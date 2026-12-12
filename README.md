# Vertex

**A C++ framework for building extensible assemblers and compilers.**

Vertex is an experimental framework with interchangeable CPU, language, and
grammar components. Its assembler, **kasm**, translates KASM (Ken's Assembly
Language) to raw binary using a runtime-loaded CPU plugin. The x86 plugin can
encode and decode short and near jumps in 16-, 32-, and 64-bit modes. It also
supports immediate far jumps in 16- and 32-bit modes and software interrupts in all
three modes.

Vertex provides the infrastructure for building assemblers, compilers, languages, grammars, and CPU plugins. Execution and emulation are outside the scope of the framework. Users targeting custom CPUs are responsible for providing their own testing, emulation, simulation, or hardware environment.

## What's Next
Loading a 32-bit kernel from the boot disk

## What exists today

- Runtime-loaded CPU, language, and grammar plugin interfaces.
- A CPU-owned register file, default data byte order, and optional encoding and
  decoding capabilities.
- A `kasmlang` lexer, parser, and semantic analyzer for labels, instructions,
  directives, and comma-delimited operands. The lexer handles traditional and
  C-style comments and LF, CRLF, and CR line endings.
- Width-checked binary, octal, decimal, and hexadecimal integer literals with
  modern prefixes and legacy suffixes. An overflow-checked expression evaluator
  supports `+`, `-`, `*`, `/`, `%`, precedence, and parentheses.
- Endian-aware `db`, `dw`, `dd`, and `dq` output, expression-based `repeat`,
  padding to an output position, and optional `format` metadata.
- Quoted `include` directives that insert statements from another source file.
- Operand-free `code16`, `code32`, and `code64` directives for x86 mode changes
  within a source file.
- Symbol lookup for forward and backward jumps.
- Raw binary output through the `kasm` CLI, with validation before the output
  file is opened.
- CTest coverage for plugin loading, KASM parsing and semantics, raw output,
  x86 encoding, and decoding round trips.

## Byte collection and endianness

The byte collection pipeline is:

```text
source -> KASM lexing and parsing -> include expansion -> semantic checks -> data and instruction bytes -> raw binary file
```

Each comma-delimited `db` operand contributes one byte. For example,
[`examples/directives.asm`](examples/directives.asm):

```asm
db 0x5
db 0xFF, 42
db 0x1, 0x2, 0x3, 0x4, 0x5
```

produces these eight byte values:

```text
5, 255, 42, 1, 2, 3, 4, 5
```

The collector accepts `db`, `dw`, `dd`, and `dq` for unsigned 1-, 2-, 4-, and
8-byte values. Each data value is a single integer literal within its
directive's unsigned range. The optional `format` metadata emits zero bytes.

With the x86 plugin, `mov` and `add` accept `al`, `cl`, `dl`, `bl`, `ah`, `ch`,
`dh`, or `bh` and an immediate expression in the range `0`–`255`. Both `hlt`
and `nop` take zero operands. For example, `mov al, 6 * 7`, `add al, 5`, and
`hlt` emit `B0 2A 80 C0 05 F4` in source order. Data directives can appear
between instructions. A bare operand such as `ah` names the register if the
CPU defines it. Spell a hexadecimal immediate such as `0Ah` or `0xA` to avoid
that ambiguity.

`mov` also accepts a wider register and immediate. The bytes after the opcode
are written least significant byte first.

| KASM mode | Destination registers | Opcode | Immediate range |
| --- | --- | --- | --- |
| `code16` | `ax`, `cx`, `dx`, `bx`, `sp`, `bp`, `si`, `di` | `B8`–`BF` | `0`–`0xFFFF` in two bytes |
| `code32`, `code64` | `eax`, `ecx`, `edx`, `ebx`, `esp`, `ebp`, `esi`, `edi` | `B8`–`BF` | `0`–`0xFFFFFFFF` in four bytes |
| `code64` | `rax`, `rcx`, `rdx`, `rbx`, `rsp`, `rbp`, `rsi`, `rdi` | `48` + `B8`–`BF` | `0`–`0xFFFFFFFFFFFFFFFF` in eight bytes |

`mov bx, 0x1234` emits `BB 34 12` in `code16`. In `code32` or `code64`,
`mov ebx, 0x12345678` emits `BB 78 56 34 12`. In `code64`,
`mov rax, 0x1122334455667788` emits `48 B8 88 77 66 55 44 33 22 11`.
The decoder uses the active mode and the REX.W prefix (`48`) to choose the
register and immediate width.

KASM passes register names, evaluated immediates, resolved displacements, or
far addresses to the CPU encoder. The x86 encoder looks up the instruction
form in its table and calls a helper that writes the bytes.

### x86 software interrupts

`int` takes one immediate expression in the range `0`–`255` in `code16`,
`code32`, and `code64`. The encoder emits `CD` followed by the interrupt
number; for example, `int 0x80` emits `CD 80`. The decoder reads both bytes
and renders the interrupt number in decimal, such as `int 128`. An incomplete
`CD` instruction is rejected without advancing the decoder.

