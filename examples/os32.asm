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
or ax, 0x1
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
    mov al, 0x4F
    out 0xE9, al
    mov al, 0x53
    out 0xE9, al
    mov al, 0x33
    out 0xE9, al
    mov al, 0x32
    out 0xE9, al
    mov al, 0x10
    out 0xF4, al
halt:
    hlt
    jmp halt

repeat 510 - ($ - $$) db 0
db 0x55, 0xAA

