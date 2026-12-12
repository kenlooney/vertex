/*
 * Copyright (C) 2026 Kenneth Looney
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 */

#include "vertex/plugins/cpuplugin.h"
#include "vertex/common/registers.h"
#include <memory>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>
#include "vertex/common/encoder.h"
#include "vertex/common/decoder.h"
#include <string>
#include <array>
#include <iostream>

class X86Register : public Register
{
public:
    X86Register(const std::string &name, std::size_t width, std::size_t group_code) : Register(name, width), group_code_(group_code) {}
    std::size_t group_code() const { return group_code_; }

private:
    std::size_t group_code_;
};

class X86SegmentRegister : public Register
{
public:
    X86SegmentRegister(const std::string &name, std::size_t group_code) : Register(name, 16), group_code_(group_code) {}
    std::size_t group_code() const { return group_code_; }

private:
    std::size_t group_code_;
};

class X86ControlRegister : public Register
{
public:
    X86ControlRegister(const std::string &name, std::size_t width, std::size_t code)
        : Register(name, width), group_code_(code) {}

    std::size_t group_code() const { return group_code_; }

private:
    std::size_t group_code_;
};

class X86RegisterFile : public RegisterFile
{
public:
    X86RegisterFile()
    {
        // A registers
        addRegister(std::make_unique<X86Register>("al", 8, 0));
        addRegister(std::make_unique<X86Register>("ah", 8, 4));
        addRegister(std::make_unique<X86Register>("ax", 16, 0));
        addRegister(std::make_unique<X86Register>("eax", 32, 0));
        addRegister(std::make_unique<X86Register>("rax", 64, 0));

        // C registers
        addRegister(std::make_unique<X86Register>("cl", 8, 1));
        addRegister(std::make_unique<X86Register>("ch", 8, 5));
        addRegister(std::make_unique<X86Register>("cx", 16, 1));
        addRegister(std::make_unique<X86Register>("ecx", 32, 1));
        addRegister(std::make_unique<X86Register>("rcx", 64, 1));

        // D registers
        addRegister(std::make_unique<X86Register>("dl", 8, 2));
        addRegister(std::make_unique<X86Register>("dh", 8, 6));
        addRegister(std::make_unique<X86Register>("dx", 16, 2));
        addRegister(std::make_unique<X86Register>("edx", 32, 2));
        addRegister(std::make_unique<X86Register>("rdx", 64, 2));

        // B registers
        addRegister(std::make_unique<X86Register>("bl", 8, 3));
        addRegister(std::make_unique<X86Register>("bh", 8, 7));
        addRegister(std::make_unique<X86Register>("bx", 16, 3));
        addRegister(std::make_unique<X86Register>("ebx", 32, 3));
        addRegister(std::make_unique<X86Register>("rbx", 64, 3));

        // Stack registers
        addRegister(std::make_unique<X86Register>("sp", 16, 4));
        addRegister(std::make_unique<X86Register>("esp", 32, 4));
        addRegister(std::make_unique<X86Register>("rsp", 64, 4));

        // Base pointer registers
        addRegister(std::make_unique<X86Register>("bp", 16, 5));
        addRegister(std::make_unique<X86Register>("ebp", 32, 5));
        addRegister(std::make_unique<X86Register>("rbp", 64, 5));

        // Source index registers
        addRegister(std::make_unique<X86Register>("si", 16, 6));
        addRegister(std::make_unique<X86Register>("esi", 32, 6));
        addRegister(std::make_unique<X86Register>("rsi", 64, 6));

        // Destination index registers
        addRegister(std::make_unique<X86Register>("di", 16, 7));
        addRegister(std::make_unique<X86Register>("edi", 32, 7));
        addRegister(std::make_unique<X86Register>("rdi", 64, 7));

        // Segment registers
        addRegister(std::make_unique<X86SegmentRegister>("es", 0));
        addRegister(std::make_unique<X86SegmentRegister>("cs", 1));
        addRegister(std::make_unique<X86SegmentRegister>("ss", 2));
        addRegister(std::make_unique<X86SegmentRegister>("ds", 3));
        addRegister(std::make_unique<X86SegmentRegister>("fs", 4));
        addRegister(std::make_unique<X86SegmentRegister>("gs", 5));

        // Control registers
        addRegister(std::make_unique<X86ControlRegister>("cr0", 32, 0));
        addRegister(std::make_unique<X86ControlRegister>("cr2", 32, 2));
        addRegister(std::make_unique<X86ControlRegister>("cr3", 32, 3));
        addRegister(std::make_unique<X86ControlRegister>("cr4", 32, 4));
    }
    const X86Register *getRegisterByCode(std::size_t code, std::size_t width) const
    {
        for (const auto *candidate : getRegisters())
        {
            const auto *reg = dynamic_cast<const X86Register *>(candidate);
            if (reg && reg->group_code() == code && reg->getWidth() == width)
            {
                return reg;
            }
        }
        return nullptr;
    }
    const X86SegmentRegister *getSegmentRegisterByCode(std::size_t code) const
    {
        for (const auto *candidate : getRegisters())
        {
            const auto *segment =
                dynamic_cast<const X86SegmentRegister *>(candidate);
            if (segment && segment->group_code() == code)
            {
                return segment;
            }
        }
        return nullptr;
    }
    const X86ControlRegister *getControlRegisterByCode(std::size_t code) const
    {
        for (const auto *candidate : getRegisters())
        {
            const auto *control =
                dynamic_cast<const X86ControlRegister *>(candidate);
            if (control && control->group_code() == code)
            {
                return control;
            }
        }
        return nullptr;
    }
};

enum class X86Mode
{
    Bits16,
    Bits32,
    Bits64
};

constexpr std::size_t stack_register_width(X86Mode mode)
{
    switch (mode)
    {
    case X86Mode::Bits16:
        return 16;
    case X86Mode::Bits32:
        return 32;
    case X86Mode::Bits64:
        return 64;
    }
    return 0;
}

constexpr std::size_t near_displacement_size(X86Mode mode)
{
    switch (mode)
    {
    case X86Mode::Bits16:
        return 2;
    case X86Mode::Bits32:
    case X86Mode::Bits64:
        return 4;
    }
    return 0;
}

static constexpr std::array<std::string_view, 16> short_conditions = {
    "jo", "jno", "jc", "jnc", "jz", "jnz", "jbe", "ja",
    "js", "jns", "jp", "jnp", "jl", "jnl", "jle", "jnle"};

