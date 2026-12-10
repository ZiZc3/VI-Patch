; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: NPC interaction.
; Build: nasm -f bin -o identity.bin identity.asm
;
; Cave 1 makes Lucia's model slot point at Mandy and writes Lucia's name at model+0x60, but the
; story character id at model+0x174 stays Mandy's. NPC prompts (square / circle while focused)
; match that id against player_lucia (0xD058819F) and do nothing when it does not match.
; The asset names at +0x68 / +0x218 / +0x21C stay cs_mandy: those are what the head and hair load from.
; Entered from 0x8F69799 (8 bytes replaced with jmp here). rsi = Mandy's model info, rax = Lucia's
; registry slot, r9d = Mandy's model index. Then the original exit 0x113C291.

bits 64
org 0x8F6B4C0

        cmp     dword [rax], r9d
        je      .id
        mov     dword [rax], r9d
.id:    mov     dword [rsi+0x174], 0xD058819F
        jmp     0x113C291
