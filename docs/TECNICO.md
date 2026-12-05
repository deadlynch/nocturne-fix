# Notas técnicas

Base: `nocturne.exe` v1.0 (build de 13/out/1999), SHA-256 `216205a09fb00008b37f115820e82c588d083873a34164f41c4d353761a3a844`. É um PE32 compilado com Watcom, com as seções `AUTO` (código, VA `0x401000`, offset `0x400`) e `DGROUP` (dados). Todos os endereços abaixo são VAs.

Ferramentas usadas na análise: Ghidra 12.1, objdump, perf e os traces do Wine (`+ddraw`, `+fps`).

## 1. Crash na paleta (8 bpp)

- **Sintoma:** page fault lendo `NULL` em `0x552704`, dentro de `setpal` (`..\wincore\wddvmem.cpp`).
- **Causa:** a função de troca de modo (`0x551cc0`) cria a superfície primária sempre com `DDSCAPS_COMPLEX | FLIP | PRIMARYSURFACE | 3DDEVICE | VIDEOMEMORY` (`0x6218`), inclusive no modo 640×480×8 do menu. O wined3d recusa `P8` como render target, então `CreateSurface` falha e o ponteiro da primária fica nulo.
- **Correção:** em `0x551e99`, `mov ebx,0x6218` vira um `jmp` para uma code cave em `0x573a80`, que usa `0x4218` (sem `3DDEVICE`) quando `ebx == 8` (bpp) e mantém o valor original nos demais modos.

## 2. Timer que quase para

- **Função:** `0x5578a0`, o relógio do jogo em "ticks" de ~1,18 MHz. A espera ativa em `0x403f50` gira até `ticks >> 16` mudar, ou seja, um tick de 18,2 Hz.
- **Original:** a cada chamada, `ticks += floor((QPC_agora - QPC_anterior) / freq * 65536 * 18)`, e depois `QPC_anterior = QPC_agora`. A fração é descartada **a cada chamada**. Em CPUs atuais, com o jogo consultando o relógio milhões de vezes por segundo, cada delta vale menos de 1 tick e é truncado para zero: o relógio praticamente para, e todo fade, transição ou carregamento que depende dele se arrasta.
- **Correção (3 trechos):**
  - `0x55769c`: na inicialização, o QPC inicial vai para `0x2e05cb0` ("início"), e não para `0x2e05cb8`.
  - `0x5578ce`: os dois `movs` que sobrescreviam o "anterior" viram `nop`.
  - `0x557940`: `add esi,eax` vira `mov esi,eax`. O timer passa a retornar `floor((agora - início) / freq * 1179648)`, absoluto e sem perda acumulada.

## 3. Vídeo de abertura

- `0x4c8372`: a chamada `playVideo("video", "opening.avi")` vira 5 × `nop`. O `add esp,8` seguinte continua equilibrando a pilha.
- Só apagar o arquivo não basta: o jogo mostraria a caixa "Unable to open .AVI!".

## 4. Limitador de FPS

- `0x552780` apresenta o quadro, tanto no 3D por hardware (`0x531c30`) quanto no modo software. O prólogo dela (6 bytes) vira `jmp 0x573ab0` + `nop`.
- Em `0x573ab0` (fonte em [`src/cave.s`](../src/cave.s)): na primeira vez chama `timeBeginPeriod(1)`. A cada quadro, espera com `Sleep` até `próximo` (em 1/3 ms), avança `próximo` em 50 (16,67 ms) e ressincroniza se atrasar mais de 50 ms. As variáveis ficam em `0x573aa0`/`0x573aa4`, por isso a seção `AUTO` passa a ser gravável (`0x60000020` → `0xE0000020`).
- `0x403fa1`: a chamada ao bombeamento de mensagens dentro da espera ativa passa a ir para `0x573b30`, que bombeia e faz `Sleep(1)`.
- No Wine, o restante do consumo no 3D vinha da espera ativa do CSMT do wined3d, resolvida com `csmt=0`.

## Resolução

- Com `useDirect3D=0` (renderizador por software), o código das opções (`0x4cf2b0`) força 640×480 sempre que a altura passa de 480. O mesmo vale para o `trid3d.dll` (DirectX 5).
- Com `useDirect3D=1` + `tridx6.dll`/`tridx7.dll`, a resolução do ini é respeitada, mas **até 1024 linhas**: `APIDLLsetVideoMode` copia uma dword por linha para um array fixo de 1024 entradas em `0x10225848`. Com 1200 linhas ele sobrescreve `0x10226a48` (`masterZBufferCount`), e a rotina de limpeza (`0x10002370`) crasha em `0x10002423`.
- O primeiro uso (`firstTimeFlag=1`) reseta a configuração para 640×480 em software (`0x4c8532`), por isso o NocturneFix grava `firstTimeFlag=0`.