In all three modes, `int3` takes no operands and emits the single-byte
breakpoint opcode `CC`. Use `int 3` for the two-byte form `CD 03`. Both use
vector 3 in the protected-mode boot example.

`KasmAssembler::assemble` writes the collected bytes to the specified output file
in binary mode, replacing any existing contents. Validation and collection finish
before the file is opened. File open, write, or close failures are reported as
errors; the CLI exits with code 0 only after successful assembly and plugin cleanup.
The byte vector is not returned in the assemble result. A failure during writing
may leave a partial file; output replacement is not atomic.

CPU plugins specify their default data byte order through the `Cpu` constructor
and expose it through `endianness()`. The x86 plugin declares `Endianness::Little`.
The collector uses this setting for multi-byte data emission.
Endianness does not change `db` output: operands always stay in source order.
`dw`, `dd`, and `dq` serialize each value in the selected CPU's data byte order.

### x86 register-to-register moves

`mov destination, source` accepts two general-purpose registers of the same
width. The following examples use the register-only form of opcode `89`.

| KASM mode | Example | Encoded bytes |
| --- | --- | --- |
| `code16` | `mov ax, bx` | `89 D8` |
| `code32`, `code64` | `mov eax, ebx` | `89 D8` |
| `code64` | `mov rax, rbx` | `48 89 D8` |

The ModR/M byte uses `mod=11` for register operands. Its `reg` field holds
the source register code, and its `r/m` field holds the destination code.
The decoder uses the mode and REX.W prefix to look up both names. This form
supports the eight registers listed above for each width.

### x86 segment-register moves

In `code16` and `code32`, KASM supports register-only moves between a 16-bit
general register and `es`, `cs`, `ss`, or `ds`. MOV can read `cs`. Loading
`cs` is rejected.

| Instruction | `code16` | `code32` |
| --- | --- | --- |
| `mov ds, ax` | `8E D8` | `8E D8` |
| `mov ax, cs` | `8C C8` | `66 8C C8` |

The ModR/M `reg` field selects the segment register, and `r/m` selects the
general register. The `66` prefix selects a 16-bit destination for a segment
read in `code32`. The decoder follows the same supported forms as the encoder.

See [the 16-bit example](examples/segment_registers_16.asm) and
[the 32-bit example](examples/segment_registers_32.asm). Run
`ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_segment_registers_'`
to see their bytes and decoded instructions.

### x86 control-register moves

KASM encodes and decodes `mov` in both directions between `cr0`, `cr2`,
`cr3`, or `cr4` and one of the eight legacy general-purpose registers. Use a
32-bit general register in `code16` or `code32` and a 64-bit one in `code64`.

| KASM mode | Read | Write |
| --- | --- | --- |
| `code16`, `code32` | `mov eax, cr0` → `0F 20 C0` | `mov cr3, eax` → `0F 22 D8` |
| `code64` | `mov rax, cr0` → `0F 20 C0` | `mov cr3, rax` → `0F 22 D8` |

The encoder emits the unprefixed three-byte form in all three modes.
ModR/M uses `mod=11`, with the control register in `reg` and the general
register in `r/m`. The decoder uses the active mode to select the general
register width and the opcode to order the operands.

See [control_registers.asm](examples/control_registers.asm). Run
`ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_x86_control_moves_test$'`
to see both directions in all three modes. The test checks exact bytes,
decoded text, and rejection of invalid operands and byte sequences.

`rdmsr` (`0F 32`) and `wrmsr` (`0F 30`) take no explicit operands in any
x86 mode. Both use `ecx` to select the model-specific register and
`edx:eax` to carry its value.

### x86 OR with an immediate

KASM encodes and decodes the accumulator forms of `or` shown below. The
four-byte immediate after `0D` is little-endian. For `rax`, the requested
64-bit mask must equal the sign extension of its low 32 bits.

| KASM mode | Instruction | Encoded bytes |
| --- | --- | --- |
| `code16` | `or ax, 1` | `83 C8 01` |
| `code16` | `or eax, 0x80000000` | `66 0D 00 00 00 80` |
| `code32`, `code64` | `or eax, 0x80000000` | `0D 00 00 00 80` |
| `code64` | `or rax, 0xFFFFFFFF80000000` | `48 0D 00 00 00 80` |

The `code16` short-immediate `ax` form accepts values from `0` to `127`.
The decoder prints the full mask as an unsigned decimal value so the text
can be reassembled, including sign-extended `rax` masks. See
[or_immediate.asm](examples/or_immediate.asm) and run
`ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_x86_or_immediate_test$'`
to see the bytes and decoded text.

### x86 memory loads

The assembler accepts bracketed x86 memory loads. Use `mov register, [base]`
in any supported mode, `[base+number]` or `[base-number]` in `code32`, and
`[base+index*scale]` in `code32` or `code64` with supported registers.
The KASM frontend builds a `MemoryOperand`, and the x86 encoder validates
the mode and registers and emits opcode `8B` with its addressing bytes.

