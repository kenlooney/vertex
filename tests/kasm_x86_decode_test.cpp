#include "kasmlang/grammar.h"
#include "kasm/assembler.h"
#include "vertex/loaders/cpuloader.h"

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

int main(int argc, char* argv[]) {
    if (argc != 4 && argc != 5) {
        std::cerr << "Usage: kasm_x86_decode_test <source> <cpu-plugin> <output> [test-case]\n";
        return 1;
    }

    Source source;
    if (!Source::load(argv[1], source)) {
        std::cerr << "Could not load source: " << argv[1] << '\n';
        return 1;
    }

    CpuLoader loader;
    std::string error;
    if (!loader.open(argv[2], error)) {
        std::cerr << "Could not load x86 plugin: " << error << '\n';
        return 1;
    }

    auto* cpu = loader.cpu();
    auto* decoder = cpu->decoder();
    const auto* registers = cpu->register_file();
    if (!decoder || !registers) {
        std::cerr << "The x86 plugin must supply a decoder and register file\n";
        return 1;
    }

    KasmGrammar grammar;
    kasm::KasmAssembler assembler;
    assembler.setCpu(cpu);
    assembler.setGrammar(&grammar);

    Options options;
    options.add(std::make_unique<StringOption>("input", argv[1]));
    options.add(std::make_unique<StringOption>("output", argv[3]));
    const std::string test_case = argc == 5 ? argv[4] : "";
    const std::string map_path = std::string(argv[3]) + ".csv";
    if (test_case == "control-flow") {
        options.add(std::make_unique<StringOption>("debug-map", map_path));
    }
    const auto result = assembler.assemble(source, options);
    if (!result || result->failed()) {
        std::cerr << "Could not assemble " << source.path << '\n';
        return 1;
    }

    std::ifstream input(argv[3], std::ios::binary);
    if (!input) {
        std::cerr << "Could not read binary: " << argv[3] << '\n';
        return 1;
    }
    const std::vector<std::uint8_t> bytes{
        std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    std::vector<std::uint8_t> expected_bytes{
        0xB0, 0x01, 0xB1, 0x02, 0x90, 0xE9, 0x01, 0x00, 0x90, 0xEB, 0xFA, 0xE9, 0xF7, 0xFF};
    struct ExpectedInstruction {
        const char* text;
        std::size_t next_offset;
    };
    std::vector<ExpectedInstruction> expected = {
        {"mov al, 1", 2}, {"mov cl, 2", 4}, {"nop", 5}, {"jmp near relative 1", 8},
        {"nop", 9}, {"jmp relative -6", 11}, {"jmp near relative -9", 14}};
    if (test_case == "control-flow") {
        expected_bytes = {0xB0, 0x00, 0x74, 0x04, 0xB0, 0x01, 0x75, 0xF8, 0x90};
        expected = {
            {"mov al, 0", 2}, {"jz relative 4", 4}, {"mov al, 1", 6},
            {"jnz relative -8", 8}, {"nop", 9}};

        std::ifstream map(map_path);
        const std::string records{std::istreambuf_iterator<char>(map), std::istreambuf_iterator<char>()};
        if (!map || records.find("\nsymbol,0,0,start,") == std::string::npos ||
            records.find("\nsymbol,8,0,done,") == std::string::npos) {
            std::cerr << "Expected start at byte 0 and done at byte 8 in the debug map\n";
            return 1;
        }
        std::cout << "Symbol addresses: start=0, done=8\n";
    } else if (argc == 5) {
        std::string mode = test_case;
        if (test_case == "segment16") {
            mode = "code16";
            expected_bytes = {0x8E, 0xD8, 0x8C, 0xC8, 0x8E, 0xD3, 0x8E, 0xC2};
            expected = {{"mov ds, ax", 2}, {"mov ax, cs", 4}, {"mov ss, bx", 6}, {"mov es, dx", 8}};
        } else if (test_case == "segment32") {
            mode = "code32";
            expected_bytes = {0x8E, 0xD8, 0x66, 0x8C, 0xC8, 0x8E, 0xD3, 0x8E, 0xC2};
            expected = {{"mov ds, ax", 2}, {"mov ax, cs", 5}, {"mov ss, bx", 7}, {"mov es, dx", 9}};
        } else if (mode == "code16") {
            expected_bytes = {0x8B, 0x07, 0x8B, 0x46, 0x00};
            expected = {{"mov ax, [bx]", 2}, {"mov ax, [bp]", 5}};
        } else if (mode == "code32") {
            expected_bytes = {
                0x8B, 0x43, 0x04, 0x8B, 0x43, 0xFC, 0x8B, 0x85, 0x34, 0x12, 0x00, 0x00,
                0x8B, 0x04, 0x8B, 0x8B, 0x04, 0x24, 0xB0, 0x2A};
            expected = {
                {"mov eax, [ebx+4]", 3}, {"mov eax, [ebx-4]", 6},
                {"mov eax, [ebp+4660]", 12}, {"mov eax, [ebx+ecx*4]", 15},
                {"mov eax, [esp]", 18}, {"mov al, 42", 20}};
        } else if (mode == "code64") {
            expected_bytes = {0x48, 0x8B, 0x03, 0x48, 0x8B, 0x04, 0x8B, 0x8B, 0x04, 0x24};
            expected = {{"mov rax, [rbx]", 3}, {"mov rax, [rbx+rcx*4]", 7}, {"mov eax, [rsp]", 10}};
        } else {
            std::cerr << "Unknown x86 decode test case: " << test_case << '\n';
            return 1;
        }
        if (!cpu->configure(mode)) {
            std::cerr << "Could not configure decoder for " << mode << '\n';
            return 1;
        }
    }
    if (input.bad() || bytes != expected_bytes) {
        std::cerr << "Unexpected machine bytes for " << source.path << '\n';
        return 1;
    }

    std::size_t offset = 0;
    std::string text;
    for (const auto& instruction : expected) {
        const auto start = offset;
        if (!decoder->decode(*registers, bytes, offset, text)) {
            std::cerr << "Could not decode instruction at byte " << start << '\n';
            return 1;
        }
        if (text != instruction.text || offset != instruction.next_offset) {
            std::cerr << "At byte " << start << ", expected '" << instruction.text
                      << "' and next offset " << instruction.next_offset
                      << ", got '" << text << "' and next offset " << offset << '\n';
            return 1;
        }
        if (argc == 5) {
            for (auto i = start; i < offset; ++i) {
                std::cout << std::uppercase << std::hex << std::setfill('0')
                          << std::setw(2) << static_cast<unsigned>(bytes[i]) << ' ';
            }
            std::cout << std::dec << "-> ";
        }
        std::cout << text << '\n';
    }

    const auto last_text = text;
    if (offset != bytes.size() || decoder->decode(*registers, bytes, offset, text) ||
        offset != bytes.size() || text != last_text) {
        std::cerr << "Decoding past the last instruction must preserve offset and text\n";
        return 1;
    }

    const std::vector<std::uint8_t> truncated_cases[] = {{0xB0}, {0xE9}, {0xE9, 0x01}};
    for (const auto& truncated : truncated_cases) {
        offset = 0;
        if (decoder->decode(*registers, truncated, offset, text) || offset != 0 || text != last_text) {
            std::cerr << "A truncated instruction must preserve offset and text\n";
            return 1;
        }
    }
}
