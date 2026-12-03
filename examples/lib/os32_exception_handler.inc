common_exception_handler:
    mov eax, [esp]
    out 0xe9, al
    mov al, 0x45
    out 0xe9, al
    jmp boot_exit
