# Introduction

Vertex is a C++ framework for building extensible assemblers and compilers. OSASM is its flagship assembler and the first assembler built with Vertex. OSASM was designed for operating system development, which is where the OS in its name comes from. KASM, Ken's Assembly Language, is the assembly language designated for Vertex and the source language that OSASM assembles.

## What OSASM produces

OSASM reads a KASM source file and writes a flat binary. The file contains emitted instructions and data in source order, with no executable headers. The optional CSV debug map records where bytes and labels came from. The supplied x86 CPU plugin supports selected instruction forms in 16-, 32-, and 64-bit modes.

Use the raw output in a development process that controls where and how bytes are loaded. The source can select the mode used to encode instructions. Processor setup and the memory layout of a boot or operating system image are the responsibility of the surrounding code and tools.

## How the pieces fit

OSASM loads a CPU plugin and creates a KASM grammar. The grammar tokenizes and parses source, expands includes, checks the statements, and collects data bytes. The CPU plugin supplies the register file, data byte order, and instruction encoder. During collection, the grammar records labels and resolves relative jumps once all output offsets are known.

```text
KASM source -> OSASM + KASM grammar + CPU plugin -> raw binary
                                               -> optional CSV map
```

Use the quick start to produce and inspect a small binary. The KASM and x86 chapters cover source syntax and valid operand combinations. The last chapter introduces the interfaces for C++ plugin authors.
