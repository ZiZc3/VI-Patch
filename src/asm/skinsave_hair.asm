; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: conditional hair & hair-color restore tail for asm/skinsave.asm.
; Build: nasm -f bin -o skinsave_hair.bin skinsave_hair.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; Tail-jumped from asm/skinsave.asm (0x8F6B3B1) with rbp = saved frame, rsp = 0 (mod 16), [rsp+4] = 0x44E21C90,
; r12d = outfit handle, and bl = request scan flags:
;   bit0 = has_set (ctype == 0), bit1 = has_hair, bit2 = lucia_hair (0xC3705DC9),
;   bit3 = has_hcol, bit4 = lucia_hcol (0xAFA8B4C2).
; Restores SAVED_HAIR / SAVED_HCOL (falling back to Mandy's defaults 0x4F8B73EB / 0x5D788B10) only when
; Lucia's default hair/hair-color is queued OR an outfit set is queued without an explicit piece in that
; category, then pops r14, r13, r12, rbx, rbp and returns to put_skin's caller.

bits 64
%ifndef CAVE
%define CAVE 0x8F6BF5A
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define PUT_DEF     0x8F6ABF6                   ; put_def inside asm/skinsave_lr.asm
%define SAVED_HAIR  0xE7C7EE8
%define SAVED_HCOL  0xE7C7EEC
%define DEF_HAIR    0x4F8B73EB
%define DEF_HCOL    0x5D788B10

hair_apply:
        test    bl, 4                           ; Lucia default hair in request?
        jnz     .ph
        mov     al, bl
        and     al, 3
        cmp     al, 1                           ; outfit set with no explicit HAIR?
        jne     .dhc
.ph:    mov     eax, [rel RVA(SAVED_HAIR)]
        mov     edx, DEF_HAIR
        call    RVA(PUT_DEF)
.dhc:   test    bl, 16                          ; Lucia default hair color in request?
        jnz     .pc
        and     bl, 9
        cmp     bl, 1                           ; outfit set with no explicit HAIRCOL?
        jne     .done
.pc:    mov     eax, [rel RVA(SAVED_HCOL)]
        mov     edx, DEF_HCOL
        call    RVA(PUT_DEF)
.done:  lea     rsp, [rbp - 0x20]
        pop     r14
        pop     r13
        pop     r12
        pop     rbx
        pop     rbp
        ret
