/* In-game code for the station's own picture (GTA VI 01.003.001). Method: VI-Patch (icon.c, iconpick2). */
    .intel_syntax noprefix
    .section .text.0hook,"ax"
/* in front of the names code, only while the payload has a request: every register the lookup takes is kept */
    .globl hook
hook:
    cmp     dword ptr [rip + PD], 1             /* 1 = make the image */
    jne     1f
    push    rdi
    push    rsi
    push    rdx
    push    rcx
    push    r8
    push    r9
    sub     rsp, 8
    call    make_image
    add     rsp, 8
    pop     r9
    pop     r8
    pop     rcx
    pop     rdx
    pop     rsi
    pop     rdi
1:  jmp     NAMES

/* at the wheel's picture function, over its "texture of the slot" (rcx = slot, r12 = picture key): for our station's key
 * our texture, but only while our image still holds it and nobody dropped it; every other key gets the game's own */
    .section .text.1pick,"ax"
    .globl pick
pick:
    cmp     dword ptr [rip + PD], 3             /* 3 = make our texture, here: the game makes its own on this thread next */
    jne     3f
    push    rcx
    sub     rsp, 8
    mov     rdi, qword ptr [r13 + 0x10]         /* the texture manager the game uses here */
    call    make_texture
    add     rsp, 8
    pop     rcx
3:
    mov     rsi, qword ptr [rcx]
    test    rsi, rsi
    je      PICK_NONE
    lock inc dword ptr [rip + PD + 0x5c]
    cmp     r12, qword ptr [rip + PD + 0x40]
    jne     2f
    lock inc dword ptr [rip + PD + 0x50]
    mov     rax, qword ptr [rip + PD + 0x48]
    test    rax, rax
    je      2f
    mov     rdx, qword ptr [rip + PD + 0x08]
    mov     rdx, qword ptr [rdx + 0x10]
    cmp     rdx, qword ptr [rip + PD + 0x20]
    jne     1f
    cmp     word ptr [rax + 0x46], 2
    jb      1f
    mov     rsi, rax
    lock inc dword ptr [rip + PD + 0x54]
    jmp     PICK_BACK
1:  lock inc dword ptr [rip + PD + 0x58]
2:  jmp     PICK_BACK
    .section .note.GNU-stack,"",@progbits
