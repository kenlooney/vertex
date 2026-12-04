# Find and fix errors

## Read an error message

Start with the file, line, and column in the message when OSASM provides them. For an error in an included file, open the named file and go to the reported line. In the example below, line 2 asks `db` to store a value too large for one byte.

```text
Error:location.inc:2:4: The 'db' directive contains an invalid byte value: 256
```

For a duplicate label, check both definitions. The message points to the later one and can also show where the label was first defined. For an unknown label, check its spelling and capitalization.

---

## Find the source of a byte

Add `--debug-map=hello.csv` to the end of the quick-start command and run it again. Open `hello.csv` in a spreadsheet or text editor.

The map gives byte ranges and their source locations. The `address` column reports the origin plus the byte offset in decimal. The default origin is zero. For the quick-start program, address `2` points to the `nop` on line 4 of `hello.asm`. Rows with kind `symbol` mark labels. For example, `start` appears at address `0`.

The map is a separate file. Your assembled program stays in `hello.bin`.
