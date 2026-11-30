# Documentation

- Use `README.md` for technical information about the repository and for developer guidance, including architecture, building from source, testing, and plugin development.
- Use `Vertex-OSASM-User-Manual.pdf` for end users. Explain what Vertex is, how to use it, what it currently supports, and how to get started with OSASM, its flagship assembler. Use practical examples and keep implementation details in the developer documentation.
- When a change affects what users can do or how they use Vertex or OSASM, update the relevant chapters under `docs/manual/chapters/` in the same change. This includes changes to supported features, setup, commands, syntax, and examples. Keep the manual's displayed version current when the project version changes.
- After updating the chapters or the project version, regenerate the PDF with `python docs/manual/build.py`. The generator's dependencies are listed in `docs/manual/requirements.txt`. Verify the generated PDF and any changed examples, and include the updated PDF with the source changes.