| CPU mode | Destination width | Address bases | Example decoded text | Encoded bytes |
| --- | --- | --- | --- | --- |
| `code16` | 16-bit | `bx`, `si`, `di`, `bp` | `mov ax, [bp]` | `8B 46 00` |
| `code32` | 32-bit | `eax`, `ecx`, `edx`, `ebx`, `esp`, `ebp`, `esi`, `edi` | `mov eax, [esp]` | `8B 04 24` |
| `code64` | 32- or 64-bit | `rax`, `rcx`, `rdx`, `rbx`, `rsp`, `rbp`, `rsi`, `rdi` | `mov rax, [rbx]` | `48 8B 03` |

For example, with a CPU configured for `code16`, pass
`{RegisterOperand{"ax"}, MemoryOperand{"bx"}}` to its encoder with the
mnemonic `mov` to emit `8B 07`. The ModR/M `reg` field selects the
destination. Base-only `[bp]`, `[ebp]`, and `[rbp]` use a zero displacement
byte. Base-only `esp` and `rsp` addressing uses the SIB byte `24`. In `code64`,
REX.W (`48`) selects a 64-bit destination; an unprefixed load selects a
32-bit destination but still uses a 64-bit base.

The CPU API also supports a scaled index without a displacement in `code32`
and `code64`. Use `MemoryOperand{"ebx", "ecx", 4}` for `[ebx+ecx*4]` in
`code32`, or `MemoryOperand{"rbx", "rcx", 4}` for `[rbx+rcx*4]` in
`code64`. A load into `eax` encodes the first as `8B 04 8B`; a load into
`rax` encodes the second as `48 8B 04 8B`. The supported scales are 1, 2, 4,
and 8. Base and index registers must match the mode's default address width.
`esp` and `rsp` may be bases but not indexes; indexed `ebp` or `rbp` bases
are not supported. In `code64`, indexed loads currently require a 64-bit
destination and REX.W; indexed loads into 32-bit destinations are not
implemented.

In `code32`, an unindexed memory load can include a signed displacement.
For example, pass `{RegisterOperand{"eax"}, MemoryOperand{"ebp", {}, 1, 4660}}`
to encode `mov eax, [ebp+4660]` as `8B 85 34 12 00 00`. A nonzero
displacement from `-128` through `127` uses one byte. Other values in the
signed 32-bit range use four bytes in little-endian order. The `esp` SIB
byte comes before the displacement.

Nonzero displacements for indexed loads or other CPU modes, address-size
overrides, memory stores, and extended registers `r8`–`r15` remain outside
the supported forms. A rejected encode leaves the output unchanged, and an
unsupported or truncated decode leaves its offset and text unchanged.

Runnable sources for [16-bit](examples/memory_16.asm),
[32-bit](examples/memory_32.asm), and [64-bit](examples/memory_64.asm) modes
are in `examples/`. Run their assembly, disassembly, and diagnostic tests
with `ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_memory_'`
after building `kasm` and `kasm_x86_decode_test`.

### Repeating data and padding

`repeat <count> <data directive> <value>` emits a `db`, `dw`, `dd`, or `dq`
value for each repetition. Both the count and value can be arithmetic
expressions. The collector evaluates the count once and the value at each
entry's output position. A count of zero validates the value and emits zero
bytes. Each entry must fit the directive's width and uses the CPU's byte order.
For example, with the x86 plugin, `repeat 2 dw 0x1234` emits `34 12 34 12`.
At offset zero, `repeat 2 dd ($ + 3)` emits `03 00 00 00 07 00 00 00`.

In a `db` or `repeat` expression, `$` is the current assembly address and
`$$` is the origin. With the default origin of zero, `$` equals the output
byte offset. To pad to a section-relative position, subtract `($ - $$)`
from the desired offset.

```asm
db 0xAA
repeat 4 - ($ - $$) db 0
```

This emits `AA 00 00 00`. With `510` in place of `4`, the next statement would
start at byte `510`. If the output has already passed the target, the count
expression reports integer underflow and assembly fails before opening the
output file.

### Including another source file

`include "lib/startup.inc"` takes one filename in single or double quotes.
Relative paths resolve from the directory of the main source file. The
assembler inserts the included statements at the position of the directive
before semantic checks and byte collection. This version supports one level
of inclusion.

[`examples/include.asm`](examples/include.asm) emits `01 2A 02`. The middle
byte comes from `db 42` in [`examples/lib/startup.inc`](examples/lib/startup.inc).
The `kasm_include_test` assembles this example, checks the exact bytes, and
prints them in verbose mode.

```powershell
ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_include_test$'
```

#### Source locations and diagnostics

Labels, instructions, and directives retain their original filenames through
include expansion. Each label symbol records its output byte offset, defining
filename, and source span. The `kasm_include_filename_test` prints and verifies
the filename attached to an included directive.