class X86Decoder : public Decoder
{
public:
    X86Decoder(X86Mode m) : selected_mode(m) {}
    bool decode(const RegisterFile &registers, const std::vector<std::uint8_t> &bytes, std::size_t &offset, std::string &text) override
    {
        if (offset >= bytes.size())
        {
            return false;
        }
        std::size_t opcode = bytes[offset];

        if ((opcode & 0xF8) == 0xB0) // MOV reg8, imm8 opcodes range from B0 to B7
        {
            return decode_mov_reg8_imm8(registers, bytes, offset, text);
        }

        if ((opcode & 0xF8) == 0xB8) // MOV reg16/32, immediate
        {
            return decode_mov_b8(registers, bytes, offset, text);
        }
        if ((opcode & 0xF0) == 0x50)
        {
            return decode_stack_register(registers, bytes, offset, text);
        }

        switch (opcode)
        {
        case 0x90: // NOP opcode
            return decode_nop(registers, bytes, offset, text);
        case 0xEB: // Short jump opcode
            return decode_relative8("jmp", bytes, offset, text);
        case 0x70:
            return decode_relative8("jo", bytes, offset, text);
        case 0x71:
            return decode_relative8("jno", bytes, offset, text);
        case 0x72:
            return decode_relative8("jc", bytes, offset, text);
        case 0x73:
            return decode_relative8("jnc", bytes, offset, text);
        case 0x74:
            return decode_relative8("jz", bytes, offset, text);
        case 0x75:
            return decode_relative8("jnz", bytes, offset, text);
        case 0x76:
            return decode_relative8("jbe", bytes, offset, text);
        case 0x77:
            return decode_relative8("ja", bytes, offset, text);
        case 0x78:
            return decode_relative8("js", bytes, offset, text);
        case 0x79:
            return decode_relative8("jns", bytes, offset, text);
        case 0x7A:
            return decode_relative8("jp", bytes, offset, text);
        case 0x7B:
            return decode_relative8("jnp", bytes, offset, text);
        case 0x7C:
            return decode_relative8("jl", bytes, offset, text);
        case 0x7D:
            return decode_relative8("jnl", bytes, offset, text);
        case 0x7E:
            return decode_relative8("jle", bytes, offset, text);
        case 0x7F:
            return decode_relative8("jnle", bytes, offset, text);

        case 0xE9: // Near relative jump
            return decode_near_jump(bytes, offset, text);
        case 0xEA: // Far jump opcode
            return decode_far_jump(bytes, offset, text);
        case 0x48:
            if (selected_mode != X86Mode::Bits64 || bytes.size() - offset < 2)
            {
                return false;
            }
            if (bytes[offset + 1] == 0x0D)
            {
                return decode_or_accumulator_imm32(bytes, offset, text);
            }
            if (bytes[offset + 1] == 0x89)
            {
                return decode_mov_89(registers, bytes, offset, text, true);
            }
            if (bytes[offset + 1] == 0x8B)
            {
                return decode_mov_memory_wide(registers, bytes, offset, text, true);
            }
            return decode_mov_b8(registers, bytes, offset, text, true);
        case 0x89: // MOV r/m16, r16 opcode
            return decode_mov_89(registers, bytes, offset, text);
        case 0xCD: // INT opcode
            return decode_interrupt(registers, bytes, offset, text);

        case 0x8B:
            if (selected_mode != X86Mode::Bits16)
                return decode_mov_memory_wide(registers, bytes, offset, text);
            return decode_mov_memory(registers, bytes, offset, text);

        case 0x66: // Operand-size override prefix
            if (bytes.size() - offset >= 2 && bytes[offset + 1] == 0x0D)
            {
                return decode_or_accumulator_imm32(bytes, offset, text);
            }
            [[fallthrough]];
        case 0x8C: // MOV r/m16, Sreg opcode
        case 0x8E: // MOV Sreg, r/m16 opcode
            return decode_mov_segment(registers, bytes, offset, text);

        case 0xFA: // CLI opcode
            return decode_cli(registers, bytes, offset, text);
        case 0xFB: // STI opcode
            return decode_sti(registers, bytes, offset, text);
        case 0xF4: // HLT opcode
            return decode_hlt(registers, bytes, offset, text);
        case 0x0F:
            if (bytes.size() - offset >= 2 && bytes[offset + 1] == 0x0B)
            {
                return decode_ud2(registers, bytes, offset, text);
            }
            if (bytes.size() - offset >= 2 &&
                (bytes[offset + 1] == 0x30 || bytes[offset + 1] == 0x32))
            {
                text = bytes[offset + 1] == 0x30 ? "wrmsr" : "rdmsr";
                offset += 2;
                return true;
            }
            if (bytes.size() - offset >= 2 &&
                (bytes[offset + 1] == 0x20 || bytes[offset + 1] == 0x22))
            {
                return decode_mov_control(registers, bytes, offset, text);
            }
            if (bytes.size() - offset < 3 || bytes[offset + 1] != 0x01)
            {
                return false;
            }

            switch (bytes[offset + 2])
            {
            case 0x15:
            case 0x16:
            case 0x1D:
            case 0x1E:
                return decode_descriptor_table_load(bytes, offset, text);
            case 0xE0:
                return decode_smsw(offset, text);
            case 0xF0:
                return decode_lmsw(offset, text);

            default:
                return false;
            }
        case 0x83:
            return decode_or_ax_imm8(bytes, offset, text);
        case 0x0D:
            return decode_or_accumulator_imm32(bytes, offset, text);
        case 0xE6:
            return decode_out_imm8_al(bytes, offset, text);
        case 0x60:
            return decode_pushad(registers, bytes, offset, text);
        case 0x61:
            return decode_popad(registers, bytes, offset, text);
        case 0xC3:
            return decode_ret(registers, bytes, offset, text);
        case 0xCF:
            return decode_iret(registers, bytes, offset, text);
        case 0xCC:
            return decode_int3(registers, bytes, offset, text);
        case 0x6A:
            return decode_push_imm8(bytes, offset, text);

        default:
            return false;
        }
    }
    void set_mode(X86Mode m)
    {
        selected_mode = m;
    }
    X86Mode get_mode() const
    {
        return selected_mode;
    }

private:
    X86Mode selected_mode = X86Mode::Bits16;

    bool decode_descriptor_table_load(const std::vector<std::uint8_t> &bytes,
                                      std::size_t &offset, std::string &text)
    {
        const std::size_t width = selected_mode == X86Mode::Bits16 ? 2 : 4;
        const auto modrm = bytes[offset + 2];
        const auto base = selected_mode == X86Mode::Bits16 ? 6 : 5;
        if (selected_mode == X86Mode::Bits64 || bytes.size() - offset < 3 + width ||
            (modrm & 7) != base)
        {
            return false;
        }
        std::uint64_t address = 0;
        for (std::size_t i = 0; i < width; ++i)
        {
            address |= static_cast<std::uint64_t>(bytes[offset + 3 + i]) << (8 * i);
        }
        const char *mnemonic = modrm & 0x08 ? "lidt" : "lgdt";
        text = std::string(mnemonic) + " [" + std::to_string(address) + "]";
        offset += 3 + width;
        return true;
    }
    bool decode_stack_register(const RegisterFile &registers,
                               const std::vector<std::uint8_t> &bytes,
                               std::size_t &offset, std::string &text)
    {
        const auto opcode = bytes[offset];
        const auto *file = dynamic_cast<const X86RegisterFile *>(&registers);
        if (!file)
        {
            return false;
        }

        const auto *reg = file->getRegisterByCode(
            opcode & 0x07, stack_register_width(selected_mode));
        if (!reg)
        {
            return false;
        }

        const bool is_pop = (opcode & 0x08) != 0;
        text = std::string(is_pop ? "pop " : "push ") + reg->getName();
        ++offset;
        return true;
    }
    bool decode_push_imm8(const std::vector<std::uint8_t> &bytes,
                          std::size_t &offset, std::string &text)
    {
        if (bytes.size() - offset < 2 || bytes[offset + 1] > 127)
        {
            return false;
        }

        text = "push " + std::to_string(bytes[offset + 1]);
        offset += 2;
        return true;
    }

    bool decode_ud2(const RegisterFile &registers,
                    const std::vector<std::uint8_t> &bytes,
                    std::size_t &offset, std::string &text)
    {
        if (bytes.size() - offset < 2 || bytes[offset] != 0x0F || bytes[offset + 1] != 0x0B)
        {
            return false;
        }

        text = "ud2";
        offset += 2;
        return true;
    }

    bool decode_popad(const RegisterFile &registers,
                      const std::vector<std::uint8_t> &bytes,
                      std::size_t &offset, std::string &text)
    {
        if (selected_mode != X86Mode::Bits32 || bytes.size() - offset < 1)
        {
            return false;
        }

        text = "popad";
        offset += 1;
        return true;
    }
    bool decode_int3(const RegisterFile &registers,
                     const std::vector<std::uint8_t> &bytes,
                     std::size_t &offset, std::string &text)
    {
        if (bytes.size() - offset < 1)
        {
            return false;
        }

        text = "int3";
        offset += 1;
        return true;
    }

    bool decode_ret(const RegisterFile &registers,
                    const std::vector<std::uint8_t> &bytes,
                    std::size_t &offset, std::string &text)
    {
        if (selected_mode != X86Mode::Bits32 || bytes.size() - offset < 1)
        {
            return false;
        }

        text = "ret";
        offset += 1;
        return true;
    }
    bool decode_iret(const RegisterFile &registers,
                     const std::vector<std::uint8_t> &bytes,
                     std::size_t &offset, std::string &text)
    {
        if (selected_mode != X86Mode::Bits32 || bytes.size() - offset < 1)
        {
            return false;
        }

        text = "iret";
        offset += 1;
        return true;
    }

