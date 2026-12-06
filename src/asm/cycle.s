.intel_syntax noprefix
.code32
.text
.set tab, 0x587508
.set s_user32, 0x587563
.set s_gsm, 0x58756e
# botão de resolução (case 0) reescrito em 0x4cfab1, sobre o ramo morto do case 0 original:
# percorre a tabela, pulando o que não cabe na tela (EnumDisplaySettingsA) e >1024 linhas sem tridx9.dll
cycle:
    push ebx
    push ebp
    push s_user32
    call 0x552ba0            # LoadLibraryA
    push s_gsm
    push eax
    call 0x552bb0            # GetProcAddress("EnumDisplaySettingsA")
    add esp, 12
    sub esp, 156             # DEVMODEA
    mov dword ptr [esp+36], 156   # dmSize=156, dmDriverExtra=0
    push esp
    push -2                  # ENUM_REGISTRY_SETTINGS = resolução do desktop (não a do menu)
    push 0
    call eax
    mov ebx, dword ptr [esp+108]  # dmPelsWidth
    mov ebp, dword ptr [esp+112]  # dmPelsHeight
    add esp, 156
    mov edx, dword ptr [0x5b8094]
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
    push 9                   # tentativas
3:  cmp dword ptr [0x1cc3b2c], 1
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
    ja 6f
    cmp ecx, 1024
    jbe 7f
    cmp byte ptr [0x5bfb95], 0x39   # tridx9.dll
    je 7f
6:  dec dword ptr [esp]
    jnz 3b
    jmp 8f
7:  mov dword ptr [edx], eax
    mov dword ptr [edx+4], ecx
8:  pop eax
    pop ebp
    pop ebx
    jmp 0x4cf821
