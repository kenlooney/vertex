# Boot into 64-bit mode

The `examples/paging_boot64.asm` boot sector starts in BIOS real mode and switches to 64-bit mode using the tables from `examples/paging64.asm`. The QEMU window turns blue and the terminal prints `PG` after the switch.

Copy both source files into the folder with KASM and its x86 CPU plugin. You'll also need QEMU's `qemu-system-x86_64` command.

## Assemble and boot

On Windows, run these commands in PowerShell.

```powershell
.\kasm.exe -i paging_boot64.asm -o paging_boot64.bin .\x86_cpu.dll
.\kasm.exe -i paging64.asm -o paging64.bin .\x86_cpu.dll
qemu-system-x86_64 -drive "format=raw,file=paging_boot64.bin" `
  -device "loader,file=paging64.bin,addr=0x1000,force-raw=on" `
  -debugcon stdio -no-reboot
```

On Linux or macOS, run these commands in your terminal.

```sh
./kasm -i paging_boot64.asm -o paging_boot64.bin ./x86_cpu.so
./kasm -i paging64.asm -o paging64.bin ./x86_cpu.so
qemu-system-x86_64 -drive "format=raw,file=paging_boot64.bin" \
  -device "loader,file=paging64.bin,addr=0x1000,force-raw=on" \
  -debugcon stdio -no-reboot
```

The loader argument places the tables at physical address `0x1000` before the boot sector runs. After entering 64-bit mode, the boot sector fills the VGA text screen with blue, prints `PG`, and halts. Close the QEMU window when you're done.