    bool decode_pushad(const RegisterFile &registers,
                       const std::vector<std::uint8_t> &bytes,
                       std::size_t &offset, std::string &text)
    {
        if (selected_mode != X86Mode::Bits32 || bytes.size() - offset < 1)
        {
            return false;
        }

        text = "pushad";
        offset += 1;
        return true;
    }

    bool decode_smsw(std::size_t &offset, std::string &text)
    {
        if (selected_mode != X86Mode::Bits16)
        {
            return false;
        }

        text = "smsw ax";
        offset += 3;
        return true;
    }
    bool decode_lmsw(std::size_t &offset, std::string &text)
    {
        if (selected_mode != X86Mode::Bits16)
        {
            return false;
        }

        text = "lmsw ax";
        offset += 3;
        return true;
    }
    bool decode_or_ax_imm8(const std::vector<std::uint8_t> &bytes,
                           std::size_t &offset, std::string &text)
    {
        if (selected_mode != X86Mode::Bits16 || bytes.size() - offset < 3 ||
            bytes[offset + 1] != 0xC8 || bytes[offset + 2] > 127)
        {
            return false;
        }

        text = "or ax, " + std::to_string(bytes[offset + 2]);
        offset += 3;
        return true;
    }
    bool decode_or_accumulator_imm32(const std::vector<std::uint8_t> &bytes,
                                     std::size_t &offset, std::string &text)
    {
        if (offset >= bytes.size())
        {
            return false;
        }

        const bool rex_w = bytes[offset] == 0x48;
        const bool operand_size_override = bytes[offset] == 0x66;
        const std::size_t prefix_size = (rex_w || operand_size_override) ? 1 : 0;
        const std::size_t instruction_size = prefix_size + 5;

        if (bytes.size() - offset < instruction_size)
        {
            return false;
        }
        if (bytes[offset + prefix_size] != 0x0D ||
            (rex_w && selected_mode != X86Mode::Bits64) ||
            (operand_size_override != (selected_mode == X86Mode::Bits16)))
        {
            return false;
        }

        std::uint64_t value = 0;
        for (unsigned i = 0; i < 4; ++i)
        {
            value |= static_cast<std::uint64_t>(bytes[offset + prefix_size + 1 + i])
                     << (i * 8);
        }

        if (rex_w && (value & 0x80000000u) != 0)
        {
            value |= 0xFFFFFFFF00000000ULL;
        }

        text = std::string(rex_w ? "or rax, " : "or eax, ") + std::to_string(value);
        offset += instruction_size;
        return true;
    }
    bool decode_out_imm8_al(const std::vector<std::uint8_t> &bytes,
                            std::size_t &offset, std::string &text)
    {
        if (bytes.size() - offset < 2)
        {
            return false;
        }

        text = "out " + std::to_string(bytes[offset + 1]) + ", al";
        offset += 2;
        return true;
    }

    bool decode_cli(const RegisterFile &registers,
                    const std::vector<std::uint8_t> &bytes,
                    std::size_t &offset, std::string &text)
    {
        if (bytes.size() - offset < 1)
        {
            return false;
        }
        text = "cli";
        offset += 1;
        return true;
    }
    bool decode_sti(const RegisterFile &registers,
                    const std::vector<std::uint8_t> &bytes,
                    std::size_t &offset, std::string &text)
    {
        if (bytes.size() - offset < 1)
        {
            return false;
        }
        text = "sti";
        offset += 1;
        return true;
    }
    bool decode_hlt(const RegisterFile &registers,
                    const std::vector<std::uint8_t> &bytes,
                    std::size_t &offset, std::string &text)
    {
        if (bytes.size() - offset < 1)
        {
            return false;
        }
        text = "hlt";
        offset += 1;
        return true;
    }
    bool decode_interrupt(const RegisterFile &registers,
                          const std::vector<std::uint8_t> &bytes,
                          std::size_t &offset, std::string &text)
    {
        if (bytes.size() - offset < 2)
        {
            return false;
        }
        const auto interrupt_number = bytes[offset + 1];
        text = "int " + std::to_string(interrupt_number);
        offset += 2;
        return true;
    }
    bool decode_mov_b8(const RegisterFile &registers,
                       const std::vector<std::uint8_t> &bytes,
                       std::size_t &offset, std::string &text,
                       bool rex_w = false)
    {
        const std::size_t default_width = selected_mode == X86Mode::Bits16 ? 16 : 32;
        const std::size_t register_width = rex_w ? 64 : default_width;
        const std::size_t prefix_size = rex_w ? 1 : 0;
        const std::size_t immediate_size = register_width / 8;
        const std::size_t instruction_size = prefix_size + 1 + immediate_size;

        if (bytes.size() - offset < instruction_size)
        {
            return false;
        }

        const auto opcode = bytes[offset + prefix_size];
        if ((opcode & 0xF8) != 0xB8)
        {
            return false;
        }

        const auto regcode = opcode & 0x07;
        const auto *file = dynamic_cast<const X86RegisterFile *>(&registers);
        const auto *reg = file ? file->getRegisterByCode(regcode, register_width) : nullptr;
        if (!reg)
        {
            return false;
        }

        std::uint64_t value = 0;
        for (std::size_t i = 0; i < immediate_size; ++i)
        {
            value |= static_cast<std::uint64_t>(bytes[offset + prefix_size + 1 + i]) << (8 * i);
        }

        text = "mov " + reg->getName() + ", " + std::to_string(value);
        offset += instruction_size;
        return true;
    }
    bool decode_relative8(std::string_view mnemonic,
                          const std::vector<std::uint8_t> &bytes,
                          std::size_t &offset, std::string &text)
    {
        if (bytes.size() - offset < 2)
        {
            return false;
        }

        const int raw = bytes[offset + 1];
        const int displacement = raw < 0x80 ? raw : raw - 0x100;
        text = std::string(mnemonic) + " relative " + std::to_string(displacement);
        offset += 2;
        return true;
    }
    bool decode_mov_89(const RegisterFile &registers,
                       const std::vector<std::uint8_t> &bytes,
                       std::size_t &offset, std::string &text, bool rex_w = false)
    {
        const std::size_t prefix_size = rex_w ? 1 : 0;
        const std::size_t instruction_size = prefix_size + 2;

        if (bytes.size() - offset < instruction_size)
        {
            return false;
        }

        const auto modrm = bytes[offset + prefix_size + 1];
        if ((modrm & 0xC0) != 0xC0)
        {
            return false;
        }

        const auto source_code = (modrm >> 3) & 0x07;
        const auto destination_code = modrm & 0x07;

        const auto *file = dynamic_cast<const X86RegisterFile *>(&registers);
        if (!file)
        {
            return false;
        }
        const std::size_t register_width = rex_w ? 64 : (selected_mode == X86Mode::Bits16 ? 16 : 32);

        const auto *source = file->getRegisterByCode(source_code, register_width);
        const auto *destination = file->getRegisterByCode(destination_code, register_width);
        if (!source || !destination)
        {
            return false;
        }

        text = "mov " + destination->getName() + ", " + source->getName();
        offset += instruction_size;
        return true;
    }
    bool decode_mov_control(const RegisterFile &registers,
                            const std::vector<std::uint8_t> &bytes,
                            std::size_t &offset, std::string &text)
    {
        if (offset >= bytes.size() || bytes.size() - offset < 3)
        {
            return false;
        }
        const auto opcode = bytes[offset + 1];
        const auto modrm = bytes[offset + 2];
        if (bytes[offset] != 0x0F || (opcode != 0x20 && opcode != 0x22) ||
            (modrm & 0xC0) != 0xC0)
        {
            return false;
        }

        const auto control_code = (modrm >> 3) & 7;
        const auto general_code = modrm & 7;
        const auto *file = dynamic_cast<const X86RegisterFile *>(&registers);
        if (!file)
        {
            return false;
        }

        const std::size_t gpr_width = selected_mode == X86Mode::Bits64 ? 64 : 32;
        const auto *control = file->getControlRegisterByCode(control_code);
        const auto *general = file->getRegisterByCode(general_code, gpr_width);
        if (!control || !general)
        {
            return false;
        }
        text = opcode == 0x22
                   ? "mov " + control->getName() + ", " + general->getName()
                   : "mov " + general->getName() + ", " + control->getName();
        offset += 3;
        return true;
    }
    bool decode_mov_segment(const RegisterFile &registers,
                            const std::vector<std::uint8_t> &bytes,
                            std::size_t &offset, std::string &text)
    {
        const bool prefixed = bytes[offset] == 0x66;
        const std::size_t prefix_size = prefixed ? 1 : 0;
        if (selected_mode == X86Mode::Bits64 ||
            bytes.size() - offset < prefix_size + 2)
        {
            return false;
        }

        const auto opcode = bytes[offset + prefix_size];
        const bool load_segment = opcode == 0x8E;
        if (load_segment ? prefixed
                         : opcode != 0x8C || prefixed != (selected_mode == X86Mode::Bits32))
        {
            return false;
        }

        const auto modrm = bytes[offset + prefix_size + 1];
        const auto segment_code = (modrm >> 3) & 7;
        const auto general_code = modrm & 7;
        if ((modrm >> 6) != 3 || segment_code > 3 ||
            (load_segment && segment_code == 1))
        {
            return false;
        }

        const auto *file = dynamic_cast<const X86RegisterFile *>(&registers);
        const auto *segment = file ? file->getSegmentRegisterByCode(segment_code) : nullptr;
        const auto *general = file ? file->getRegisterByCode(general_code, 16) : nullptr;
        if (!segment || !general)
        {
            return false;
        }

        text = load_segment
                   ? "mov " + segment->getName() + ", " + general->getName()
                   : "mov " + general->getName() + ", " + segment->getName();
        offset += prefix_size + 2;
        return true;
    }
    bool decode_near_jump(const std::vector<std::uint8_t> &bytes,
                          std::size_t &offset, std::string &text)
    {
        const auto width = near_displacement_size(selected_mode);

        if (width == 0 || bytes.size() - offset < 1 + width)
        {
            return false;
        }

        std::int64_t raw = 0;
        for (std::size_t i = 0; i < width; ++i)
        {
            raw |= static_cast<std::int64_t>(bytes[offset + 1 + i]) << (8 * i);
        }

        const auto sign_bit = std::int64_t{1} << (width * 8 - 1);
        const auto range = std::int64_t{1} << (width * 8);
        const auto displacement = raw < sign_bit ? raw : raw - range;
        text = "jmp near relative " + std::to_string(displacement);
        offset += 1 + width;
        return true;
    }
    bool decode_far_jump(const std::vector<std::uint8_t> &bytes,
                         std::size_t &offset, std::string &text)
    {
        if (selected_mode == X86Mode::Bits64)
        {
            return false;
        }
        const std::size_t offset_width = selected_mode == X86Mode::Bits16 ? 2 : 4;
        const std::size_t length = 1 + offset_width + 2;
        if (bytes.size() - offset < length)
        {
            return false;
        }

        std::uint32_t target = 0;
        for (std::size_t i = 0; i < offset_width; ++i)
        {
            target |= static_cast<std::uint32_t>(bytes[offset + 1 + i]) << (8 * i);
        }
        const auto selector = bytes[offset + 1 + offset_width] |
                              (bytes[offset + 2 + offset_width] << 8);
        text = "jmp far " + std::to_string(selector) + ":" + std::to_string(target);
        offset += length;
        return true;
    }

