#pragma once
#include <memory>
#include "vertex/common/grammar.h"
#include "lexer.h"
#include "parser.h"
#include "kasmlang/semantic.h"
#include "kasmlang/statements/statements.h"
#include "utils/integer.h"
#include <algorithm>
#include <cctype>
#include <iostream>
#include <limits>
#include "vertex/common/symbols.h"
#include "vertex/common/fixup.h"
#include <string>
#include <filesystem>
#include "vertex/common/source.h"
#include "vertex/common/source_map.h"

class KasmGrammar : public Grammar
{
public:
    KasmGrammar() : Grammar("kasmlang") {}
    bool parse_statements(
        std::vector<std::unique_ptr<Statement>> &statements,
        std::string &error) override
    {
        auto *kasmParser = dynamic_cast<KasmParser *>(parser());
        if (!kasmParser)
        {
            error = "Failed to create parser";
            return false;
        }
        if (!kasmParser->parse_statements(statements, error))
        {
            return false;
        }
        std::vector<std::unique_ptr<Statement>> expanded_statements;

        for (auto &statement : statements)
        {
            if (auto *named = dynamic_cast<NamedStatement *>(statement.get()))
            {
                named->set_filename(lexer()->source().path);
            }

            const auto *directive = dynamic_cast<const DirectiveStatement *>(statement.get());

            if (!directive || directive->name() != "include")
            {
                expanded_statements.push_back(std::move(statement));
                continue;
            }
            const auto &operands = directive->operands();
            if (operands.size() != 1 || operands.front().size() != 1 ||
                operands.front().front().kind != "string")
            {
                error = "Expected one quoted filename after 'include'";
                return false;
            }
            const auto &filename = operands.front().front().text;
            const std::filesystem::path source_path(lexer()->source().path);
            const auto include_path = source_path.parent_path() / filename;
            Source included_source;
            const auto path = include_path.string();

            if (!Source::load(path, included_source))
            {
                error = "Could not load include file: " + path;
                return false;
            }
            add_source_path(path);

            KasmLexer include_lexer(included_source);
            KasmParser include_parser(include_lexer.tokenize());

            std::vector<std::unique_ptr<Statement>> included_statements;
            if (!include_parser.parse_statements(included_statements, error))
            {
                error = path + ": " + error;
                return false;
            }

            for (auto &included_statement : included_statements)
            {
                if (auto *included_directive = dynamic_cast<NamedStatement *>(included_statement.get()))
                {
                    included_directive->set_filename(path);
                }
                expanded_statements.push_back(std::move(included_statement));
            }
        }

        statements = std::move(expanded_statements);
        return true;
    }
    bool analyze(
        const std::vector<std::unique_ptr<Statement>> &statements,
        std::string &error) override
    {
        set_error_location("", {});
        set_format("");
        KasmSemanticAnalyzer analyzer;
        if (!analyzer.analyze(statements, error))
        {
            set_error_location(analyzer.error_filename(), analyzer.error_span());
            return false;
        }
        set_format(analyzer.format());
        return true;
    }
    bool collect_bytes(
        const std::vector<std::unique_ptr<Statement>> &statements,
        std::vector<std::uint8_t> &output,
        Endianness endianness,
        std::string &error) override
    {
        return collect_bytes(statements, output, endianness, nullptr, error);
    }

    bool collect_bytes(
        const std::vector<std::unique_ptr<Statement>> &statements,
        std::vector<std::uint8_t> &output,
        Cpu &cpu,
        std::string &error,
        DebugMap *debug_map = nullptr) override
    {
        const std::string initial_option(cpu.configuration());
        std::vector<std::uint8_t> bytes;
        DebugMap collected_map;
        const bool collected = collect_bytes(statements, bytes, cpu.endianness(), &cpu, error,
                                             debug_map ? &collected_map : nullptr);
        if (!initial_option.empty() && cpu.configuration() != initial_option &&
            !cpu.configure(initial_option))
        {
            if (collected)
            {
                error = "Could not restore the CPU configuration: " + initial_option;
            }
            return false;
        }
        if (collected)
        {
            output = std::move(bytes);
            if (debug_map)
            {
                *debug_map = std::move(collected_map);
            }
        }
        return collected;
    }

private:
    struct JumpFixup
    {
        Fixup fixup;
        std::string cpu_option;
        std::string filename;
    };

