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

bool check_far_jump(X86Cpu &cpu, X86Mode mode)
{
    const bool wide = mode == X86Mode::Bits32;
    const Bytes expected = wide ? Bytes{0xEA, 0xEF, 0xCD, 0xAB, 0x89, 0x34, 0x12}
                                : Bytes{0xEA, 0x78, 0x56, 0x34, 0x12};
    const std::uint32_t target = wide ? 0x89ABCDEF : 0x5678;
    Bytes bytes;
    const bool encoded = cpu.encoder()->encode(*cpu.register_file(), "jmp far",
                                               {FarOperand{0x1234, target}}, bytes);
    std::size_t offset = 0;
    std::string text = "unchanged";
    const bool decoded = cpu.decoder()->decode(*cpu.register_file(), expected, offset, text);
    if (mode == X86Mode::Bits64)
        return !encoded && bytes.empty() && !decoded && offset == 0 && text == "unchanged";
    if (!encoded || bytes != expected || !decoded || offset != expected.size() ||
        text != "jmp far 4660:" + std::to_string(target))
        return false;
    std::cout << "Far jump: " << hex_bytes(bytes) << " -> " << text << '\n';

    bytes.pop_back();
    offset = 0;
    text = "unchanged";
    return !cpu.decoder()->decode(*cpu.register_file(), bytes, offset, text) &&
           offset == 0 && text == "unchanged";
}

bool check_interrupts(X86Cpu &cpu)
{
    const auto &registers = *cpu.register_file();
    for (const std::uint64_t number : {0ULL, 3ULL, 128ULL, 255ULL})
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

    const Bytes breakpoint{0x90, 0xCC};
    if (!cpu.decoder()->decode(registers, breakpoint, offset, text) ||
        offset != breakpoint.size() || text != "int3")
    {
        std::cerr << "Failed to decode the one-byte breakpoint\n";
        return false;
    }
    Bytes rejected{0x90};
    if (cpu.encoder()->encode(registers, "int3", {ImmediateOperand{3}}, rejected) ||
        rejected != Bytes{0x90})
    {
        std::cerr << "INT3 accepted an operand or changed the output\n";
        return false;
    }

    KasmGrammar grammar;
    grammar.set_source(Source{"interrupt-test.asm", "int 0\nint 0x80\nint 255\nint3\nint 3\n"});
    std::vector<std::unique_ptr<Statement>> statements;
    Bytes assembly;
    std::string error;
    const Bytes expected{0xCD, 0x00, 0xCD, 0x80, 0xCD, 0xFF, 0xCC, 0xCD, 0x03};
    if (!grammar.parse_statements(statements, error) ||
        !grammar.collect_bytes(statements, assembly, cpu, error) || assembly != expected)
    {
        std::cerr << "Interrupt assembly failed: " << error << '\n';
        return false;
    }

    std::cout << cpu.configuration() << " interrupt bytes: " << hex_bytes(assembly) << '\n';
    return true;
}

bool check_descriptor_table_loads(X86Cpu &cpu, X86Mode mode)
{
    const auto &registers = *cpu.register_file();
    const bool narrow = mode == X86Mode::Bits16;
    const bool supported = mode != X86Mode::Bits64;
    const std::uint64_t address = narrow ? 0x7C68 : 0x12345678;
    for (const std::string mnemonic : {"lgdt", "lidt"})
    {
        const bool idt = mnemonic == "lidt";
        const auto modrm = static_cast<std::uint8_t>(
            (idt ? 0x18 : 0x10) | (narrow ? 6 : 5));
        const Bytes expected = narrow
            ? Bytes{0x0F, 0x01, modrm, 0x68, 0x7C}
            : Bytes{0x0F, 0x01, modrm, 0x78, 0x56, 0x34, 0x12};
        Bytes encoded;
        if (cpu.encoder()->encode(registers, mnemonic, {AbsoluteMemoryOperand{address}}, encoded) != supported ||
            encoded != (supported ? expected : Bytes{}))
        {
            std::cerr << "Unexpected " << mnemonic << " encoding in " << cpu.configuration() << '\n';
            return false;
        }

        std::size_t offset = 0;
        std::string text = "unchanged";
        if (cpu.decoder()->decode(registers, expected, offset, text) != supported ||
            offset != (supported ? expected.size() : 0) ||
            text != (supported ? mnemonic + " [" + std::to_string(address) + "]" : "unchanged"))
        {
            std::cerr << "Unexpected " << mnemonic << " decoding in " << cpu.configuration() << '\n';
            return false;
        }
        auto truncated = expected;
        truncated.pop_back();
        const auto previous_text = text;
        offset = 0;
        if (cpu.decoder()->decode(registers, truncated, offset, text) ||
            offset != 0 || text != previous_text)
        {
            std::cerr << "Truncated " << mnemonic << " changed decoder state\n";
            return false;
        }
    }
    return true;
}

