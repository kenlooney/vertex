# Documentation

- Use `README.md` for technical information about the repository and for developer guidance, including architecture, building from source, testing, and plugin development.
- Use `Vertex-OSASM-User-Manual.pdf` for end users. Explain what Vertex is, how to use it, what it currently supports, and how to get started with OSASM, its flagship assembler. Use practical examples and keep implementation details in the developer documentation.
- When a change affects what users can do or how they use Vertex or OSASM, update the relevant chapters under `docs/manual/chapters/` in the same change. This includes changes to supported features, setup, commands, syntax, and examples. Keep the manual's displayed version current when the project version changes.
- After updating the chapters or the project version, regenerate the PDF with `python docs/manual/build.py`. The generator's dependencies are listed in `docs/manual/requirements.txt`. Verify the generated PDF and any changed examples, and include the updated PDF with the source changes.

## Working with Kenneth

- Kenneth is learning by adapting the tutorial *Building an Assembler, One Step at a Time* to Vertex and OSASM. The tutorial is served locally at `http://127.0.0.1:3000/`. Read the current chapter and check the repository before suggesting edits. The tutorial's syntax, architecture, and feature scope can differ from OSASM's.
- When Kenneth is working through a chapter, teach in baby steps. Give one small edit at a time and point to the exact file or helper. When he asks “like this?” or “done?”, inspect his saved edits, explain what works, and identify the next small step. Implement a step when he asks you to do it. He also asks agents to write tests, update docs, and prepare version bumps once a feature works.
- Build on the plugin's existing register file, shared helpers, and encoder and decoder entry points. Keep related handlers together in `targets/cpus/x86/x86_cpu.cpp`. Check the x86 rules for `code16`, `code32`, and `code64` up front so the implementation can cover the applicable modes in one pass.
- For a new instruction test, put a runnable source in `examples/` and have verbose CTest output show the produced bytes and decoded text. Check exact bytes, round trips, and relevant failure cases. On Windows use `cmake --build build/windows-debug --config Debug` and `ctest --test-dir build/windows-debug -C Debug --output-on-failure`. Use `-V -R '<test name>'` for a focused byte check.

## Tutorial checkpoint

- Chapter 76 added two protected-mode exception examples that share boot and handler includes. The QEMU tests check logs `55 06 45` for invalid opcode and `47 0D 45` for general protection. `examples/os32.asm` demonstrates the software-interrupt path.
- Chapter 77 added `mov` to and from `cr0`, `cr2`, and `cr3`. The codec uses 32-bit general registers in `code16` and `code32`, and 64-bit general registers in `code64`. See `examples/control_registers.asm` and `osasm_x86_control_moves_test`.
- Chapter 78 is complete at Vertex `0.36.0`. The codec handles `or eax, imm32` in all three modes, `or rax, imm32` with sign extension in `code64`, and the existing short-immediate `or ax` form in `code16`. See `examples/or_immediate.asm` and `osasm_x86_or_immediate_test`. The Windows Debug suite passed all 35 tests with QEMU available.
- Resume at [Chapter 79, Activate 32-bit Paging](http://127.0.0.1:3000/chapter_79.html#79-activate-32-bit-paging). Chapters 77 and 78 supply the control-register moves and the OR mask used by the paging example. Read the chapter and check the current boot examples with Kenneth before editing. Update this checkpoint when a chapter is complete.
