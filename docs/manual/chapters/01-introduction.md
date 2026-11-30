# What is Vertex?

Vertex is a framework for building assemblers and compilers. Tools built with Vertex can support different source languages and processors. OSASM is the first tool built with Vertex and its flagship assembler.

## How to use Vertex

Start with OSASM to turn KASM source into a binary. Choose the CPU plugin for the processor you want to target. This manual uses the x86 plugin in its examples.

If you want to create a tool or add support for a different processor, the project README is the starting point for working with the framework source.

## What Vertex supports today

- Assembler tools that can work with different source languages and CPU plugins.
- OSASM, a command-line assembler for KASM with support for x86 through a CPU plugin.
- Raw binary output for projects that use machine instructions or byte data directly.
- Optional debug maps that show where the output and labels came from in your source.

Begin with Get Vertex, then follow the OSASM quick start to assemble your first file.