    struct AbsoluteFixup
    {
        Token target;
        std::string filename;
        std::size_t offset;
        std::size_t size;
        std::string encoder_key{};
        std::string cpu_option{};
        std::optional<std::uint16_t> far_segment{};
    };

    static bool is_label_reference(const Token &token)
    {
        return token.kind == "identifier" || token.kind == "directive";
    }

    static std::size_t data_width(const std::string &directive)
    {
        if (directive == "db") return 1;
        if (directive == "dw") return 2;
        if (directive == "dd") return 4;
        if (directive == "dq") return 8;
        return 0;
    }

    bool collect_bytes(
        const std::vector<std::unique_ptr<Statement>> &statements,
        std::vector<std::uint8_t> &output,
        Endianness endianness,
        Cpu *cpu,
        std::string &error,
        DebugMap *debug_map = nullptr)
    {
        SymbolTable symbols;
        std::vector<JumpFixup> fixups;
        std::vector<AbsoluteFixup> absolute_fixups;

        if (!analyze(statements, error))
        {
            return false;
        }

        std::vector<std::uint8_t> bytes;
        std::vector<DebugByteRange> debug_ranges;
        std::uint64_t origin = 0;
        const auto check_address = [&](std::size_t offset, const NamedStatement &statement, Span span)
        {
            if (offset <= std::numeric_limits<std::uint64_t>::max() - origin)
            {
                return true;
            }
            error = "Assembly address is out of range";
            set_error_location(statement.filename(), span);
            return false;
        };

        for (const auto &statement : statements)
        {
            if (const auto *label = dynamic_cast<const LabelStatement *>(statement.get()))
            {
                if (!check_address(bytes.size(), *label, label->span()))
                {
                    return false;
                }
                if (!symbols.addSymbol({SymbolType::Label, label->name(), bytes.size(), label->filename(), label->span()}))
                {
                    const Symbol *duplicate = symbols.getSymbol(label->name());
                    Source first_source;

                    error = "Duplicate label: " + label->name();
                    if (duplicate && Source::load(duplicate->filename, first_source))
                    {
                        const auto [line, column] =
                            first_source.line_column(duplicate->definition_span.begin);
                        error += " (first defined at " + duplicate->filename + ":" +
                                 std::to_string(line) + ":" + std::to_string(column) + ")";
                    }
                    set_error_location(label->filename(), label->span());
                    return false;
                }
                continue;
            }

            if (const auto *instruction = dynamic_cast<const InstructionStatement *>(statement.get()))
            {
                const auto start_offset = bytes.size();

                if (instruction->name() == "jmp" ||
                    instruction->name() == "jz" ||
                    instruction->name() == "jnz")
                {
                    if (!collect_jump(*instruction, cpu, bytes, fixups, absolute_fixups, error))
                    {
                        return false;
                    }
                }
                else if (!collect_instruction(*instruction, cpu, bytes, absolute_fixups, error))
                {
                    return false;
                }
                if (bytes.size() > start_offset)
                {
                    if (!check_address(bytes.size() - 1, *instruction, instruction->span()))
                    {
                        return false;
                    }
                    if (debug_map)
                    {
                        debug_ranges.push_back({start_offset,
                                                bytes.size() - start_offset,
                                                instruction->filename(),
                                                instruction->span()});
                    }
                }
                continue;
            }

            const auto *directive =
                dynamic_cast<const DirectiveStatement *>(statement.get());

            if (!directive || (directive->name() != "db" &&
                               directive->name() != "dw" &&
                               directive->name() != "dd" &&
                               directive->name() != "dq" &&
                               directive->name() != "format" &&
                               directive->name() != "repeat" &&
                               directive->name() != "include" &&
                               directive->name() != "code16" &&
                               directive->name() != "code32" &&
                               directive->name() != "code64" &&
                               directive->name() != "org"))
            {
                error = "Unsupported statement for byte collection";
                return false;
            }
            if (directive->name() == "org")
            {
                if (!bytes.empty() || !symbols.getSymbols().empty())
                {
                    error = "'org' must appear before any labels or emitted bytes";
                    set_error_location(directive->filename(), directive->span());
                    return false;
                }

                const auto &tokens = directive->operands().front();
                Expression expression;
                std::optional<Span> error_span;
                if (!parse_expression(tokens, expression, error, &error_span) ||
                    !evaluate(expression, expression.root, origin, error, nullptr, &error_span))
                {
                    set_error_location(directive->filename(),
                                       error_span.value_or(directive->span()));
                    return false;
                }
                continue;
            }

            if (directive->name() == "code16" || directive->name() == "code32" || directive->name() == "code64")
            {
                if (!cpu || cpu->configuration().empty() || !cpu->configure(directive->name()))
                {
                    error = "CPU does not support directive: " + directive->name();
                    return false;
                }
                continue;
            }

            const auto start_offset = bytes.size();

            const auto width = data_width(directive->name());
            for (const auto &operand : directive->operands())
            {
                if (width != 0 && operand.size() == 1 && is_label_reference(operand.front()))
                {
                    absolute_fixups.push_back({operand.front(), directive->filename(), bytes.size(), width});
                    bytes.insert(bytes.end(), width, 0);
                    continue;
                }

                if (directive->name() == "include")
                {

                    if (operand.size() != 1)
                    {
                        error = "Expected 'include <file>'";
                        return false;
                    }
                    const auto &file_token = operand.front();
                    const std::string &file_name = file_token.text;

                    continue;
                }
                if (directive->name() == "repeat")
                {
                    const auto data = std::find_if(
                        operand.begin(), operand.end(), [](const Token &token)
                        { return token.kind == "directive" &&
                                 (token.text == "db" || token.text == "dw" ||
                                  token.text == "dd" || token.text == "dq"); });

                    if (data == operand.end() || data == operand.begin() ||
                        data + 1 == operand.end())
                    {
                        error = "Expected 'repeat <count> <data directive> <value>'";
                        return false;
                    }

                    const auto &data_directive = data->text;
                    const std::vector<Token> count_tokens(operand.begin(), data);
                    const std::vector<Token> value_tokens(data + 1, operand.end());

                    Expression expression;
                    std::uint64_t repeat_count = 0;
                    if (!check_address(bytes.size(), *directive, directive->span()))
                    {
                        return false;
                    }
                    const ExpressionPosition position{origin + bytes.size(), origin};

                    std::optional<Span> error_span;

                    if (!parse_expression(count_tokens, expression, error, &error_span) ||
                        !evaluate(expression, expression.root, repeat_count, error, &position, &error_span))
                    {
                        if (error_span)
                        {
                            set_error_location(directive->filename(), *error_span);
                        }
                        return false;
                    }
                    const auto width = data_width(data_directive);
                    Expression value_expression;
                    if (!parse_expression(value_tokens, value_expression, error, &error_span))
                    {
                        set_error_location(directive->filename(),
                                           error_span.value_or(value_tokens.front().span));
                        return false;
                    }

                    std::uint64_t remaining = repeat_count;
                    do
                    {
                        if (!check_address(bytes.size(), *directive, value_tokens.front().span))
                        {
                            return false;
                        }
                        const ExpressionPosition value_position{origin + bytes.size(), origin};

                        std::uint64_t value = 0;
                        if (!evaluate(value_expression, value_expression.root, value, error,
                                      &value_position, &error_span))
                        {
                            set_error_location(directive->filename(),
                                               error_span.value_or(value_tokens.front().span));
                            return false;
                        }
                        if (width < sizeof(value) && (value >> (width * 8)) != 0)
                        {
                            error = "Repeated value is out of range for " + data_directive;
                            set_error_location(directive->filename(), value_tokens.front().span);
                            return false;
                        }

                        // Validate the initializer even when the count is zero.
                        if (remaining == 0)
                        {
                            break;
                        }
                        for (std::size_t byte = 0; byte < width; ++byte)
                        {
                            const auto index = endianness == Endianness::Little
                                                   ? byte
                                                   : width - 1 - byte;
                            bytes.push_back(static_cast<std::uint8_t>(value >> (index * 8)));
                        }
                        --remaining;
                    } while (remaining != 0);

                    continue;
                }
                if (directive->name() == "dq")
                {
                    std::uint64_t qword = 0;
                    if (!parse_qword(operand.front().text, qword))
                    {
                        error = "Invalid qword value: " + operand.front().text;
                        return false;
                    }
                    if (endianness == Endianness::Little)
                    {
                        bytes.push_back(static_cast<std::uint8_t>(qword & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 8) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 16) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 24) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 32) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 40) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 48) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 56) & 0xFF));
                    }
                    else
                    {
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 56) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 48) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 40) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 32) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 24) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 16) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((qword >> 8) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>(qword & 0xFF));
                    }
                    continue;
                }
                if (directive->name() == "dd")
                {
                    std::uint32_t dword = 0;
                    if (!parse_dword(operand.front().text, dword))
                    {
                        error = "Invalid dword value: " + operand.front().text;
                        return false;
                    }
                    if (endianness == Endianness::Little)
                    {
                        bytes.push_back(static_cast<std::uint8_t>(dword & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((dword >> 8) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((dword >> 16) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((dword >> 24) & 0xFF));
                    }
                    else
                    {
                        bytes.push_back(static_cast<std::uint8_t>((dword >> 24) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((dword >> 16) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((dword >> 8) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>(dword & 0xFF));
                    }
                    continue;
                }
                if (directive->name() == "dw")
                {
                    std::uint16_t word = 0;
                    if (!parse_word(operand.front().text, word))
                    {
                        error = "Invalid word value: " + operand.front().text;
                        return false;
                    }

                    if (endianness == Endianness::Little)
                    {
                        bytes.push_back(static_cast<std::uint8_t>(word & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>((word >> 8) & 0xFF));
                    }
                    else
                    {
                        bytes.push_back(static_cast<std::uint8_t>((word >> 8) & 0xFF));
                        bytes.push_back(static_cast<std::uint8_t>(word & 0xFF));
                    }
                    continue;
                }
                else if (directive->name() == "db")
                {
                    Expression expression;
                    std::optional<Span> error_span;
                    std::uint64_t value = 0;

                    if (!check_address(bytes.size(), *directive, operand.front().span))
                    {
                        return false;
                    }

                    const ExpressionPosition position{origin + bytes.size(), origin};
                    if (!parse_expression(operand, expression, error, &error_span) ||
                        !evaluate(expression, expression.root, value, error, &position, &error_span))
                    {
                        set_error_location(directive->filename(),
                                           error_span.value_or(operand.front().span));
                        return false;
                    }

                    if (value > std::numeric_limits<std::uint8_t>::max())
                    {
                        error = "Byte expression is out of range";
                        set_error_location(directive->filename(), operand.front().span);
                        return false;
                    }

                    bytes.push_back(static_cast<std::uint8_t>(value));
                }
                else if (directive->name() == "format")
                {
                    // No bytes are generated for the format directive
                    if (operand.empty())
                    {
                        error = "The 'format' directive requires a format specifier.";
                        return false;
                    }
                    std::string format = operand.front().text;
                    // For now just print the format specifier
                    std::cout << "Output Format: " << format << std::endl;
                }
            }
            if (bytes.size() > start_offset)
            {
                if (!check_address(bytes.size() - 1, *directive, directive->span()))
                {
                    return false;
                }
                if (debug_map)
                {
                    debug_ranges.push_back({start_offset,
                                            bytes.size() - start_offset,
                                            directive->filename(),
                                            directive->span()});
                }
            }
        }

        if (!fixups.empty() && !resolve_jump_fixups(fixups, symbols, *cpu, bytes, error))
        {
            return false;
        }
        if (!resolve_absolute_fixups(absolute_fixups, symbols, origin, endianness, cpu, bytes, error))
        {
            return false;
        }

        if (debug_map)
        {
            debug_map->byte_ranges = std::move(debug_ranges);
            debug_map->symbols = symbols.getSymbols();
            debug_map->origin = origin;
        }

        output = std::move(bytes);
        return true;
    }

    static Operand absolute_operand(std::uint64_t address, std::optional<std::uint16_t> far_segment)
    {
        if (far_segment)
        {
            return FarOperand{*far_segment, static_cast<std::uint32_t>(address)};
        }
        return AbsoluteMemoryOperand{address};
    }

    bool collect_absolute_instruction(const InstructionStatement &instruction,
                                      const Token &target, const std::string &encoder_key,
                                      std::optional<std::uint16_t> far_segment, const Cpu *cpu,
                                      std::vector<std::uint8_t> &bytes,
                                      std::vector<AbsoluteFixup> &fixups, std::string &error)
    {
        const auto start = bytes.size();
        if (!cpu || !cpu->encoder() || !cpu->register_file() ||
            !cpu->encoder()->encode(*cpu->register_file(), encoder_key,
                                    {absolute_operand(0, far_segment)}, bytes) ||
            bytes.size() == start)
        {
            error = "Unsupported instruction or operands: " + encoder_key;
            set_error_location(instruction.filename(), target.span);
            return false;
        }
        fixups.push_back({target, instruction.filename(), start, bytes.size() - start,
                          encoder_key, std::string(cpu->configuration()), far_segment});
        return true;
    }

    bool resolve_absolute_fixups(const std::vector<AbsoluteFixup> &fixups,
                                 const SymbolTable &symbols, std::uint64_t origin,
                                 Endianness endianness, Cpu *cpu,
                                 std::vector<std::uint8_t> &bytes, std::string &error)
    {
        for (const auto &fixup : fixups)
        {
            const auto fail = [&](std::string message)
            {
                error = std::move(message) + fixup.target.text;
                set_error_location(fixup.filename, fixup.target.span);
                return false;
            };
            const auto *symbol = symbols.getSymbol(fixup.target.text);
            if (!symbol)
            {
                return fail("Unknown label: ");
            }

            // Collection already checked that each label's assembly address fits.
            const auto address = origin + symbol->offset;
            if (fixup.encoder_key.empty())
            {
                if (fixup.size < sizeof(address) && (address >> (fixup.size * 8)) != 0)
                {
                    return fail("Absolute address out of range for label: ");
                }
                for (std::size_t i = 0; i < fixup.size; ++i)
                {
                    const auto byte = endianness == Endianness::Little ? i : fixup.size - 1 - i;
                    bytes[fixup.offset + i] = static_cast<std::uint8_t>(address >> (byte * 8));
                }
                continue;
            }

            if (!fixup.cpu_option.empty() && cpu->configuration() != fixup.cpu_option &&
                !cpu->configure(fixup.cpu_option))
            {
                return fail("Could not configure the CPU for absolute reference to label: ");
            }
            std::vector<std::uint8_t> encoded;
            if ((fixup.far_segment && address > std::numeric_limits<std::uint32_t>::max()) ||
                !cpu->encoder()->encode(*cpu->register_file(), fixup.encoder_key,
                                        {absolute_operand(address, fixup.far_segment)}, encoded))
            {
                return fail("Absolute address out of range for label: ");
            }
            if (encoded.size() != fixup.size)
            {
                return fail("Absolute fixup changed instruction size for label: ");
            }
            std::copy(encoded.begin(), encoded.end(), bytes.data() + fixup.offset);
        }
        return true;
    }

    bool collect_jump(const InstructionStatement &instruction,
                             const Cpu *cpu,
                             std::vector<std::uint8_t> &bytes,
                             std::vector<JumpFixup> &fixups,
                             std::vector<AbsoluteFixup> &absolute_fixups,
                             std::string &error)
    {
        const auto &operands = instruction.operands();
        const bool unconditional = instruction.name() == "jmp";
        if (operands.size() != 1)
        {
            error = "Expected 'jmp label' or 'jmp near label'";
            return false;
        }
        const auto &tokens = operands.front();
        const bool far = unconditional && tokens.size() > 1 && tokens.front().text == "far";
        if (far)
        {
            std::uint16_t segment = 0;
            std::uint32_t target_offset = 0;

            if (tokens.size() != 4 || tokens[2].text != ":" ||
                !parse_word(tokens[1].text, segment))
            {
                error = "Expected 'jmp far segment:offset' with a 16-bit segment";
                return false;
            }
            if (is_label_reference(tokens[3]))
            {
                return collect_absolute_instruction(instruction, tokens[3], "jmp far", segment,
                                                    cpu, bytes, absolute_fixups, error);
            }
            if (!parse_dword(tokens[3].text, target_offset))
            {
                error = "Expected a far jump offset of at most 32 bits or a label";
                set_error_location(instruction.filename(), tokens[3].span);
                return false;
            }

            if (!cpu || !cpu->encoder() || !cpu->register_file() ||
                !cpu->encoder()->encode(*cpu->register_file(), "jmp far",
                                        {FarOperand{segment, target_offset}}, bytes))
            {
                error = "The selected CPU cannot encode a far jump";
                return false;
            }

            return true;
        }
        const bool near = unconditional && tokens.size() == 2 && tokens.front().kind == "identifier" &&
                          tokens.front().text == "near";
        if (tokens.size() != 1 && !near)
        {
            error = "Expected 'jmp label' or 'jmp near label'";
            return false;
        }
        const auto &target = tokens.back();
        // A label name can also be a directive keyword or a suffix-style hex literal.
        if (target.kind == "label" || target.text.empty() ||
            !std::isalpha(static_cast<unsigned char>(target.text.front())))
        {
            error = "Expected a jump target label";
            return false;
        }

        const std::string encoder_key = near ? "jmp near" : instruction.name();
        const auto start = bytes.size();
        if (!cpu || !cpu->encoder() || !cpu->register_file() ||
            !cpu->encoder()->encode(*cpu->register_file(), encoder_key, {RelativeOperand{0}}, bytes) ||
            bytes.size() == start)
        {
            error = "The selected CPU cannot encode a relative jump";
            return false;
        }
        fixups.push_back({{target.text, start, bytes.size(), target.span, encoder_key},
                          std::string(cpu->configuration()),
                          instruction.filename()});
        return true;
    }

    bool resolve_jump_fixups(const std::vector<JumpFixup> &fixups,
                             const SymbolTable &symbols,
                             Cpu &cpu,
                             std::vector<std::uint8_t> &bytes,
                             std::string &error)
    {
        for (const auto &[fixup, cpu_option, filename] : fixups)
        {
            const auto *target = symbols.getSymbol(fixup.target);
            if (!target)
            {
                error = "Unknown label: " + fixup.target;
                set_error_location(filename, fixup.source_span);
                return false;
            }

            const bool backward = target->offset < fixup.next_offset;
            const auto distance = backward ? fixup.next_offset - target->offset
                                           : target->offset - fixup.next_offset;
            if (distance > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
            {
                error = "Relative jump out of range for label: " + fixup.target;
                set_error_location(filename, fixup.source_span);
                return false;
            }
            const auto magnitude = static_cast<std::int64_t>(distance);
            const auto displacement = backward ? -magnitude : magnitude;

            if (!cpu_option.empty() && cpu.configuration() != cpu_option &&
                !cpu.configure(cpu_option))
            {
                error = "Could not configure the CPU for jump to label: " + fixup.target;
                set_error_location(filename, fixup.source_span);
                return false;
            }

            std::vector<std::uint8_t> encoded;
            if (!cpu.encoder()->encode(*cpu.register_file(), fixup.encoder_key,
                                       {RelativeOperand{displacement}}, encoded))
            {
                error = "Relative jump out of range for label: " + fixup.target;
                set_error_location(filename, fixup.source_span);
                return false;
            }
            if (encoded.size() != fixup.next_offset - fixup.instruction_offset)
            {
                error = "Relative jump changed size for label: " + fixup.target;
                set_error_location(filename, fixup.source_span);
                return false;
            }

            std::copy(encoded.begin(), encoded.end(), bytes.data() + fixup.instruction_offset);
        }
        return true;
    }

    bool collect_instruction(const InstructionStatement &instruction,
                             const Cpu *cpu,
                             std::vector<std::uint8_t> &bytes,
                             std::vector<AbsoluteFixup> &absolute_fixups,
                             std::string &error)
    {
        if (!cpu || !cpu->encoder() || !cpu->register_file())
        {
            error = "No CPU encoder and register file available for '" + instruction.name() + "'";
            return false;
        }

        const RegisterFile &registers = *cpu->register_file();
        if ((instruction.name() == "lgdt" || instruction.name() == "lidt") &&
            instruction.operands().size() == 1)
        {
            const auto &tokens = instruction.operands().front();
            if (tokens.size() == 3 && tokens.front().kind == "opening_bracket" &&
                is_label_reference(tokens[1]) && tokens.back().kind == "closing_bracket")
            {
                return collect_absolute_instruction(instruction, tokens[1], instruction.name(),
                                                    std::nullopt, cpu, bytes, absolute_fixups, error);
            }
        }
        std::vector<Operand> operands;
        operands.reserve(instruction.operands().size());
        std::optional<Span> memory_span;
        for (const auto &tokens : instruction.operands())
        {
            // A bare register name can also look like a suffix-style hex literal (ah, bh, ch, dh).
            if (tokens.size() == 1 &&
                (tokens.front().kind == "identifier" ||
                 (tokens.front().kind == "integer" && registers.getRegisterByName(tokens.front().text))))
            {
                operands.emplace_back(RegisterOperand{tokens.front().text});
                continue;
            }
            if (!tokens.empty() && tokens.front().kind == "opening_bracket")
            {
                memory_span = tokens.front().span;
                if (tokens.size() == 3 &&
                    tokens[1].kind == "integer" &&
                    tokens[2].kind == "closing_bracket")
                {
                    std::uint64_t address = 0;
                    if (!parse_integer(tokens[1].text, address))
                    {
                        error = "Invalid absolute memory address";
                        set_error_location(instruction.filename(), tokens[1].span);
                        return false;
                    }

                    operands.emplace_back(AbsoluteMemoryOperand{address});
                    continue;
                }
                if (tokens.size() == 7 &&
                    tokens[1].kind == "identifier" &&
                    tokens[2].kind == "punctuation" && tokens[2].text == "+" &&
                    tokens[3].kind == "identifier" &&
                    tokens[4].kind == "punctuation" && tokens[4].text == "*" &&
                    tokens[5].kind == "integer" &&
                    tokens[6].kind == "closing_bracket")
                {
                    std::uint64_t scale = 0;
                    if (!parse_integer(tokens[5].text, scale) ||
                        (scale != 1 && scale != 2 && scale != 4 && scale != 8))
                    {
                        error = "Memory index scale must be 1, 2, 4, or 8";
                        set_error_location(instruction.filename(), tokens[5].span);
                        return false;
                    }

                    operands.emplace_back(MemoryOperand{
                        tokens[1].text, tokens[3].text, static_cast<std::uint32_t>(scale)});
                    continue;
                }
                if (tokens.size() == 5 &&
                    tokens[1].kind == "identifier" &&
                    tokens[2].kind == "punctuation" &&
                    (tokens[2].text == "+" || tokens[2].text == "-") &&
                    tokens[3].kind == "integer" &&
                    tokens[4].kind == "closing_bracket")
                {
                    const bool negative = tokens[2].text == "-";
                    constexpr auto max_positive =
                        static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
                    const auto max_magnitude = negative ? max_positive + 1 : max_positive;

                    std::uint64_t magnitude = 0;
                    if (!parse_integer(tokens[3].text, magnitude) || magnitude > max_magnitude)
                    {
                        error = "Memory displacement is out of range";
                        set_error_location(instruction.filename(), tokens[3].span);
                        return false;
                    }

                    std::int64_t displacement;
                    if (magnitude > max_positive)
                    {
                        displacement = std::numeric_limits<std::int64_t>::min();
                    }
                    else
                    {
                        const auto value = static_cast<std::int64_t>(magnitude);
                        displacement = negative ? -value : value;
                    }

                    operands.emplace_back(MemoryOperand{tokens[1].text, {}, 1, displacement});
                    continue;
                }
                if (tokens.size() != 3 ||
                    tokens[1].kind != "identifier" ||
                    tokens.back().kind != "closing_bracket")
                {
                    error = "Expected a memory operand of the form [base]";
                    set_error_location(instruction.filename(), tokens[0].span);
                    return false;
                }

                operands.emplace_back(MemoryOperand{tokens[1].text});
                continue;
            }
            Expression expression;
            std::uint64_t value = 0;
            if (!parse_expression(tokens, expression, error) ||
                !evaluate(expression, expression.root, value, error))
            {
                return false;
            }
            operands.emplace_back(ImmediateOperand{value});
        }

        if (!cpu->encoder()->encode(registers, instruction.name(), operands, bytes))
        {
            error = "Unsupported instruction or operands: " + instruction.name();
            if (memory_span)
            {
                set_error_location(instruction.filename(), *memory_span);
            }
            return false;
        }
        return true;
    }

protected:
    std::unique_ptr<Lexer> make_lexer(const Source &source) override
    {
        return std::make_unique<KasmLexer>(source);
    }

    std::unique_ptr<Parser> make_parser(std::vector<Token> tokens) override
    {
        return std::make_unique<KasmParser>(std::move(tokens));
    }
};