Tokens and expression nodes carry zero-based, half-open source spans. For
errors with a source location, KASM reports a one-based line and column,
prints the source line, and marks the span with carets. A missing token uses a
zero-width span and still gets one caret. For example, an invalid `repeat`
count can produce:

```text
Error:output-test.asm:2:8: Division by zero in expression
repeat 1 / 0 db 0
       ^^^^^
```

Expression parsing and evaluation errors in `repeat` counts carry their
locations through the grammar. An out-of-range `db` operand also reports its
original file and marks the operand, including in an included file.

A duplicate-label diagnostic points to the second definition and names the
first definition's location. Either definition can come from an included
file. For example, a label indented by four spaces on line 2 of `main.asm`
can produce:

```text
Error:main.asm:2:5: Duplicate label: target (first defined at labels.inc:2:3)
    target:
    ^^^^^^^
```

Not all errors carry a source location yet. Statement parsing, instruction
errors, and deferred jump fixup errors still need location propagation.

### CSV debug maps

Pass `--debug-map=<path>` after the CPU plugin path to write a source map
alongside the assembled binary. For example, from the repository root:

```powershell
.\bin\Debug\kasm.exe -i examples/debug_map.asm -o build/windows-debug/debug-map.bin .\bin\Debug\x86_cpu.dll --debug-map=build/windows-debug/debug-map.csv
```

The CSV header is `kind,address,length,name,file,line,column`. Each address is
the origin plus its zero-based byte offset. Source lines and columns start at
one.

- A `bytes` row describes one instruction or data directive that emitted
  bytes. Its `name` field is empty. Jump fixups patch the bytes inside the
  recorded range.
- A `symbol` row names a label at its assembly address and gives its definition
  location with length zero. Multiple labels can share the same address.

The map uses the original source paths, including paths from included files.
CSV quoting keeps filenames containing commas in one field. Use a map path
distinct from the binary and source paths. `kasm` writes the binary first, so
a map write failure reports an error and leaves the assembled binary on disk.

The `kasm_debug_map_test` assembles [`examples/debug_map.asm`](examples/debug_map.asm)
with and without the map and verifies identical bytes. Verbose mode prints
the bytes and CSV.

```powershell
ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_debug_map_test$'
```

## x86 jumps and fixups

A label records the current output byte offset and emits zero bytes. It can
appear on its own line or before a statement.

| KASM syntax | x86 mode | Bytes | Target |
| --- | --- | --- | --- |
| `jmp label` | All three | `EB` + one byte | Signed displacement from the end of the jump, `-128` to `127` |
| `jmp near label` | 16-bit | `E9` + two bytes | Signed displacement from the end of the jump, `-32768` to `32767` |
| `jmp near label` | 32- and 64-bit | `E9` + four bytes | Signed displacement from the end of the jump, `-2147483648` to `2147483647` |
| `jmp far segment:offset` | 16-bit | `EA` + two offset bytes + two segment bytes | Explicit address with two unsigned 16-bit fields |
| `jmp far segment:offset` | 32-bit | `EA` + four offset bytes + two segment bytes | Explicit address with an unsigned 16-bit selector and unsigned 32-bit offset |

The x86 CPU passes its mode to both codecs. The plugin factory starts the CPU
in 16-bit mode. In KASM source, put `code16`, `code32`, or `code64` on its
own line to select the mode for subsequent instructions. These directives
take no operands and emit no bytes. Assembly restores the CPU's starting mode
when byte collection finishes, including after an assembly error.

[`examples/code_modes.asm`](examples/code_modes.asm) uses all three directives.
A near jump written before the first directive keeps its 16-bit encoding even
though its target appears under `code64`. For raw binary decoding, the caller
supplies the mode at each boundary because a mode directive emits no marker.

For a far jump, KASM passes a `FarOperand` to the encoder. The segment is a
16-bit number. The numeric offset or resolved label address must fit the
active mode's offset width. Each field is written low byte first. In
`code16`, `jmp far 0x1234:0x5678` emits `EA 78 56 34 12` and decodes as
`jmp far 4660:22136`. In `code32`, `jmp far 0x1234:0x89abcdef` emits
`EA EF CD AB 89 34 12` and decodes as `jmp far 4660:2309737967`.

Short and near jumps use the same label-fixup process.

1. `collect_jump()` selects the encoder key `jmp` or `jmp near` and passes
   `RelativeOperand{0}`. The x86 plugin emits the opcode and a zero displacement
   of the selected width. The collector saves the start offset, end offset,
   and selected key in a `Fixup` alongside the active CPU setting.
2. After collecting all statements, `resolve_jump_fixups()` looks up each
   target in the symbol table and computes `target.offset - fixup.next_offset`.
   The resolver calculates the magnitude before applying the sign so a backward
   jump cannot underflow the unsigned offsets.
