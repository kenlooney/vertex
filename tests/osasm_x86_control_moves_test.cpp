#include "kasmlang/grammar.h"

// Mode selection is private to the x86 plugin.
#include "x86_cpu.cpp"

#include <array>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

int main(int argc, char **argv)
{
    Source source;
    if (argc != 2 || !Source::load(argv[1], source))
    {
        std::cerr << "Could not load the control-register example\n";
        return 1;
    }

    KasmGrammar grammar;
    grammar.set_source(source);
    X86Cpu cpu;
    std::vector<std::unique_ptr<Statement>> statements;
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!grammar.parse_statements(statements, error) ||
        !grammar.collect_bytes(statements, bytes, cpu, error))
    {
        std::cerr << error << '\n';
        return 1;
    }

    const std::array<std::uint8_t, 9> mode_bytes{
        0x0F, 0x20, 0xC0, 0x0F, 0x22, 0xD8, 0x0F, 0x20, 0xD2};
    const struct
    {
        X86Mode mode;
        const char *name;
        std::array<const char *, 3> instructions;
        const char *wrong_width;
    } cases[] = {
        {X86Mode::Bits16, "code16", {"mov eax, cr0", "mov cr3, eax", "mov edx, cr2"}, "ax"},
        {X86Mode::Bits32, "code32", {"mov eax, cr0", "mov cr3, eax", "mov edx, cr2"}, "rax"},
        {X86Mode::Bits64, "code64", {"mov rax, cr0", "mov cr3, rax", "mov rdx, cr2"}, "eax"},
    };

    std::vector<std::uint8_t> expected;
    for (std::size_t index = 0; index < std::size(cases); ++index)
    {
        expected.insert(expected.end(), mode_bytes.begin(), mode_bytes.end());
    }
    if (bytes != expected)
    {
        std::cerr << "Unexpected assembled bytes for control-register moves\n";
        return 1;
    }

    std::size_t offset = 0;
    for (const auto &test : cases)
    {
        cpu.set_mode(test.mode);
        const auto &registers = *cpu.register_file();
        for (const auto *instruction : test.instructions)
        {
            const auto start = offset;
            std::string text;
            if (!cpu.decoder()->decode(registers, bytes, offset, text) ||
                offset != start + 3 || text != instruction)
            {
                std::cerr << test.name << " expected " << instruction << ", got " << text << '\n';
                return 1;
            }
            std::cout << test.name << ' ' << std::hex << std::uppercase << std::setfill('0')
                      << std::setw(2) << static_cast<unsigned>(bytes[start]) << ' '
                      << std::setw(2) << static_cast<unsigned>(bytes[start + 1]) << ' '
                      << std::setw(2) << static_cast<unsigned>(bytes[start + 2])
                      << " -> " << text << '\n';
        }

        std::vector<std::uint8_t> rejected{0x90};
        if (cpu.encoder()->encode(registers, "mov",
                                  {RegisterOperand{test.wrong_width}, RegisterOperand{"cr0"}},
                                  rejected) ||
            rejected != std::vector<std::uint8_t>{0x90})
        {
            std::cerr << test.name << " accepted an incorrect general-register width\n";
            return 1;
        }
    }

    const std::vector<std::uint8_t> invalid[] = {
        {0x90, 0x0F, 0x22},       // Missing ModR/M
        {0x90, 0x0F, 0x20, 0xC8}, // Unsupported CR1
        {0x90, 0x0F, 0x22, 0x18}, // ModR/M outside the supported register-direct form
    };
    for (const auto &input : invalid)
    {
        offset = 1;
        std::string text = "unchanged";
        if (cpu.decoder()->decode(*cpu.register_file(), input, offset, text) ||
            offset != 1 || text != "unchanged")
        {
            std::cerr << "Invalid control-register move changed decoder state\n";
            return 1;
        }
    }
}
