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
lidt [idtr]
int 3
boot_returned:
mov al, 0x52
out 0xe9, al
boot_exit:
mov al, 0x10
out 0xf4, al
boot_halt:
hlt
jmp boot_halt

interrupt_handler:
pushad
mov al, 0x49
out 0xe9, al
popad
iret
handler_halt:
hlt
jmp handler_halt

invalid_opcode_handler:
mov al, 0x55
out 0xe9, al
jmp boot_exit

idt_start:
repeat 3 dq 0
idt_vector_3:
dw interrupt_handler
dw 0x08
db 0
db 0x8e
dw 0
repeat 2 dq 0
idt_vector_6:
dw invalid_opcode_handler
dw 0x08
db 0
db 0x8e
dw 0
idt_end:
idtr:
dw 55
dd idt_start

repeat 510-($-$$) db 0
db 0x55
db 0xaa
