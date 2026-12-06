.intel_syntax noprefix
.code32
.text
# Blair Witch: menu de opções gráficas com resolução real e tabela até 1920x1200 (porte de label.s/cycle.s do Nocturne).
# Montado na seção .nfix por tools/patch_bw.py. Símbolos (--defsym) por exe:
#   A_CFG      ponteiro para a struct de config (w, h, bpp...)      A_BUF       buffer do texto do item
#   A_SPRINTF  sprintf do jogo (cdecl)                              A_LABEL_RET volta depois do sprintf original
#   A_DIR      1 = clique para trás                                 A_SWEND     fim do switch do menu
#   A_LOADLIB / A_GETPROC  entradas da IAT (kernel32)
# +0x00: texto do item:  sprintf(buf, "Resolution : %dx%d", w, h)
label:
    mov eax, dword ptr [A_CFG]
    push dword ptr [eax+4]
    push dword ptr [eax]
    push offset fmt
    push A_BUF
    call A_SPRINTF
    add esp, 16
    jmp A_LABEL_RET

# +0x40: botão (case 0): percorre a tabela pulando o que não cabe no desktop (EnumDisplaySettingsA)
.org 0x40
cycle:
    push ebx
    push ebp
    or ebx, -1
    or ebp, -1
    push offset s_user32
    call dword ptr [A_LOADLIB]
    test eax, eax
    jz 0f
    push offset s_gsm
    push eax
    call dword ptr [A_GETPROC]
    test eax, eax
    jz 0f
    sub esp, 156              # DEVMODEA
    mov dword ptr [esp+36], 156   # dmSize=156, dmDriverExtra=0
    push esp
    push -2                   # ENUM_REGISTRY_SETTINGS = resolução do desktop
    push 0
    call eax
    test eax, eax
    jz 9f
    mov ebx, dword ptr [esp+108]  # dmPelsWidth
    mov ebp, dword ptr [esp+112]  # dmPelsHeight
9:  add esp, 156
0:  mov edx, dword ptr [A_CFG]
    lea edi, [tab]
    or esi, -1
    xor eax, eax
1:  mov ecx, dword ptr [edi+eax*8]
    cmp ecx, dword ptr [edx]
    jne 2f
    mov ecx, dword ptr [edi+eax*8+4]
    cmp ecx, dword ptr [edx+4]
    jne 2f
    mov esi, eax
2:  inc eax
    cmp al, 9
    jb 1b
    push 9                    # tentativas
3:  cmp dword ptr [A_DIR], 1
    je 4f
    inc esi
    cmp esi, 9
    jb 5f
    xor esi, esi
    jmp 5f
4:  dec esi
    jns 5f
    push 8
    pop esi
5:  mov eax, dword ptr [edi+esi*8]
    cmp eax, ebx
    ja 6f
    mov ecx, dword ptr [edi+esi*8+4]
    cmp ecx, ebp
    jbe 7f
6:  dec dword ptr [esp]
    jnz 3b
    jmp 8f
7:  mov dword ptr [edx], eax
    mov dword ptr [edx+4], ecx
8:  pop eax
    pop ebp
    pop ebx
    jmp A_SWEND

.p2align 2
tab:    .long 640,480, 800,600, 1024,768, 1440,900, 1280,960, 1680,1050, 1920,1080, 1600,1200, 1920,1200
fmt:    .asciz "Resolution : %dx%d"
s_user32: .asciz "user32.dll"
s_gsm:  .asciz "EnumDisplaySettingsA"
