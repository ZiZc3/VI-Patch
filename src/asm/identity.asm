; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: NPC interaction and Lucia index capture.
; Build: nasm -f bin -o identity.bin identity.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; Cave 1 makes Lucia's model slot point at Mandy and writes Lucia's name at model+0x60, but the
; story character id at model+0x174 stays Mandy's. NPC prompts (square / circle while focused)
; match that id against player_lucia (0xD058819F) and do nothing when it does not match.
; The asset names at +0x68 / +0x218 / +0x21C / +0x220 stay cs_mandy: those are what the head,
; hair, and outfits load from.
;
; Before overwriting Lucia's registry slot [rax] with Mandy's model index r9d, stash Lucia's
; original model index at u32 0xE7C7EE4. Then pass the masked index in ecx to asm/profile.asm
; (0x8F6B661) to copy Lucia's health, personality, motion, melee, and combat fields onto Mandy's
; CPedModelInfo.
;
; Entered from 0x8F69799 (8 bytes replaced with jmp here). rsi = Mandy's model info,
; rax = Lucia's registry slot, r9d = Mandy's model index.

bits 64
%ifndef CAVE
%define CAVE 0x8F6B4C0
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define LUCIA     0xD058819F
%define LUCIA_IDX 0xE7C7EE4
%define PROFILE   0x8F6B661
%define EXIT      0x113C291

        mov     dword [rsi + 0x174], LUCIA
        mov     ecx, [rax]
        cmp     ecx, r9d
        je      .load
        mov     [rax], r9d
        mov     [rel RVA(LUCIA_IDX)], ecx
        jmp     short .chk
.load:  mov     ecx, [rel RVA(LUCIA_IDX)]
.chk:   and     ecx, 0x3FFFFF
        jz      .exit
        cmp     ecx, 0x3FFFFF
        je      .exit
        jmp     RVA(PROFILE)
.exit:  jmp     RVA(EXIT)
