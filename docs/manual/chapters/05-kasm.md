# KASM language reference

## Statements, labels, and comments

Write one instruction or directive per line, with an optional label such as `loop_start: nop`. A label can also stand alone. Start it with a letter and continue with letters, digits, or underscores. Labels are case-sensitive and record the current byte offset. Jumps accept forward and backward references. Use lowercase for directives, mnemonics, and registers.

Separate operands with commas. A semicolon or `//` starts a line comment. Use `/* ... */` for a block comment. The lexer accepts LF, CRLF, and CR line endings.

## Integer literals and expressions

Binary uses `0b1010` or `1010b`. Octal uses `0o17`, `17o`, or `17q`. Decimal uses `42`, `0d42`, or `42d`. Hexadecimal uses `0xA5` or `0A5h`. Use `0Ah` or `0xA` for a hexadecimal immediate when `ah` could name a register.

Instruction immediates and repeat counts accept unsigned arithmetic. `*`, `/`, and `%` bind more tightly than `+` and `-`. Equal-precedence operators associate left to right. Parentheses group expressions. Evaluation checks overflow, underflow, and zero divisors. Each instruction or directive applies its own width limits.

## Directives and includes

- `db`, `dw`, `dd`, and `dq` emit unsigned 1-, 2-, 4-, and 8-byte values respectively. Each comma-separated value is one integer literal. Multi-byte data follows the CPU's byte order. The x86 plugin uses little endian.
- `repeat <count> <data-directive> <literal>` repeats one data value. A count of zero emits nothing. In the count, `$` is the current output offset and `$$` is the section start, which is zero for raw output.
- `format raw` selects raw output and emits no bytes. `code16`, `code32`, and `code64` set the x86 encoding mode for subsequent instructions and take no operands.
- `include "lib/startup.inc"` inserts another file's statements at that point. Use single or double quotes. Relative paths are resolved from the main source file's directory. One level of inclusion is supported.

```asm
db 0xAA
repeat 4 - ($ - $$) db 0
dw 0x1234
```

The example produces `AA 00 00 00 34 12` with x86. The `dw` starts at offset 4. If the current output already exceeds the target of the padding expression, the subtraction underflows and assembly fails.
