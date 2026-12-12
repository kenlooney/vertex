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
gdtr:
dw 0x17
dd gdt_start

repeat 0x80-($-$$) db 0
code32
protected_mode_entry:
mov eax, 0x10
mov ds, ax
mov es, ax
mov ss, ax
mov esp, 0x7c00
mov eax, 0x1000
mov cr3, eax
mov eax, cr0
or eax, 0x80000000
mov cr0, eax
mov al, 0x50
out 0xe9, al
mov al, 0x47
out 0xe9, al
mov al, 0x10
out 0xf4, al
halt:
hlt
jmp halt
repeat 510-($-$$) db 0
db 0x55
db 0xaa