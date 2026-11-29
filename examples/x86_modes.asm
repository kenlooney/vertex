; Assemble with different x86 modes to compare near jump widths.
start:
    jmp near forward
    nop
forward:
    jmp near start
    jmp start
