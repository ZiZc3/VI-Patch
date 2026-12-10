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
; The tail jumps to asm/companion.asm. When the player is Jason that cave points r12 at Mandy
; for this pass, so cave 2 streams her outfit and dresses the companion instead of returning
; on Jason's model. r12 is otherwise still the player.
;
; Opening the window because the previous ped was real (a load, including from the pause menu)
; sets u8 RELOAD. companion.asm then leaves r12 as the player until that window closes. The
; first ped, and a ped that appears after the pointer was empty, clears it.

bits 64
%ifndef CAVE
%define CAVE 0x8F6B992
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define MODEL  0x95460BFDB3907738   ; cs_mandy name hash, model+0x220
%define PLAYER  0xDCDBCB0
%define LASTPED 0xE7C7EC8
%define LEFT    0xE7C7ED0
%define WINDOW  900
%define POOL    0xDCECE80               ; ped pool: base +0, stride u32 +8, slot cap u32 +0xC
%define SLOTS   0xDCECE4C               ; ECS slots per entity
%define WORDS   0xDCECE58               ; ECS u16 component index
%define ECS     0xDCECE68               ; slot 7 pool: base +0x70, stride +0x78
%define JASON   0x072B3FF4              ; player_jason, model+0x174
%define RELOAD  0xE7C7EE8               ; u8: this window is a load from a ped that already existed

; ---- from swapstream on_enter
enter:
        mov     r12, [rel RVA(PLAYER)]
        sub     rsp, 8                          ; rsp was 0 mod 16; the calls want 8
        mov     rax, [rel RVA(LASTPED)]
        cmp     r12, rax
        je      .same
        test    rax, rax
        jz      .fresh
        mov     r11, rax
        call    other
        test    al, al
        jnz     .store
        mov     byte [rel RVA(RELOAD)], 1
        jmp     .open
.fresh: mov     byte [rel RVA(RELOAD)], 0
.open:  mov     dword [rel RVA(LEFT)], WINDOW
.store: mov     [rel RVA(LASTPED)], r12
        jmp     .leave
.same:  cmp     dword [rel RVA(LEFT)], 0
        je      .dosync
        dec     dword [rel RVA(LEFT)]
        jmp     .leave
.dosync:
        call    sync
.leave: add     rsp, 8
        jmp     RVA(0x8F6A940)                  ; asm/companion.asm, then cave 2 at 0x8F69BB0

; al = 1 when r11 and r12 are the two protagonists and both peds are still the ones they were.
; A freed or reused ped fails the pool / entity check and the caller opens the window. Preserves r11, r12.
other:
        mov     rcx, [rel RVA(POOL)]
        mov     rax, r11
        sub     rax, [rcx]
        jb      .no
        mov     esi, [rcx+8]
        test    esi, esi
        jz      .no
        xor     edx, edx
        div     rsi
        test    rdx, rdx
        jnz     .no
        cmp     eax, [rcx+0xC]                  ; slot cap (0 rejects every index)
        jae     .no
        mov     r10d, eax                       ; pool slot
        mov     eax, [r11+0x9C]
        mov     edx, eax
        and     edx, 0x1FFFF
        cmp     edx, r10d
        jne     .no
        and     eax, 0x3E0000
        cmp     eax, 0x60000
        jne     .no
        mov     rax, [r11+0x20]
        test    rax, rax
        jz      .no
        mov     rcx, MODEL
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
        test    r12, r12
        jz      .bail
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
        mov     esi, eax
        mov     edi, 0xAAAAAAAB
        imul    rsi, rdi
        shr     rsi, 0x21                       ; slot / 3
        lea     ecx, [rsi+rsi*2]
        sub     eax, ecx                        ; slot % 3
        mov     rcx, [r8+rsi*8+0x168]
        test    rcx, rcx
        jz      .next
        imul    eax, eax, 0x28
        mov     esi, eax
        mov     rax, [rcx+rsi]                  ; entry
        mov     rdi, [rcx+rsi+8]                ; descriptor
        test    rax, rax
        jz      .desc
        cmp     dword [rax+0x50], r11d
        je      .desc
        mov     dword [rax+0x50], r11d
.desc:  test    rdi, rdi
        jz      .next
        cmp     dword [rdi], r11d
        je      .next
        mov     dword [rdi], r11d
.next:  inc     r10d
        jmp     .loop
.out:   pop     r14
        pop     rbx
.bail:  ret
