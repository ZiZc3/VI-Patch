; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: keep body textures across a clothing change.
; Build: nasm -f bin -o skinsave.bin skinsave.asm
;
; Look-rules (0x5C489D0) is what the wardrobe and the mod menu run when a look is applied. It deletes
; every persistent category the new look mentions (heads 0x378AD10C, eyes 0xEA24B45E, bodyuppers
; 0x3817131D, bodylowers 0x44925BFD) and then only puts Lucia's own pieces back. Those pieces do not
; bind on Mandy's drawable, so the composite texture slots at obj+0x78..0x88 stay 0x3FFFFF and the
; whole model draws untextured. Hook the epilogue (0x5C4A368, 7 bytes: mov eax,r14d / lea rsp,[rbp-0x28])
; and, when the ped being dressed is Mandy, add her skin pieces back onto the same outfit request
; before it returns (the caller finalizes after this). rbx is look-rules' frame: +0x08 outfit handle,
; +0x88 target ped. r12-r15 and rbx belong to the epilogue and are left alone. Execute-only page:
; piece ids are immediates.

bits 64
org 0x8F6B400

        mov     r11, [rbx+0x88]
        test    r11, r11
        jz      .back
        mov     r11, [r11+0x20]
        test    r11, r11
        jz      .back
        mov     rax, 0x95460BFDB3907738
        cmp     qword [r11+0x220], rax
        jne     .back
        mov     rcx, rsp
        and     rsp, -16
        sub     rsp, 0x28                       ; rsp = 8 (mod 16), pair at [rsp], saved rsp at [rsp+0x20]
        mov     [rsp+0x20], rcx
        mov     dword [rsp+4], 0x44E21C90
        mov     dword [rsp], 0xDA41B1AE         ; heads
        call    put
        mov     dword [rsp], 0x9342C964         ; eyes
        call    put
        mov     dword [rsp], 0x806B7D17         ; bodyuppers
        call    put
        mov     dword [rsp], 0x2D338191         ; bodylowers
        call    put
        mov     dword [rsp], 0x4F8B73EB         ; hair
        call    put
        mov     dword [rsp], 0x5D788B10         ; hair color
        call    put
        mov     rsp, [rsp+0x20]
.back:  mov     eax, r14d
        lea     rsp, [rbp-0x28]
        jmp     0x5C4A36F

; entered by call (rsp = 0 mod 16). The pair is the caller's [rsp], now at [rsp+8].
put:    sub     rsp, 8
        lea     rdi, [rsp+0x10]
        mov     esi, [rbx+8]
        xor     edx, edx
        xor     ecx, ecx
        call    0x5C349E0
        add     rsp, 8
        ret