    bool decode_nop(const RegisterFile &registers, const std::vector<std::uint8_t> &bytes, std::size_t &offset, std::string &text)
    {
        if (offset < bytes.size() && bytes[offset] == 0x90) // NOP opcode
        {
            text = "nop";
            ++offset;
            return true;
        }
        return false;
    }
    bool decode_mov_reg8_imm8(const RegisterFile &registers, const std::vector<std::uint8_t> &bytes, std::size_t &offset, std::string &text)
    {
        if (offset >= bytes.size())
        {
            return false;
        }
        if (offset + 1 >= bytes.size())
        {
            return false;
        }
        const auto reg_code = bytes[offset] & 0x07;
        const auto imm = bytes[offset + 1];
        for (const auto *candidate : registers.getRegisters())
        {
            const auto *reg = dynamic_cast<const X86Register *>(candidate);
            if (reg && reg->getWidth() == 8 && reg->group_code() == reg_code)
            {
                text = "mov " + reg->getName() + ", " + std::to_string(imm);
                offset += 2;
                return true;
            }
        }

        return false;
    }
    bool decode_mov_memory(const RegisterFile &registers,
                           const std::vector<std::uint8_t> &bytes,
                           std::size_t &offset, std::string &text)
    {
        if (selected_mode != X86Mode::Bits16 || bytes.size() - offset < 2)
        {
            return false;
        }

        const auto modrm = bytes[offset + 1];
        const auto mod = (modrm >> 6) & 3;
        const auto destination_code = (modrm >> 3) & 7;
        const auto base_code = modrm & 7;

        const char *base = nullptr;
        std::size_t instruction_size = 2;

        if (mod == 0)
        {
            if (base_code == 4)
                base = "si";
            else if (base_code == 5)
                base = "di";
            else if (base_code == 7)
                base = "bx";
        }
        else if (mod == 1 && base_code == 6 &&
                 bytes.size() - offset >= 3 && bytes[offset + 2] == 0)
        {
            base = "bp";
            instruction_size = 3;
        }

        const auto *file = dynamic_cast<const X86RegisterFile *>(&registers);
        if (!base || !file)
        {
            return false;
        }

        const auto *destination = file->getRegisterByCode(destination_code, 16);
        if (!destination)
        {
            return false;
        }

        text = "mov " + destination->getName() + ", [" + base + "]";
        offset += instruction_size;
        return true;
    }
    bool decode_mov_memory_wide(const RegisterFile &registers,
                                const std::vector<std::uint8_t> &bytes,
                                std::size_t &offset, std::string &text, bool rex_w = false)
    {
        const std::size_t prefix_size = rex_w ? 1 : 0;

        if (bytes.size() - offset < prefix_size + 2)
        {
            return false;
        }

        const auto modrm = bytes[offset + prefix_size + 1];
        const auto mod = (modrm >> 6) & 3;
        const auto destination_code = (modrm >> 3) & 7;
        const auto base_code = modrm & 7;

        std::size_t instruction_size = prefix_size + 2;
        std::int64_t displacement = 0;

        if ((selected_mode == X86Mode::Bits32 ||
             (selected_mode == X86Mode::Bits64 && rex_w)) &&
            mod == 0 && base_code == 4 &&
            bytes.size() - offset >= prefix_size + 3 &&
            bytes[offset + prefix_size + 2] != 0x24)
        {
            const std::size_t register_width = rex_w ? 64 : 32;
            const auto sib = bytes[offset + prefix_size + 2];
            const auto scale = 1u << (sib >> 6);
            const auto index_code = (sib >> 3) & 7;
            const auto sib_base_code = sib & 7;

            if (index_code == 4 || sib_base_code == 5)
            {
                return false;
            }

            const auto *file = dynamic_cast<const X86RegisterFile *>(&registers);
            if (!file)
            {
                return false;
            }

            const auto *destination = file->getRegisterByCode(destination_code, register_width);
            const auto *base = file->getRegisterByCode(sib_base_code, register_width);
            const auto *index = file->getRegisterByCode(index_code, register_width);
            if (!destination || !base || !index)
            {
                return false;
            }

            text = "mov " + destination->getName() + ", [" + base->getName() +
                   "+" + index->getName() + "*" + std::to_string(scale) + "]";
            offset += prefix_size + 3;
            return true;
        }
        if (selected_mode == X86Mode::Bits32 && (mod == 1 || mod == 2))
        {
            // ESP has a SIB byte before the displacement.
            if (base_code == 4)
            {
                if (bytes.size() - offset <= instruction_size ||
                    bytes[offset + instruction_size] != 0x24)
                {
                    return false;
                }
                ++instruction_size;
            }

            const std::size_t width = mod == 1 ? 1 : 4;
            if (bytes.size() - offset < instruction_size + width)
            {
                return false;
            }

            std::int64_t raw = 0;
            for (std::size_t i = 0; i < width; ++i)
            {
                raw |= static_cast<std::int64_t>(bytes[offset + instruction_size + i])
                       << (8 * i);
            }

            const auto sign_bit = std::int64_t{1} << (width * 8 - 1);
            const auto range = std::int64_t{1} << (width * 8);
            displacement = raw < sign_bit ? raw : raw - range;
            instruction_size += width;
        }
        else if (mod == 0 && base_code == 4 &&
                 bytes.size() - offset >= prefix_size + 3 &&
                 bytes[offset + prefix_size + 2] == 0x24)
        {
            instruction_size = prefix_size + 3;
        }
        else if (mod == 1 && base_code == 5 &&
                 bytes.size() - offset >= prefix_size + 3 &&
                 bytes[offset + prefix_size + 2] == 0)
        {
            instruction_size = prefix_size + 3;
        }
        else if (mod != 0 || base_code == 4 || base_code == 5)
        {
            return false;
        }

        const auto *file = dynamic_cast<const X86RegisterFile *>(&registers);
        if (!file)
        {
            return false;
        }

        const auto *destination = file->getRegisterByCode(destination_code, rex_w ? 64 : 32);
        const auto base_width = selected_mode == X86Mode::Bits64 ? 64 : 32;
        const auto *base = file->getRegisterByCode(base_code, base_width);

        if (!destination || !base)
        {
            return false;
        }

        text = "mov " + destination->getName() + ", [" + base->getName();
        if (displacement > 0)
        {
            text += "+";
        }
        if (displacement != 0)
        {
            text += std::to_string(displacement);
        }
        text += "]";
        offset += instruction_size;
        return true;
    }
};

