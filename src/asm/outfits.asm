; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: merge Lucia's outfits into Mandy's outfit catalog.
; Build: nasm -f bin -o outfits.bin outfits.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; The per-ped outfit table at [0xB10C730] (open-addressing hash map, 0x18-byte entries, keyed by
; CPedModelInfo+0x21C) holds 272 story/mission outfits for Lucia (0xE472B687) and only 9 NPC outfits
; for cs_mandy (0xD7C0CDFF), with zero overlap. All 272 of Lucia's outfit sets are already resident in
; the global outfit-set DB ([0xE55FB70]). When a mission script requests or applies one of Lucia's
; outfits by asset hash or index, the engine resolves player_lucia -> Mandy's CPedModelInfo -> +0x21C
; (0xD7C0CDFF) and looks it up in [0xB10C730], failing because none of Lucia's 272 outfits are there.
;
; Called as a subroutine (rsp = 8 mod 16) from both asm/profile.asm (during boot/load) and
; asm/companion.asm (in-world ticks, covering post-load init and mid-session patch activation).
; Allocates (lcnt + mcnt) * 0x20 bytes via 0x5D0100, copies Lucia's entries into [0..lcnt-1]
; (preserving exact index parity for index-based lookups like 0x5C2F2D0) and appends Mandy's entries
; at [lcnt..lcnt+mcnt-1] with flags (+0x18) cleared so default-outfit scans (0x6E740C7) still see only
; Lucia[0], then publishes ptr before capacity/count. Preserves rbx, rbp, r12-r15.
; No data in the cave (execute-only pages).

bits 64
%ifndef CAVE
%define CAVE 0x8F6AD2A
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define OTAB      0xB10C730
%define ALLOC     0x5D0100
%define LUCIA_KEY 0xE472B687
%define MANDY_KEY 0xD7C0CDFF

outfits:
        mov     rax, [rel RVA(OTAB)]
        test    rax, rax
        jz      .exit
        mov     r8d, [rax]                      ; table capacity (power of 2)
        sub     r8d, 1                          ; mask = cap - 1 (CF=1 if cap == 0)
        jc      .exit
        mov     r9, [rax + 8]                   ; entry array (stride 0x18)
        test    r9, r9
        jz      .exit
        mov     edx, LUCIA_KEY
        call    find
        test    rax, rax
        jz      .exit
        mov     r10, rax                        ; r10 = Lucia catalog entry
        mov     edx, MANDY_KEY
        call    find
        test    rax, rax
        jz      .exit
        mov     ecx, [r10 + 0x0C]               ; lcnt (272)
        mov     edx, [rax + 0x0C]               ; mcnt (9)
        test    edx, edx
        jz      .exit
        cmp     edx, ecx                        ; already merged (mcnt >= lcnt)? (also rejects lcnt == 0)
        jb      .merge
.exit:  ret

.merge: push    rbx                             ; 3 pushes keep rsp = 0 (mod 16) from call entry
        push    rbp
        push    rax                             ; align rsp (slot unused)
        mov     rbx, r10                        ; rbx = Lucia catalog entry
        mov     rbp, rax                        ; rbp = Mandy catalog entry
        lea     edi, [rcx + rdx]                ; total = lcnt + mcnt
        shl     rdi, 5                          ; total * 0x20 bytes
        push    16
        pop     rsi                             ; alignment = 16
        call    RVA(ALLOC)
        test    rax, rax
        jz      .pop
        mov     rdi, rax                        ; dst = new array
        mov     rsi, [rbx + 0x10]               ; src = Lucia items
        mov     ecx, [rbx + 0x0C]
        shl     ecx, 2                          ; lcnt * 4 qwords
        rep     movsq
        mov     rdx, rdi                        ; start of appended Mandy entries
        mov     rsi, [rbp + 0x10]               ; src = Mandy items
        mov     ecx, [rbp + 0x0C]
        shl     ecx, 2                          ; mcnt * 4 qwords
        rep     movsq
        mov     ecx, [rbp + 0x0C]
.clr:   and     dword [rdx + 0x18], 0           ; clear flags on appended Mandy entries
        add     rdx, 0x20
        dec     ecx
        jnz     .clr
        mov     ecx, [rbx + 0x0C]
        add     ecx, [rbp + 0x0C]               ; total = lcnt + mcnt
        mov     [rbp + 0x10], rax               ; publish ptr before cap/cnt
        mov     [rbp + 0x08], ecx
        mov     [rbp + 0x0C], ecx
.pop:   pop     rcx
        pop     rbp
        pop     rbx
        ret

; Lookup edx in open-addressing map r9 (mask r8d, stride 0x18). Preserves r8-r10.
find:   mov     ecx, edx
        and     ecx, r8d
        mov     r11d, r8d
.loop:  lea     rax, [rcx + rcx*2]
        lea     rax, [r9 + rax*8]
        cmp     dword [rax], 0
        je      .none
        cmp     [rax], edx
        je      .hit
        inc     ecx
        and     ecx, r8d
        dec     r11d
        jns     .loop
.none:  xor     eax, eax
.hit:   ret
