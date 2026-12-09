; 0xE81F8A0 (hand-encoded, bytes in vipatch.c FG_HEX): 0xA37A40 "shot blocked?" (rdi+8 = ped) answers no for the player.
;   mov rax,[rdi+8]; cmp rax,[rip->0xDCDBCB0]; jne orig
;   lock inc dword [rip->0xE81F908]; xor eax,eax; ret
; orig: push rbp; mov rbp,rsp; push r15; jmp 0xA37A46