3. The resolver reapplies the CPU setting recorded for that jump and passes the
   signed displacement to the same encoder helper. The helper checks the form's
   range, and the collector checks that the result is the same length as the
   placeholder before copying it into the buffer.
   Malformed jumps, duplicate or unknown labels, and out-of-range targets fail
   before `kasm` opens the output file.

The KASM collector owns the symbol table and fixup list for the current
assembly. The x86 encoder helper owns the opcode and displacement range.
[KASM collector](targets/languages/kasmlang/include/kasmlang/grammar.h) ·
[x86 encoder](targets/cpus/x86/x86_cpu.cpp)

| `Fixup` field | Meaning |
| --- | --- |
| `target` | Label name to look up after layout |
| `instruction_offset` | First byte of the placeholder and where to write the final encoding |
| `next_offset` | First byte after the instruction and the base for the displacement |
| `source_span` | Source range of the jump statement, available for diagnostics |
| `encoder_key` | Encoder table entry for the selected form. Defaults to `jmp` |

In 16-bit mode, this program emits `E9 01 00 90 EA 78 56 34 12 EB F5`.

```asm
start:
    jmp near handoff
    nop
handoff:
    jmp far 0x1234:0x5678
    jmp start
```

The near jump ends at byte `3` and targets byte `4`, so its displacement is
`+1`. The short jump ends at byte `11` and targets byte `0`, so its displacement
is `-11`, encoded as `F5`. The far jump carries its segment and offset in the
instruction, so it uses no label lookup or fixup.

### Short conditional branches

The x86 encoder and decoder support all 16 short conditional branch opcodes
`70`–`7F` in each mode. In opcode order they are `jo`, `jno`, `jc`, `jnc`,
`jz`, `jnz`, `jbe`, `ja`, `js`, `jns`, `jp`, `jnp`, `jl`, `jnl`, `jle`,
and `jnle`. Each takes a signed one-byte displacement from the end of the
instruction. For example, the encoder API accepts `jz` with
`RelativeOperand{-2}` and emits `74 FE`, which decodes as `jz relative -2`.

KASM accepts `jz label` and `jnz label`. The first pass emits a two-byte
placeholder and records the mnemonic as the encoder key. The second pass
measures the displacement from the end of the branch and uses that same key
to patch the bytes. Unknown targets and displacements outside `-128` to
`127` are reported at the label reference.

[examples/control_flow.asm](examples/control_flow.asm) demonstrates both
directions. Run `ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_control_flow_test$'`
to see the symbol offsets, produced bytes, and decoded instructions.

### Adding another jump form

- Use the same encoding form for the placeholder and the final jump. For a
  fixed-size relative form, save the encoder key in the fixup and let the
  encoder determine the length and check the displacement range.
  [Fixup definition](targets/vertex/include/vertex/common/fixup.h)
- If the assembler will choose between short and near jumps, allow for layout
  changes before patching. Growing a jump shifts later labels and fixups, so
  recompute offsets and displacements until the instruction sizes are settled.
- Extend the encoding test with exact forward and backward bytes, both
  displacement limits, and a case just beyond each limit. The existing test
  also checks that failed assembly preserves an earlier output file.
  [x86 encoding test](tests/kasm_x86_encoding_test.cmake)

## Project direction

The intended kasm frontend is:

```text
assembly source -> lexer -> parser -> AST -> IR -> CPU-specific output
```

CPU plugins will provide target-specific register and instruction information. The grammar and frontend will define the assembly language and translate it into an intermediate representation before handing off target-specific work.

The next parser milestone is attaching parsed expression trees to statement operand
groups. The current instruction path parses and evaluates immediate expressions
during byte collection.

### Output formats

Raw binary is the built-in output target: collected bytes are written directly
to a file, without executable headers or container metadata. No external format
plugin is needed.

The assembler defaults to `raw` when no format is specified and accepts
`format raw` in source. Unsupported formats are rejected before opening the
output file. Its options API also accepts a `format` setting; an empty setting
or a conflict with the source request is rejected. The CLI does not yet expose
a format argument.

A source file that uses `org` must declare `format raw` before `org`. The
`org` directive accepts one constant expression and must precede labels and
emitted bytes. It sets the assembly address of file byte zero without emitting
padding. Label offsets and fixup patch positions remain file-relative, so
jumps within the image keep the same displacement.

[examples/org.asm](examples/org.asm) produces `EB 01 00 03` and reports
`start` at `0x7C00` and `done` at `0x7C03` in the debug map.

An absolute label reference uses the origin plus the label's file offset.
KASM accepts a bare label as a `db`, `dw`, `dd`, or `dq` operand, as the
offset of a far jump in `code16` or `code32`, or inside brackets for `lgdt`
and `lidt` in either mode. Byte collection reserves space on the first pass.
It resolves data using the CPU's byte order and re-encodes instructions in
their original modes. Undefined or out-of-range addresses report the
reference location.

The x86 codec supports `cli`, `sti`, and `out imm8, al` in all three modes,
plus `smsw ax`, `lmsw ax`, and `or ax, imm8` with immediates `0` through
`127` in `code16`.

