; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: keep body textures & preserve custom hair across outfit changes.
; Build: nasm -f bin -o skinsave.bin skinsave.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; Two entry points share put_skin (called with esi = outfit handle):
;   1. nolook (at CAVE = 0x8F6B3B1), called in place of `call 0x5C349E0` at 0x5C4C531 inside 0x5C4C4A0
;      (the Lucia-only branch used by 0x5C4C215 and 0x6BB889D when an outfit is applied without look-rules):
;      executes the replaced put (0x1058A252), then calls put_skin with esi = ebx.
;   2. asm/skinsave_lr.asm (0x8F6ABBA), jumped to from the look-rules epilogue at 0x5C4A368: when the ped
;      at [rbx+0x88] is Mandy, calls put_skin with esi = [rbx+8], then runs the epilogue and returns to 0x5C4A36F.
;
; put_skin always puts Mandy's 4 non-customizable core skin pieces (heads, eyes, bodyuppers, bodylowers)
; and clears LEFT when Mandy's head put succeeds. It then scans the outfit request's queued pairs at
; 0xB106570 + (handle & 0xFFFF) * 0x80 (+0x4C count, +0x50 array) and tail-jumps to asm/skinsave_hair.asm
; (0x8F6BF5A) to restore Mandy's hair / hair color only when Lucia's defaults (0xC3705DC9 / 0xAFA8B4C2)
; or an outfit set without explicit hair/hair-color would otherwise replace them.
;
; Preserves rbx, rbp, r12-r15, rsp. Execute-only page: piece ids are immediates.

bits 64
%ifndef CAVE
%define CAVE 0x8F6B3B1
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define PUT         0x5C349E0
%define FIND_ITEM   0x42DEB0
%define ITEMDB      0xE55FB00
%define REQ_MAX     0xB10656C
%define REQ_BASE    0xB106570
%define LEFT        0xE7C7ED0
%define HAIR        0x864B03AE
%define HAIRCOL     0x83BC550A
%define LUCIA_HAIR  0xC3705DC9
%define LUCIA_HCOL  0xAFA8B4C2
%define HAIR_APPLY  0x8F6BF5A

; ---- +0x00 (0x8F6B3B1): called from 0x5C4C531 (0x5C4C4A0, player_lucia branch). rsp = 8 (mod 16).
nolook:
        push    rax                             ; align rsp to 0 (mod 16)
        call    RVA(PUT)                        ; replaced put (0x1058A252)
        mov     esi, ebx                        ; outfit handle
        call    put_skin
        pop     rax
        ret

; ---- put_one: put eax with ctype = 0x44E21C90 onto handle r12d. Caller has pair at [rsp].
; Also called from asm/skinsave_hair.asm.
put_one:
        mov     [rsp + 8], eax
        push    rcx                             ; align rsp to 0 (mod 16); pair is now at [rsp + 0x10]
        lea     rdi, [rsp + 0x10]
        mov     esi, r12d
        xor     edx, edx
        xor     ecx, ecx
        call    RVA(PUT)
        pop     rcx
        ret

; ---- put_skin: called from nolook above and asm/skinsave_lr.asm (0x8F6ABBA) with esi = outfit handle.
; Aligns rsp safely (look-rules uses dynamic stack). Preserves rbx, rbp, r12-r15, rsp.
put_skin:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    r12
        push    r13
        push    r14
        and     rsp, -16
        sub     rsp, 0x10                       ; rsp = 0 (mod 16), pair at [rsp]
        mov     r12d, esi
        mov     dword [rsp + 4], 0x44E21C90
        mov     eax, 0xDA41B1AE                 ; heads
        call    put_one
        test    al, al
        jz      .eyes
        mov     dword [rel RVA(LEFT)], 0        ; Mandy's .ymt is resident & applied: close load window
.eyes:  mov     eax, 0x9342C964                 ; eyes
        call    put_one
        mov     eax, 0x806B7D17                 ; bodyuppers
        call    put_one
        mov     eax, 0x2D338191                 ; bodylowers
        call    put_one

        ; Scan outfit request queued pairs -> bl flags:
        ;   bit0=has_set, bit1=has_hair, bit2=lucia_hair, bit3=has_hcol, bit4=lucia_hcol
        xor     ebx, ebx
        movzx   eax, r12w
        cmp     eax, [rel RVA(REQ_MAX)]
        jae     .apply
        shl     eax, 7
        lea     rcx, [rel RVA(REQ_BASE)]
        add     rcx, rax
        mov     r13d, [rcx + 0x4C]              ; queued count
        test    r13d, r13d
        jz      .apply
        mov     r14, [rcx + 0x50]               ; queued {u32 piece, u32 ctype} array
        test    r14, r14
        jz      .apply
.lp:    mov     esi, [r14]
        cmp     dword [r14 + 4], 0              ; ctype == 0 -> outfit set
        jne     .it
        or      bl, 1
        jmp     short .nx
.it:    mov     rdi, [rel RVA(ITEMDB)]
        call    RVA(FIND_ITEM)                  ; preserves rbx, r12-r14
        test    rax, rax
        jz      .nx
        mov     ecx, [rax]                      ; piece id
        mov     eax, [rax + 0x18]               ; category
        cmp     eax, HAIR
        jne     .hc
        or      bl, 2
        and     bl, ~4
        cmp     ecx, LUCIA_HAIR
        jne     .nx
        or      bl, 4
        jmp     short .nx
.hc:    cmp     eax, HAIRCOL
        jne     .nx
        or      bl, 8
        and     bl, ~16
        cmp     ecx, LUCIA_HCOL
        jne     .nx
        or      bl, 16
.nx:    add     r14, 8
        dec     r13d
        jnz     .lp
.apply: jmp     RVA(HAIR_APPLY)