class X86Encoder : public Encoder
{
public:
    X86Encoder(X86Mode m) : selected_mode(m) {}
    bool encode(const RegisterFile &registers,
                const std::string &mnemonic,
                const std::vector<Operand> &operands,
                std::vector<std::uint8_t> &bytes) override
    {
        for (const auto &instruction : instructions_)
        {
            if (mnemonic == instruction.mnemonic)
            {
                return (this->*instruction.encode)(registers, operands, bytes);
            }
        }
        for (std::size_t i = 0; i < short_conditions.size(); ++i)
        {
            if (mnemonic == short_conditions[i])
            {
                const auto opcode = static_cast<std::uint8_t>(0x70 + i);
                return encode_relative8(opcode, operands, bytes);
            }
        }
        return false;
    }
    void set_mode(X86Mode m)
    {
        selected_mode = m;
    }
    X86Mode get_mode() const
    {
        return selected_mode;
    }

private:
    X86Mode selected_mode = X86Mode::Bits16;
    struct RegisterImmediate8
    {
        std::uint8_t register_code;
        std::uint8_t value;
    };

    std::optional<RegisterImmediate8> get_register_immediate8(
        const RegisterFile &registers, const std::vector<Operand> &operands)
    {
        if (operands.size() != 2)
        {
            return std::nullopt;
        }

        const auto *destination = std::get_if<RegisterOperand>(&operands[0]);
        const auto *immediate = std::get_if<ImmediateOperand>(&operands[1]);
        if (!destination || !immediate || immediate->value > 255)
        {
            return std::nullopt;
        }
        const auto *reg = dynamic_cast<const X86Register *>(
            registers.getRegisterByName(destination->name));
        if (!reg || reg->getWidth() != 8 || reg->group_code() > 7)
        {
            return std::nullopt;
        }

        return RegisterImmediate8{static_cast<std::uint8_t>(reg->group_code()),
                                  static_cast<std::uint8_t>(immediate->value)};
    }

    bool encode_mov(const RegisterFile &registers,
                    const std::vector<Operand> &operands,
                    std::vector<std::uint8_t> &bytes)
    {
        return encode_mov_reg8_imm8(registers, operands, bytes) ||
               encode_mov_b8(registers, operands, bytes) ||
               encode_mov_89(registers, operands, bytes) ||
               encode_mov_segment(registers, operands, bytes) ||
               encode_mov_memory(registers, operands, bytes) ||
               encode_mov_control(registers, operands, bytes);
    }
    bool encode_mov_b8(const RegisterFile &registers,
                       const std::vector<Operand> &operands,
                       std::vector<std::uint8_t> &bytes)
    {
        if (operands.size() != 2)
        {
            return false;
        }
        const auto *destination = std::get_if<RegisterOperand>(&operands[0]);
        const auto *immediate = std::get_if<ImmediateOperand>(&operands[1]);
        if (!destination || !immediate)
        {
            return false;
        }

        const auto *reg = dynamic_cast<const X86Register *>(
            registers.getRegisterByName(destination->name));
        if (!reg || reg->group_code() > 7)
        {
            return false;
        }

        const auto register_width = reg->getWidth();
        const std::size_t default_width = selected_mode == X86Mode::Bits16 ? 16 : 32;
        const bool rex_w = selected_mode == X86Mode::Bits64 && register_width == 64;
        if (register_width != default_width && !rex_w)
        {
            return false;
        }

        const auto value = immediate->value;
        if (!rex_w && (value >> register_width) != 0)
        {
            return false;
        }

        const auto immediate_size = register_width / 8;
        if (rex_w)
        {
            bytes.push_back(0x48);
        }
        bytes.push_back(static_cast<std::uint8_t>(0xB8 + reg->group_code()));
        for (std::size_t i = 0; i < immediate_size; ++i)
        {
            bytes.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
        }
        return true;
    }
    bool encode_mov_reg8_imm8(const RegisterFile &registers,
                              const std::vector<Operand> &operands,
                              std::vector<std::uint8_t> &bytes)
    {
        const auto form = get_register_immediate8(registers, operands);
        if (!form)
        {
            return false;
        }
        // B0 + rb puts the register code in the opcode.
        const auto opcode = static_cast<std::uint8_t>(0xB0 + form->register_code);
        bytes.insert(bytes.end(), {opcode, form->value});
        return true;
    }
    bool encode_mov_89(const RegisterFile &registers,
                       const std::vector<Operand> &operands,
                       std::vector<std::uint8_t> &bytes)
    {
        if (operands.size() != 2)
        {
            return false;
        }

        const std::size_t default_width = selected_mode == X86Mode::Bits16 ? 16 : 32;
        const auto *destination = std::get_if<RegisterOperand>(&operands[0]);
        const auto *source = std::get_if<RegisterOperand>(&operands[1]);
        if (!destination || !source)
        {
            return false;
        }

        const auto *destination_reg = dynamic_cast<const X86Register *>(
            registers.getRegisterByName(destination->name));
        const auto *source_reg = dynamic_cast<const X86Register *>(
            registers.getRegisterByName(source->name));

        if (!destination_reg || !source_reg ||
            destination_reg->group_code() > 7 || source_reg->group_code() > 7)
        {
            return false;
        }

        const bool rex_w = selected_mode == X86Mode::Bits64 &&
                           destination_reg->getWidth() == 64;
        const std::size_t register_width = rex_w ? 64 : default_width;
        if (destination_reg->getWidth() != register_width || source_reg->getWidth() != register_width)
        {
            return false;
        }

        // 89 /r uses ModR/M with mod=11 (register), reg=source, and r/m=destination.
        const auto modrm = static_cast<std::uint8_t>(0xC0 | (source_reg->group_code() << 3) | destination_reg->group_code());
        if (rex_w)
        {
            bytes.push_back(0x48);
        }
        bytes.insert(bytes.end(), {0x89, modrm});

        return true;
    }