#### Boot the os32 example in QEMU

[examples/os32.asm](examples/os32.asm) uses these fixups in a 512-byte BIOS
boot sector that enters 32-bit protected mode, loads an IDT, and invokes
its vector 3 handler with `int 3`. After a Windows Debug build, run these
commands in PowerShell from the repository root.

```powershell
.\bin\Debug\kasm.exe -i examples/os32.asm -o build/windows-debug/os32.bin .\bin\Debug\x86_cpu.dll
qemu-system-i386 -drive "format=raw,file=build/windows-debug/os32.bin" `
  -display none -serial none -monitor none -debugcon stdio `
  -global isa-debugcon.iobase=0xe9 `
  -device "isa-debug-exit,iobase=0xf4,iosize=0x04" -no-reboot
```

QEMU prints `IR` in the terminal through the debug console on port `0xE9`.
The handler prints `I` between `pushad` and `popad`. The instruction sequence
after `int 3` prints `R` once `iret` returns control. The debug-exit device
on port `0xF4` closes QEMU with status `33`.

The `kasm_absolute_fixups_test` CTest checks all 512 bytes, including the
resolved descriptor addresses, vector 3 and vector 6 gates, and `55 AA` boot
signature.

[os32_invalid_opcode.asm](examples/os32_invalid_opcode.asm) and
[os32_general_protection.asm](examples/os32_general_protection.asm) share
their boot setup and common handler through includes in `examples/lib`.
The vector 6 stub pushes a zero error code and vector number before entering
the common handler. The vector 13 stub pushes the vector number over the
error code supplied by the CPU. The common handler reads the vector from
`[esp]`. With `-debugcon file:os32.log` in the QEMU command, the two images
produce `55 06 45` and `47 0D 45`, respectively, and exit with status `33`.
CTest checks the image layout for both examples and adds boot checks when
`qemu-system-i386` is available at CMake configure time.

[paging_boot32.asm](examples/paging_boot32.asm) is a separate 512-byte BIOS
boot sector that enables 32-bit paging. QEMU preloads the 8 KiB raw binary
assembled from [paging32.asm](examples/paging32.asm) at physical address
`0x1000`. The directory points to the page table at `0x2000`, which
identity-maps the first 4 MiB and keeps the boot code at `0x7C00` mapped.
The boot sector loads `CR3`, sets `CR0.PG`, then prints `PG` and exits QEMU
with status `33`. See “Try 32-bit paging” in the
[user manual](Vertex-KASM-User-Manual.pdf) for the commands.

[paging_boot64.asm](examples/paging_boot64.asm) enters 64-bit mode from a
512-byte BIOS boot sector. QEMU loads the 12 KiB binary from
[paging64.asm](examples/paging64.asm) at `0x1000`. The boot sector enables
`CR4.PAE`, loads the PML4 address into `CR3`, sets `EFER.LME` and
`CR0.PG`, then jumps to the 64-bit code selector `0x18`. The 64-bit
entry fills the VGA text screen with blue before writing `PG` to the
debug port. See “Boot into 64-bit mode” in the
[user manual](Vertex-KASM-User-Manual.pdf) for the interactive run.

The image test checks the boot signature, transition bytes, VGA fill, and
page-table entries. If CMake finds `qemu-system-x86_64`, the boot test also
checks the `PG` marker and exit status `33` using QEMU's debug-exit device.

```powershell
ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_paging_boot64(_qemu)?_test$'
```

The x86 plugin encodes and decodes register `push` and `pop` for the eight
legacy general-purpose registers at the active mode's stack operand width
(16, 32, or 64 bits). It also supports `push` immediates from 0 to 127.

An output-format plugin system is a longer-term design goal, separate from CPU
and grammar plugins:

```text
source -> grammar -> validation -> encoding -> output-format plugin -> file
```

The grammar will expose an optional source format request. The assembler will
resolve source, command-line, and default selection, then hand the prepared output
to the selected format plugin for final layout and serialization. The plugin
will report success or an error; overall assembly will succeed only after output
is written successfully. Raw binary is the intended default when no format is
requested.

Raw binary needs only the emitted bytes. Future structured formats such as ELF
and PE will also need sections, symbols, relocations, entry-point information,
and target metadata. Their shared output model will be developed when those
formats are introduced; format-specific loading and writing will not live in KASM.

The `format testformat` collector test exercises only a placeholder directive and
debug message; the assembler rejects that name for actual file output. No
output-format plugins or structured-format writers exist yet.

## Build and test

You’ll need CMake 3.24 or newer and a C++17 compiler.

Configure, build, and run the test suite with a single-configuration generator.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

For a multi-configuration generator such as Visual Studio, use the same
configuration for the build and the tests.

```powershell
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

