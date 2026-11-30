# OSASM quick start

OSASM is the flagship Vertex assembler. It reads a KASM source file and produces a raw binary. Use that binary in a project or tool that controls how the bytes are loaded.

## Create a source file

Save the following as `hello.asm` in the folder where you plan to run OSASM.

```asm
code16
start:
    mov al, 42
    nop
```

## Assemble it

On Windows, run this in PowerShell.

```powershell
.\osasm.exe -i hello.asm -o hello.bin .\x86_cpu.dll
```

On Linux or macOS, run this in your terminal.

```sh
./osasm -i hello.asm -o hello.bin ./x86_cpu.so
```

The command reads `hello.asm`, uses the x86 plugin, and creates `hello.bin` in the current folder.

## Check the result

Open `hello.bin` in a hex viewer. On Windows you can run `Format-Hex -Path hello.bin`. On Linux or macOS you can run `od -An -tx1 -v hello.bin`.

You should see three bytes, `B0 2A 90`. That confirms your first source file assembled successfully.
