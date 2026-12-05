# NocturneFix

Correções não oficiais para **Nocturne** (1999, Terminal Reality) rodar bem em PCs atuais, no **Windows** e no **Linux (Wine)**.

> 🇺🇸 English summary [below](#english).

Um único executável (`NocturneFix.exe`, ~10 KB) que corrige o `nocturne.exe` original e configura o jogo. **Nenhum arquivo do jogo é distribuído aqui**: você precisa da sua própria cópia (CD original).

## O que é corrigido

| # | Problema | Correção |
|---|----------|----------|
| 1 | **Crash ao abrir** (Wine e drivers modernos): a tela de 8 bits é criada com a flag de 3D e o DirectDraw atual recusa | remove a flag 3D só nos modos de 8 bits |
| 2 | **Carregamentos, menus e transições lentíssimos** (dezenas de segundos de tela preta) | conserta o relógio interno do jogo, que perdia tempo a cada consulta em CPUs rápidas |
| 3 | Vídeo de abertura (quadrado preto em sistemas atuais) | vídeo de abertura removido, o jogo abre direto no menu |
| 4 | **CPU/GPU no máximo e ventoinhas a toda** em um jogo de 1999 | limitador de **60 FPS** e esperas que cedem a CPU (no teste: menu de 41 W/100 °C para 9 W/61 °C) |
| + | Preso em **640×480** | ativa o 3D por hardware (DirectX 7) e escolhe a resolução pela proporção da tela |

Resolução escolhida automaticamente (o motor suporta no máximo **1024 linhas**):

| Tela | Resolução do jogo |
|------|-------------------|
| 16:9 | 1600×900 |
| 16:10 | 1440×900 |
| 4:3 | 1280×960 |
| 5:4 | 1280×1024 |

O menu principal é uma imagem 2D fixa de 640×480 (4:3), então nele aparecem faixas laterais em telas widescreen. No jogo, não.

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
- aplica as correções e configura o `system\nocturne.ini`;
- no Wine, também define `csmt=0` (menos uso de CPU) e o driver gráfico `wayland,x11`.

**Para desfazer:** apague o `nocturne.exe` e renomeie `nocturne.exe.orig` para `nocturne.exe`.

### Observações para Windows

- Se o jogo estiver em `C:\Program Files`, o Windows pedirá permissão de administrador (UAC). Isso é necessário para gravar na pasta.
- Executáveis pequenos e desconhecidos às vezes geram alerta de antivírus/SmartScreen. O código-fonte completo está em [`src/`](src) e você pode compilar o seu próprio (veja abaixo).
- Se o 3D apresentar falhas no Windows 10/11, o [dgVoodoo2](https://dege.freeweb.hu/dgVoodoo2/) costuma resolver problemas de DirectX 7 em jogos antigos.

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

Não precisa de Windows nem de MinGW, só de LLVM no Linux:

```bash
cd src && ./build.sh      # requer clang, lld e llvm (llvm-dlltool, llvm-rc)
```

O executável não usa runtime C: chama a API Win32 diretamente.

- [`src/nocturnefix.c`](src/nocturnefix.c): o patcher.
- [`src/patchdata.h`](src/patchdata.h): os 175 bytes alterados (17 trechos) e os hashes.
- [`src/cave.s`](src/cave.s): limitador de FPS em assembly x86, montado em `0x573aa0`.
- [`tools/patch_nocturne.py`](tools/patch_nocturne.py): versão de referência do patch em Python.

Detalhes técnicos de cada bug e de cada endereço estão em [`docs/TECNICO.md`](docs/TECNICO.md).

## Aviso legal

Projeto de fã, sem relação com a Terminal Reality, a Gathering of Developers ou os atuais detentores dos direitos. *Nocturne* é propriedade dos respectivos donos. Este repositório contém apenas o patcher (licença MIT) e **não distribui nenhum arquivo do jogo**: use apenas com uma cópia que você possua.

---

## English

**NocturneFix** is a tiny (~10 KB) single-file patcher for **Nocturne (1999)** v1.0 (original English CD, `nocturne.exe` SHA-256 `216205a0…3a844`). It runs natively on **Windows** and on **Linux through Wine**.

**Fixes:**
1. Crash on startup with modern DirectDraw/Wine (8-bit primary surface created with `DDSCAPS_3DDEVICE`).
2. Extremely slow loads, menus and transitions: the game's QPC timer dropped the fractional part on every call, so the clock nearly stopped on fast CPUs.
3. Intro video removed.
4. No frame limit and busy-waiting everywhere: adds a **60 FPS limiter** and yielding waits (menu went from 41 W/100 °C to 9 W/61 °C in testing).
5. Enables hardware 3D (DirectX 7) and picks a resolution matching your screen's aspect ratio (the engine is limited to 1024 lines).

**Usage:** download `NocturneFix.exe` from [Releases](../../releases/latest), put it in the game folder and run it (Linux: `wine NocturneFix.exe` using the game's prefix). The original executable is kept as `nocturne.exe.orig`. On Wine it also sets `csmt=0` and the `wayland,x11` graphics driver.

**Build:** `cd src && ./build.sh` (clang + lld + llvm, no MinGW needed).

No game files are distributed. Use your own legally owned copy.
