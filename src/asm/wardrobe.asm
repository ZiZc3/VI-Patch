; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: a wardrobe change survives the switch to Jason.
; Build: nasm -f bin -o wardrobe_mandy.bin wardrobe.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; swapstream's on_enter (asm/swapstream.asm +0xC0) jumps here. On entry rsp is 0 mod 16, cave 2 has
; just returned from its lock call, and r12 is free; cave 2 then does test r12,r12, so r12 leaves as
; the player ped. No data in the cave (execute-only pages): constants are immediates.
;
; The outfit window opens when the player ped changes and the previous ped is gone, or is not the other
; protagonist: a load, a new game. It stays closed for a switch between the two peds who are already in
; the world. Opening it there made every set but the default outfit foreign for ~20 s, so cave 2
; (0x8F69B80) redressed whoever it still saw as the player in the default outfit and the wardrobe
; change was gone.
;
; The switch rebuilds the companion from appearance component slot 7 (the table 0x985520 returns:
; count at +0x160, groups of three 0x28-byte records from +0x168, piece id at record+0 and at
; entry+0x50). The wardrobe writes the live piece buffer (+0xC8 count, chunk pointers at +0xD0) and
; not that table, so the rebuild put the original pieces back. While the window is closed and the
; player is the replacement, each type-4 live record is copied into the table slot in bits 24..31 of
; its first dword (console, 2026-12-09: Mandy's heads record 04 00 04 00 / da41b1ae is table slot 0).
; Those copies run only while the window is closed and Mandy is the player.
;
; 1.9: write only the descriptor (record+8 -> piece id), not the entry copy at entry+0x50
; (from ZiZc3/VI-Patch#246 by OfficerMeido). Writing entry+0x50 fought the game over temporary
; pieces such as weapon slings and stash bags, causing them to flicker on and off.
; 2.0: cache Mandy's current HAIR (u32 0xE7C7EE8) and HAIRCOL (u32 0xE7C7EEC) pieces while
; synced so skinsave.asm preserves barber haircuts/dyes across clothing, accessory, and mission
; outfit changes; clear both on load (.open).
;
; The tail jumps to asm/companion.asm. When the player is Jason that cave points r12 at Mandy
; for this pass, so cave 2 streams her outfit and dresses the companion instead of returning
; on Jason's model. r12 is otherwise still the player.
;
; Both LASTPED and its 32-bit entity id (LASTID, slot + generation) are tracked so a pause-menu
; load that reuses the same ped-pool slot still opens the outfit window and resets TICK.
; When [PLAYER] drops to 0 during load teardown, swapstream's on_zero clears LASTPED/LASTID/TICK.

bits 64
%ifndef CAVE
%define CAVE 0x8F6B992
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define MODEL   0x95460BFDB3907738   ; cs_mandy name hash, model+0x220
%define PLAYER  0xDCDBCB0
%define TICK    0xE7C7EC0
%define LASTPED 0xE7C7EC8
%define LEFT    0xE7C7ED0
%define LASTID     0xE7C7EE0            ; u32: [LASTPED+0x9C] (slot + generation)
%define SAVED_HAIR 0xE7C7EE8            ; u32: Mandy's last worn HAIR piece (0x864B03AE)
%define SAVED_HCOL 0xE7C7EEC            ; u32: Mandy's last worn HAIRCOL piece (0x83BC550A)
%define HAIR       0x864B03AE
%define HAIRCOL    0x83BC550A
%define WINDOW  900
%define POOL    0xDCECE80               ; ped pool: base +0, stride u32 +8, slot cap u32 +0xC
%define SLOTS   0xDCECE4C               ; ECS slots per entity
%define WORDS   0xDCECE58               ; ECS u16 component index
%define ECS     0xDCECE68               ; slot 7 pool: base +0x70, stride +0x78
%define JASON   0x072B3FF4              ; player_jason, model+0x174

; ---- from swapstream on_enter
enter:
        mov     r12, [rel RVA(PLAYER)]
        test    r12, r12
        jz      .leave
        mov     rax, [rel RVA(LASTPED)]
        cmp     r12, rax
        jne     .chg
        mov     ecx, [r12+0x9C]
        cmp     ecx, [rel RVA(LASTID)]
        je      .same
.chg:   test    rax, rax
        jz      .open
        mov     r11, rax
        call    other
        test    al, al
        jnz     .store
.open:  mov     dword [rel RVA(LEFT)], WINDOW
        xor     eax, eax
        mov     [rel RVA(TICK)], eax
        mov     [rel RVA(SAVED_HAIR)], rax      ; clear SAVED_HAIR + SAVED_HCOL on load
.store: mov     [rel RVA(LASTPED)], r12
        mov     eax, [r12+0x9C]
        mov     [rel RVA(LASTID)], eax
        jmp     .leave
.same:  cmp     dword [rel RVA(LEFT)], 0
        je      .dosync
        dec     dword [rel RVA(LEFT)]
        jmp     .leave
.dosync:
        call    sync
.leave: jmp     RVA(0x8F6A940)                  ; asm/companion.asm, then cave 2 at 0x8F69BB0

; al = 1 when r11 and r12 are the two protagonists and both peds are still the ones they were.
; A freed or reused ped fails the pool / entity / generation check and the caller opens the window.
; Preserves r11, r12.
other:
        mov     rcx, [rel RVA(POOL)]
        mov     rax, r11
        sub     rax, [rcx]
        jb      .no0
        cmp     dword [rcx+8], 0x100
        jne     .no0
        test    al, al
        jnz     .no0
        shr     rax, 8
        cmp     eax, [rcx+0xC]                  ; slot cap (0 rejects every index)
        jae     .no0
        mov     esi, eax                        ; pool slot
        mov     eax, [r11+0x9C]
        cmp     eax, [rel RVA(LASTID)]          ; must still be the exact same entity generation
        jne     .no0
        mov     edx, eax
        and     edx, 0x1FFFF
        cmp     edx, esi
        jne     .no0
        and     eax, 0x3E0000
        cmp     eax, 0x60000
        jne     .no0
        mov     rax, [r11+0x20]
        test    rax, rax
        jnz     .chk
.no0:   xor     eax, eax
        ret
.chk:   mov     rcx, MODEL
        cmp     qword [rax+0x220], rcx
        sete    r9b                             ; old ped is the replacement
        cmp     dword [rax+0x174], JASON
        sete    r8b                             ; old ped is Jason
        mov     rax, [r12+0x20]
        test    rax, rax
        jz      .no
        cmp     qword [rax+0x220], rcx
        sete    dl                              ; new ped is the replacement
        cmp     dword [rax+0x174], JASON
        sete    r10b                            ; new ped is Jason
        cmp     r9b, dl
        je      .no                             ; both the replacement (a reload) or neither
        test    r9b, r9b
        jz      .oldjason
        test    r10b, r10b                      ; replacement -> Jason
        jz      .no
.yes:   mov     al, 1
        ret
.oldjason:
        test    r8b, r8b
        jz      .no
        test    dl, dl                          ; Jason -> replacement
        jnz     .yes
.no:    xor     eax, eax
        ret

; worn pieces -> slot 7, so the switch rebuild keeps them. Jason returns immediately. Preserves r12.
sync:
        mov     rax, [r12+0x20]
        test    rax, rax
        jz      .bail
        mov     rcx, MODEL
        cmp     qword [rax+0x220], rcx
        jne     .bail
        mov     eax, [r12+0x9C]
        mov     edx, eax
        and     edx, 0x3E0000
        cmp     edx, 0x60000
        jne     .bail
        push    rbx
        push    r14
        and     eax, 0x1FFFF
        mov     ecx, [rel RVA(SLOTS)]
        imul    eax, ecx
        add     eax, 7                          ; appearance component
        mov     rcx, [rel RVA(WORDS)]
        movzx   eax, word [rcx+rax*2]
        cmp     eax, 0xFFFF
        je      .out
        mov     rcx, [rel RVA(ECS)]
        mov     rdx, [rcx+0x78]
        imul    rax, rdx
        add     rax, [rcx+0x70]
        mov     r8, rax
        mov     ebx, [r8+0xC8]                  ; live piece count (0 ends the walk)
        cmp     ebx, 80
        ja      .out
        mov     r14d, [r8+0x160]                ; saved-entry count
        cmp     r14d, 80
        ja      .out
        xor     r10d, r10d
.loop:  cmp     r10d, ebx
        jae     .out
        mov     eax, r10d
        shr     eax, 4
        mov     rdx, [r8+rax*8+0xD0]
        test    rdx, rdx
        jz      .next
        mov     eax, r10d
        and     eax, 15
        lea     rdx, [rdx+rax*8]
        cmp     byte [rdx], 4
        jne     .next
        movzx   eax, byte [rdx+3]               ; table slot
        cmp     eax, r14d
        jae     .next
        mov     r11d, [rdx+4]                   ; piece id
        xor     edx, edx
        push    3
        pop     rcx
        div     ecx                             ; eax = slot / 3, edx = slot % 3
        mov     rcx, [r8+rax*8+0x168]
        test    rcx, rcx
        jz      .next
        imul    esi, edx, 0x28
        mov     rdi, [rcx+rsi+8]                ; descriptor (skip entry+0x50 to avoid temporary-piece flicker)
        test    rdi, rdi
        jz      .next
        mov     eax, [rdi+0xC]                  ; category
        cmp     eax, HAIR
        jne     .chc
        mov     [rel RVA(SAVED_HAIR)], r11d
.chc:   cmp     eax, HAIRCOL
        jne     .wr
        mov     [rel RVA(SAVED_HCOL)], r11d
.wr:    cmp     dword [rdi], r11d
        je      .next
        mov     dword [rdi], r11d
.next:  inc     r10d
        jmp     .loop
.out:   pop     r14
        pop     rbx
.bail:  ret
