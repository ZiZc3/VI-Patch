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
; other saved slot back onto the same request, and cave 2 finalizes. Heads, eyes, and body skin
; are always skipped so Lucia's saved body is not put back on. Hair and hair color are skipped
; only when they are Lucia's default hair family (item+4 == 0xA0A8A4CA, covering 0xC3705DC9 and
; its hat variants) or Lucia's default hair color (0xAFA8B4C2), so barber haircuts and dyes on
; Mandy survive save loads and companion redresses (and are cached in SAVED_HAIR / SAVED_HCOL).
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

%define TICK        0xE7C7EC0
%define LEFT        0xE7C7ED0
%define FORCE       0xE7C7ED8           ; asm/companion.asm, this pass only
%define SAVED_HAIR  0xE7C7EE8
%define SAVED_HCOL  0xE7C7EEC
%define ITEMDB      0xE55FB00
%define FIND_ITEM   0x42DEB0
%define PUT         0x5C349E0
%define AUTOSAVE    0x42DE0674
%define HEADS       0x378AD10C
%define EYES        0xEA24B45E
%define BODYUP      0x3817131D
%define BODYLO      0x44925BFD
%define HAIR        0x864B03AE
%define HAIRCOL     0x83BC550A
%define LUCIA_HFAM  0xA0A8A4CA          ; base hair hash (+4) of Lucia's default hair family
%define LUCIA_HCOL  0xAFA8B4C2          ; Lucia's default hair color

        mov     dword [rel RVA(TICK)], 0        ; next not_ready (if save script overwrites) requests immediately
        sub     rsp, 8                          ; entry is 8 (mod 16); the put wants 0
        call    RVA(PUT)
        add     rsp, 8
        test    rbx, rbx
        jz      .back
        cmp     dword [rel RVA(LEFT)], 0
        jne     .apply
        cmp     dword [rel RVA(FORCE)], 0
        jne     .apply
        mov     r11d, [rbx + 0x160]             ; a closed-window put keeps clothes only for an autosave look
        cmp     r11d, 80
        ja      .back
        xor     r10d, r10d
.seek:  cmp     r10d, r11d
        jae     .back
        mov     eax, r10d
        call    get_desc                        ; rcx = descriptor or 0 (preserves r10, r11)
        test    rcx, rcx
        jz      .seekn
        cmp     dword [rcx + 0x10], AUTOSAVE
        je      .apply
.seekn: inc     r10d
        jmp     short .seek
.back:  ret
.apply: push    rax                             ; default put's al, for the test after this call
        push    r12
        push    r13
        push    r14
        sub     rsp, 8                          ; 4 pushes leave 8; the pair sits here, calls see 0
        mov     r12d, ebp                       ; outfit handle
        mov     r13d, [rbx + 0x160]
        cmp     r13d, 80
        ja      .out
        xor     r14d, r14d
        jmp     short .chk
.next:  inc     r14d
.chk:   cmp     r14d, r13d
        jae     .out
        mov     eax, r14d
        call    get_desc                        ; rcx = descriptor or 0
        test    rcx, rcx
        jz      .next
        mov     r10d, [rcx]                     ; piece id
        test    r10d, r10d
        jz      .next
        mov     edx, [rcx + 4]                  ; component type, the put's second dword
        test    edx, edx
        jz      .next
        mov     [rsp], r10d
        mov     [rsp + 4], edx
        mov     eax, [rcx + 0xC]                ; category
        cmp     eax, HEADS
        je      .next
        cmp     eax, EYES
        je      .next
        cmp     eax, BODYUP
        je      .next
        cmp     eax, BODYLO
        je      .next
        cmp     eax, HAIR
        jne     .chc
        mov     rdi, [rel RVA(ITEMDB)]
        mov     esi, r10d
        call    RVA(FIND_ITEM)                  ; clobbers r10/r11; pair is safe at [rsp]
        test    rax, rax
        jz      .next
        cmp     dword [rax + 4], LUCIA_HFAM     ; skip Lucia's default hair family
        je      .next
        mov     eax, [rsp]
        mov     [rel RVA(SAVED_HAIR)], eax
        jmp     short .put
.chc:   cmp     eax, HAIRCOL
        jne     .put
        cmp     r10d, LUCIA_HCOL                ; skip Lucia's default hair color
        je      .next
        mov     [rel RVA(SAVED_HCOL)], r10d
.put:   lea     rdi, [rsp]
        mov     esi, r12d
        xor     edx, edx
        xor     ecx, ecx
        call    RVA(PUT)
        jmp     short .next
.out:   add     rsp, 8
        pop     r14
        pop     r13
        pop     r12
        pop     rax
        ret

; Descriptor pointer for slot eax in appearance comp rbx -> rcx (or 0). Preserves rbx, r10-r14.
get_desc:
        xor     edx, edx
        push    3
        pop     rcx
        div     ecx                             ; eax = slot / 3, edx = slot % 3
        mov     rcx, [rbx + rax*8 + 0x168]
        test    rcx, rcx
        jz      .z
        imul    edx, edx, 0x28
        mov     rcx, [rcx + rdx + 8]
.z:     ret
