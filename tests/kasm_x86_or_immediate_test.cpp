#include "kasmlang/grammar.h"

// Mode selection is private to the x86 plugin.
#include "x86_cpu.cpp"

#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using Bytes = std::vector<std::uint8_t>;

bool assemble(const Source &source, X86Cpu &cpu, Bytes &bytes)
{
    KasmGrammar grammar;
    grammar.set_source(source);
    std::vector<std::unique_ptr<Statement>> statements;
    std::string error;
    if (!grammar.parse_statements(statements, error) ||
        !grammar.collect_bytes(statements, bytes, cpu, error))
    {
        std::cerr << error << '\n';
        return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    Source source;
    if (argc != 2 || !Source::load(argv[1], source))
    {
        std::cerr << "Could not load the OR-immediate example\n";
        return 1;
    }

    X86Cpu cpu;
    Bytes bytes;
    if (!assemble(source, cpu, bytes))
    {
        return 1;
    }

    const struct
    {
        X86Mode mode;
        const char *directive;
        Bytes encoded;
        const char *decoded;
    } cases[] = {
        {X86Mode::Bits16, "code16", {0x83, 0xC8, 0x01}, "or ax, 1"},
        {X86Mode::Bits16, "code16", {0x66, 0x0D, 0, 0, 0, 0x80}, "or eax, 2147483648"},
        {X86Mode::Bits32, "code32", {0x0D, 0, 0, 0, 0x80}, "or eax, 2147483648"},
        {X86Mode::Bits32, "code32", {0x0D, 0xFF, 0xFF, 0xFF, 0xFF}, "or eax, 4294967295"},
        {X86Mode::Bits64, "code64", {0x0D, 0x78, 0x56, 0x34, 0x12}, "or eax, 305419896"},
        {X86Mode::Bits64, "code64", {0x48, 0x0D, 0xFF, 0xFF, 0xFF, 0x7F}, "or rax, 2147483647"},
        {X86Mode::Bits64, "code64", {0x48, 0x0D, 0, 0, 0, 0x80}, "or rax, 18446744071562067968"},
    };

    const auto &registers = *cpu.register_file();
    std::size_t offset = 0;
    std::string decoded_source;
    for (const auto &test : cases)
    {
        const auto start = offset;
        if (bytes.size() - start < test.encoded.size() ||
            !std::equal(test.encoded.begin(), test.encoded.end(), bytes.begin() + start))
        {
            std::cerr << test.directive << " has unexpected bytes for " << test.decoded << '\n';
            return 1;
        }

        cpu.set_mode(test.mode);
        std::string text;
        if (!cpu.decoder()->decode(registers, bytes, offset, text) ||
            offset != start + test.encoded.size() || text != test.decoded)
        {
            std::cerr << test.directive << " expected " << test.decoded << ", got " << text << '\n';
            return 1;
        }
        decoded_source += std::string(test.directive) + '\n' + text + '\n';

        std::cout << test.directive << std::hex << std::uppercase << std::setfill('0');
        for (std::size_t index = start; index < offset; ++index)
        {
            std::cout << ' ' << std::setw(2) << static_cast<unsigned>(bytes[index]);
        }
        std::cout << " -> " << text << '\n';

        const Bytes truncated(bytes.begin() + start, bytes.begin() + offset - 1);
        std::size_t truncated_offset = 0;
        std::string rejected_text = "unchanged";
        if (cpu.decoder()->decode(registers, truncated, truncated_offset, rejected_text) ||
            truncated_offset != 0 || rejected_text != "unchanged")
        {
            std::cerr << test.directive << " changed decoder state on a truncated immediate\n";
            return 1;
        }
    }

    Bytes round_trip;
    if (offset != bytes.size() ||
        !assemble(Source{"decoded_or.asm", decoded_source}, cpu, round_trip) ||
        round_trip != bytes)
    {
        std::cerr << "Decoded OR-immediate instructions did not round-trip\n";
        return 1;
    }

    const struct
    {
        X86Mode mode;
        const char *reg;
        std::uint64_t value;
    } invalid[] = {
        {X86Mode::Bits32, "rax", 1},
        {X86Mode::Bits32, "ebx", 1},
        {X86Mode::Bits32, "eax", 0x100000000ULL},
        {X86Mode::Bits64, "rax", 0x80000000ULL},
    };
    for (const auto &test : invalid)
    {
        cpu.set_mode(test.mode);
        Bytes output{0x90};
        if (cpu.encoder()->encode(registers, "or",
                                  {RegisterOperand{test.reg}, ImmediateOperand{test.value}}, output) ||
            output != Bytes{0x90})
        {
            std::cerr << "Invalid OR-immediate operands changed encoder output\n";
            return 1;
        }
    }
}
