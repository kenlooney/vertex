# Write KASM source files

KASM is the assembly language OSASM reads. Use lowercase instruction names, directives, and register names. Write one instruction or directive per line. A semicolon starts a comment.

## Name a place in your program

Write a label followed by a colon. Use the same spelling and capitalization when you refer to it. For example, `jmp done` jumps to the line marked `done:`.

```asm
code16
    jmp done
    db 0xAA
done:
    nop
```

## Add data

Use `db` for bytes, `dw` for two-byte values, `dd` for four-byte values, and `dq` for eight-byte values. Separate multiple values with commas. For example, `db 1, 2, 3` adds three bytes. Use `repeat 4 db 0` to add four zero bytes.

You can write values in decimal or use a prefix such as `0x` for hexadecimal. Instruction values, repeat counts, and repeated values can use arithmetic.

In a `repeat` value, `$` is the byte offset where the next entry will be written. For example, `repeat 3 db ($ + 1)` at the start of a file writes `01 02 03`.

## Use another source file

Write `include "lib/startup.inc"` to assemble that file's contents at the include line. OSASM looks for a relative path beside the main source file. Keep included files one level deep.
