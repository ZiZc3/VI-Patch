; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: keep body textures across clothing & mission outfit changes.
; Build: nasm -f bin -o skinsave.bin skinsave.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; Two entry points share put_skin (which puts Mandy's 6 skin/hair pieces onto an outfit request and clears
; LEFT when Mandy's head put succeeds, so an open load window does not overwrite a freshly applied scripted
; or wardrobe outfit):
;   1. +0x00 (0x8F6B3D0), called in place of `call 0x5C349E0` at 0x5C4C531 inside 0x5C4C4A0 (the Lucia-only
;      branch used by 0x5C4C215 and 0x6BB889D when an outfit is applied without look-rules): executes the
;      replaced put (0x1058A252), then calls put_skin with esi = ebx (outfit handle).
;   2. +0x30 (0x8F6B400), jumped to from the look-rules epilogue at 0x5C4A368 (7 bytes: mov eax,r14d /
;      lea rsp,[rbp-0x28]): when the ped at [rbx+0x88] is Mandy (model+0x220 == 0x95460BFDB3907738), calls
;      put_skin with esi = [rbx+8], then runs the epilogue and returns to 0x5C4A36F.
;
; rbx, rbp and r12-r15 are preserved. Execute-only page: piece ids are immediates.

bits 64
%ifndef CAVE
%define CAVE 0x8F6B3D0
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define MODEL  0x95460BFDB3907738
%define PUT    0x5C349E0
%define LEFT   0xE7C7ED0

; ---- +0x00 (0x8F6B3D0): called from 0x5C4C531 (0x5C4C4A0, player_lucia branch). rsp = 8 (mod 16).
nolook:
        sub     rsp, 8
        call    RVA(PUT)                        ; replaced put (0x1058A252)
        mov     esi, ebx                        ; outfit handle
        call    put_skin
        add     rsp, 8
        ret

; Entered by call with rsp = 8 (mod 16). Caller's pair is at [rsp + 8].
put_one:
        sub     rsp, 8
        lea     rdi, [rsp + 0x10]
        mov     esi, r12d
        xor     edx, edx
        xor     ecx, ecx
        call    RVA(PUT)
        add     rsp, 8
        ret

        times 0x30 - ($ - $$) db 0xCC
; ---- +0x30 (0x8F6B400): jumped to from look-rules epilogue 0x5C4A368.
look_rules:
        mov     r11, [rbx + 0x88]
        test    r11, r11
        jz      .back
        mov     r11, [r11 + 0x20]
        test    r11, r11
        jz      .back
        mov     rax, MODEL
        cmp     qword [r11 + 0x220], rax
        jne     .back
        mov     esi, [rbx + 8]                  ; outfit handle
        call    put_skin
.back:  mov     eax, r14d
        lea     rsp, [rbp - 0x28]
        jmp     RVA(0x5C4A36F)

; Put Mandy's 6 core skin/hair pieces onto outfit handle esi. Aligns rsp safely (look-rules uses dynamic stack).
; Preserves rbx, rbp, r12-r15, rsp.
put_skin:
        push    rbp
        mov     rbp, rsp
        push    r12
        and     rsp, -16
        sub     rsp, 0x10                       ; rsp = 0 (mod 16), pair at [rsp]
        mov     r12d, esi
        mov     dword [rsp + 4], 0x44E21C90
        mov     dword [rsp], 0xDA41B1AE         ; heads
        call    put_one
        test    al, al
        jz      .eyes
        mov     dword [rel RVA(LEFT)], 0        ; Mandy's .ymt is resident & applied: close load window
.eyes:  mov     dword [rsp], 0x9342C964         ; eyes
        call    put_one
        mov     dword [rsp], 0x806B7D17         ; bodyuppers
        call    put_one
        mov     dword [rsp], 0x2D338191         ; bodylowers
        call    put_one
        mov     dword [rsp], 0x4F8B73EB         ; hair
        call    put_one
        mov     dword [rsp], 0x5D788B10         ; hair color
        call    put_one
        mov     r12, [rbp - 8]
        mov     rsp, rbp
        pop     rbp
        ret
