; text lookup chain: the stock table (0x9ECA400) did not have the hash -> look in the Body Shape table (T2), else the original prologue
; (org 0: every RVA target is written as RVA - CAVE so the rip-relative displacement comes out right)
bits 64
org 0
%define CAVE 0x8F6B660
%define T2 0xE7C5C30
%define HIT  0xE7C7010
%define BACK 0x1F6B348
        lea     r10, [rel $$ + (T2 - CAVE)]
        mov     r11d, [r10]
        add     r10, 8
.l:     test    r11d, r11d
        je      .nf
        cmp     esi, [r10]
        je      .f
        add     r10, 16
        dec     r11d
        jmp     .l
.f:     mov     rax, [r10+8]
        test    rax, rax
        je      .nf
        inc     dword [rel $$ + (HIT - CAVE)]
        ret
.nf:    push    rbp
        mov     rbp, rsp
        push    r15
        push    r14
        jmp     BACK - CAVE
