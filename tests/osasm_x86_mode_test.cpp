#include "kasmlang/grammar.h"

// Mode selection is private to the x86 plugin.
#include "x86_cpu.cpp"

#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using Bytes = std::vector<std::uint8_t>;

std::string hex_bytes(const Bytes &bytes)
{
    std::ostringstream output;
    output << std::hex << std::uppercase << std::setfill('0');
    const char *separator = "";
    for (const auto byte : bytes)
    {
        output << separator << std::setw(2) << static_cast<unsigned>(byte);
        separator = " ";
    }
    return output.str();
}

bool near_jump_round_trip(X86Cpu &cpu, std::int64_t displacement, const Bytes &expected)
{
    Bytes bytes;
    if (!cpu.encoder()->encode(*cpu.register_file(), "jmp near", {RelativeOperand{displacement}}, bytes) ||
        bytes != expected)
    {
        std::cerr << "Near displacement " << displacement << " produced " << hex_bytes(bytes)
                  << ", expected " << hex_bytes(expected) << '\n';
        return false;
    }

    auto *decoder = cpu.decoder();
    std::size_t offset = 0;
    std::string text;
    if (!decoder->decode(*cpu.register_file(), bytes, offset, text) || offset != bytes.size() ||
        text != "jmp near relative " + std::to_string(displacement))
    {
        std::cerr << "Near jump did not round-trip: " << hex_bytes(bytes) << '\n';
        return false;
    }

    bytes.pop_back();
    offset = 0;
    return !decoder->decode(*cpu.register_file(), bytes, offset, text) && offset == 0 &&
           text == "jmp near relative " + std::to_string(displacement);
}

bool rejects_near_jump(X86Cpu &cpu, std::int64_t displacement)
{
    Bytes bytes{0x90};
    return !cpu.encoder()->encode(*cpu.register_file(), "jmp near", {RelativeOperand{displacement}}, bytes) &&
           bytes == Bytes{0x90};
}

bool check_far_jump(X86Cpu &cpu, bool supported)
{
    const Bytes expected{0xEA, 0x78, 0x56, 0x34, 0x12};
    Bytes bytes;
    const bool encoded = cpu.encoder()->encode(*cpu.register_file(), "jmp far",
                                               {FarOperand{0x1234, 0x5678}}, bytes);
    std::size_t offset = 0;
    std::string text = "unchanged";
    const bool decoded = cpu.decoder()->decode(*cpu.register_file(), expected, offset, text);
    if (supported)
        return encoded && bytes == expected && decoded && offset == expected.size() &&
               text == "jmp far 4660:22136";
    return !encoded && bytes.empty() && !decoded && offset == 0 && text == "unchanged";
}

bool check_interrupts(X86Cpu &cpu)
{
    const auto &registers = *cpu.register_file();
    for (const std::uint64_t number : {0ULL, 128ULL, 255ULL})
    {
        Bytes bytes{0x90};
        const Bytes expected{0x90, 0xCD, static_cast<std::uint8_t>(number)};
        if (!cpu.encoder()->encode(registers, "int", {ImmediateOperand{number}}, bytes) ||
            bytes != expected)
        {
            std::cerr << "Failed to encode int " << number << '\n';
            return false;
        }

        std::size_t offset = 1;
        std::string text;
        if (!cpu.decoder()->decode(registers, bytes, offset, text) ||
            offset != bytes.size() || text != "int " + std::to_string(number))
        {
            std::cerr << "Failed to decode int " << number << '\n';
            return false;
        }
    }

    const std::vector<std::vector<Operand>> invalid_operands = {
        {},
        {ImmediateOperand{256}},
        {RegisterOperand{"al"}},
        {ImmediateOperand{1}, ImmediateOperand{2}},
    };
    for (const auto &operands : invalid_operands)
    {
        Bytes bytes{0x90};
        if (cpu.encoder()->encode(registers, "int", operands, bytes) || bytes != Bytes{0x90})
        {
            std::cerr << "Invalid interrupt operands were accepted or changed output\n";
            return false;
        }
    }

    const Bytes truncated{0x90, 0xCD};
    std::size_t offset = 1;
    std::string text = "unchanged";
    if (cpu.decoder()->decode(registers, truncated, offset, text) ||
        offset != 1 || text != "unchanged")
    {
        std::cerr << "Truncated interrupt changed the decoder output\n";
        return false;
    }

    KasmGrammar grammar;
    grammar.set_source(Source{"interrupt-test.asm", "int 0\nint 0x80\nint 255\n"});
    std::vector<std::unique_ptr<Statement>> statements;
    Bytes assembly;
    std::string error;
    const Bytes expected{0xCD, 0x00, 0xCD, 0x80, 0xCD, 0xFF};
    if (!grammar.parse_statements(statements, error) ||
        !grammar.collect_bytes(statements, assembly, cpu, error) || assembly != expected)
    {
        std::cerr << "Interrupt assembly failed: " << error << '\n';
        return false;
    }

    std::cout << cpu.configuration() << " interrupt bytes: " << hex_bytes(assembly) << '\n';
    return true;
}

