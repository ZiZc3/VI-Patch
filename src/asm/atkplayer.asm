; 0xE81F800 (hand-encoded, RIP-relative; bytes in vipatch.c ATK_HEX):
;   cmp  rdi, [rip -> 0xDCDBCB0]      ; attacker == local player ped?
;   jne  orig
;   lock inc dword [rip -> 0xE81F900] ; count of forced answers
;   mov  eax, 1 ; ret                 ; "may attack": yes
; orig: push rbp; mov rbp,rsp; push r15; jmp 0x2C48336   (original prologue of 0x2C48330)
