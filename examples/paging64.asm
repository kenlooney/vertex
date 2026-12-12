format raw
org 0x1000

; PML4 at 0x1000. Entry 0 points to the PDPT at 0x2000.
dq 0x2003
repeat 511 dq 0

; PDPT at 0x2000. Entry 0 points to the page directory at 0x3000.
dq 0x3003
repeat 511 dq 0

; Identity-map the first 1 GiB using 512 writable 2 MiB pages.
; Each 8-byte entry advances the mapped address by 0x200000.
repeat 512 dq ((($ - $$) - 8192) * 0x40000) + 0x83
