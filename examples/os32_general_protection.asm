include "lib/os32_exception_boot.inc"

mov eax, 0x18
mov ds, ax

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
push 0
push 6
mov al, 0x55
out 0xe9, al
jmp common_exception_handler

general_protection_handler:
    push 13
    mov al, 0x47
    out 0xe9, al
    jmp common_exception_handler

include "lib/os32_exception_handler.inc"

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

repeat 6 dq 0
idt_vector_13:
    dw general_protection_handler
    dw 0x08
    db 0
    db 0x8e
    dw 0

idt_end:
idtr:
dw 111
dd idt_start

repeat 510-($-$$) db 0
db 0x55
db 0xaa