    bool encode_add_reg8_imm8(const RegisterFile &registers,
                              const std::vector<Operand> &operands,
                              std::vector<std::uint8_t> &bytes)
    {
        const auto form = get_register_immediate8(registers, operands);
        if (!form)
        {
            return false;
        }
        // 80 /0 uses ModR/M with mod=11 (register), reg=000, and r/m=register code.
        const auto modrm = static_cast<std::uint8_t>(0xC0 | form->register_code);
        bytes.insert(bytes.end(), {0x80, modrm, form->value});
        return true;
    }
    bool encode_mov_control(const RegisterFile &registers,
                            const std::vector<Operand> &operands,
                            std::vector<std::uint8_t> &bytes)
    {

        if (operands.size() != 2)
        {
            return false;
        }

        const std::size_t gpr_width = selected_mode == X86Mode::Bits64 ? 64 : 32;

        const auto *destination = std::get_if<RegisterOperand>(&operands[0]);
        const auto *source = std::get_if<RegisterOperand>(&operands[1]);
        if (!destination || !source)
        {
            return false;
        }
        const auto *destination_reg = registers.getRegisterByName(destination->name);
        const auto *source_reg = registers.getRegisterByName(source->name);

        const auto *control =
            dynamic_cast<const X86ControlRegister *>(destination_reg);
        const bool write_control = control != nullptr;
        if (!write_control)
        {
            control = dynamic_cast<const X86ControlRegister *>(source_reg);
        }

        const auto *general = dynamic_cast<const X86Register *>(
            write_control ? source_reg : destination_reg);

        if (!control || !general || general->getWidth() != gpr_width)
        {
            return false;
        }

        const std::uint8_t opcode = write_control ? 0x22 : 0x20;
        const auto modrm = static_cast<std::uint8_t>(
            0xC0 | (control->group_code() << 3) | general->group_code());

        bytes.insert(bytes.end(), {0x0F, opcode, modrm});
        return true;
    }
    bool encode_mov_segment(const RegisterFile &registers,
                            const std::vector<Operand> &operands,
                            std::vector<std::uint8_t> &bytes)
    {
        if (selected_mode == X86Mode::Bits64 || operands.size() != 2)
        {
            return false;
        }

        const auto *destination = std::get_if<RegisterOperand>(&operands[0]);
        const auto *source = std::get_if<RegisterOperand>(&operands[1]);
        if (!destination || !source)
        {
            return false;
        }

        const auto *destination_reg = registers.getRegisterByName(destination->name);
        const auto *source_reg = registers.getRegisterByName(source->name);

        const auto *segment = dynamic_cast<const X86SegmentRegister *>(destination_reg);
        const bool load_segment = segment != nullptr;
        if (!load_segment)
        {
            segment = dynamic_cast<const X86SegmentRegister *>(source_reg);
        }

        const auto *general = dynamic_cast<const X86Register *>(
            load_segment ? source_reg : destination_reg);
        if (!segment || !general || general->getWidth() != 16 ||
            segment->group_code() > 3 ||
            (load_segment && segment->group_code() == 1))
        {
            return false;
        }

        const auto modrm = static_cast<std::uint8_t>(
            0xC0 | (segment->group_code() << 3) | general->group_code());
        const std::uint8_t opcode = load_segment ? 0x8E : 0x8C;

        if (!load_segment && selected_mode == X86Mode::Bits32)
        {
            bytes.push_back(0x66);
        }
        bytes.insert(bytes.end(), {opcode, modrm});
        return true;
    }

    bool encode_hlt(const RegisterFile &, const std::vector<Operand> &operands,
                    std::vector<std::uint8_t> &bytes)
    {
        if (!operands.empty())
        {
            return false;
        }
        bytes.push_back(0xF4);
        return true;
    }
    bool encode_rdmsr(const RegisterFile &, const std::vector<Operand> &operands,
                      std::vector<std::uint8_t> &bytes)
    {
        if (!operands.empty())
        {
            return false;
        }
        bytes.push_back(0x0F);
        bytes.push_back(0x32);
        return true;
    }
    bool encode_wrmsr(const RegisterFile &, const std::vector<Operand> &operands,
                      std::vector<std::uint8_t> &bytes)
    {
        if (!operands.empty())
        {
            return false;
        }
        bytes.push_back(0x0F);
        bytes.push_back(0x30);
        return true;
    }

    bool encode_nop(const RegisterFile &, const std::vector<Operand> &operands,
                    std::vector<std::uint8_t> &bytes)
    {
        if (!operands.empty())
        {
            return false;
        }
        bytes.push_back(0x90);
        return true;
    }
    bool encode_interrupt(const RegisterFile &, const std::vector<Operand> &operands,
                          std::vector<std::uint8_t> &bytes)
    {

        if (operands.size() != 1)
        {
            std::cerr << "Interrupt instruction requires exactly one operand\n";
            return false;
        }
        const auto *immediate = std::get_if<ImmediateOperand>(&operands.front());
        if (!immediate)
        {
            std::cerr << "Interrupt instruction requires an immediate operand\n";
            return false;
        }
        const auto interrupt_number = immediate->value;
        if (interrupt_number < 0 || interrupt_number > 255)
        {
            std::cerr << "Interrupt number must be between 0 and 255\n";
            return false;
        }
        bytes.push_back(0xCD);
        bytes.push_back(static_cast<std::uint8_t>(interrupt_number));
        return true;
    }
    bool encode_lgdt(const RegisterFile &,
                     const std::vector<Operand> &operands,
                     std::vector<std::uint8_t> &bytes)
    {
        return encode_descriptor_table_load(0x10, operands, bytes);
    }

    bool encode_lidt(const RegisterFile &,
                     const std::vector<Operand> &operands,
                     std::vector<std::uint8_t> &bytes)
    {
        return encode_descriptor_table_load(0x18, operands, bytes);
    }

    bool encode_descriptor_table_load(std::uint8_t extension,
                                      const std::vector<Operand> &operands,
                                      std::vector<std::uint8_t> &bytes)
    {
        if (selected_mode == X86Mode::Bits64 || operands.size() != 1)
        {
            return false;
        }

        const auto *memory = std::get_if<AbsoluteMemoryOperand>(&operands.front());
        const std::size_t width = selected_mode == X86Mode::Bits16 ? 2 : 4;
        if (!memory || (memory->address >> (width * 8)) != 0)
        {
            return false;
        }

        const auto modrm = static_cast<std::uint8_t>(
            extension | (selected_mode == X86Mode::Bits16 ? 6 : 5));
        bytes.insert(bytes.end(), {0x0F, 0x01, modrm});
        for (std::size_t i = 0; i < width; ++i)
        {
            bytes.push_back(static_cast<std::uint8_t>(memory->address >> (8 * i)));
        }
        return true;
    }
    bool encode_smsw(const RegisterFile &,
                     const std::vector<Operand> &operands,
                     std::vector<std::uint8_t> &bytes)
    {
        if (selected_mode != X86Mode::Bits16 || operands.size() != 1)
        {
            return false;
        }

        const auto *reg = std::get_if<RegisterOperand>(&operands.front());
        if (!reg || reg->name != "ax")
        {
            return false;
        }

        bytes.insert(bytes.end(), {0x0F, 0x01, 0xE0});
        return true;
    }
    bool encode_lmsw(const RegisterFile &,
                     const std::vector<Operand> &operands,
                     std::vector<std::uint8_t> &bytes)
    {
        if (selected_mode != X86Mode::Bits16 || operands.size() != 1)
        {
            return false;
        }

        const auto *reg = std::get_if<RegisterOperand>(&operands.front());
        if (!reg || reg->name != "ax")
        {
            return false;
        }

        bytes.insert(bytes.end(), {0x0F, 0x01, 0xF0});
        return true;
    }
    bool encode_or(const RegisterFile &registers,
                   const std::vector<Operand> &operands,
                   std::vector<std::uint8_t> &bytes)
    {
        return encode_or_ax_imm8(registers, operands, bytes) ||
               encode_or_accumulator_imm32(registers, operands, bytes);
    }
    bool encode_or_ax_imm8(const RegisterFile &,
                           const std::vector<Operand> &operands,
                           std::vector<std::uint8_t> &bytes)
    {
        if (selected_mode != X86Mode::Bits16 || operands.size() != 2)
        {
            return false;
        }

        const auto *reg = std::get_if<RegisterOperand>(&operands[0]);
        const auto *immediate = std::get_if<ImmediateOperand>(&operands[1]);
        if (!reg || reg->name != "ax" || !immediate || immediate->value > 127)
        {
            return false;
        }

        bytes.insert(bytes.end(), {0x83, 0xC8, static_cast<std::uint8_t>(immediate->value)});
        return true;
    }
    bool encode_or_accumulator_imm32(const RegisterFile &,
                                     const std::vector<Operand> &operands,
                                     std::vector<std::uint8_t> &bytes)
    {
        if (operands.size() != 2)
        {
            return false;
        }

        const auto *reg = std::get_if<RegisterOperand>(&operands[0]);
        const auto *immediate = std::get_if<ImmediateOperand>(&operands[1]);
        if (!reg || !immediate)
        {
            return false;
        }
        const bool rex_w = reg->name == "rax" && selected_mode == X86Mode::Bits64;
        if (reg->name != "eax" && !rex_w)
        {
            return false;
        }

        const bool operand_size_override =
            reg->name == "eax" && selected_mode == X86Mode::Bits16;

        const auto value = immediate->value;
        const auto imm32 = static_cast<std::uint32_t>(value);

        std::uint64_t sign_extended = imm32;
        if ((imm32 & 0x80000000u) != 0)
        {
            sign_extended |= 0xFFFFFFFF00000000ULL;
        }

        if (value != (rex_w ? sign_extended : imm32))
        {
            return false;
        }

        if (rex_w)
        {
            bytes.push_back(0x48);
        }
        else if (operand_size_override)
        {
            bytes.push_back(0x66);
        }

        bytes.push_back(0x0D);
        for (unsigned i = 0; i < 4; ++i)
        {
            bytes.push_back(static_cast<std::uint8_t>(imm32 >> (i * 8)));
        }
        return true;
    }
    bool encode_out_imm8_al(const RegisterFile &,
                            const std::vector<Operand> &operands,
                            std::vector<std::uint8_t> &bytes)
    {
        if (operands.size() != 2)
        {
            return false;
        }

        const auto *port = std::get_if<ImmediateOperand>(&operands[0]);
        const auto *reg = std::get_if<RegisterOperand>(&operands[1]);
        if (!port || port->value > 0xFF || !reg || reg->name != "al")
        {
            return false;
        }

        bytes.insert(bytes.end(), {0xE6, static_cast<std::uint8_t>(port->value)});
        return true;
    }

