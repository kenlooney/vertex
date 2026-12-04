# OSASM command reference

## Command format

```text
osasm -i <source> -o <binary> <cpu-plugin> [--debug-map=<path>]
```

Enter the command on one line in the order shown. Use the executable name for your platform, as in the quick start.

- `-i` or `--input` selects the source file.
- `-o` or `--output` names the binary to create.
- `<cpu-plugin>` is the path to the plugin you want OSASM to use.
- `--debug-map=<path>` also creates a CSV showing where the bytes and labels came from. Put this optional argument last.

For paths with spaces, use quotes. For example, quote the whole map argument as `"--debug-map=my maps/hello.csv"`. Create output folders before running OSASM.

## What happens when you run it

OSASM checks both output paths against the main source and every include. If either output points to a source file, even through another name for the same file, OSASM reports the conflict before writing either output.

OSASM writes a raw binary to the output path you specified. A successful run replaces an existing binary at that path. Your shell receives exit code `0` for success or `1` for an error. If writing the optional map fails, the assembled binary may still be available.
