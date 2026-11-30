# Diagnostics and CSV debug maps

## Read an assembly diagnostic

Source diagnostics use a filename and, where available, a one-based line and column. Included statements keep their original source locations. A duplicate-label message can include the location of the first definition. For example, an out-of-range operand in an included file may be reported as:

```text
Error:location.inc:2:4: The 'db' directive contains an invalid byte value: 256
```

Check the reported location and then the operand width, label spelling, include path, or active CPU mode as appropriate. Some failures, such as deferred jump fixups, identify the target by name without a precise statement location. Plugin load, source open, and output errors are reported separately.

## Read a debug map

From the repository root after a Windows multi-configuration Release build, run:

```powershell
.\bin\Release\osasm.exe -i examples/debug_map.asm -o mapped.bin `
    .\bin\Release\x86_cpu.dll --debug-map=mapped.csv
```

The binary is `EB 02 01 02 90`. The first records in the CSV are:

```csv
kind,address,length,name,file,line,column
bytes,0,2,,examples/debug_map.asm,2,5
bytes,2,2,,"examples/lib/debug,labels.inc",3,5
bytes,4,1,,examples/debug_map.asm,5,5
```

Shown paths use forward slashes. The separator in an included path may vary by host.

- `address` is a decimal byte offset from the start of the binary. `line` and `column` start at one.
- A `bytes` row describes one emitting instruction or directive. Its `length` is the number of bytes and its `name` is empty. The reported jump range includes its patched displacement bytes.
- A `symbol` row has length zero and gives a label name and definition location. Multiple labels can share an offset. In this fixture, `data_start` and `data_alias` both have address 2.

Read the file with a CSV parser so a quoted path containing a comma stays in one field. The map records assembly locations and remains separate from the raw binary.