    bool encode_mov_memory(const RegisterFile &registers,
                           const std::vector<Operand> &operands,
                           std::vector<std::uint8_t> &bytes)
    {
        if (operands.size() != 2)
        {
            return false;
        }

        const auto *destination = std::get_if<RegisterOperand>(&operands[0]);
        const auto *memory = std::get_if<MemoryOperand>(&operands[1]);
        if (!destination || !memory)
        {
            return false;
        }
        const auto displacement = memory->displacement;
        constexpr std::int64_t min_displacement = -2147483648LL;
        constexpr std::int64_t max_displacement = 2147483647LL;

        if (displacement != 0 &&
            (selected_mode != X86Mode::Bits32 || memory->index ||
             displacement < min_displacement || displacement > max_displacement))
        {
            return false;
        }
        if (!memory->index && memory->scale != 1)
        {
            return false;
        }

        const auto *reg = dynamic_cast<const X86Register *>(
            registers.getRegisterByName(destination->name));
        if (!reg || reg->group_code() > 7)
        {
            return false;
        }

        const bool rex_w = selected_mode == X86Mode::Bits64 &&
                           reg->getWidth() == 64;
        const std::size_t width = selected_mode == X86Mode::Bits16 ? 16 : 32;

        if (reg->getWidth() != width && !rex_w)
        {
            return false;
        }

        if (memory->index)
        {
            if (selected_mode != X86Mode::Bits32 &&
                !(selected_mode == X86Mode::Bits64 && rex_w))
            {
                return false;
            }
            const std::size_t address_width =
                selected_mode == X86Mode::Bits64 ? 64 : 32;
            const auto *base = dynamic_cast<const X86Register *>(
                registers.getRegisterByName(memory->base));
            const auto *index = dynamic_cast<const X86Register *>(
                registers.getRegisterByName(*memory->index));

            if (!base || base->getWidth() != address_width || base->group_code() > 7 ||
                base->group_code() == 5 ||
                !index || index->getWidth() != address_width || index->group_code() > 7 ||
                index->group_code() == 4)
            {
                return false;
            }

            std::uint8_t scale_bits;
            switch (memory->scale)
            {
            case 1:
                scale_bits = 0;
                break;
            case 2:
                scale_bits = 1;
                break;
            case 4:
                scale_bits = 2;
                break;
            case 8:
                scale_bits = 3;
                break;
            default:
                return false;
            }

            const auto modrm = static_cast<std::uint8_t>((reg->group_code() << 3) | 4);
            const auto sib = static_cast<std::uint8_t>(
                (scale_bits << 6) | (index->group_code() << 3) | base->group_code());

            if (rex_w)
            {
                bytes.push_back(0x48);
            }
            bytes.insert(bytes.end(), {0x8B, modrm, sib});
            return true;
        }

        std::uint8_t base_code;
        std::uint8_t mod = 0;

        if (selected_mode == X86Mode::Bits16)
        {
            if (memory->base == "si")
                base_code = 4;
            else if (memory->base == "di")
                base_code = 5;
            else if (memory->base == "bx")
                base_code = 7;
            else if (memory->base == "bp")
            {
                base_code = 6;
                mod = 0x40;
            }
            else
                return false;
        }
        else
        {
            const auto *base = dynamic_cast<const X86Register *>(
                registers.getRegisterByName(memory->base));

            if (!base || base->getWidth() != (selected_mode == X86Mode::Bits64 ? 64 : 32) || base->group_code() > 7)
            {
                return false;
            }

            base_code = static_cast<std::uint8_t>(base->group_code());
            if (displacement < -128 || displacement > 127)
            {
                mod = 0x80; // Four displacement bytes
            }
            else if (base_code == 5 || displacement != 0)
            {
                mod = 0x40; // One displacement byte
            }
        }

        const auto modrm = static_cast<std::uint8_t>(
            mod | (reg->group_code() << 3) | base_code);

        if (rex_w)
        {
            bytes.push_back(0x48);
        }
        bytes.insert(bytes.end(), {0x8B, modrm});
        if (selected_mode != X86Mode::Bits16 && base_code == 4)
        {
            bytes.push_back(0x24);
        }
        if (mod == 0x40)
        {
            bytes.push_back(static_cast<std::uint8_t>(displacement));
        }
        else if (mod == 0x80)
        {
            const auto bits = static_cast<std::uint32_t>(displacement);
            for (std::size_t i = 0; i < 4; ++i)
            {
                bytes.push_back(static_cast<std::uint8_t>(bits >> (i * 8)));
            }
        }
        return true;
    }

    bool encode_near_jump(const RegisterFile &, const std::vector<Operand> &operands,
                          std::vector<std::uint8_t> &bytes)
    {
        if (operands.size() != 1)
        {
            return false;
        }
        const auto *relative = std::get_if<RelativeOperand>(&operands.front());
        const auto width = near_displacement_size(selected_mode);
        if (!relative || width == 0)
        {
            return false;
        }

        const auto limit = std::int64_t{1} << (width * 8 - 1);
        if (relative->displacement < -limit || relative->displacement >= limit)
        {
            return false;
        }

        const auto bits = static_cast<std::uint32_t>(relative->displacement);
        bytes.push_back(0xE9);
        for (std::size_t i = 0; i < width; ++i)
        {
            bytes.push_back(static_cast<std::uint8_t>(bits >> (8 * i)));
        }
        return true;
    }

    bool encode_relative8(std::uint8_t opcode, const std::vector<Operand> &operands,
                          std::vector<std::uint8_t> &bytes)
    {
        if (operands.size() != 1)
        {
            return false;
        }
        const auto *relative = std::get_if<RelativeOperand>(&operands.front());
        if (!relative || relative->displacement < -128 || relative->displacement > 127)
        {
            return false;
        }
        bytes.insert(bytes.end(), {opcode, static_cast<std::uint8_t>(relative->displacement)});
        return true;
    }
    bool encode_short_jump(const RegisterFile &, const std::vector<Operand> &operands,
                           std::vector<std::uint8_t> &bytes)
    {
        return encode_relative8(0xEB, operands, bytes);
    }
    bool encode_far_jump(const RegisterFile &, const std::vector<Operand> &operands,
                         std::vector<std::uint8_t> &bytes)
    {
        if (selected_mode == X86Mode::Bits64 || operands.size() != 1)
        {
            return false;
        }
        const auto *far = std::get_if<FarOperand>(&operands.front());
        const std::size_t offset_width = selected_mode == X86Mode::Bits16 ? 2 : 4;
        if (!far || (offset_width == 2 && far->offset > 0xFFFF))
        {
            return false;
        }

        bytes.push_back(0xEA);
        for (std::size_t i = 0; i < offset_width; ++i)
        {
            bytes.push_back(static_cast<std::uint8_t>(far->offset >> (8 * i)));
        }
        bytes.push_back(static_cast<std::uint8_t>(far->segment));
        bytes.push_back(static_cast<std::uint8_t>(far->segment >> 8));
        return true;
    }

