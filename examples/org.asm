format raw
org 0x7000 + 0xC00
start:
    jmp done
    db 0
done:
    db ($ - $$)
