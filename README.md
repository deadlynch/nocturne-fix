# NocturneFix

Correções não oficiais para **Nocturne** (1999, Terminal Reality) rodar bem em PCs atuais, no **Windows** e no **Linux (Wine)**.

> 🇺🇸 English summary [below](#english).

Um único executável (`NocturneFix.exe`, ~45 KB) que corrige o `nocturne.exe` original, instala um **renderizador Direct3D 9 novo** e configura o jogo. **Nenhum arquivo do jogo é distribuído aqui**: você precisa da sua própria cópia (CD original).

## O que é corrigido

| # | Problema | Correção |
|---|----------|----------|
| 1 | **Crash ao abrir** (Wine e drivers modernos): a tela de 8 bits é criada com a flag de 3D e o DirectDraw atual recusa | remove a flag 3D só nos modos de 8 bits |
| 2 | **Carregamentos, menus e transições lentíssimos** (dezenas de segundos de tela preta) | conserta o relógio interno do jogo, que perdia tempo a cada consulta em CPUs rápidas |
| 3 | Vídeo de abertura (quadrado preto em sistemas atuais) | vídeo de abertura removido, o jogo abre direto no menu |
| 4 | **CPU/GPU no máximo e ventoinhas a toda** em um jogo de 1999 | limitador de **60 FPS** e esperas que cedem a CPU (no teste: menu de 41 W/100 °C para 9 W/61 °C) |
| 6 | **"Skip cinematic" congelava o jogo** em cinemáticas sem ponto de pulo (bug do original) | o pulo funciona quando existe; quando não existe, a cena simplesmente continua |
| 5 | Menu de opções só oferecia até 1280×1024 (e mostrava "320×240" para qualquer outra) | lista **640×480 até 1920×1200**, só as que cabem no seu monitor |
| + | Preso em **640×480** e limitado a **1024 linhas** | **`tridx9.dll`**: renderizador **Direct3D 9** escrito do zero no lugar do original (DirectX 7). Roda até **1920×1200** |
| + | Cenários borrados em resolução alta | fundos ampliados com **bicúbico + nitidez adaptativa** (estilo AMD CAS), **filtro anisotrópico 16x** e **vsync**, já ligados por padrão |

A resolução inicial é escolhida pela sua tela: a maior da lista que cabe nela com a mesma proporção (por exemplo 1920×1080 num monitor Full HD). Dá para trocar no jogo em **Options → Graphic options → Resolution**.

| Lista do menu | |
|---|---|
| 640×480, 800×600, 1024×768, 1280×1024, 1440×900, 1600×900 | qualquer renderizador |
| 1680×1050, 1920×1080, 1920×1200 | só com o `tridx9.dll` (Direct3D 9) |

O teto é **1920×1200** porque o próprio executável do jogo guarda tabelas de linhas com 1200 posições.

**Já vem na melhor configuração:** não precisa mexer em nada. Quem quiser ajustar pode acrescentar na seção `[Graphics]` de `system\render.ini`:

```ini
d3d9Sharpen=50   ; nitidez dos cenários: 0 desliga, 100 é o máximo (fica granulado)
d3d9Upscale=1    ; 0 = esticamento simples, como o original
d3d9Aniso=16     ; filtro anisotrópico (0 desliga)
d3d9VSync=1      ; 0 desliga
d3d9Windowed=0   ; 1 = janela
```

**Limitações conhecidas:**
- Os cenários são **imagens pré-renderizadas de 640×480** do jogo original. A ampliação com nitidez deixa bem mais definido, mas não é um remaster: não existe detalhe além do que a imagem original tem.
- Menus e legendas desenhados pelo jogo continuam no tamanho de pixel original e ficam pequenos em resolução alta (igual ao renderizador original).
- O menu principal é uma imagem 2D fixa de 640×480 (4:3), então nele aparecem faixas laterais em telas widescreen. No jogo, não.

## Requisitos

- **Nocturne versão 1.0 do CD original, em inglês**: o `nocturne.exe` deve ter SHA-256
  `216205a09fb00008b37f115820e82c588d083873a34164f41c4d353761a3a844`.
  Outras versões (patch 1.1, outros idiomas) são recusadas sem alterar nada.
- Windows 7 ou mais novo, ou Linux com Wine (testado com Wine 11).

## Como usar

1. Instale o jogo a partir do CD (no Linux, veja [Instalação no Linux](#instalação-no-linux) abaixo).
2. Baixe o `NocturneFix.exe` em **[Releases](../../releases/latest)**.
3. Copie o `NocturneFix.exe` para a **pasta do jogo** (onde está o `nocturne.exe`) e:
   - **Windows:** dê dois cliques nele (ou arraste o `nocturne.exe` em cima dele).
   - **Linux:** `cd pasta/do/jogo && wine NocturneFix.exe` (use o mesmo `WINEPREFIX` do jogo).
4. Jogue normalmente pelo `nocturne.exe`.

O NocturneFix:
- confere o SHA-256 do `nocturne.exe` (detecta se já está corrigido);
- salva o original como **`nocturne.exe.orig`**;
- aplica as correções;
- instala o `tridx9.dll` (renderizador Direct3D 9) e configura o `system\nocturne.ini` para usá-lo;
- no Wine, também define `csmt=0` (menos uso de CPU) e o driver gráfico `wayland,x11`.

**Para desfazer:** apague o `nocturne.exe` e renomeie `nocturne.exe.orig` para `nocturne.exe`. Para voltar só ao renderizador original (DirectX 7), troque `rendererDLLPath=tridx9.dll` por `rendererDLLPath=tridx7.dll` em `system\nocturne.ini` e use uma resolução de até 1024 linhas.

Se algo der errado no 3D, o `tridx9.dll` grava um log em `tridx9.log` na pasta do jogo.

**Atualizando de uma versão anterior:** é só rodar o `NocturneFix.exe` novo. Ele reconhece um exe corrigido por versão anterior e refaz tudo a partir do `nocturne.exe.orig`.

### Observações para Windows

- Se o jogo estiver em `C:\Program Files`, o Windows pedirá permissão de administrador (UAC). Isso é necessário para gravar na pasta.
- Executáveis pequenos e desconhecidos às vezes geram alerta de antivírus/SmartScreen. O código-fonte completo está em [`src/`](src) e você pode compilar o seu próprio (veja abaixo).
- **O `tridx9.dll` foi testado no Linux (Wine), ainda não num Windows real.** Alt-tab e bloqueio de tela são tratados (recuperação de "dispositivo perdido" do Direct3D 9), mas esse caminho só foi exercitado num teste forçado: relatos do Windows são bem-vindos. Para rodar em janela, adicione `d3d9Windowed=1` na seção `[Graphics]` de `system\render.ini`.

### Instalação no Linux

O instalador de 1999 (InstallShield) pode ser dispensado: dá para extrair os arquivos direto do CD com o [`unshield`](https://github.com/twogood/unshield).

```bash
# monte ou extraia o CD (ex.: 7z x Nocturne.iso -ocd)
unshield -d extraido x cd/DATA1.CAB
unshield -d extraido_user x cd/_USER1.CAB

mkdir -p ~/Jogos/Nocturne/system ~/Jogos/Nocturne/video
cp extraido/Program_Executable_Files/*.{exe,dll,POD,pod} ~/Jogos/Nocturne/
cp extraido/Act_*/* ~/Jogos/Nocturne/
cp extraido/System/SYSTEM/RENDER.INI ~/Jogos/Nocturne/system/
cp extraido_user/Language_Independent_OS_Independent_Files/NOCTURNE.INI ~/Jogos/Nocturne/system/nocturne.ini
cp extraido_user/English_OS_Independent_Files/ENGLISH.POD ~/Jogos/Nocturne/

cd ~/Jogos/Nocturne
export WINEPREFIX=~/.wine-nocturne
wine NocturneFix.exe
wine nocturne.exe
```

Em desktops **Wayland**, o Wine usa o driver Wayland (configurado pelo fix), que escala o jogo para tela cheia. Para **KDE Plasma** existe um lançador opcional em [`extras/linux`](extras/linux) que também esconde o painel e põe um fundo preto atrás do jogo.

## Compilar

Não precisa de Windows nem de MinGW, só de LLVM no Linux e dos headers do Windows que vêm com o Wine (para o `d3d9.h`):

```bash
cd src && ./build.sh      # requer clang, lld, llvm (llvm-dlltool, llvm-rc) e wine (headers)
```

Nada usa runtime C: tudo chama a API Win32 e o Direct3D 9 diretamente.

- [`src/fix/nocturnefix.c`](src/fix/nocturnefix.c): o patcher (embute o `tridx9.dll`).
- [`src/fix/patchdata.h`](src/fix/patchdata.h): os bytes alterados no exe e os hashes.
- [`src/tridx9/tridx9.c`](src/tridx9/tridx9.c): o renderizador Direct3D 9 (mesma interface `APIDLL*` do original).
- [`src/asm/`](src/asm): código em assembly x86 injetado no exe (limitador de FPS, menu de resolução).
- [`tools/patch_nocturne.py`](tools/patch_nocturne.py): versão de referência do patch em Python.

Detalhes técnicos de cada bug e de cada endereço estão em [`docs/TECNICO.md`](docs/TECNICO.md).

## Aviso legal

Projeto de fã, sem relação com a Terminal Reality, a Gathering of Developers ou os atuais detentores dos direitos. *Nocturne* é propriedade dos respectivos donos. Este repositório contém apenas o patcher (licença MIT) e **não distribui nenhum arquivo do jogo**: use apenas com uma cópia que você possua.

---

## English

**NocturneFix** is a small (~45 KB) single-file patcher for **Nocturne (1999)** v1.0 (original English CD, `nocturne.exe` SHA-256 `216205a0…3a844`). It runs natively on **Windows** and on **Linux through Wine**.

**Fixes:**
1. Crash on startup with modern DirectDraw/Wine (8-bit primary surface created with `DDSCAPS_3DDEVICE`).
2. Extremely slow loads, menus and transitions: the game's QPC timer dropped the fractional part on every call, so the clock nearly stopped on fast CPUs.
3. Intro video removed.
4. No frame limit and busy-waiting everywhere: adds a **60 FPS limiter** and yielding waits (menu went from 41 W/100 °C to 9 W/61 °C in testing).
5. Options menu now lists 640×480 up to 1920×1200 (filtered by your desktop size).
6. "Skip cinematic" no longer freezes the game forever on cutscenes that have no skip point (an original bug: the fallback fast-forward stopped updating animations, so the cutscene never ended).
7. **New Direct3D 9 renderer (`tridx9.dll`)** written from scratch to replace the original DirectX 7 one, removing its 1024-line limit: the game runs at up to **1920×1200** (the cap comes from the game executable's own 1200-row tables).
8. Better image out of the box: the 640×480 pre-rendered backgrounds are upscaled with bicubic + adaptive sharpening (AMD CAS style), plus 16x anisotropic filtering and vsync. Optional `d3d9Sharpen`/`d3d9Upscale`/`d3d9Aniso`/`d3d9VSync` keys in `system\render.ini`.

Running a newer `NocturneFix.exe` over an older install upgrades it automatically. The renderer also recovers from Direct3D 9 device loss (alt-tab) and keeps CPU usage on par with the original renderer.

**Usage:** download `NocturneFix.exe` from [Releases](../../releases/latest), put it in the game folder and run it (Linux: `wine NocturneFix.exe` using the game's prefix). The original executable is kept as `nocturne.exe.orig`; the patcher installs `tridx9.dll` and sets the resolution from your screen. On Wine it also sets `csmt=0` and the `wayland,x11` graphics driver. `tridx9.dll` has been tested on Linux/Wine only so far; device-loss recovery (alt-tab) is implemented but has only been exercised with a forced-reset test, so Windows reports are welcome.

**Build:** `cd src && ./build.sh` (clang + lld + llvm + Wine headers, no MinGW needed).

No game files are distributed. Use your own legally owned copy.