    bool encode_cli(const RegisterFile &, const std::vector<Operand> &operands,
                    std::vector<std::uint8_t> &bytes)
    {
        if (!operands.empty())
        {
            return false;
        }
        bytes.push_back(0xFA);
        return true;
    }

    bool encode_sti(const RegisterFile &, const std::vector<Operand> &operands,
                    std::vector<std::uint8_t> &bytes)
    {
        if (!operands.empty())
        {
            return false;
        }
        bytes.push_back(0xFB);
        return true;
    }
    //---- Push/Pop Instructions ----
    bool encode_push(const RegisterFile &registers,
                     const std::vector<Operand> &operands,
                     std::vector<std::uint8_t> &bytes)
    {
        if (operands.size() != 1)
        {
            return false;
        }
        if (const auto *immediate = std::get_if<ImmediateOperand>(&operands.front()))
        {
            if (immediate->value > 127)
            {
                return false;
            }

            bytes.insert(bytes.end(), {0x6A, static_cast<std::uint8_t>(immediate->value)});
            return true;
        }

        const X86RegisterFile *x86_regs =
            dynamic_cast<const X86RegisterFile *>(&registers);
        if (!x86_regs)
        {
            return false;
        }

        const auto *reg = std::get_if<RegisterOperand>(&operands.front());
        if (!reg)
        {
            return false;
        }

        const auto *x86_reg = dynamic_cast<const X86Register *>(
            x86_regs->getRegisterByName(reg->name));
        if (!x86_reg || x86_reg->getWidth() != stack_register_width(selected_mode))
        {
            return false;
        }

        bytes.push_back(static_cast<std::uint8_t>(0x50 + x86_reg->group_code()));
        return true;
    }
    bool encode_pop(const RegisterFile &registers,
                    const std::vector<Operand> &operands,
                    std::vector<std::uint8_t> &bytes)
    {
        if (operands.size() != 1)
        {
            return false;
        }

        const X86RegisterFile *x86_regs =
            dynamic_cast<const X86RegisterFile *>(&registers);
        if (!x86_regs)
        {
            return false;
        }

        const auto *reg = std::get_if<RegisterOperand>(&operands.front());
        if (!reg)
        {
            return false;
        }

        const auto *x86_reg = dynamic_cast<const X86Register *>(
            x86_regs->getRegisterByName(reg->name));
        if (!x86_reg || x86_reg->getWidth() != stack_register_width(selected_mode))
        {
            return false;
        }

        bytes.push_back(static_cast<std::uint8_t>(0x58 + x86_reg->group_code()));
        return true;
    }
    bool encode_pushad(const RegisterFile &,
                       const std::vector<Operand> &operands,
                       std::vector<std::uint8_t> &bytes)
    {
        if (selected_mode != X86Mode::Bits32 || !operands.empty())
        {
            return false;
        }

        bytes.push_back(0x60);
        return true;
    }
    bool encode_popad(const RegisterFile &,
                      const std::vector<Operand> &operands,
                      std::vector<std::uint8_t> &bytes)
    {
        if (selected_mode != X86Mode::Bits32 || !operands.empty())
        {
            return false;
        }

        bytes.push_back(0x61);
        return true;
    }
    //---- ret/iret Instructions ----
    bool encode_ret(const RegisterFile &,
                    const std::vector<Operand> &operands,
                    std::vector<std::uint8_t> &bytes)
    {
        if (selected_mode != X86Mode::Bits32 || !operands.empty())
        {
            return false;
        }

        bytes.push_back(0xC3);
        return true;
    }

    bool encode_iret(const RegisterFile &,
                     const std::vector<Operand> &operands,
                     std::vector<std::uint8_t> &bytes)
    {
        if (selected_mode != X86Mode::Bits32 || !operands.empty())
        {
            return false;
        }

        bytes.push_back(0xCF);
        return true;
    }
    bool encode_int3(const RegisterFile &,
                     const std::vector<Operand> &operands,
                     std::vector<std::uint8_t> &bytes)
    {
        if (!operands.empty())
        {
            return false;
        }

        bytes.push_back(0xCC);
        return true;
    }
    bool encode_ud2(const RegisterFile &,
                    const std::vector<Operand> &operands,
                    std::vector<std::uint8_t> &bytes)
    {
        if (!operands.empty())
        {
            return false;
        }

        bytes.push_back(0x0F);
        bytes.push_back(0x0B);
        return true;
    }
    struct InstructionEncoding
    {
        std::string_view mnemonic;
        bool (X86Encoder::*encode)(const RegisterFile &, const std::vector<Operand> &,
                                   std::vector<std::uint8_t> &);
    };

    static constexpr InstructionEncoding instructions_[] = {
        {"mov", &X86Encoder::encode_mov},
        {"add", &X86Encoder::encode_add_reg8_imm8},
        {"hlt", &X86Encoder::encode_hlt},
        {"nop", &X86Encoder::encode_nop},
        {"jmp", &X86Encoder::encode_short_jump},
        {"jmp near", &X86Encoder::encode_near_jump},
        {"jmp far", &X86Encoder::encode_far_jump},
        {"int", &X86Encoder::encode_interrupt},
        {"cli", &X86Encoder::encode_cli},
        {"sti", &X86Encoder::encode_sti},
        {"lgdt", &X86Encoder::encode_lgdt},
        {"lidt", &X86Encoder::encode_lidt},
        {"smsw", &X86Encoder::encode_smsw},
        {"lmsw", &X86Encoder::encode_lmsw},
        {"or", &X86Encoder::encode_or},
        {"out", &X86Encoder::encode_out_imm8_al},
        {"pushad", &X86Encoder::encode_pushad},
        {"popad", &X86Encoder::encode_popad},
        {"ret", &X86Encoder::encode_ret},
        {"iret", &X86Encoder::encode_iret},
        {"int3", &X86Encoder::encode_int3},
        {"ud2", &X86Encoder::encode_ud2},
        {"push", &X86Encoder::encode_push},
        {"pop", &X86Encoder::encode_pop},
        {"rdmsr", &X86Encoder::encode_rdmsr},
        {"wrmsr", &X86Encoder::encode_wrmsr}};
};
class X86Cpu : public Cpu
{
public:
    explicit X86Cpu(X86Mode mode = X86Mode::Bits16)
        : Cpu("x86", std::make_unique<X86RegisterFile>(), Endianness::Little,
              std::make_unique<X86Encoder>(mode)),
          selected_mode(mode)
    {
    }

    void reset() override {}
    bool configure(std::string_view config) override
    {
        if (config == "code16")
        {
            set_mode(X86Mode::Bits16);
            return true;
        }
        if (config == "code32")
        {
            set_mode(X86Mode::Bits32);
            return true;
        }
        if (config == "code64")
        {
            set_mode(X86Mode::Bits64);
            return true;
        }
        return false;
    }

    std::string_view configuration() const override
    {
        switch (selected_mode)
        {
        case X86Mode::Bits16:
            return "code16";
        case X86Mode::Bits32:
            return "code32";
        case X86Mode::Bits64:
            return "code64";
        }
        return {};
    }

    Decoder *decoder() override
    {
        if (!Cpu::decoder())
        {
            set_decoder(std::make_unique<X86Decoder>(selected_mode));
        }
        return Cpu::decoder();
    }
    void set_mode(X86Mode mode)
    {
        selected_mode = mode;
        static_cast<X86Encoder *>(encoder())->set_mode(mode);

        if (auto *x86_decoder = dynamic_cast<X86Decoder *>(Cpu::decoder()))
        {
            x86_decoder->set_mode(mode);
        }
    }

private:
    X86Mode selected_mode;
};
VERTEX_REGISTER_CPU(X86Cpu)
