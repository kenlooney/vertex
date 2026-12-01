start:
    mov al, 0
    jz done
    mov al, 1
    jnz start
done:
    nop
