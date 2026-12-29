/* In-game code for the station's label (GTA VI 01.003.001).
 * cap: in front of the text lookup. For our station the game's own text object gets our current text before anyone reads it.
 * tick: in front of the UI's per-frame update of one root, at the call in the game's job for it. There label.c keeps
 *      the labels that show our station up to date. */
    .intel_syntax noprefix
    .section .text.0cap,"ax"
    .globl cap, tick
cap:
    cmp     esi, 0xFD094486
    je      1f
    jmp     lookup
1:  sub     rsp, 8
    call    lookup
    add     rsp, 8
    test    rax, rax
    je      2f
    mov     qword ptr [rip + CAPRES], rax
    lea     rcx, [rip + TEXTVT]
    cmp     qword ptr [rax], rcx
    jne     2f
    mov     rcx, qword ptr [rip + LB]
    test    rcx, rcx
    je      2f
    mov     qword ptr [rax + 8], rcx
2:  ret
lookup:                                         /* the lookup's own first 8 bytes, then the rest of it */
    push    rbp
    mov     rbp, rsp
    push    r15
    push    r14
    jmp     LOOKUP8
    .balign 16
tick:
    push    rdi
    push    rsi
    push    rdx
    sub     rsp, 16
    vmovss  dword ptr [rsp], xmm0
    call    refresh
    vmovss  xmm0, dword ptr [rsp]
    add     rsp, 16
    pop     rdx
    pop     rsi
    pop     rdi
    jmp     UPDATE
    .section .note.GNU-stack,"",@progbits
