# OSASM quick start

## Assemble a file

Open a shell in the directory containing OSASM and the x86 plugin. Save this KASM program as `hello.asm` in the same directory:

```asm
code16
start:
    mov al, 6 * 7
    jmp done
    db 0xAA
done:
    nop
```

On Windows, run these PowerShell commands:

```powershell
.\osasm.exe -i hello.asm -o hello.bin .\x86_cpu.dll
Format-Hex -Path hello.bin
```

On Linux or macOS, run:

```sh
./osasm -i hello.asm -o hello.bin ./x86_cpu.so
od -An -tx1 -v hello.bin
```

## Check the bytes

```text
B0 2A EB 01 AA 90
```

`B0 2A` moves 42 into `al`. The short jump `EB 01` moves forward one byte from the end of the jump, over the data byte `AA`, to the `nop` at byte offset 5. Labels and `code16` emit zero bytes. Inspect `hello.bin` as data using the commands above.

To see the source locations for these bytes, append `--debug-map=hello.csv` after the CPU plugin path in the assembly command. The debug map chapter explains the CSV fields.
