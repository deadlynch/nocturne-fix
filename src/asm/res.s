.intel_syntax noprefix
.code32
.text
.set tab, 0x587508          # tabela (640x480..1920x1200, gravada pelo patcher sobre as strings antigas "Resolution : ...")
.set fmt, 0x587550
# --- texto do item de resolução: sprintf(buf, "Resolution : %dx%d", w, h) ---  (entra em 0x4cf551)
label:
    mov eax, dword ptr [0x5b8094]
    push dword ptr [eax+4]
    push dword ptr [eax]
    push offset fmt
    push 0x1cc3b50
    call 0x562af0
    add esp, 16
    jmp 0x4cf580
# --- botão de resolução (case 0): percorre a tabela; até 1024 linhas exceto com tridx9.dll ---
cycle:
    mov edx, dword ptr [0x5b8094]
    mov ecx, 6
    cmp byte ptr [0x5bfb95], 0x39        # rendererDLLPath[5] == '9' (tridx9.dll)?
    jne 1f
    mov ecx, 9
1:  mov esi, -1
    xor eax, eax
2:  mov edi, dword ptr [tab+eax*8]
    cmp edi, dword ptr [edx]
    jne 3f
    mov edi, dword ptr [tab+eax*8+4]
    cmp edi, dword ptr [edx+4]
    jne 3f
    mov esi, eax
3:  inc eax
    cmp eax, ecx
    jb 2b
    cmp dword ptr [0x1cc3b2c], 1          # direção (1 = anterior)
    je 4f
    inc esi
    cmp esi, ecx
    jb 5f
    xor esi, esi
    jmp 5f
4:  dec esi
    jns 5f
    lea esi, [ecx-1]
5:  mov eax, dword ptr [tab+esi*8]
    mov dword ptr [edx], eax
    mov eax, dword ptr [tab+esi*8+4]
    mov dword ptr [edx+4], eax
    jmp 0x4cf821
