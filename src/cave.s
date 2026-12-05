.intel_syntax noprefix
.code32
.text
# --- variáveis (seção AUTO marcada como gravável) ---
inited: .long 0                       # 0x573aa0
next3:  .long 0                       # 0x573aa4  (próximo quadro, em 1/3 ms)
.balign 16
# --- limitador de 60 FPS: entra no lugar do prólogo de 0x552780 ---
limit:                                # 0x573ab0
    pushad
    cmp dword ptr [inited], 0
    jne 1f
    push 1
    call dword ptr [0x5743e4]         # timeBeginPeriod(1)
    mov dword ptr [inited], 1
    call dword ptr [0x5743ec]         # timeGetTime
    lea eax, [eax+eax*2]
    mov dword ptr [next3], eax
1:  call dword ptr [0x5743ec]         # timeGetTime
    lea eax, [eax+eax*2]              # agora em 1/3 ms
    mov ecx, dword ptr [next3]
    sub ecx, eax                      # falta = next3 - agora
    jle 2f
    mov eax, ecx
    xor edx, edx
    mov ecx, 3
    div ecx                           # falta em ms
    test eax, eax
    jnz 3f
    inc eax
3:  push eax
    call dword ptr [0x5745b8]         # Sleep(falta)
    jmp 1b
2:  cmp ecx, -150                     # atrasou > 50 ms? ressincroniza
    jge 4f
    mov dword ptr [next3], eax
4:  add dword ptr [next3], 50         # +16,67 ms
    popad
    push ebx                          # prólogo original de 0x552780
    push esi
    push edi
    push ebp
    mov ebp, esp
    jmp 0x552786
.balign 16
# --- espera ativa de 0x403f50: bombeia mensagens e cede 1 ms ---
waitpump:
    call 0x557950
    pushad
    push 1
    call dword ptr [0x5745b8]         # Sleep(1)
    popad
    ret
