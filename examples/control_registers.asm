code16
mov eax, cr0
mov cr3, eax
mov edx, cr2
mov eax, cr4
mov cr4, eax
rdmsr
wrmsr

code32
mov eax, cr0
mov cr3, eax
mov edx, cr2
mov eax, cr4
mov cr4, eax
rdmsr
wrmsr

code64
mov rax, cr0
mov cr3, rax
mov rdx, cr2
mov rax, cr4
mov cr4, rax
rdmsr
wrmsr
