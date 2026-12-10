; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: her companion look while Jason is the player.
; Build: nasm -f bin -o companion.bin companion.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; Cave 2 dresses only the ped wardrobe left in r12, which is the player. On a launch as Jason
; that ped is Jason, his model has none of Mandy's outfits, and cave 2 returns. Nobody requests
; her outfit stream and nobody puts her head, hair or body on the companion, so those composites
; stay unbound: no head, no hair, and often no body texture. The clothes she is wearing are
; still in her appearance table. Switching to her finally runs cave 2, the load window is closed,
; and a saved set that is still foreign is replaced by the default outfit alone.
;
; asm/wardrobe.asm jumps here. r12 is the player and rsp is what cave 2 wants at 0x8F69BB0
; (0 mod 16). rbx, rbp and r13-r15 are cave 2's. When the player is Jason, the other protagonist
; is Mandy, and she is not already wearing the default outfit, r12 becomes her for this one pass
; and u32 FORCE is set. Classify then marks every other set foreign, and asm/loadclothes.asm puts
; her saved clothing back onto the same request as the default outfit. The next pass sees that
; outfit on a slot and leaves r12 as Jason. No calls: rsp stays as it arrived.
;
; Loading a save from the pause menu wipes her table and then frees the ped while this is still
; running. Cave 2 calls through r12's vtable, so handing it that ped crashes. u8 RELOAD is set
; for a window that was opened from a ped that already existed, and r12 stays the player until
; the window closes. An empty table during steady play is that wipe starting, and is left alone.
; A pool slot is used only when its entity id still names that slot. The stride on this eboot
; is 0x100. The companion ped is not cached: the pool is small enough to walk each pass.

bits 64
%ifndef CAVE
%define CAVE 0x8F6A940
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define FORCE   0xE7C7ED8
%define RELOAD  0xE7C7EE8
%define LEFT    0xE7C7ED0
%define MODEL   0x95460BFDB3907738
%define LUCIA   0xD058819F
%define JASON   0x072B3FF4
%define OUTFIT  0x8241E9C0
%define POOL    0xDCECE80
%define SLOTS   0xDCECE4C
%define WORDS   0xDCECE58
%define ECS     0xDCECE68
%define BACK    0x8F69BB0

        mov     dword [rel RVA(FORCE)], 0
        cmp     dword [rel RVA(LEFT)], 0
        je      .run
        cmp     byte [rel RVA(RELOAD)], 0
        jne     .back
.run:   test    r12, r12
        jz      .back
        mov     rax, [r12 + 0x20]
        test    rax, rax
        jz      .back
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
        test    edi, edi
        jz      .back
        cmp     edi, 2048
        ja      .back
        mov     rax, r12
        sub     rax, r9
        jb      .back
        test    al, al
        jnz     .back
        shr     eax, 8
        cmp     eax, edi
        jae     .back
        mov     edx, [r12 + 0x9C]
        and     edx, 0x1FFFF
        cmp     edx, eax
        jne     .back
        xor     esi, esi
.next:  cmp     esi, edi
        jae     .back
        mov     r10, rsi
        shl     r10, 8
        add     r10, r9
        mov     eax, [r10 + 0x9C]
        mov     edx, eax
        and     edx, 0x1FFFF
        cmp     edx, esi
        jne     .step
        and     eax, 0x3E0000
        cmp     eax, 0x60000
        jne     .step
        mov     rax, [r10 + 0x20]
        test    rax, rax
        jz      .step
        mov     rcx, MODEL
        cmp     qword [rax + 0x220], rcx
        jne     .step
        cmp     dword [rax + 0x174], LUCIA
        jne     .step
        jmp     .sets
.step:  inc     esi
        jmp     .next
.sets:  mov     eax, [r10 + 0x9C]
        and     eax, 0x1FFFF
        mov     ecx, [rel RVA(SLOTS)]
        imul    eax, ecx
        add     eax, 7
        mov     rcx, [rel RVA(WORDS)]
        movzx   eax, word [rcx + rax*2]
        cmp     eax, 0xFFFF
        je      .empty
        mov     rcx, [rel RVA(ECS)]
        test    rcx, rcx
        jz      .empty
        mov     rdx, [rcx + 0x78]
        test    rdx, rdx
        jz      .empty
        imul    rax, rdx
        add     rax, [rcx + 0x70]
        mov     r8, rax
        mov     ecx, [r8 + 0x160]
        cmp     ecx, 80
        ja      .back
        xor     r11d, r11d
        xor     esi, esi
.slot:  cmp     esi, ecx
        jae     .saw
        mov     eax, esi
        mov     edx, 0xAAAAAAAB
        imul    rax, rdx
        shr     rax, 0x21
        lea     edx, [eax + eax*2]
        mov     r9d, esi
        sub     r9d, edx
        mov     rdx, [r8 + rax*8 + 0x168]
        test    rdx, rdx
        jz      .slotn
        imul    r9d, r9d, 0x28
        mov     rdx, [rdx + r9 + 8]
        test    rdx, rdx
        jz      .slotn
        mov     r11d, 1
        cmp     dword [rdx + 0x10], OUTFIT
        je      .back
.slotn: inc     esi
        jmp     .slot
.saw:   test    r11d, r11d
        jnz     .need
.empty: cmp     dword [rel RVA(LEFT)], 0
        je      .back
.need:  mov     rax, [r10]
        test    rax, rax
        jz      .back
        mov     r12, r10
        mov     dword [rel RVA(FORCE)], 1
.back:  jmp     RVA(BACK)
