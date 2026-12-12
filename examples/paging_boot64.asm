format raw
org 0x7c00
code16
cli
mov ax, 0
mov ds, ax
mov es, ax
mov ss, ax
mov sp, 0x7c00
lgdt [gdtr]
smsw ax
or ax, 1
lmsw ax
jmp far 0x08:protected_mode_entry

repeat 0x50-($-$$) db 0
gdt_start:
dq 0
dq 0x00cf9a000000ffff
dq 0x00cf92000000ffff
dq 0x00af9a000000ffff
gdtr:
dw 0x1f
dd gdt_start
repeat 0x80-($-$$) db 0
code32
protected_mode_entry:
mov eax, 0x10
mov ds, ax
mov es, ax
mov ss, ax
mov esp, 0x7c00
mov eax, cr4
or eax, 0x20
mov cr4, eax
mov eax, 0x1000
mov cr3, eax
mov ecx, 0xc0000080
rdmsr
or eax, 0x100
wrmsr
mov eax, cr0
or eax, 0x80000000
mov cr0, eax