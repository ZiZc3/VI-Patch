; GTA VI (PPSA38500 v01.002.001) Mandy replaces Lucia: saved clothing on a loaded game save.
; Build: nasm -f bin -o loadclothes.bin loadclothes.asm
;        (bytes go to RVA CAVE; XML address = RVA + 0x400000)
;
; A game save keeps the worn piece ids in appearance component slot 7 (the table cave 2 reads:
; count at +0x160, groups of three 0x28-byte records from +0x168, descriptor at record+8,
; piece at +0, component type at +4, category at +0xC). With the patch off, Lucia is dressed
; from those slots, so a shirt or a pair of sunglasses changed on Mandy is still in the file.
; With the patch on, cave 2's load window treats that look as foreign. It takes every foreign
; piece id off the outfit request (0x5C348D0) and the put at 0x8F69E48 queues only Mandy's
; default outfit, so the saved slots never reach her.
;
; This cave is that put. It still queues the default outfit (that is what brings Mandy's head,
; hair and body; asm/skinsave.asm does the same when look-rules runs). It then queues every
; other saved slot back onto the same request, and cave 2 finalizes. Heads, eyes, body, hair
; and hair color are left off that second pass so Lucia's saved body is not put back on.
; The set hash is not rewritten. The game's own outfit apply assigns the set, and once any
; slot carries the default outfit cave 2 stops, so this runs on the load rather than every
; frame. It also runs when asm/companion.asm sets u32 0xE7C7ED8 (Mandy is the companion and
; Jason is the player) and when a slot still has the autosave set 0x42DE0674, which is the
; switch onto her after that look was left foreign. Any other closed-window put stays the
; original one, so a story outfit and No clothing still resolve to the default outfit.
;
; Console, 2026-12-09: opening the window on a dressed Mandy kept all 42 worn piece ids,
; each still the only piece in its category. The default outfit added five categories that
; look did not have. It did not replace the ones she was already wearing.
;
; Entered in place of `call 0x5C349E0` at 0x8F69E48. rdi, esi, edx and ecx are that call's
; arguments. rbx is the appearance component and ebp the outfit handle; both are callee-saved
; and are left as they were. rsp is 8 (mod 16) on entry. al is the default put's result.

bits 64
%ifndef CAVE
%define CAVE 0x8F6B500
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define TICK    0xE7C7EC0
%define LEFT    0xE7C7ED0
%define FORCE   0xE7C7ED8          ; asm/companion.asm, this pass only
%define PUT     0x5C349E0
%define AUTOSAVE 0x42DE0674
%define HEADS   0x378AD10C
%define EYES    0xEA24B45E
%define BODYUP  0x3817131D
%define BODYLO  0x44925BFD
%define HAIR    0x864B03AE          ; piece 0x4F8B73EB, the hair skinsave puts back
%define HAIRCOL 0x83BC550A          ; piece 0x5D788B10

        mov     dword [rel RVA(TICK)], 0        ; next not_ready (if save script overwrites) requests immediately
        sub     rsp, 8                          ; entry is 8 (mod 16); the put wants 0
        call    RVA(PUT)
        add     rsp, 8
        cmp     dword [rel RVA(LEFT)], 0
        jne     .apply
        cmp     dword [rel RVA(FORCE)], 0
        jne     .apply
        test    rbx, rbx
        jz      .back
        mov     r11d, [rbx + 0x160]             ; a closed-window put keeps clothes only for an autosave look
        cmp     r11d, 80
        ja      .back
        xor     r10d, r10d
.seek:  cmp     r10d, r11d
        jae     .back
        mov     eax, r10d
        mov     edx, 0xAAAAAAAB
        imul    rax, rdx
        shr     rax, 0x21
        lea     ecx, [eax + eax*2]
        mov     edx, r10d
        sub     edx, ecx
        mov     rcx, [rbx + rax*8 + 0x168]
        test    rcx, rcx
        jz      .seekn
        imul    edx, edx, 0x28
        mov     rcx, [rcx + rdx + 8]
        test    rcx, rcx
        jz      .seekn
        cmp     dword [rcx + 0x10], AUTOSAVE
        je      .apply
.seekn: inc     r10d
        jmp     .seek
.apply: test    rbx, rbx
        jz      .back
        push    rax                             ; default put's al, for the test after this call
        push    r12
        push    r13
        push    r14
        sub     rsp, 8                          ; 4 pushes leave 8; the pair sits here, calls see 0
        mov     r12d, ebp                       ; outfit handle
        mov     r13d, [rbx + 0x160]
        cmp     r13d, 80
        ja      .out
        xor     r14d, r14d
.loop:  cmp     r14d, r13d
        jae     .out
        mov     eax, r14d
        mov     edx, 0xAAAAAAAB
        imul    rax, rdx
        shr     rax, 0x21                       ; slot / 3
        lea     ecx, [eax + eax*2]
        mov     edx, r14d
        sub     edx, ecx                        ; slot % 3
        mov     rcx, [rbx + rax*8 + 0x168]
        test    rcx, rcx
        jz      .next
        imul    edx, edx, 0x28
        mov     r11, [rcx + rdx + 8]            ; descriptor
        test    r11, r11
        jz      .next
        mov     r10d, [r11]                     ; piece id
        test    r10d, r10d
        jz      .next
        mov     eax, [r11 + 0xC]                ; category
        cmp     eax, HEADS
        je      .next
        cmp     eax, EYES
        je      .next
        cmp     eax, BODYUP
        je      .next
        cmp     eax, BODYLO
        je      .next
        cmp     eax, HAIR
        je      .next
        cmp     eax, HAIRCOL
        je      .next
        mov     ecx, [r11 + 4]                  ; component type, the put's second dword
        test    ecx, ecx
        jz      .next
        mov     [rsp], r10d
        mov     [rsp + 4], ecx
        lea     rdi, [rsp]
        mov     esi, r12d
        xor     edx, edx
        xor     ecx, ecx
        call    RVA(PUT)
.next:  inc     r14d
        jmp     .loop
.out:   add     rsp, 8
        pop     r14
        pop     r13
        pop     r12
        pop     rax
.back:  ret
