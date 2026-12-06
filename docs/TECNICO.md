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

## 5. Menu de resolução (v1.1)

- **Texto:** a cadeia de `if` que escolhia entre sete strings fixas ("Resolution : 320x240" … "1280x1024", com "320x240" como padrão) foi trocada: `0x4cf551` desvia para `0x573b40`, que chama `sprintf(0x1cc3b50, "Resolution : %dx%d", w, h)` (`0x562af0`) e volta em `0x4cf580`.
- **Botão:** a entrada 0 da tabela do switch (`0x4cf280`) aponta para um código novo em `0x4cfab1`, escrito sobre o ramo morto do `case 0` original (`0x4cfab1`–`0x4cfc3e`, alcançável só dele). Ele percorre a tabela `640×480 … 1920×1200`, pulando:
  - modos maiores que o desktop. O tamanho vem de `EnumDisplaySettingsA(ENUM_REGISTRY_SETTINGS)`; o `GetSystemMetrics` não serve, porque devolveria o modo atual do menu (640×480). Um modo que a tela não suporta faz o exe cair para 640×480, porque ele mesmo chama `SetDisplayMode` antes do renderizador.
  - modos acima de 1024 linhas quando o renderizador não é o `tridx9.dll`.
- A tabela, o formato e as strings `user32.dll`/`EnumDisplaySettingsA` são gravados sobre as strings antigas em `0x587508` (seção `DGROUP`), que ficam sem uso.
- **Teto de 1200 linhas:** o exe tem duas tabelas de ponteiros de linha (`0x1bd0fa0` e `0x1bd2260`) com 1200 entradas cada, preenchidas pela troca de modo (`0x551cc0`).

## 6. tridx9.dll: renderizador Direct3D 9

O jogo carrega o renderizador pelo nome em `rendererDLLPath` e conversa com ele por 37 funções `APIDLL*` (cdecl). O `tridx9.dll` reimplementa todas, a partir da análise do `tridx7.dll` (DirectX 7):

| Original (DX7) | tridx9 (DX9) |
|---|---|
| `D3DTLVERTEX` (FVF `0x1c4`) + `DrawIndexedPrimitive` em lotes de até `0x3e76` vértices | mesmo FVF, `DrawIndexedPrimitiveUP` |
| render states do D3D7 | 18 IDs idênticos repassados; `TEXTUREADDRESS`, filtros e `TEXTUREMAPBLEND` viram sampler/texture-stage states |
| texturas 8 bits + paleta RGB (+ alfa opcional), cache por nome (objeto do jogo `+8`) | conversão para `A8R8G8B8` com mipmaps 2×2, cache por nome |
| hold buffer 640×480 (fundos pré-renderizados) + `Blt` esticado | superfície offscreen + `StretchRect` |
| `lockFrame`: ponteiros de linha do backbuffer escritos na tabela do jogo (HUD pela CPU) | backbuffer `LOCKABLE` |
| master Z: `Blt` do Z-buffer salvo, restaurado todo quadro | `D3DFMT_D16_LOCKABLE` + `memcpy` |
| cópia da tabela de linhas num array fixo de 1024 (o limite original) | alocada dinamicamente |

**Detalhes que importam:**
- **Handshake:** o exe confere a struct devolvida por `APIDLLInformation` (`0x531e80`): `+0x200 = 0x0100`, `+0x204 = 1`, `+0x208` com bit 0 e `+0x20c = 0x10`. Sem isso ele descarta o DLL e cai no renderizador por software em 640×480.
- O device é criado com `D3DCREATE_FPU_PRESERVE`. Sem isso o D3D9 reduz a precisão da FPU e quebra a matemática em `double` do jogo, inclusive o timer.
- Partículas e linhas (`addParticle`, `add3dLine` e os `flush`) já eram vazias no original.

## 7. "Skip cinematic" que congela (v1.2)

- A opção 5 do menu de pausa chama `0x503ee0`, que tenta saltar o script até o ponto de pulo da cinemática. Se não existe ponto de pulo (`script[0x114] < 0`), ela retorna 0, e `0x49e0cc` grava `game+0xcc = 1`.
- Com `game+0xcc` ligado, o jogo entra num "avanço rápido sem render": `0x49c930` simula com dt fixo de 0,25 s e espera um tick (`0x403f50`) a cada passo, mas **não chama `0x49a5c0`**, que atualiza as animações. Cinemáticas que esperam um personagem chegar a algum ponto nunca terminam (`game+0x228` fica ligado), e a tela fica congelada para sempre. É um bug do jogo original.
- **Correção:** em `0x49e0cc`, `test eax,eax; sete al` vira `xor eax,eax` + `nop`s, então `game+0xcc` nunca é ligado. Com ponto de pulo, nada muda; sem ele, o "Skip cinematic" só fecha o menu e a cena continua.

