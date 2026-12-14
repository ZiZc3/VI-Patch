; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: protagonist health, melee, and targeting profile.
; Build: nasm -f bin -o profile.bin profile.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; Entered from asm/identity.asm (0x8F6B4C0) with rsi = Mandy's CPedModelInfo* and ecx = Lucia's
; original masked model index (1..0x3FFFFE). Resolves Lucia's original CPedModelInfo* via the
; model-info bitmask (0xE758078) and array (0xE758058 / stride 0xE758060), then copies Lucia's
; gameplay profile onto Mandy's CPedModelInfo once both pointer fields (+0x1C0 health/stamina/core
; config and +0x1D8 PedPersonality) are initialized, leaving all cs_mandy visual/asset fields alone:
;   +0x110..+0x118  protagonist locomotion and action clipset hashes (lucia vs NPC/gen_female)
;   +0x11C          protagonist gameplay config hash (0x44A6ED03 vs DEFAULT)
;   +0x1C0          CPedHealthInfo* (200 HP + tiers, player stamina/regen & core vs NPC 150 HP / NULL core)
;   +0x1D4, +0x1D8  PedPersonality hash & pointer (player vs NPC)
;   +0x228, +0x22C  MotionTaskDataSet (PLAYER_ZERO vs STANDARD_PED) & PedCapsule (standard_player_female)
;   +0x244          combat/decision profile hash (protagonist vs civ)
;   +0x25C          melee combatant fighting style hash (Lucia's moveset vs generic NPC)
;   +0x294          ped flags (clears ambient bit 0x02 and cutscene bit 0x20000 to match Lucia)
;
; Once both models are initialized (whether freshly applied or already applied), calls
; asm/outfits.asm (0x8F6AD2A) so Lucia's outfit catalog is merged into Mandy's entry in [0xB10C730],
; then exits to 0x113C291. No data in the cave (execute-only pages).

bits 64
%ifndef CAVE
%define CAVE 0x8F6B661
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define ARRBASE  0xE758058
%define ARRSTR   0xE758060
%define ARRBIT   0xE758078
%define OUTFITS  0x8F6AD2A
%define EXIT     0x113C291

        mov     rdx, [rel RVA(ARRBIT)]
        bt      dword [rdx], ecx
        jae     .exit
        mov     rdx, [rel RVA(ARRBASE)]
        mov     eax, [rel RVA(ARRSTR)]
        imul    rcx, rax
        mov     rdi, [rdx + rcx]
        test    rdi, rdi
        jz      .exit
        add     rdi, 0x220
        add     rsi, 0x220
        mov     rdx, [rdi - 0x60]       ; +0x1C0: CPedHealthInfo*
        test    rdx, rdx
        jz      .exit
        mov     rcx, [rdi - 0x48]       ; +0x1D8: PedPersonality*
        test    rcx, rcx
        jz      .exit
        cmp     [rsi - 0x60], rdx
        jne     .apply
        cmp     [rsi - 0x48], rcx
        je      .outfits
.apply: mov     [rsi - 0x60], rdx       ; +0x1C0: CPedHealthInfo*
        mov     [rsi - 0x48], rcx       ; +0x1D8: PedPersonality*
        movups  xmm0, [rdi - 0x110]     ; +0x110..+0x11C (16 bytes)
        movups  [rsi - 0x110], xmm0
        mov     eax, [rdi - 0x4C]       ; +0x1D4
        mov     [rsi - 0x4C], eax
        mov     rax, [rdi + 0x08]       ; +0x228, +0x22C
        mov     [rsi + 0x08], rax
        mov     eax, [rdi + 0x24]       ; +0x244
        mov     [rsi + 0x24], eax
        mov     eax, [rdi + 0x3C]       ; +0x25C
        mov     [rsi + 0x3C], eax
        mov     eax, [rdi + 0x74]       ; +0x294
        mov     [rsi + 0x74], eax
.outfits:
        call    RVA(OUTFITS)
.exit:  jmp     RVA(EXIT)
