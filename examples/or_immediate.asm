code16
or ax, 1
or eax, 0x80000000

code32
or eax, 0x80000000
or eax, 0xFFFFFFFF

code64
or eax, 0x12345678
or rax, 0x7FFFFFFF
or rax, 0xFFFFFFFF80000000
