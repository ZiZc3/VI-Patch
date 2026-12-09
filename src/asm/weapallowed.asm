; 0xE81F840 (hand-encoded, bytes in vipatch.c WAL_HEX): 0x1ECD710 "weapon type allowed" filter (rdi = ped component
; +0x1050, rsi = weapon info) answers yes when rdi is the local player's component; others run the original.
;   push rdi; push rsi; push rax
;   mov rax,[rip->0xDCDBCB0]; test rax,rax; jz orig
;   mov edi,[rax+0x9C]; call 0x78880; test rax,rax; jz orig
;   mov rax,[rax+0x1050]; cmp rax,[rsp+0x10]; jne orig
;   add rsp,24; lock inc dword [rip->0xE81F904]; mov al,1; ret
; orig: pop rax; pop rsi; pop rdi; mov ecx,[rsi+0x90]; jmp 0x1ECD716
