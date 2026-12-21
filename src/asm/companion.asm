; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: companion dressing and skin-integrity guard.
; Build: nasm -f bin -o companion.bin companion.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; asm/wardrobe.asm jumps here. r12 is the player and rsp is what cave 2 wants at 0x8F69BB0
; (0 mod 16). rbx, rbp and r13-r15 are cave 2's and are preserved.
;
; Two responsibilities:
;   1. When the player is Mandy, scan her appearance table (slot 7) for her four core skin pieces
;      (head 0xDA41B1AE, eyes 0x9342C964, bodyuppers 0x806B7D17, bodylowers 0x2D338191). If the
;      table is non-empty and any of those four is missing, set u32 FORCE = 2 so cave 2 restores
;      her skin while keeping her saved clothing (even outside the load window or if a leftover
;      slot still carries 0x8241E9C0). When all four are present, FORCE stays 0 (No clothing works).
;   2. When the player is Jason, walk the entire ped pool for every live Mandy ped whose vtable
;      matches Jason's live CPed vtable. Peds with no slot 7 or an empty appearance table (such as
;      an old ped being torn down during a pause-menu load) are always skipped, never handed to
;      cave 2. Healthy peds (all four core skin pieces present and no autosave set 0x42DE0674) are
;      skipped so scripted mission outfits and wardrobe changes on companion Mandy are preserved
;      and any other Mandy ped in the pool is still checked. The first live Mandy needing dress
;      becomes r12 with FORCE = 1 (autosave set present) or FORCE = 2 (missing core skin).

bits 64
%ifndef CAVE
%define CAVE 0x8F6A940
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define FORCE    0xE7C7ED8
%define MODEL    0x95460BFDB3907738
%define LUCIA    0xD058819F
%define JASON    0x072B3FF4
%define AUTOSAVE 0x42DE0674
%define HEAD_P   0xDA41B1AE
%define EYES_P   0x9342C964
%define BUP_P    0x806B7D17
%define BLO_P    0x2D338191
%define POOL     0xDCECE80
%define SLOTS    0xDCECE4C
%define WORDS    0xDCECE58
%define ECS      0xDCECE68
%define BACK     0x8F69BB0
%define OUTFITS  0x8F6AD2A

start:
        call    RVA(OUTFITS)
        xor     eax, eax
        mov     [rel RVA(FORCE)], eax
        test    r12, r12
        jz      .back
        mov     rax, [r12 + 0x20]
        test    rax, rax
        jz      .back
        mov     rcx, MODEL
        cmp     qword [rax + 0x220], rcx
        je      .player_mandy
        cmp     dword [rax + 0x174], JASON
        jne     .back
        mov     rcx, [rel RVA(POOL)]
        test    rcx, rcx
        jz      .back
        mov     r9, [rcx]
        test    r9, r9
        jz      .back
        cmp     dword [rcx + 8], 0x100
        jne     .back
        mov     edi, [rcx + 0xC]
        cmp     edi, 2048
        ja      .back
        mov     rax, r12
        sub     rax, r9
        jb      .back
        test    al, al
        jnz     .back
        shr     rax, 8
        cmp     rax, rdi
        jae     .back
        mov     edx, [r12 + 0x9C]
        and     edx, 0x1FFFF
        cmp     edx, eax
        jne     .back
        cmp     qword [r12], 0
        jnz     .walk
.back:  jmp     RVA(BACK)

.player_mandy:
        mov     r10, r12
        call    scan_slot7
        cmp     al, 3
        jne     .back
        mov     dword [rel RVA(FORCE)], 2
        jmp     .back

.walk:  xor     esi, esi
        mov     r10, r9
.next:  cmp     esi, edi
        jae     .back
        mov     eax, [r10 + 0x9C]
        and     eax, 0x3FFFFF
        lea     edx, [rsi + 0x60000]
        cmp     eax, edx
        jne     .step
        mov     rax, [r10 + 0x20]
        test    rax, rax
        jz      .step
        mov     rcx, MODEL
        cmp     qword [rax + 0x220], rcx
        jne     .step
        cmp     dword [rax + 0x174], LUCIA
        jne     .step
        mov     rax, [r10]
        cmp     rax, [r12]
        jne     .step
        call    scan_slot7
        cmp     al, 2
        jb      .step
        mov     r12, r10
        dec     eax
        mov     [rel RVA(FORCE)], eax
        jmp     .back
.step:  inc     esi
        add     r10, 0x100
        jmp     .next

; Inspect r10's appearance component (slot 7). Preserves rsi, rdi, r9, r10, r12, rbx, rbp, r13-r15.
; Returns eax:
;   0 = missing/invalid/empty slot 7
;   1 = healthy (all 4 core skin pieces present, no AUTOSAVE set)
;   2 = all 4 core skin pieces present, AUTOSAVE set present
;   3 = non-empty table, at least one of HEAD/EYES/BODYUP/BODYLO missing
scan_slot7:
        push    rbx
        push    rsi
        push    r9
        xor     eax, eax
        mov     ecx, [r10 + 0x9C]
        and     ecx, 0x1FFFF
        mov     edx, [rel RVA(SLOTS)]
        imul    ecx, edx
        add     ecx, 7
        mov     rdx, [rel RVA(WORDS)]
        movzx   ecx, word [rdx + rcx*2]
        cmp     ecx, 0xFFFF
        je      .ret
        mov     rdx, [rel RVA(ECS)]
        test    rdx, rdx
        jz      .ret
        mov     r8, [rdx + 0x78]
        test    r8, r8
        jz      .ret
        imul    rcx, r8
        add     rcx, [rdx + 0x70]
        mov     r8, rcx
        mov     ecx, [r8 + 0x160]
        cmp     ecx, 80
        ja      .ret
        test    ecx, ecx
        jnz     .scan
.ret:   pop     r9
        pop     rsi
        pop     rbx
        ret

.scan:  xor     ebx, ebx                        ; b0=HEAD b1=EYES b2=BUP b3=BLO b4=AUTOSAVE b5=SAW_ANY
        lea     r9, [r8 + 0x168]                ; group pointer cursor (3 x 0x28-byte records per group)
.grp:   mov     rsi, [r9]
        add     r9, 8
        mov     r8d, 3
.ent:   test    rsi, rsi
        jz      .next
        mov     rdx, [rsi + 8]                  ; descriptor
        add     rsi, 0x28
        test    rdx, rdx
        jz      .next
        or      bl, 0x20
        mov     eax, [rdx]
        cmp     eax, HEAD_P
        jne     .c1
        or      bl, 1
.c1:    cmp     eax, EYES_P
        jne     .c2
        or      bl, 2
.c2:    cmp     eax, BUP_P
        jne     .c3
        or      bl, 4
.c3:    cmp     eax, BLO_P
        jne     .set
        or      bl, 8
.set:   cmp     dword [rdx + 0x10], AUTOSAVE
        jne     .next
        or      bl, 0x10
.next:  dec     ecx
        jz      .done
        dec     r8d
        jnz     .ent
        jmp     .grp

.done:  xor     eax, eax
        test    bl, 0x20
        jz      .ret
        and     bl, 0x1F
        cmp     bl, 0x0F
        mov     al, 1
        je      .ret
        cmp     bl, 0x1F
        mov     al, 2
        je      .ret
        mov     al, 3
        jmp     .ret