bool check_mov_immediates(X86Cpu &cpu, X86Mode mode)
{
    const bool narrow = mode == X86Mode::Bits16;
    const char *const registers16[] = {"ax", "cx", "dx", "bx", "sp", "bp", "si", "di"};
    const char *const registers32[] = {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"};
    const auto *names = narrow ? registers16 : registers32;
    const std::uint64_t value = narrow ? 0x5678 : 0x12345678;
    Bytes expected = narrow ? Bytes{0xB8, 0x78, 0x56} : Bytes{0xB8, 0x78, 0x56, 0x34, 0x12};

    auto *encoder = cpu.encoder();
    auto *decoder = cpu.decoder();
    const auto &registers = *cpu.register_file();
    for (std::size_t code = 0; code < 8; ++code)
    {
        expected.front() = static_cast<std::uint8_t>(0xB8 + code);
        Bytes bytes;
        if (!encoder->encode(registers, "mov", {RegisterOperand{names[code]}, ImmediateOperand{value}}, bytes) ||
            bytes != expected)
        {
            std::cerr << "Expected " << hex_bytes(expected) << " for " << names[code]
                      << ", got " << hex_bytes(bytes) << '\n';
            return false;
        }

        bytes.push_back(0x90);
        std::size_t offset = 0;
        std::string text;
        const auto mov_text = std::string("mov ") + names[code] + ", " + std::to_string(value);
        if (!decoder->decode(registers, bytes, offset, text) ||
            offset != expected.size() || text != mov_text ||
            !decoder->decode(registers, bytes, offset, text) ||
            offset != bytes.size() || text != "nop")
        {
            std::cerr << "Expected " << mov_text << " followed by nop\n";
            return false;
        }
    }

    std::cout << cpu.configuration() << " mov " << names[7] << ", " << value
              << " bytes: " << hex_bytes(expected) << '\n';
    return true;
}

bool check_mov_imm64(const char *path)
{
    Source source;
    if (!Source::load(path, source))
    {
        std::cerr << "Could not load the 64-bit mov example: " << path << '\n';
        return false;
    }

    KasmGrammar grammar;
    grammar.set_source(source);
    X86Cpu cpu;
    std::vector<std::unique_ptr<Statement>> statements;
    Bytes bytes;
    std::string error;
    if (!grammar.parse_statements(statements, error) ||
        !grammar.collect_bytes(statements, bytes, cpu, error))
    {
        std::cerr << error << '\n';
        return false;
    }

    const std::string registers64[] = {"rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi"};
    Bytes expected;
    for (std::size_t code = 0; code < 7; ++code)
    {
        expected.insert(expected.end(), {0x48, static_cast<std::uint8_t>(0xB8 + code),
                                         0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11});
    }
    expected.insert(expected.end(), {0x48, 0xBF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                                     0xBB, 0x78, 0x56, 0x34, 0x12, 0x90});
    if (bytes != expected)
    {
        std::cerr << "Expected " << hex_bytes(expected) << ", got " << hex_bytes(bytes) << '\n';
        return false;
    }

    cpu.set_mode(X86Mode::Bits64);
    auto *decoder = cpu.decoder();
    const auto &registers = *cpu.register_file();
    std::size_t offset = 0;
    const auto check_decode = [&](const std::string &expected_text, std::size_t length)
    {
        const auto start = offset;
        std::string text;
        if (!decoder->decode(registers, bytes, offset, text) ||
            text != expected_text || offset != start + length)
        {
            std::cerr << "Expected " << expected_text << " at byte " << start << '\n';
            return false;
        }
        std::cout << hex_bytes(Bytes(bytes.begin() + start, bytes.begin() + offset))
                  << " -> " << text << '\n';
        return true;
    };
    for (const auto &name : registers64)
    {
        const auto value = name == "rdi" ? 0xFFFFFFFFFFFFFFFFULL : 0x1122334455667788ULL;
        if (!check_decode("mov " + name + ", " + std::to_string(value), 10))
            return false;
    }
    if (!check_decode("mov ebx, 305419896", 5) || !check_decode("nop", 1))
        return false;

    const auto rejects_decode = [&](const Bytes &input)
    {
        std::size_t position = 0;
        std::string text = "unchanged";
        return !decoder->decode(registers, input, position, text) &&
               position == 0 && text == "unchanged";
    };
    const Bytes complete(bytes.begin(), bytes.begin() + 10);
    for (Bytes truncated = complete; truncated.size() > 1;)
    {
        truncated.pop_back();
        if (!rejects_decode(truncated))
        {
            std::cerr << "Truncated 64-bit mov changed decoder state\n";
            return false;
        }
    }

    for (const auto mode : {X86Mode::Bits16, X86Mode::Bits32})
    {
        cpu.set_mode(mode);
        Bytes output{0x90};
        if (cpu.encoder()->encode(registers, "mov", {RegisterOperand{"rax"}, ImmediateOperand{1}}, output) ||
            output != Bytes{0x90} || !rejects_decode(complete))
        {
            std::cerr << "Expected " << cpu.configuration() << " to reject the 64-bit mov form\n";
            return false;
        }
    }
    return true;
}

bool check_configuration_restore()
{
    X86Cpu cpu(X86Mode::Bits32);
    KasmGrammar grammar;
    std::string error;
    const auto collect = [&](const std::string &text, Bytes &bytes)
    {
        grammar.set_source(Source{"", text});
        std::vector<std::unique_ptr<Statement>> statements;
        return grammar.parse_statements(statements, error) &&
               grammar.collect_bytes(statements, bytes, cpu, error);
    };

    const Bytes expected{0xE9, 0, 0, 0, 0, 0xE9, 0xF8, 0xFF};
    Bytes bytes;
    if (!collect("start:\njmp near target\ncode16\ntarget:\njmp near start\n", bytes) ||
        bytes != expected || cpu.configuration() != "code32")
    {
        std::cerr << "Expected mixed-mode bytes and restoration to code32: " << error << '\n';
        return false;
    }

    if (collect("code16\njmp near missing\n", bytes) || error != "Unknown label: missing" ||
        bytes != expected || cpu.configuration() != "code32")
    {
        std::cerr << "Expected the unknown label error, preserved bytes, and restoration to code32\n";
        return false;
    }
    std::cout << "Restored preconfigured code32 after successful and failed assembly\n";
    return true;
}

int main(int argc, char **argv)
{
    Source source;
    if (argc != 3 || !Source::load(argv[1], source))
    {
        std::cerr << "Could not load the x86 mode example\n";
        return 1;
    }

    KasmGrammar grammar;
    grammar.set_source(source);
    std::vector<std::unique_ptr<Statement>> statements;
    std::string error;
    if (!grammar.parse_statements(statements, error))
    {
        std::cerr << error << '\n';
        return 1;
    }

    struct ModeCase
    {
        X86Mode mode;
        const char *name;
        std::int64_t limit;
        Bytes negative_two;
        Bytes minimum;
        Bytes maximum;
        Bytes assembly;
    };

    const ModeCase modes[] = {
        {X86Mode::Bits16, "Bits16", 32768,
         {0xE9, 0xFE, 0xFF}, {0xE9, 0, 0x80}, {0xE9, 0xFF, 0x7F},
         {0xE9, 1, 0, 0x90, 0xE9, 0xF9, 0xFF, 0xEB, 0xF7}},
        {X86Mode::Bits32, "Bits32", 2147483648LL,
         {0xE9, 0xFE, 0xFF, 0xFF, 0xFF}, {0xE9, 0, 0, 0, 0x80}, {0xE9, 0xFF, 0xFF, 0xFF, 0x7F},
         {0xE9, 1, 0, 0, 0, 0x90, 0xE9, 0xF5, 0xFF, 0xFF, 0xFF, 0xEB, 0xF3}},
        {X86Mode::Bits64, "Bits64", 2147483648LL,
         {0xE9, 0xFE, 0xFF, 0xFF, 0xFF}, {0xE9, 0, 0, 0, 0x80}, {0xE9, 0xFF, 0xFF, 0xFF, 0x7F},
         {0xE9, 1, 0, 0, 0, 0x90, 0xE9, 0xF5, 0xFF, 0xFF, 0xFF, 0xEB, 0xF3}},
    };

    X86Cpu cpu;
    for (const auto &mode : modes)
    {
        cpu.set_mode(mode.mode);
        Bytes assembly;
        if (!grammar.collect_bytes(statements, assembly, cpu, error) || assembly != mode.assembly)
        {
            std::cerr << mode.name << " expected " << hex_bytes(mode.assembly) << ", got "
                      << hex_bytes(assembly) << ' ' << error << '\n';
            return 1;
        }
        std::cout << mode.name << " example bytes: " << hex_bytes(assembly) << '\n';

        const bool supports_far_jump = mode.mode == X86Mode::Bits16;
        if (!near_jump_round_trip(cpu, -2, mode.negative_two) ||
            !near_jump_round_trip(cpu, -mode.limit, mode.minimum) ||
            !near_jump_round_trip(cpu, mode.limit - 1, mode.maximum) ||
            !rejects_near_jump(cpu, -mode.limit - 1) ||
            !rejects_near_jump(cpu, mode.limit) ||
            !check_far_jump(cpu, supports_far_jump) ||
            !check_interrupts(cpu) ||
            !check_mov_immediates(cpu, mode.mode))
        {
            std::cerr << mode.name << " codec checks failed\n";
            return 1;
        }
        std::cout << mode.name << " near jump -2: " << hex_bytes(mode.negative_two)
                  << ", far jump " << (supports_far_jump ? "accepted" : "rejected") << '\n';
    }
    return check_configuration_restore() && check_mov_imm64(argv[2]) ? 0 : 1;
}
