; GTA VI (PPSA38500 v01.002.001) Mandy / Vicky replaces Lucia 1.1: loaded saves (issue #110).
; Build: nasm -f bin -o swapstream_mandy.bin swapstream.asm
;        nasm -f bin -DVICKY -o swapstream_vicky.bin swapstream.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; On a loaded save the game scripts dress the player in the saved look (Lucia's head, hair, body and clothes,
; one item set) 0.5..4 s after the swapped ped is created, over the replacement's own look. Cave 2 (0x8F69B80, run
; from native 0x6C7C270 about 45 times a second) dresses the ped in the replacement's default outfit (Mandy
; 0x8241E9C0 / Vicky 0xEFF6B078, which brings back her head and body sets too) only when (1) an item's set is one of
; the replacement's outfits or 0x42DE0674, and (2) the outfit and the base set 0xDE172CC1 are resident and no
; appearance instance still has the outfit pending. Console probes (2026-12-01): an autosave's look came with set
; 0x42DE0674 and was replaced; a manual save's look came with sets 0xEF6B60A4 / 0x77FF70B6, never matched (1), and
; Lucia stayed. After a saved look the outfit is also streamed out, so (2) fails and cave 2 never asks for it.
;
; Fix, three jumps into this cave (each over whole instructions of cave 2) and, in the Mandy
; build only, the default-outfit put:
;   0x8F69BA9 on_enter  (mov r12,[0xDCDBCB0], 7 bytes): the Mandy build jumps to asm/wardrobe.asm. That cave
;                       opens the window of WINDOW cave 2 runs (~20 s) on a load. A switch between the two
;                       protagonists leaves it closed, and while it is closed her worn pieces are copied into
;                       the appearance table the switch rebuilds from. Its tail is asm/companion.asm, which
;                       while Jason is the player points r12 at Mandy so this same pass streams and
;                       dresses her. The Vicky build keeps the 1.1 on_enter
;                       and opens the window on any new player ped. Every run counts the window down.
;   0x8F69E8E classify  (test eax,eax / je / cmp eax,r15d, 7 bytes; cave 2's "is this item's set foreign" helper,
;                       ZF=1 = foreign): inside the window every set but 0 and the default outfit is foreign, so any
;                       look without the default outfit is replaced (cave 2 already leaves a ped that wears the
;                       default outfit alone). Outside the window, the Mandy build treats only 0x42DE0674 (autosave)
;                       as foreign and skips cave 2's catalog loop (0x8F69E9E), so Lucia's merged 272 story/mission
;                       outfits (asm/outfits.asm) and No clothing are never overwritten back to 0x8241E9C0.
;                       The Vicky build keeps cave 2's own rule.
;   0x8F69E48 the Mandy build's default-outfit put is asm/loadclothes.asm: after the outfit is
;                       queued, the saved clothing slots are queued on the same request. Vicky keeps
;                       the plain put. The load window is unchanged.
;   0x8F69B8C on_zero   (jmp 0x1050, 5 bytes; Mandy build only at +0xA1, with cave 2's exit at 0x8F69E89 jumping
;                       directly to 0x1050): when [PLAYER] drops to 0 during a pause-menu load teardown, clear
;                       LASTPED, LASTID and TICK so the next load opens the window and streams immediately.
;   0x8F69CAF check_def (cmp eax,r15d / je 0x8F69E6C, 9 bytes; Mandy build only at +0xC5): when FORCE == 2 (core
;                       skin pieces missing), do not bail on a leftover default-outfit slot and force a redress pass.
;   0x8F69D5C not_ready (lea rdi,[0xB0F8B50], 7 bytes; cave 2's exit when (2) fails): unlock as the original, then on
;                       every EVERY-th pass (16 in Mandy, 64 in Vicky; first pass included, reset on load/put)
;                       request the outfit stream the way No clothing's re-dress does (0x8F6A08F): 0x2D509D0(model
;                       name hash, &id) and, if the model is known, 0x1908520(.., asset, 6, 1, 1, &out) under the
;                       native's mutex 0xE6B6F10 (recursive: the native already holds it).
; State (bss tail, zero at start; VI-Patch uses 0xE7C7D00.., Freecam 0xE7C7E00..7F, 120 Hz ..EB7):
;   u32 0xE7C7EC0 not-ready passes, u64 0xE7C7EC8 last player ped, u32 0xE7C7ED0 window runs left,
;   u32 0xE7C7ED8 force mode (Mandy: 1 = companion, 2 = missing core skin), u32 0xE7C7EE0 last player entity id.
; No data in the cave (execute-only pages): constants are immediates.

bits 64
%ifndef CAVE
%define CAVE 0x8F6AC00
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%ifdef VICKY
%define MODEL 0x63073D1EE4A0783A        ; cs_vicki name hash (cave 1)
%define ASSET 0xC9754ACF                ; outfit stream asset (No clothing, Vicky)
%define EVERY 64
%else
%define MODEL 0x95460BFDB3907738        ; Mandy name hash (cave 1)
%define ASSET 0xEFE7506B                ; outfit stream asset (No clothing, Mandy)
%define EVERY 16
%endif
%define TICK   0xE7C7EC0
%define LASTPED 0xE7C7EC8
%define LEFT   0xE7C7ED0
%define FORCE  0xE7C7ED8
%define LASTID 0xE7C7EE0
%define AUTOSAVE 0x42DE0674
%define WINDOW 900                      ; cave 2 runs (~45 a second)

