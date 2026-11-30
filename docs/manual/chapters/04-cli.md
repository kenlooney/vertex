# OSASM CLI reference

## Invocation

```text
osasm (-i|--input) <input-file> (-o|--output) <output-file>
      <cpu-plugin> [--debug-map=<path>]
```

Enter the invocation on one shell line. The CLI expects the arguments in the order shown. Use these option names exactly and provide a value for every supplied option.

- `-i` or `--input` takes the KASM source path as the next argument.
- `-o` or `--output` takes the destination binary path as the next argument.
- `<cpu-plugin>` is the runtime library path. Use an explicit relative or absolute path, such as `./x86_cpu.so` or `.\x86_cpu.dll`.
- `--debug-map=<path>` writes the optional CSV sidecar. The equals sign and the path belong to the same argument. Put this option last.

Quote paths containing spaces. For a map with spaces, quote the entire argument, for example `"--debug-map=my maps/hello.csv"`. Create the destination directories before running OSASM and choose distinct paths for source, binary, and map.

## Output and exit status

OSASM writes raw binary by default. `format raw` is the explicit source form. The CLI exposes CPU selection through the plugin path and x86 mode through KASM source directives.

Exit code `0` means the requested output was written and the CPU plugin closed successfully. Exit code `1` covers invalid command lines, plugin or input failures, assembly errors, and output failures.

Assembly checks complete before the binary is opened. On a successful write, an existing binary is replaced. A write failure can leave a partial file. OSASM writes the optional map after the binary, so a map write failure can leave a complete binary even though the command exits with an error.