The semantic test loads [`examples/directives.asm`](examples/directives.asm), then
verifies directive recognition, comma-delimited operand grouping, and byte-range
validation. The statement test separately covers labels and instructions, while the
expression tests cover AST construction, evaluation, precedence, grouping, mixed
numeric bases, and arithmetic error cases.

The `kasm_bytes_test` checks exact byte vectors for `db`, `dw`, `dd`, and `dq`
in little- and big-endian order, including zero and maximum `dd`/`dq` values.
It also covers `repeat` for all four widths, zero repeats, arithmetic counts,
and rejection of malformed directives without modifying the caller's output
vector.

A placeholder `format testformat` fixture checks the format debug message and
verifies that the directive adds no bytes in either endian mode. This does not
implement or validate a real output-file format.

The `kasm_output_test` verifies exact raw file contents, default and explicit
raw selection, output truncation, unsupported/conflicting formats, invalid input,
and output-open failures. It also checks diagnostic source lines and carets for
invalid `repeat` expressions, including a missing operand. Error diagnostics
from these deliberate failure cases are expected in a passing test run. The
test creates its output in a temporary directory and removes that directory
during cleanup; it does not leave a binary file to inspect. To see the
diagnostics, run:

```powershell
ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_output_test$'
```

The `kasm_x86_encoding_test` checks the short and near jump encodings at both
displacement limits, among other x86 instruction and failure cases. The
far-jump example above gives the expected bytes for an explicit address.

The `kasm_x86_mode_test` assembles [`examples/x86_modes.asm`](examples/x86_modes.asm)
in all three modes and prints the emitted bytes. It checks forward and backward
fixups, near-jump round trips and signed limits, truncated input, and the
immediate far-jump restriction. It also round-trips all eight `B8`–`BF`
`mov` opcodes in each mode and checks the offset of a following instruction.
Interrupt tests cover assembly and round trips for `0`, `128`, and `255`,
invalid operands, and truncated input in each mode.
It also tests API-level memory loads in all three modes, including the
special base encodings, REX.W, nonzero decode offsets, and rejection without
changing encoder or decoder output. Scaled-index tests cover all four scales
in 32-bit mode, 64-bit round trips, and invalid addresses.

```powershell
cmake --build build/windows-debug --config Debug --target kasm_x86_mode_test
ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_x86_mode_test$'
```

The `kasm_code_modes_test` assembles [`examples/code_modes.asm`](examples/code_modes.asm)
with the CLI and prints the bytes. The companion test checks diagnostics for
extra mode-directive operands, out-of-range far addresses, and immediate
far jumps in `code64`.

```powershell
ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_code_modes(_errors)?_test$'
```

### x86 decoding round trip

The `kasm_x86_decode_test` assembles [examples/decode.asm](examples/decode.asm)
and verifies the raw bytes `B0 01 B1 02 90 E9 01 00 90 EB FA E9 F7 FF`. The
loaded x86 plugin decodes them to this text.

```text
mov al, 1
mov cl, 2
nop
jmp near relative 1
nop
jmp relative -6
jmp near relative -9
```

To build the test and see its output on Windows, use the `windows-debug` build
directory after configuring the project.

```powershell
cmake --build build/windows-debug --config Debug --target kasm_x86_decode_test
ctest --test-dir build/windows-debug -C Debug -V -R '^kasm_x86_decode_test$'
```

The x86 decoder recognizes `90` (`nop`), `B0`–`B7` (byte-register immediate
`mov`), `B8`–`BF` (wider register-immediate `mov`), and `89` (register-to-register
`mov`), and the supported memory-load forms of `8B` described above. It also
recognizes `CC` as `int3` and `CD` followed by an interrupt number as `int`.
The `48` prefix selects the
64-bit forms of `B8`–`BF`, `89`, and `8B`.
Jump opcodes include `70`–`7F` (short conditional branches), `EB` (short jump),
`E9` (mode-dependent near jump), and `EA` (far jump in 16- and 32-bit modes).
Relative jumps print a signed displacement. Far jumps print `segment:offset` in
decimal. Each successful call writes one instruction and advances the byte
offset. Unknown opcodes, truncated instructions, and end of input return
`false` and preserve the offset and text. Disassembly is currently available
through the decoder API and the round-trip test.

### Debugging in VS Code on Windows

The checked-in [launch configuration](.vscode/launch.json) uses the Microsoft C++
debugger. With the C/C++ and CMake Tools extensions installed, select the
`windows-debug` configure and build presets, then build `kasm` and `x86_cpu`.
In Run and Debug, select **Debug kasm (directives)** and click the green arrow
or press F5.

The configuration supplies the directive fixture, output path, and CPU-plugin
path. A breakpoint at the final return in `KasmAssembler::assemble` lets you
inspect the collected `output` vector. Rebuild after code changes before starting
another debug session.

### Inspecting raw output in VS Code

Let **Debug kasm (directives)** run to completion. It writes
[`bin/Debug/output.bin`](bin/Debug/output.bin), which remains available after the
debug session. In the Explorer, right-click the file and choose **Open With...**
then **Hex Editor** (install the Microsoft Hex Editor extension if needed).