bool check_invalid_segment_moves(X86Cpu &cpu, X86Mode mode)
{
    const auto &registers = *cpu.register_file();
    std::vector<std::vector<Operand>> invalid_operands = {
        {RegisterOperand{"cs"}, RegisterOperand{"ax"}},
        {RegisterOperand{"ds"}, RegisterOperand{"eax"}},
        {RegisterOperand{"ds"}, RegisterOperand{"ss"}},
        {RegisterOperand{"fs"}, RegisterOperand{"ax"}},
        {RegisterOperand{"ax"}, RegisterOperand{"gs"}},
        {RegisterOperand{"ds"}, MemoryOperand{"bx"}},
    };
    std::vector<Bytes> invalid_instructions = {
        {0x8E}, {0x8C}, {0x66}, {0x66, 0x8C},
        {0x8E, 0xC8}, // MOV cannot load CS.
        {0x8E, 0x18}, // Memory operand.
        {0x8E, 0xE0}, // FS is outside this subset.
        {0x8E, 0xF0}, // Reserved segment code.
    };
    if (mode == X86Mode::Bits32)
    {
        invalid_instructions.push_back({0x8C, 0xC8}); // Needs 66 for AX.
    }
    else
    {
        invalid_instructions.push_back({0x66, 0x8C, 0xC8});
    }
    if (mode == X86Mode::Bits64)
    {
        invalid_operands.push_back({RegisterOperand{"ds"}, RegisterOperand{"ax"}});
        invalid_operands.push_back({RegisterOperand{"ax"}, RegisterOperand{"cs"}});
        invalid_instructions.push_back({0x8E, 0xD8});
        invalid_instructions.push_back({0x8C, 0xC8});
    }

    for (const auto &operands : invalid_operands)
    {
        Bytes bytes{0x90};
        if (cpu.encoder()->encode(registers, "mov", operands, bytes) || bytes != Bytes{0x90})
        {
            std::cerr << "Invalid segment move accepted or changed encoder output\n";
            return false;
        }
    }
    for (const auto &instruction : invalid_instructions)
    {
        Bytes stream{0x90};
        stream.insert(stream.end(), instruction.begin(), instruction.end());
        std::size_t offset = 1;
        std::string text = "unchanged";
        if (cpu.decoder()->decode(registers, stream, offset, text) ||
            offset != 1 || text != "unchanged")
        {
            std::cerr << "Invalid segment move accepted or changed decoder state: "
                      << hex_bytes(instruction) << '\n';
            return false;
        }
    }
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
        {X86Mode::Bits16, "Bits16", 32768, {0xE9, 0xFE, 0xFF}, {0xE9, 0, 0x80}, {0xE9, 0xFF, 0x7F}, {0xE9, 1, 0, 0x90, 0xE9, 0xF9, 0xFF, 0xEB, 0xF7}},
        {X86Mode::Bits32, "Bits32", 2147483648LL, {0xE9, 0xFE, 0xFF, 0xFF, 0xFF}, {0xE9, 0, 0, 0, 0x80}, {0xE9, 0xFF, 0xFF, 0xFF, 0x7F}, {0xE9, 1, 0, 0, 0, 0x90, 0xE9, 0xF5, 0xFF, 0xFF, 0xFF, 0xEB, 0xF3}},
        {X86Mode::Bits64, "Bits64", 2147483648LL, {0xE9, 0xFE, 0xFF, 0xFF, 0xFF}, {0xE9, 0, 0, 0, 0x80}, {0xE9, 0xFF, 0xFF, 0xFF, 0x7F}, {0xE9, 1, 0, 0, 0, 0x90, 0xE9, 0xF5, 0xFF, 0xFF, 0xFF, 0xEB, 0xF3}},
    };

    X86Cpu cpu;
    cpu.set_mode(X86Mode::Bits16);

    Bytes memory_bytes;
    if (!cpu.encoder()->encode(
            *cpu.register_file(),
            "mov",
            {RegisterOperand{"ax"}, MemoryOperand{"bx"}},
            memory_bytes) ||
        memory_bytes != Bytes{0x8B, 0x07})
    {
        std::cerr << "Expected mov ax, [bx] to encode as 8B 07\n";
        return 1;
    }
    std::cout << "mov ax, [bx]: " << hex_bytes(memory_bytes) << '\n';

    Bytes bp_bytes;
    if (!cpu.encoder()->encode(
            *cpu.register_file(),
            "mov",
            {RegisterOperand{"ax"}, MemoryOperand{"bp"}},
            bp_bytes) ||
        bp_bytes != Bytes{0x8B, 0x46, 0x00})
    {
        std::cerr << "Expected mov ax, [bp] to encode as 8B 46 00\n";
        return 1;
    }

    std::cout << "mov ax, [bp]: " << hex_bytes(bp_bytes) << '\n';

    std::size_t decode_offset = 0;
    std::string decoded_text;

    if (!cpu.decoder()->decode(*cpu.register_file(), memory_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != memory_bytes.size() ||
        decoded_text != "mov ax, [bx]")
    {
        std::cerr << "Failed to decode mov ax, [bx]\n";
        return 1;
    }

    decode_offset = 0;
    if (!cpu.decoder()->decode(*cpu.register_file(), bp_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != bp_bytes.size() ||
        decoded_text != "mov ax, [bp]")
    {
        std::cerr << "Failed to decode mov ax, [bp]\n";
        return 1;
    }

    std::cout << "Decoded: " << decoded_text << '\n';

    const std::vector<Bytes> invalid_memory16 = {
        {0x8B},             // Missing ModR/M
        {0x8B, 0x46},       // Missing [bp] displacement
        {0x8B, 0x46, 0x01}, // Nonzero displacement isn't supported yet
        {0x8B, 0xC0},       // Register-only form
    };

    for (const auto &invalid : invalid_memory16)
    {
        decode_offset = 0;
        decoded_text = "unchanged";

        if (cpu.decoder()->decode(*cpu.register_file(), invalid,
                                  decode_offset, decoded_text) ||
            decode_offset != 0 || decoded_text != "unchanged")
        {
            std::cerr << "Invalid memory load changed decoder state\n";
            return 1;
        }
    }

    const Bytes si_then_byte = {0x8B, 0x04, 0x8B};
    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), si_then_byte,
                               decode_offset, decoded_text) ||
        decode_offset != 2 ||
        decoded_text != "mov ax, [si]")
    {
        std::cerr << "Failed to decode 16-bit [si]\n";
        return 1;
    }

    cpu.set_mode(X86Mode::Bits32);

    Bytes memory32_bytes;
    if (!cpu.encoder()->encode(
            *cpu.register_file(),
            "mov",
            {RegisterOperand{"eax"}, MemoryOperand{"ebx"}},
            memory32_bytes) ||
        memory32_bytes != Bytes{0x8B, 0x03})
    {
        std::cerr << "Expected mov eax, [ebx] to encode as 8B 03\n";
        return 1;
    }

    std::cout << "mov eax, [ebx]: " << hex_bytes(memory32_bytes) << '\n';

    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), memory32_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != memory32_bytes.size() ||
        decoded_text != "mov eax, [ebx]")
    {
        std::cerr << "Failed to decode mov eax, [ebx]\n";
        return 1;
    }

    std::cout << "Decoded: " << decoded_text << '\n';

    Bytes ebp_bytes;

    if (!cpu.encoder()->encode(
            *cpu.register_file(),
            "mov",
            {RegisterOperand{"eax"}, MemoryOperand{"ebp"}},
            ebp_bytes) ||
        ebp_bytes != Bytes{0x8B, 0x45, 0x00})
    {
        std::cerr << "Expected mov eax, [ebp] to encode as 8B 45 00\n";
        return 1;
    }

    std::cout << "mov eax, [ebp]: " << hex_bytes(ebp_bytes) << '\n';
    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), ebp_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != ebp_bytes.size() ||
        decoded_text != "mov eax, [ebp]")
    {
        std::cerr << "Failed to decode mov eax, [ebp]\n";
        return 1;
    }

    std::cout << "Decoded: " << decoded_text << '\n';
    Bytes esp_bytes;
    if (!cpu.encoder()->encode(
            *cpu.register_file(),
            "mov",
            {RegisterOperand{"eax"}, MemoryOperand{"esp"}},
            esp_bytes) ||
        esp_bytes != Bytes{0x8B, 0x04, 0x24})
    {
        std::cerr << "Expected mov eax, [esp] to encode as 8B 04 24\n";
        return 1;
    }

    std::cout << "mov eax, [esp]: " << hex_bytes(esp_bytes) << '\n';

    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), esp_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != esp_bytes.size() ||
        decoded_text != "mov eax, [esp]")
    {
        std::cerr << "Failed to decode mov eax, [esp]\n";
        return 1;
    }

    std::cout << "Decoded: " << decoded_text << '\n';

    struct DisplacementCase
    {
        MemoryOperand operand;
        Bytes expected_bytes;
        const char *expected_text;
    };
    const DisplacementCase displacement_cases[] = {
        {{"ebx", {}, 1, 4}, {0x8B, 0x43, 0x04}, "mov eax, [ebx+4]"},
        {{"ebx", {}, 1, -4}, {0x8B, 0x43, 0xFC}, "mov eax, [ebx-4]"},
        {{"ebx", {}, 1, 127}, {0x8B, 0x43, 0x7F}, "mov eax, [ebx+127]"},
        {{"ebx", {}, 1, -128}, {0x8B, 0x43, 0x80}, "mov eax, [ebx-128]"},
        {{"ebp", {}, 1, 1}, {0x8B, 0x45, 0x01}, "mov eax, [ebp+1]"},
        {{"esp", {}, 1, 4}, {0x8B, 0x44, 0x24, 0x04}, "mov eax, [esp+4]"},
        {{"ebx", {}, 1, 128}, {0x8B, 0x83, 0x80, 0x00, 0x00, 0x00}, "mov eax, [ebx+128]"},
        {{"ebx", {}, 1, -129}, {0x8B, 0x83, 0x7F, 0xFF, 0xFF, 0xFF}, "mov eax, [ebx-129]"},
        {{"ebp", {}, 1, 4660}, {0x8B, 0x85, 0x34, 0x12, 0x00, 0x00}, "mov eax, [ebp+4660]"},
        {{"esp", {}, 1, -2147483648LL}, {0x8B, 0x84, 0x24, 0x00, 0x00, 0x00, 0x80}, "mov eax, [esp-2147483648]"},
    };

    for (const auto &test : displacement_cases)
    {
        Bytes bytes;
        if (!cpu.encoder()->encode(*cpu.register_file(), "mov",
                                   {RegisterOperand{"eax"}, test.operand}, bytes) ||
            bytes != test.expected_bytes)
        {
            std::cerr << "Unexpected encoding for " << test.expected_text << '\n';
            return 1;
        }

        decode_offset = 0;
        decoded_text.clear();
        if (!cpu.decoder()->decode(*cpu.register_file(), bytes, decode_offset, decoded_text) ||
            decode_offset != bytes.size() || decoded_text != test.expected_text)
        {
            std::cerr << "Failed to decode " << hex_bytes(bytes)
                      << " as " << test.expected_text << '\n';
            return 1;
        }

        std::cout << hex_bytes(bytes) << " -> " << decoded_text << '\n';
    }

    const std::vector<Bytes> invalid_memory32 = {
        {0x8B},                         // Missing ModR/M
        {0x8B, 0x45},                   // Missing [ebp] displacement
        {0x8B, 0x44},                   // Missing SIB for [esp+disp8]
        {0x8B, 0x44, 0x24},             // Missing [esp+disp8] displacement
        {0x8B, 0x44, 0x23, 0x04},       // Unsupported SIB with displacement
        {0x8B, 0x85, 0x34, 0x12, 0x00}, // Truncated [ebp+disp32]
        {0x8B, 0x84, 0x24, 0, 0, 0},   // Truncated [esp+disp32]
        {0x8B, 0x04},                   // Missing SIB
        {0x8B, 0x04, 0x0D},             // Unsupported no-base form
        {0x8B, 0xC0},                   // Register-only form
        {0x8B, 0x04, 0x23},             // Unsupported no-index SIB
        {0x8B, 0x04, 0x0D, 0, 0, 0, 0}, // No-base SIB with displacement
    };

    for (const auto &invalid : invalid_memory32)
    {
        decode_offset = 0;
        decoded_text = "unchanged";

        if (cpu.decoder()->decode(*cpu.register_file(), invalid,
                                  decode_offset, decoded_text) ||
            decode_offset != 0 || decoded_text != "unchanged")
        {
            std::cerr << "Invalid 32-bit memory load changed decoder state\n";
            return 1;
        }
    }

    Bytes scaled_bytes;
    if (!cpu.encoder()->encode(
            *cpu.register_file(), "mov",
            {RegisterOperand{"eax"}, MemoryOperand{"ebx", "ecx", 4}},
            scaled_bytes) ||
        scaled_bytes != Bytes{0x8B, 0x04, 0x8B})
    {
        std::cerr << "Failed to encode mov eax, [ebx+ecx*4]\n";
        return 1;
    }

    const struct
    {
        std::uint32_t scale;
        std::uint8_t sib;
    } scale_cases[] = {
        {1, 0x0B},
        {2, 0x4B},
        {8, 0xCB},
    };

    for (const auto &test : scale_cases)
    {
        Bytes bytes;
        if (!cpu.encoder()->encode(
                *cpu.register_file(), "mov",
                {RegisterOperand{"eax"}, MemoryOperand{"ebx", "ecx", test.scale}},
                bytes) ||
            bytes != Bytes{0x8B, 0x04, test.sib})
        {
            std::cerr << "Failed to encode scale " << test.scale << '\n';
            return 1;
        }
        decode_offset = 0;
        decoded_text.clear();

        const auto expected = "mov eax, [ebx+ecx*" +
                              std::to_string(test.scale) + "]";

        if (!cpu.decoder()->decode(*cpu.register_file(), bytes,
                                   decode_offset, decoded_text) ||
            decode_offset != bytes.size() ||
            decoded_text != expected)
        {
            std::cerr << "Failed to decode scale " << test.scale << '\n';
            return 1;
        }
    }

    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), scaled_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != scaled_bytes.size() ||
        decoded_text != "mov eax, [ebx+ecx*4]")
    {
        std::cerr << "Failed to decode scaled memory load\n";
        return 1;
    }

    const std::vector<MemoryOperand> invalid_scaled_operands = {
        {"ebx", "ecx", 3},        // Invalid scale
        {"ebx", "esp", 2},        // ESP cannot be an index
        {"ebp", "ecx", 2},        // EBP needs a displacement
        {"ebx", "cx", 2},         // Index must be 32-bit
        {"ebx", std::nullopt, 2}, // Scale without an index
    };

    for (const auto &memory : invalid_scaled_operands)
    {
        Bytes bytes{0x90};

        if (cpu.encoder()->encode(
                *cpu.register_file(), "mov",
                {RegisterOperand{"eax"}, memory}, bytes) ||
            bytes != Bytes{0x90})
        {
            std::cerr << "Invalid scaled address changed encoder output\n";
            return 1;
        }
    }

    Bytes other_scaled_bytes;
    if (!cpu.encoder()->encode(
            *cpu.register_file(), "mov",
            {RegisterOperand{"edx"}, MemoryOperand{"esi", "edi", 2}},
            other_scaled_bytes) ||
        other_scaled_bytes != Bytes{0x8B, 0x14, 0x7E})
    {
        std::cerr << "Failed to encode mov edx, [esi+edi*2]\n";
        return 1;
    }

    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), other_scaled_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != other_scaled_bytes.size() ||
        decoded_text != "mov edx, [esi+edi*2]")
    {
        std::cerr << "Failed to decode mov edx, [esi+edi*2]\n";
        return 1;
    }

    Bytes indexed_esp_bytes;
    if (!cpu.encoder()->encode(
            *cpu.register_file(), "mov",
            {RegisterOperand{"eax"}, MemoryOperand{"esp", "eax", 1}},
            indexed_esp_bytes) ||
        indexed_esp_bytes != Bytes{0x8B, 0x04, 0x04})
    {
        std::cerr << "Failed to encode mov eax, [esp+eax*1]\n";
        return 1;
    }

    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), indexed_esp_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != indexed_esp_bytes.size() ||
        decoded_text != "mov eax, [esp+eax*1]")
    {
        std::cerr << "Failed to decode mov eax, [esp+eax*1]\n";
        return 1;
    }

    const Bytes scaled_stream = {0x90, 0x8B, 0x04, 0x8B, 0x90};
    decode_offset = 1;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), scaled_stream,
                               decode_offset, decoded_text) ||
        decode_offset != 4 ||
        decoded_text != "mov eax, [ebx+ecx*4]")
    {
        std::cerr << "Failed to decode scaled load in instruction stream\n";
        return 1;
    }

    cpu.set_mode(X86Mode::Bits64);

    Bytes scaled64_bytes;
    if (!cpu.encoder()->encode(
            *cpu.register_file(), "mov",
            {RegisterOperand{"rax"}, MemoryOperand{"rbx", "rcx", 4}},
            scaled64_bytes) ||
        scaled64_bytes != Bytes{0x48, 0x8B, 0x04, 0x8B})
    {
        std::cerr << "Failed to encode mov rax, [rbx+rcx*4]\n";
        return 1;
    }

    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), scaled64_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != scaled64_bytes.size() ||
        decoded_text != "mov rax, [rbx+rcx*4]")
    {
        std::cerr << "Failed to decode 64-bit scaled load\n";
        return 1;
    }

    Bytes other_scaled64;
    if (!cpu.encoder()->encode(
            *cpu.register_file(), "mov",
            {RegisterOperand{"rdx"}, MemoryOperand{"rsi", "rdi", 2}},
            other_scaled64) ||
        other_scaled64 != Bytes{0x48, 0x8B, 0x14, 0x7E})
    {
        std::cerr << "Failed to encode mov rdx, [rsi+rdi*2]\n";
        return 1;
    }

    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), other_scaled64,
                               decode_offset, decoded_text) ||
        decode_offset != other_scaled64.size() ||
        decoded_text != "mov rdx, [rsi+rdi*2]")
    {
        std::cerr << "Failed to decode mov rdx, [rsi+rdi*2]\n";
        return 1;
    }

    const struct
    {
        const char *description;
        RegisterOperand destination;
        MemoryOperand memory;
    } invalid_scaled64[] = {
        {"invalid scale", {"rax"}, {"rbx", "rcx", 3}},
        {"rsp index", {"rax"}, {"rbx", "rsp", 2}},
        {"rbp base", {"rax"}, {"rbp", "rcx", 2}},
        {"32-bit base", {"rax"}, {"ebx", "rcx", 2}},
        {"32-bit index", {"rax"}, {"rbx", "ecx", 2}},
        {"32-bit destination", {"eax"}, {"rbx", "rcx", 2}},
        {"extended destination", {"r8"}, {"rbx", "rcx", 2}},
        {"extended base", {"rax"}, {"r8", "rcx", 2}},
        {"extended index", {"rax"}, {"rbx", "r8", 2}},
    };

    for (const auto &test : invalid_scaled64)
    {
        Bytes bytes{0x90};
        if (cpu.encoder()->encode(*cpu.register_file(), "mov",
                                  {test.destination, test.memory}, bytes) ||
            bytes != Bytes{0x90})
        {
            std::cerr << "Invalid 64-bit scaled address (" << test.description
                      << ") changed encoder output or was accepted\n";
            return 1;
        }
    }

    Bytes memory64_bytes;
    if (!cpu.encoder()->encode(
            *cpu.register_file(),
            "mov",
            {RegisterOperand{"rax"}, MemoryOperand{"rbx"}},
            memory64_bytes) ||
        memory64_bytes != Bytes{0x48, 0x8B, 0x03})
    {
        std::cerr << "Expected mov rax, [rbx] to encode as 48 8B 03\n";
        return 1;
    }

    std::cout << "mov rax, [rbx]: " << hex_bytes(memory64_bytes) << '\n';

    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), memory64_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != memory64_bytes.size() ||
        decoded_text != "mov rax, [rbx]")
    {
        std::cerr << "Failed to decode mov rax, [rbx]\n";
        return 1;
    }

    std::cout << "Decoded: " << decoded_text << '\n';
    Bytes rsp_bytes;
    if (!cpu.encoder()->encode(
            *cpu.register_file(),
            "mov",
            {RegisterOperand{"eax"}, MemoryOperand{"rsp"}},
            rsp_bytes) ||
        rsp_bytes != Bytes{0x8B, 0x04, 0x24})
    {
        std::cerr << "Expected mov eax, [rsp] to encode as 8B 04 24\n";
        return 1;
    }

    std::cout << "mov eax, [rsp]: " << hex_bytes(rsp_bytes) << '\n';

    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), rsp_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != rsp_bytes.size() ||
        decoded_text != "mov eax, [rsp]")
    {
        std::cerr << "Failed to decode mov eax, [rsp]\n";
        return 1;
    }

    std::cout << "Decoded: " << decoded_text << '\n';
    Bytes rbp_bytes;
    if (!cpu.encoder()->encode(
            *cpu.register_file(),
            "mov",
            {RegisterOperand{"rax"}, MemoryOperand{"rbp"}},
            rbp_bytes) ||
        rbp_bytes != Bytes{0x48, 0x8B, 0x45, 0x00})
    {
        std::cerr << "Expected mov rax, [rbp] to encode as 48 8B 45 00\n";
        return 1;
    }

    std::cout << "mov rax, [rbp]: " << hex_bytes(rbp_bytes) << '\n';

    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), rbp_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != rbp_bytes.size() ||
        decoded_text != "mov rax, [rbp]")
    {
        std::cerr << "Failed to decode mov rax, [rbp]\n";
        return 1;
    }

    std::cout << "Decoded: " << decoded_text << '\n';

    const Bytes rex_rsp_bytes = {0x48, 0x8B, 0x04, 0x24};
    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), rex_rsp_bytes,
                               decode_offset, decoded_text) ||
        decode_offset != rex_rsp_bytes.size() ||
        decoded_text != "mov rax, [rsp]")
    {
        std::cerr << "Failed to decode mov rax, [rsp]\n";
        return 1;
    }

    std::cout << "Decoded: " << decoded_text << '\n';

    const std::vector<Bytes> invalid_memory64 = {
        {0x90, 0x48},                   // Missing opcode
        {0x90, 0x48, 0x8B},             // Missing ModR/M
        {0x90, 0x48, 0x8B, 0x45},       // Missing displacement
        {0x90, 0x48, 0x8B, 0x45, 0x01}, // Unsupported displacement
        {0x90, 0x48, 0x8B, 0x04},       // Missing SIB
        {0x90, 0x48, 0x8B, 0x04, 0x0D}, // Unsupported no-base form
    };

    for (const auto &invalid : invalid_memory64)
    {
        decode_offset = 1;
        decoded_text = "unchanged";

        if (cpu.decoder()->decode(*cpu.register_file(), invalid,
                                  decode_offset, decoded_text) ||
            decode_offset != 1 || decoded_text != "unchanged")
        {
            std::cerr << "Invalid 64-bit memory load changed decoder state\n";
            return 1;
        }
    }
    Bytes other_registers;
    if (!cpu.encoder()->encode(
            *cpu.register_file(), "mov",
            {RegisterOperand{"rdx"}, MemoryOperand{"rsi"}},
            other_registers) ||
        other_registers != Bytes{0x48, 0x8B, 0x16})
    {
        std::cerr << "Failed to encode mov rdx, [rsi]\n";
        return 1;
    }

    decode_offset = 0;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), other_registers,
                               decode_offset, decoded_text) ||
        decode_offset != other_registers.size() ||
        decoded_text != "mov rdx, [rsi]")
    {
        std::cerr << "Failed to decode mov rdx, [rsi]\n";
        return 1;
    }

    Bytes rejected_bytes{0x90};

    if (cpu.encoder()->encode(
            *cpu.register_file(), "mov",
            {RegisterOperand{"rax"}, MemoryOperand{"ebx"}},
            rejected_bytes) ||
        rejected_bytes != Bytes{0x90})
    {
        std::cerr << "Invalid address base changed encoder output\n";
        return 1;
    }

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

        const bool supports_far_jump = mode.mode != X86Mode::Bits64;
        if (!near_jump_round_trip(cpu, -2, mode.negative_two) ||
            !near_jump_round_trip(cpu, -mode.limit, mode.minimum) ||
            !near_jump_round_trip(cpu, mode.limit - 1, mode.maximum) ||
            !rejects_near_jump(cpu, -mode.limit - 1) ||
            !rejects_near_jump(cpu, mode.limit) ||
            !check_far_jump(cpu, mode.mode) ||
            !check_interrupts(cpu) ||
            !check_descriptor_table_loads(cpu, mode.mode) ||
            !check_invalid_segment_moves(cpu, mode.mode) ||
            !check_mov_immediates(cpu, mode.mode))
        {
            std::cerr << mode.name << " codec checks failed\n";
            return 1;
        }
        std::cout << mode.name << " near jump -2: " << hex_bytes(mode.negative_two)
                  << ", far jump " << (supports_far_jump ? "accepted" : "rejected") << '\n';
    }
    const Bytes instruction_stream = {0x90, 0x48, 0x8B, 0x04, 0x24, 0x90};
    decode_offset = 1;
    decoded_text.clear();

    if (!cpu.decoder()->decode(*cpu.register_file(), instruction_stream,
                               decode_offset, decoded_text) ||
        decode_offset != 5 ||
        decoded_text != "mov rax, [rsp]")
    {
        std::cerr << "Failed to decode memory load within instruction stream\n";
        return 1;
    }
    return check_configuration_restore() && check_mov_imm64(argv[2]) ? 0 : 1;
}
