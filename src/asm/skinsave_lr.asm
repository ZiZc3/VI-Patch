; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: look-rules epilogue entry + put_def helper for asm/skinsave.asm.
; Build: nasm -f bin -o skinsave_lr.bin skinsave_lr.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; +0x00 (0x8F6ABBA): jumped to from the look-rules epilogue at 0x5C4A368 (7 bytes: mov eax,r14d / lea rsp,[rbp-0x28]).
; When the ped at [rbx+0x88] is Mandy (model+0x220 == 0x95460BFDB3907738), calls put_skin in
; asm/skinsave.asm (0x8F6B3D8) with esi = [rbx+8] (outfit handle), then runs the epilogue and returns to 0x5C4A36F.
; +0x3C (0x8F6ABF6): put_def helper called by asm/skinsave_hair.asm (falls back to edx if eax == 0, tail-jumps to put_one).
; Preserves rbx, rbp, r12-r15. No data in the cave (execute-only pages).

bits 64
%ifndef CAVE
%define CAVE 0x8F6ABBA
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define MODEL    0x95460BFDB3907738
%define PUT_ONE  0x8F6B3C0
%define PUT_SKIN 0x8F6B3D8

look_rules:
        mov     r11, [rbx + 0x88]
        test    r11, r11
        jz      .back
        mov     r11, [r11 + 0x20]
        test    r11, r11
        jz      .back
        mov     rax, MODEL
        cmp     qword [r11 + 0x220], rax
        jne     .back
        mov     esi, [rbx + 8]                  ; outfit handle
        call    RVA(PUT_SKIN)
.back:  mov     eax, r14d
        lea     rsp, [rbp - 0x28]
        jmp     RVA(0x5C4A36F)

; ---- +0x3C (0x8F6ABF6): put eax (or edx if eax == 0) via put_one in asm/skinsave.asm.
put_def:
        test    eax, eax
        cmovz   eax, edx
        jmp     RVA(PUT_ONE)