For [`examples/directives.asm`](examples/directives.asm), the file contains exactly
these eight bytes, with no headers:

```text
05 FF 2A 01 02 03 04 05
```

Running the same configuration again replaces the file's contents.

## Automated releases

Pushes to `dev` publish prereleases named `vertex-dev-v<version>`. Pushes or merges to
`main` publish stable releases named `vertex-v<version>`. Both names use the version
declared by `project(... VERSION ...)` in [`CMakeLists.txt`](CMakeLists.txt).
The workflow builds the user manual from its chapter sources using that same
version and includes the generated PDF and the matching x86 CPU plugin in every release archive.

The release workflow runs on GitHub's standard Ubuntu, Windows, and macOS runners.
It produces packages for:

- Windows x86_64 and ARM64
- Linux x86_64 and ARM64
- macOS x86_64 and ARM64

ARM jobs are cross-compiled; no paid larger or architecture-specific runners are
used. Dev snapshots for the same CMake version are replaced with the latest push.
Stable versions are immutable, so bump the CMake project version before merging a
new stable release.

Retention keeps the newest four dev prereleases and four stable releases. Their
eight release tags are retained along with up to twelve older
`vertex-dev-v*`/`vertex-v*` tags, for a maximum of twenty managed tags. Unrelated
repository tags are not modified.

## Runtime plugins

CPU, language, and grammar plugins are shared libraries. Each kind has a base
class, a registration macro, and a loader.

| Kind | Base class | Registration macro | Loader | ABI |
| --- | --- | --- | --- | ---: |
| CPU | `Cpu` | `VERTEX_REGISTER_CPU` | `CpuLoader` | 12 |
| Language | `Language` | `VERTEX_REGISTER_LANGUAGE` | `LanguageLoader` | 1 |
| Grammar | `Grammar` | `VERTEX_REGISTER_GRAMMAR` | `GrammarLoader` | 10 |

For example, a CPU plugin implements its register file, declares its default data
endianness, and implements `reset()`:

```cpp
#include <memory>
#include "vertex/common/registers.h"
#include "vertex/plugins/cpuplugin.h"

class MyRegisterFile : public RegisterFile {
public:
    MyRegisterFile() {
        addRegister(std::make_unique<Register>("a"));
    }
};

class MyCpu : public Cpu {
public:
    MyCpu()
        : Cpu("mycpu", std::make_unique<MyRegisterFile>(), Endianness::Little, nullptr) {}

    void reset() override {}
};

VERTEX_REGISTER_CPU(MyCpu)
```

Build a plugin with `vertex_add_plugin(<target> <sources...>)`. The example CPU plugin is in [`targets/cpus`](targets/cpus).

The `kasm` executable accepts input, output, and CPU-plugin paths:

```sh
kasm -i <input-file> -o <output-file> <cpu-plugin> [--debug-map=<path>]
```

Plugins exchange C++ objects with Vertex, so build them with a compatible compiler and runtime. Keep plugin-created objects alive only while their plugin is loaded. Bump a plugin kind's ABI version whenever its base class or plugin interface changes.

`Cpu::decoder()` returns the CPU's optional decoder. The x86 plugin creates its
decoder on first access. Call `Decoder::decode()` with the CPU's register file,
the input bytes, a byte offset, and a string for the decoded instruction.

CPU ABI **8** adds the optional `Cpu::configure()` and `Cpu::configuration()`
hooks. The CPU plugin interprets the setting and reports its current setting
in a form that can be passed back to `configure()`.

CPU ABI **9** adds `MemoryOperand` to the shared `Operand` variant used by
the encoder interface. CPU ABI **10** extends it with an optional index and
scale. CPU ABI **11** adds `AbsoluteMemoryOperand` for absolute memory
addresses. CPU ABI **12** and grammar ABI **10** widen the shared
`FarOperand` offset to 32 bits. Rebuild CPU and grammar plugins against
the updated headers.

Grammar ABI **7** adds an optional `DebugMap *` output to the CPU-aware
`Grammar::collect_bytes()` overload. Grammar ABI **8** adds the origin to
`DebugMap`. The map returns file-relative byte ranges and label definitions
along with the origin after successful collection. Grammar ABI **9** tracks
source paths so KASM can check both outputs for conflicts. Grammar plugins
that read includes should register each path with `add_source_path()`.
Rebuild grammar plugins against the current headers. The loaders reject
plugins with mismatched ABI versions.

## Repository layout

```text
targets/
  vertex/       Core types, parser foundations, plugin interfaces, and loaders
  utils/        Shared numeric conversion and utility code
  kasm/         kasm command-line executable
  kasmcore/     kasm assembly orchestration and assembler integration
  cpus/         CPU plugins
  languages/    Language plugins and language frontends
    kasmlang/   KASM lexer, parser, AST, statements, semantics, and data byte collection
tests/          CTest-based tests
examples/       Sample assembly input
```