; ---- +0x00, from 0x8F69D5C, inside cave 2: rsp = 0 mod 16, the native's mutex and cave 2's 0xB0F8B50 held;
; callee-saved registers are cave 2's and are left alone.
not_ready:
        lea     rdi, [rel RVA(0xB0F8B50)]
        call    RVA(0x1000)                     ; unlock 0xB0F8B50 (the replaced instruction + the call after it)
        mov     eax, [rel RVA(TICK)]
        inc     dword [rel RVA(TICK)]
        test    eax, EVERY - 1
        jnz     .out
        call    request
.out:   jmp     RVA(0x8F69E6C)                  ; cave 2's exit, as before

; request the outfit stream (same calls and arguments as No clothing's re-dress 0x8F6A08F)
request:
        sub     rsp, 0x48                       ; 0x40 of locals, rsp = 0 mod 16 at the calls
        xor     eax, eax
%ifdef VICKY
        mov     [rsp], rax
        mov     [rsp + 0x08], rax
        mov     [rsp + 0x10], rax
        mov     [rsp + 0x18], rax
        mov     [rsp + 0x20], rax
        mov     [rsp + 0x28], rax
        mov     [rsp + 0x30], rax
        mov     [rsp + 0x38], rax
%else
        mov     rdi, rsp
        push    8
        pop     rcx
        rep     stosq
%endif
        mov     rdi, MODEL
        lea     rsi, [rsp + 0x18]
        xor     edx, edx
        call    RVA(0x2D509D0)
        test    rax, rax
        jz      .done
        lea     rdi, [rel RVA(0xE6B6F10)]
        call    RVA(0x1050)                     ; lock
        lea     rax, [rsp + 0x20]
        push    rax                             ; arg 8
        push    1                               ; arg 7
        lea     rdi, [rsp + 0x10]
        lea     rsi, [rsp + 0x28]
        lea     rdx, [rsp + 0x18]
        mov     ecx, ASSET
        mov     r8d, 6
        mov     r9d, 1
        call    RVA(0x1908520)
        add     rsp, 0x10
        lea     rdi, [rel RVA(0xE6B6F10)]
        call    RVA(0x1000)                     ; unlock
.done:  add     rsp, 0x48
        ret

%ifndef VICKY
; ---- packed before +0xC0, from 0x8F69B8C when [PLAYER] == 0 (e.g. pause-menu load teardown):
; clear cached player identity and reset TICK so the next load opens the window and streams immediately.
on_zero:
        xor     eax, eax
        mov     [rel RVA(LASTPED)], rax
        mov     [rel RVA(LASTID)], eax
        mov     [rel RVA(TICK)], eax
        jmp     RVA(0x1050)
%endif

        times 0xC0 - ($ - $$) db 0xCC
; ---- +0xC0, from 0x8F69BA9 (after cave 2's lock call: rax rcx rdx rsi rdi r8-r11 and flags are free; test r12,r12
; follows)
%ifdef VICKY
on_enter:
        mov     r12, [rel RVA(0xDCDBCB0)]       ; the replaced instruction: player ped
        cmp     r12, [rel RVA(LASTPED)]
        je      .same
        mov     [rel RVA(LASTPED)], r12         ; new player ped (a load, a character switch): open the window
        mov     dword [rel RVA(LEFT)], WINDOW
        jmp     RVA(0x8F69BB0)
.same:  cmp     dword [rel RVA(LEFT)], 0
        je      .back
        dec     dword [rel RVA(LEFT)]
.back:  jmp     RVA(0x8F69BB0)
%else
on_enter:
        jmp     0x8F6B992                       ; asm/wardrobe.asm: r12 = player ped, then back to 0x8F69BB0.
                                                ; rsp is 0 mod 16 here (cave 2 has just returned from its lock call).

; ---- +0xC5 (packed before +0x100), from 0x8F69CAF (9 bytes: cmp eax,r15d / je 0x8F69E6C): when FORCE == 2
; (core skin pieces missing), do not bail on a leftover default-outfit slot and force a redress pass.
check_def:
        cmp     dword [rel RVA(FORCE)], 2
        je      .repair
        cmp     eax, r15d
        je      RVA(0x8F69E6C)
        jmp     RVA(0x8F69CB8)
.repair:
        mov     ebp, 1
        jmp     RVA(0x8F69CC4)
%endif

        times 0x100 - ($ - $$) db 0xCC
; ---- +0x100, from 0x8F69E8E: cave 2's helper (called; eax = an item's set, r15d = default outfit; may change ecx,
; edx and flags; ZF=1 = foreign). Every other register is the caller's.
classify:
        test    eax, eax
        jz      .ok
        cmp     eax, r15d
        je      .ok
%ifdef VICKY
        cmp     dword [rel RVA(LEFT)], 0
        je      RVA(0x8F69E97)                  ; outside the window: cave 2's own rule (0x42DE0674 / own outfits)
%else
        cmp     dword [rel RVA(LEFT)], 0
        jne     .foreign
        cmp     dword [rel RVA(FORCE)], 0       ; asm/companion.asm: companion or missing core skin
        jne     .foreign
        cmp     eax, AUTOSAVE                   ; closed window, skin intact: only autosave is foreign
        jne     .ok
.foreign:
%endif
        cmp     eax, eax                        ; foreign (ZF=1)
        ret
.ok:    jmp     RVA(0x8F69EB6)                  ; or ecx,1 / ret (ZF=0)
