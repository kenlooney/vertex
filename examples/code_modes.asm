start:
    jmp near finish

code32
    jmp near start
    db 1

code16
    jmp far 0x1234:0x5678

code64
    jmp near start
finish:
    nop
