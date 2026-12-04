#include "kasmlang/grammar.h"

#include <cstdint>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

int main()
{
    KasmGrammar grammar;
    std::vector<std::unique_ptr<Statement>> statements;
    std::string error;
    struct ByteCase
    {
        const char *name;
        const char *source;
        std::vector<std::uint8_t> little;
        std::vector<std::uint8_t> big;
    };
    const ByteCase cases[] = {
        {
            "absolute data label",
            "format raw\norg 0x80\ndb target\ndw target\ndd target\ndq target\ntarget:\n",
            {0x8F, 0x8F, 0x00, 0x8F, 0x00, 0x00, 0x00,
             0x8F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
            {0x8F, 0x00, 0x8F, 0x00, 0x00, 0x00, 0x8F,
             0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x8F},
        },
        {
            "db/dw",
            "db 0xAA\ndw 0x1234, 0xFFFF\ndb 0xBB\n",
            {0xAA, 0x34, 0x12, 0xFF, 0xFF, 0xBB},
            {0xAA, 0x12, 0x34, 0xFF, 0xFF, 0xBB},
        },
        {
            "dd",
            "db 0xAA\ndd 0x12345678, 0xFFFFFFFF, 0\ndb 0xBB\n",
            {0xAA, 0x78, 0x56, 0x34, 0x12, 0xFF, 0xFF, 0xFF, 0xFF,
             0, 0, 0, 0, 0xBB},
            {0xAA, 0x12, 0x34, 0x56, 0x78, 0xFF, 0xFF, 0xFF, 0xFF,
             0, 0, 0, 0, 0xBB},
        },
        {
            "dq",
            "db 0xAA\ndq 0x0123456789ABCDEF, 0xFFFFFFFFFFFFFFFF, 0\ndb 0xBB\n",
            {0xAA, 0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01,
             0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
             0, 0, 0, 0, 0, 0, 0, 0, 0xBB},
            {0xAA, 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
             0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
             0, 0, 0, 0, 0, 0, 0, 0, 0xBB},
        },
        {
            "repeat db",
            "repeat 3 db 0xA5\nrepeat 0 db 0xFF\n",
            {0xA5, 0xA5, 0xA5},
            {0xA5, 0xA5, 0xA5},
        },
        {
            "repeat count expression",
            "repeat (2 + 1) db 0\nrepeat 6 / 3 dw 0x1234\n",
            {0, 0, 0, 0x34, 0x12, 0x34, 0x12},
            {0, 0, 0, 0x12, 0x34, 0x12, 0x34},
        },
        {
            "repeat dw",
            "repeat 2 dw 0x1234\n",
            {0x34, 0x12, 0x34, 0x12},
            {0x12, 0x34, 0x12, 0x34},
        },
        {
            "repeat dd",
            "repeat 2 dd 0x12345678\n",
            {0x78, 0x56, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12},
            {0x12, 0x34, 0x56, 0x78, 0x12, 0x34, 0x56, 0x78},
        },
        {
            "repeat dq",
            "repeat 2 dq 0x0123456789ABCDEF\n",
            {0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01,
             0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01},
            {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
             0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF},
        },
        {
            "repeat value expressions",
            "repeat 3 db ($ + 1)\n"
            "repeat 2 dw (0x1200 + $)\n"
            "repeat 2 dd (0x10203000 + $)\n"
            "repeat 2 dq (0x0123456789ABCD00 + ($ - $$))\n",
            {0x01, 0x02, 0x03, 0x03, 0x12, 0x05, 0x12,
             0x07, 0x30, 0x20, 0x10, 0x0B, 0x30, 0x20, 0x10,
             0x0F, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01,
             0x17, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01},
            {0x01, 0x02, 0x03, 0x12, 0x03, 0x12, 0x05,
             0x10, 0x20, 0x30, 0x07, 0x10, 0x20, 0x30, 0x0B,
             0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0x0F,
             0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0x17},
        },
    };
    const Endianness byte_orders[] = {Endianness::Little, Endianness::Big};
    int failures = 0;
    for (const auto &test : cases)
    {
        grammar.set_source(Source{"bytes.asm", test.source});
        statements.clear();
        if (!grammar.parse_statements(statements, error))
        {
            std::cerr << test.name << " parsing failed: " << error << '\n';
            ++failures;
            continue;
        }
        for (const auto order : byte_orders)
        {
            const char *order_name = order == Endianness::Little ? "Little" : "Big";
            const auto &expected = order == Endianness::Little ? test.little : test.big;
            std::vector<std::uint8_t> output;
            if (!grammar.collect_bytes(statements, output, order, error))
            {
                std::cerr << test.name << ' ' << order_name
                          << " collection failed: " << error << '\n';
                ++failures;
                continue;
            }
            if (output != expected)
            {
                std::cerr << test.name << ' ' << order_name << " produced unexpected bytes\n";
                ++failures;
                continue;
            }
            std::cout << test.name << ' ' << order_name << " bytes:";
            for (const auto byte : output)
            {
                std::cout << ' ' << static_cast<unsigned>(byte);
            }
            std::cout << '\n';
        }
    }

    grammar.set_source(Source{
        "format-debug.asm",
        "format testformat\ndb 0xAA\ndw 0x1234\n",
    });
    statements.clear();
    if (!grammar.parse_statements(statements, error) ||
        !grammar.analyze(statements, error))
    {
        std::cerr << "Format debug fixture failed: " << error << '\n';
        ++failures;
    }
    else
    {
        for (const auto order : byte_orders)
        {
            const char *order_name = order == Endianness::Little ? "Little" : "Big";
            std::vector<std::uint8_t> output;
            std::ostringstream debug_output;
            auto *previous_buffer = std::cout.rdbuf(debug_output.rdbuf());
            const bool collected = grammar.collect_bytes(statements, output, order, error);
            std::cout.rdbuf(previous_buffer);

            if (!collected)
            {
                std::cerr << order_name << " format collection failed: " << error << '\n';
                ++failures;
                continue;
            }
            const std::vector<std::uint8_t> expected = order == Endianness::Little
                                                           ? std::vector<std::uint8_t>{0xAA, 0x34, 0x12}
                                                           : std::vector<std::uint8_t>{0xAA, 0x12, 0x34};
            if (output != expected ||
                debug_output.str() != "Output Format: testformat\n")
            {
                std::cerr << order_name << " format debug message or bytes did not match\n";
                ++failures;
                continue;
            }
            std::cout << debug_output.str()
                      << order_name << " format directive emitted no extra bytes\n";
        }
    }

    const char *invalid_directives[] = {
        "db 256",
        "dw 65536",
        "dd 4294967296",
        "dq 18446744073709551616",
        "dd",
        "dq",
        "dd 1 + 2",
        "dq 1 + 2",
        "repeat 3",
        "repeat 3 format raw",
        "repeat (2 +) db 0",
        "repeat 3 db 0, 9",
    };
    for (const auto *directive : invalid_directives)
    {
        grammar.set_source(Source{"invalid-bytes.asm", std::string("db 1\n") + directive + "\n"});
        statements.clear();
        if (!grammar.parse_statements(statements, error))
        {
            std::cerr << "Failed to parse invalid fixture " << directive << ": " << error << '\n';
            ++failures;
            continue;
        }
        error.clear();
        if (grammar.analyze(statements, error) || error.empty())
        {
            std::cerr << "Semantic analysis did not reject with an error: " << directive << '\n';
            ++failures;
        }
        for (const auto order : byte_orders)
        {
            const char *order_name = order == Endianness::Little ? "Little" : "Big";
            const std::vector<std::uint8_t> original{0xCC};
            std::vector<std::uint8_t> output = original;
            error.clear();
            if (grammar.collect_bytes(statements, output, order, error))
            {
                std::cerr << order_name << " accepted invalid directive: " << directive << '\n';
                ++failures;
                continue;
            }
            if (error.empty() || output != original)
            {
                std::cerr << order_name << " rejection lacked an error or modified output: "
                          << directive << '\n';
                ++failures;
                continue;
            }
            std::cout << order_name << " rejected " << directive
                      << "; output unchanged: " << error << '\n';
        }
    }

    grammar.set_source(Source{"repeat-error.asm", "repeat 1 + ) db 0\n"});
    statements.clear();

    if (!grammar.parse_statements(statements, error))
    {
        std::cerr << "Failed to parse repeat statement: " << error << '\n';
        ++failures;
    }
    else if (grammar.analyze(statements, error))
    {
        std::cerr << "Expected the repeat count to fail\n";
        ++failures;
    }
    else if (grammar.error_filename() != "repeat-error.asm" ||
             grammar.error_span().begin != 11 ||
             grammar.error_span().end != 12)
    {
        std::cerr << "Expected the error to point at ')'\n";
        ++failures;
    }

    grammar.set_source(Source{"repeat-eval.asm", "repeat 1 / 0 db 0\n"});
    statements.clear();

    if (!grammar.parse_statements(statements, error))
    {
        std::cerr << "Failed to parse repeat statement: " << error << '\n';
        ++failures;
    }
    else
    {
        std::vector<std::uint8_t> evaluation_output;
        if (grammar.collect_bytes(statements, evaluation_output, Endianness::Little, error))
        {
            std::cerr << "Expected division by zero to fail\n";
            ++failures;
        }
        else if (grammar.error_filename() != "repeat-eval.asm" ||
                 grammar.error_span().begin != 7 ||
                 grammar.error_span().end != 12)
        {
            std::cerr << "Expected the error to point at '1 / 0'\n";
            ++failures;
        }
    }

    return failures == 0 ? 0 : 1;
}
