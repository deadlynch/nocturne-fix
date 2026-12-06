.intel_syntax noprefix
.code32
.text
.set tab, A_TAB
.set fmt, A_FMT
# --- texto do item de resolução: sprintf(buf, "Resolution : %dx%d", w, h) ---  (entra em 0x4cf551)
label:
    mov eax, dword ptr [A_CFG]
    push dword ptr [eax+4]
    push dword ptr [eax]
    push offset fmt
    push A_BUF
    call A_SPRINTF
    add esp, 16
    jmp A_LABEL_RET
# --- botão de resolução (case 0): percorre a tabela; até 1024 linhas exceto com tridx9.dll ---
