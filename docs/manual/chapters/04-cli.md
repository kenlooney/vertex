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

For paths with spaces, use quotes. For example, quote the whole map argument as `"--debug-map=my maps/hello.csv"`. Create output folders before running OSASM and use separate paths for your source, binary, and map.

## What happens when you run it

OSASM writes a raw binary to the output path you specified. A successful run replaces an existing binary at that path. Your shell receives exit code `0` for success or `1` for an error. If writing the optional map fails, the assembled binary may still be available.