## 8. Melhorias visuais do tridx9 (v1.3)

- **Fundos:** o hold buffer (640×480) virou uma textura dinâmica. No `unlockHoldBuffer`, em vez de um `StretchRect` bilinear, ela é desenhada em tela cheia com um pixel shader **bicúbico Catmull-Rom** (16 taps), seguido de uma segunda passada de **nitidez adaptativa** no estilo AMD CAS, numa render target W×H. Um state block (`D3DSBT_ALL`) preserva os estados do jogo em volta do desenho.
- Os shaders (HLSL, `ps_3_0`) são compilados **em tempo de execução** com o `D3DCompile` do `d3dcompiler_47.dll` (presente no Windows 10/11 e no Wine), carregado com `LoadLibrary`. Sem ele, volta ao `StretchRect`.
- **Anisotrópico:** quando o jogo pede filtro linear de minificação, usa `D3DTEXF_ANISOTROPIC` até o máximo do hardware (padrão 16x).
- **Vsync:** `D3DPRESENT_INTERVAL_ONE`.
- Padrões embutidos no DLL (`d3d9Upscale=1`, `d3d9Sharpen=50`, `d3d9Aniso=16`, `d3d9VSync=1`), sobrescrevíveis em `system\render.ini`. Na prática, o bicúbico sozinho muda pouco (a fonte já é borrada); o ganho visível vem da nitidez.

## 9. Robustez e consumo do tridx9 (v1.4)

**Dispositivo perdido (alt-tab).** Os recursos em `D3DPOOL_DEFAULT` (backbuffer, Z, hold buffer, render target da nitidez, cópias master do Z e state blocks) ficam em `release_default_res`/`create_default_res`. Quando o `Present` devolve `D3DERR_DEVICELOST`, o renderizador para de desenhar e os locks do jogo recebem um buffer descartável. Quando `TestCooperativeLevel` devolve `D3DERR_DEVICENOTRESET`, ele libera esses recursos, chama `Reset`, recria tudo e reaplica os estados. As texturas (`MANAGED`) sobrevivem. A chave `d3d9DebugReset=N` em `render.ini` força esse caminho a cada N segundos, para teste.

**Bug achado no caminho:** o `set_flags` só aplica um estado quando o bit correspondente muda. Depois do `Reset`, o "anterior" marcado como `0xffffffff` escondia bits já ligados (o teste de Z, por exemplo), e os personagens ficavam translúcidos. Agora o primeiro polígono depois de um `Reset` reaplica todos os estados.

**Consumo** (medido em 1920×1200: CPU de 27 W → 14 W, igual ao renderizador DX7 original em 1440×900):
- **HUD em camada:** em vez de travar o backbuffer, o que obrigava a ler 9 MB da GPU por quadro, o `lockFrame` entrega um buffer na RAM preenchido com uma cor marcadora. No `unlockFrame`, uma varredura SSE2 acha o retângulo alterado, só ele sobe para uma textura (marcador = transparente), é desenhado com alpha test, e depois é repintado com o marcador. O jogo só escreve pixels no HUD, com uma exceção: o cursor dos menus é desenhado com XOR `0x00FF00`, e é aproximado como verde, já que o fundo do menu é escuro. Chave: `d3d9HudOverlay`.
- **Master Z na GPU:** Z em `D24X8` e cópias master como superfícies de profundidade, salvas e restauradas com `StretchRect` (o jogo sempre pede a tela inteira). Se o driver recusar a cópia de profundidade, volta ao `D16_LOCKABLE` + `memcpy`. Depois de um `Reset`, o master fica inválido até a próxima troca de câmera, e nesse intervalo o Z é só limpo. Chave: `d3d9ZGpu`.

Os ~60 avisos por segundo `GL_INVALID_OPERATION ... required buffer is missing` no log do Wine vêm do menu 2D (DirectDraw de 8 bits do próprio exe, antes de o renderizador 3D existir) e são inofensivos.
