# NocturneFix

Correções não oficiais para **Nocturne** (1999, Terminal Reality) rodar bem em PCs atuais, no **Windows** e no **Linux (Wine)**. Desde a 1.6, também para **Blair Witch Volume I, II e III** (2000, mesmo motor); veja [Blair Witch](#blair-witch-vol-iiii).

> 🇺🇸 English summary [below](#english).

Um único executável (`NocturneFix.exe`, ~3 MB) que **atualiza o jogo para a v1.00.52** (patch oficial de 2000, já embutido), corrige o `nocturne.exe`, instala um **renderizador Direct3D 9 novo** e configura o jogo. **O repositório não distribui arquivos do jogo**: você precisa da sua própria cópia (CD original).

## Novidades

- **1.9** — **falas tratadas** nos quatro jogos: volume parelho entre personagens (cada fala vai ao nível típico do jogo), voz mais clara e compressão suave; as falas passam de MP3 para WAV na taxa original (o jogo já procura `.wav` antes de `.mp3`). Os `.POD` de falas ficam maiores (centenas de MB).
- **1.8.1** — **ambiente envolvente**: vento, chuva, rio, cachoeira, grilos e fogo em estéreo ao seu redor (com o DSOAL).
- **1.8** — **música em estéreo** e **efeitos sonoros com mais corpo** (impactos, portas, golpes, quedas, criaturas e passos, nos quatro jogos), **reverb de ambiente em todos os cenários** (Nocturne e Blair Witch I–III, cada câmera com a acústica do lugar: sala, corredor, caverna, galpão, rua, floresta) e **som 3D centrado no personagem** (Nocturne e Blair Witch I–III): o jogo punha o "ouvido" na câmera fixa, então sons ao lado do Stranger soavam longe e pulavam a cada troca de câmera; agora o ouvinte fica no herói, com a orientação da câmera (esquerda/direita seguem a tela). Também: Blair Witch III: o bacamarte e a pistola de pederneira não deixam mais um "chiado" depois do disparo. Nocturne: **Alt+F4 / fechar a janela** não faz mais o jogo falhar ao sair.
- **1.7.1** — (não publicada; incluída na 1.8) Blair Witch III: o bacamarte e a pistola de pederneira não deixam mais um "chiado" depois do disparo (gravações já brilhantes recebem realce leve). Nocturne: **Alt+F4 / fechar a janela** não faz mais o jogo falhar ao sair.
- **1.7** — **som renovado** nos quatro jogos: **sons de armas remasterizados** (impacto grave, estalo mais nítido, cauda de ambiente), processados na hora a partir dos sons do seu próprio jogo, e **áudio moderno com DSOAL + OpenAL Soft** (DirectSound3D/EAX, 48 kHz, som 3D para fone com `--fone`). Veja [Som](#sons-de-armas). `NocturneFix --som-original` volta tudo ao original.
- **1.6.3** — corrige um bug do próprio fix: depois de **~30 minutos de jogo** o relógio do jogo parava e o jogo "congelava" (por exemplo, ao fechar o menu de pausa). Atualize se você usa qualquer versão anterior com a correção de carregamentos.
- **1.6.2 / 1.6.1** — some a **listra fina nas bordas** da tela (defeito das imagens de fundo originais, visível quando ampliadas); Blair Witch: não fecha mais ao repetir uma fala antes de ela acabar.
- **1.6** — suporte a **Blair Witch Volume I, II e III**.

Para atualizar, basta rodar o `NocturneFix.exe` novo na pasta do jogo.

## O que é corrigido

| # | Problema | Correção |
|---|----------|----------|
| 0 | Jogo na v1.0, com bugs de script e sem o som ambiente do Ato 1 | aplica o **patch oficial 1.00.52** (Gathering of Developers, jan/2000): scripts da história que podiam travar (ex.: o Tommy preso no banco da igreja), som ambiente do Ato 1, mixagem de áudio. Não precisa baixar nem rodar o instalador antigo, que trava no Wine |
| 1 | **Crash ao abrir** (Wine e drivers modernos): a tela de 8 bits é criada com a flag de 3D e o DirectDraw atual recusa | remove a flag 3D só nos modos de 8 bits |
| 2 | **Carregamentos, menus e transições lentíssimos** (dezenas de segundos de tela preta) | conserta o relógio interno do jogo, que perdia tempo a cada consulta em CPUs rápidas (desde a 1.6.3 sem o estouro que fazia o jogo congelar após ~30 min) |
| 3 | Vídeo de abertura (quadrado preto em sistemas atuais) | vídeo de abertura removido, o jogo abre direto no menu |
| 4 | **CPU/GPU no máximo e ventoinhas a toda** em um jogo de 1999 | limitador de **60 FPS** e esperas que cedem a CPU (no teste: menu de 41 W/100 °C para 9 W/61 °C) |
| 6 | **"Skip cinematic" congelava o jogo** em cinemáticas sem ponto de pulo (bug do original) | o pulo funciona quando existe; quando não existe, a cena simplesmente continua |
| 8 | Som 3D "ouvido" pela **câmera fixa**: sons perto do personagem soavam distantes e mudavam de lugar a cada corte de câmera | o ouvinte 3D fica no **personagem**, com a orientação da câmera (esquerda/direita continuam batendo com a tela) |
| 7 | **Alt+F4 / fechar a janela fazia o jogo falhar** ao sair (o jogo ainda desenhava um quadro com a janela já destruída) | fechar a janela encerra o jogo na hora |
| 5 | Menu de opções só oferecia até 1280×1024 (e mostrava "320×240" para qualquer outra) | lista **640×480 até 1920×1200**, só as que cabem no seu monitor |
| + | Preso em **640×480** e limitado a **1024 linhas** | **`tridx9.dll`**: renderizador **Direct3D 9** escrito do zero no lugar do original (DirectX 7). Roda até **1920×1200** |
| + | Cenários borrados em resolução alta | fundos ampliados com **bicúbico + nitidez adaptativa** (estilo AMD CAS), **filtro anisotrópico 16x** e **vsync**, já ligados por padrão. As bordas defeituosas das imagens originais (listra clara na direita/no topo) são ignoradas (`d3d9TrimEdges=0` no `system\render.ini` desliga) |

### Sons de armas

Os disparos originais são gravações mono de 22 kHz de 1999, abafadas e sem peso. O NocturneFix pega os WAVs de armas que já estão no `.POD` do jogo e gera versões novas em 48 kHz:

- **impacto grave** sintetizado sob cada disparo (varredura de 120 a 40 Hz);
- **estalo** recuperado (excitador harmônico para as frequências que a gravação de 22 kHz cortou), com saturação e compressão;
- **cauda de ambiente** de ~2,5 s (reflexões e ruído decaindo, por convolução), o tiro "rolando" ao longe;
- volume igualado ao original (+3 dB), mono para o posicionamento 3D continuar funcionando.

| Jogo | Sons tratados |
|---|---|
| Nocturne | Colt .45, espingarda, elephant gun, metralhadora, lança-chamas, torreta, tiros dos inimigos, engatilhar/sem munição (18) |
| Blair Witch I | Colt .45, espingarda, elephant gun, metralhadora, rifle com silenciador, lança-chamas, mecânica (11) |
| Blair Witch II | Colt .45, espingarda, coronhada, sem munição (4) |
| Blair Witch III | flintlock, blunderbuss, cajados (fogo, raio, sagrado, queimar), explosões, tempestade (13) |

**Efeitos em geral (1.8):** impactos (portas, quedas, golpes, machado, vidro, desabamentos), criaturas (ataque, dor, morte, rugidos) e passos ganham corpo e peso, com volume igual ao original, sem realce de agudos e sem cauda (o [reverb por cenário](#reverb-por-cenário) dá o espaço). Clima e ambiente (vento, chuva, rio, cachoeira, água, grilos, fogo, fundos de floresta e cidade) ganham só corpo e grave, sem mexer nos agudos (são ruído) e no mesmo volume; os que tocam em loop (marcados no `.SFX`) são processados em ciclo, sem estalo na emenda. **Ambiente envolvente:** com o DSOAL instalado, os loops de clima (vento, chuva, rio, cachoeira, grilos, fogo) viram estéreo: o ouvido direito recebe o mesmo loop deslocado de meio ciclo, então os dois lados têm o mesmo timbre e volume mas não são iguais, e o som fica ao redor em vez de vir de um ponto. Só com o DSOAL porque o jogo cria esses sons como 3D, e o DirectSound do Windows recusa 3D em estéreo (se houver outro `dsound.dll` na pasta, ficam mono).

**Falas (1.9):** o carregador de diálogos dos quatro jogos procura `sound\<fala>.wav` antes do `.mp3`. O fix decodifica cada fala MP3 ([minimp3](https://github.com/lieff/minimp3), domínio público), trata a voz na **taxa original** (graves embolados reduzidos, presença em 3 kHz, compressão suave), leva cada fala ao **nível mediano daquele jogo** (as que estavam muito baixas ou altas ficam parelhas; limite de ±9 dB) e grava em WAV; na tabela do `.POD` o nome `FALA.MP3` vira `FALA.WAV` e o `.SFX` da fala tem o `length` comentado (o motor só precisa dele para MP3). O MP3 original continua no arquivo; `--som-original` desfaz. Custo: Nocturne +245 MB, Blair Witch I ~+380 MB, II ~+210 MB, III ~+260 MB.

**Música:** as trilhas em WAV ganham 48 kHz, um pouco de grave e brilho, no mesmo volume; as que tocam sem posição 3D viram **estéreo** (Lauridsen: a soma dos canais é exatamente o mono original, o grave fica no centro), saindo do "meio da cabeça" no fone. As do Blair Witch II têm posição 3D e ficam mono; as do Vol. III são MP3 e ficam como estão. A escolha é pelo nome do arquivo; falas ficam como estão. Ao todo: Nocturne 370 sons (armas, efeitos, ambiente e música), Blair Witch I 414, II 203, III 224.

Nenhum som vem dentro do patcher: tudo é calculado a partir dos arquivos do seu jogo (leva poucos segundos). Os sons novos são **anexados no fim do `.POD`** e só as entradas da tabela apontam para eles; os dados originais continuam no arquivo. **Para voltar aos sons originais:** `NocturneFix.exe --som-original` (restaura a tabela, guardada em `SOUND.POD.nfsom`/`HH_SOUNDS.POD.nfsom`, e devolve o `.POD` ao tamanho original). Com o jogo aberto o `.POD` fica bloqueado e os sons não são alterados: feche o jogo e rode de novo.

### Reverb por cenário

O motor do jogo já troca o reverb (EAX 1.0) a cada câmera, conforme o arquivo `.set` de cada cenário, mas no Nocturne os designers só preencheram **61 das 1.534 câmeras** (salão da mansão, corredor do castelo, cavernas da mina e do templo); no resto o reverb ficava desligado. O NocturneFix preenche as outras 1.473 com o preset que combina com o lugar, escolhido olhando o fundo pré-renderizado de cada câmera:

| Cenário | Presets |
|---|---|
| Mina, templo | caverna |
| Fábricas, armazém | galpão (hangar) |
| Cidade (Hamburg), cemitério | exterior aberto; interiores como sala |
| Chicago | becos e ruas; interiores e escadarias |
| Floresta | floresta, desfiladeiro, cabanas |
| Castelo, mansão, teatro, QG | salas de pedra, corredores, salões, auditório, quartos |

As 61 câmeras definidas pelos designers ficam como estão. Nos **Blair Witch I–III** nenhuma câmera tinha reverb (o motor suporta, mas não foi usado): o fix preenche as 2.423 câmeras dos três volumes (floresta, casas, igreja, cavernas, ravinas e rochedos, delegacia, vila), em [`tools/reverb_bw.txt`](tools/reverb_bw.txt). A tabela do Nocturne está em [`tools/reverb_noc.txt`](tools/reverb_noc.txt); a alteração usa o mesmo mecanismo reversível dos sons de armas (`--som-original` desfaz). O reverb precisa do DSOAL (instalado pelo fix).

### Áudio moderno (DSOAL)

O NocturneFix instala o **[DSOAL](https://github.com/kcat/dsoal)** (`dsound.dll` + `dsoal-aldrv.dll`, binários oficiais sem modificação, LGPL), que roda o DirectSound3D e o EAX do jogo em cima do **OpenAL Soft**:

- mixagem em **48 kHz** com reamostragem de alta qualidade (`bsinc24`) e reverb EAX;
- o `system\nocturne.ini` (ou `bw3.ini`) passa a usar o caminho de áudio "por hardware", que o DSOAL oferece (`HwMixingEnabled=1`, ou `AccelEnabled=2` no Vol. III, e `MaxSwLatency=0.15`); os valores anteriores ficam em `nfsom-audio.ini`;
- **joga de fone?** Rode `NocturneFix.exe --fone`: liga o **HRTF** (som 3D binaural: dá para ouvir se o som vem de trás, de cima). Em caixas de som o HRTF piora, por isso vem desligado; `--caixas` desliga de novo. A escolha fica no `alsoft.ini` da pasta do jogo (um `alsoft.ini` seu, sem a marca do NocturneFix, é mantido);
- no Wine, o patcher grava `AppDefaults\<exe>\DllOverrides dsound=native,builtin` (no Windows o jogo já usa a `dsound.dll` da própria pasta);
- se já existir outro `dsound.dll` na pasta (outro wrapper), o DSOAL não é instalado.

Licenças e links do código-fonte (versões exatas: DSOAL `7ce0fbd`, OpenAL Soft 1.25.2 `f9745d281`) vão junto, em `DSOAL-LICENCAS.txt` na pasta do jogo ([`licenses/DSOAL-LICENCAS.txt`](licenses/DSOAL-LICENCAS.txt) no repositório). `--som-original` remove o DSOAL, o `alsoft.ini` e a regra do Wine e volta o ini de som ao que era.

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

- **Nocturne do CD original em inglês**, na versão **1.0** (`nocturne.exe` SHA-256
  `216205a09fb00008b37f115820e82c588d083873a34164f41c4d353761a3a844`) ou já com o
  **patch oficial 1.00.52** (`333e12d182294b13ded2ffca4c51828dff663c6c420a8c6c673efbae4b0d7325`).
- **Blair Witch Volume I, II e III**: os executáveis de referência são os do **LGU Repack by Bladez1992 (Volumes I thru III)**,
  versão inglesa: `nocturne.exe` (Vol. I) `c30b8ba37ea7a2aae2375e18d07ea6bef8ff20cbb01b980c6192a4175123719f`,
  `blairwitch2.exe` (Vol. II) `2b7d2c49a1d61277627f3969237b493932d131e8a8b26f97b09a585c04c6aa2d` e
  `bw3.exe` (Vol. III) `a4f181f28de7cb827e055f52365699173076e935d98d3ac7dff402095dd1fb22`.
- Windows 7 ou mais novo, ou Linux com Wine (testado com Wine 11).

**Versões suportadas:** o fix foi desenvolvido e testado **somente** com os executáveis acima (Nocturne do CD 1.0 em inglês,
ou com o patch oficial 1.00.52, e os do repack LGU do Blair Witch). O patcher confere o SHA-256 antes de mexer em qualquer
coisa: qualquer outro executável (outros idiomas, versões com crack/no-CD, outras revisões ou repacks) é **recusado sem
alterar nada**. Não há planos de testar cada executável que existe por aí.

## Como usar

1. Instale o jogo a partir do CD (no Linux, veja [Instalação no Linux](#instalação-no-linux) abaixo).
2. Baixe o `NocturneFix.exe` em **[Releases](../../releases/latest)**.
3. Copie o `NocturneFix.exe` para a **pasta do jogo** (onde está o `nocturne.exe`) e:
   - **Windows:** dê dois cliques nele (ou arraste o `nocturne.exe` em cima dele).
   - **Linux:** `cd pasta/do/jogo && wine NocturneFix.exe` (use o mesmo `WINEPREFIX` do jogo).
4. Jogue normalmente pelo `nocturne.exe`.

O NocturneFix:
- confere o SHA-256 do `nocturne.exe` (detecta se já está corrigido);
- na v1.0, aplica o patch oficial 1.00.52 (8 arquivos, cada um conferido por SHA-256 antes e depois; arquivos ausentes numa instalação mínima ou alterados por mods ficam como estão). O exe da 1.0 é guardado como `nocturne.exe.v10`;
- salva o exe oficial sem correções como **`nocturne.exe.orig`**;
- aplica as correções;
- instala o `tridx9.dll` (renderizador Direct3D 9) e configura o `system\nocturne.ini` para usá-lo;
- remasteriza os sons de armas no `SOUND.POD` ([Sons de armas](#sons-de-armas)) e instala o DSOAL ([Áudio moderno](#áudio-moderno-dsoal));
- no Wine, também define `csmt=0` (menos uso de CPU) e o driver gráfico `wayland,x11`.

**Para desfazer:** sons de armas: `NocturneFix.exe --som-original`. Exe: apague o `nocturne.exe` e renomeie `nocturne.exe.orig` para `nocturne.exe`. Para voltar só ao renderizador original (DirectX 7), troque `rendererDLLPath=tridx9.dll` por `rendererDLLPath=tridx7.dll` em `system\nocturne.ini` e use uma resolução de até 1024 linhas.

Se algo der errado no 3D, o `tridx9.dll` grava um log em `tridx9.log` na pasta do jogo.

**Atualizando de uma versão anterior:** é só rodar o `NocturneFix.exe` novo. Ele reconhece um exe corrigido por versão anterior, desfaz as correções antigas e atualiza tudo (inclusive para a 1.00.52). Instalou um ato depois (instalação mínima)? Rode o fix de novo para atualizar os arquivos dele.

## Blair Witch Vol. I–III

O mesmo `NocturneFix.exe` reconhece os executáveis dos três volumes (pelo SHA-256) e aplica:

| Problema | Correção |
|----------|----------|
| Personagens pretos e falhas com o renderizador original (DirectX 7) | o `tridx9` (variante para o Blair Witch, com as 53 funções do renderizador desses jogos) é instalado **no lugar do `tridx7.dll`**; o original fica como `tridx7.dll.orig` |
| Crash com a tela de 8 bits, loadings lentos, CPU no máximo | as mesmas correções do Nocturne (8 bits, timer, limite de 60 FPS) |
| Menu de resolução até 1280×960 | texto com a resolução real e opções de 640×480 a 1920×1200 (filtradas pelo desktop) |
| Fechar a janela (Alt+F4/X) deixava o jogo rodando invisível | fechar a janela encerra o jogo |
| Crash ("ABNORMAL TERMINATION") ao repetir uma fala antes de ela acabar (ex.: clicar várias vezes na banheira com o Doc Holliday, Vol. I) | bug original do som corrigido: o jogo só libera o canal que terminou |
| Som 3D "ouvido" pela câmera fixa (sons perto do personagem soavam longe e pulavam a cada corte) | o ouvinte 3D fica no personagem, com a orientação da câmera |
| Tiros abafados e sem peso | [sons de armas remasterizados](#sons-de-armas) (`SOUND.POD` nos Vol. I e III, `HH_SOUNDS.POD` no Vol. II) |

Uso: copie o `NocturneFix.exe` para a pasta do volume (onde está o `nocturne.exe`, o `blairwitch2.exe` ou o `bw3.exe`) e rode, como no Nocturne. Os exes suportados são os do **LGU Repack by Bladez1992 (Volumes I thru III)**, versão inglesa (Vol. I `c30b8ba3…`, Vol. II `2b7d2c49…`, Vol. III `a4f181f2…`; hashes completos em [Requisitos](#requisitos)).
Para desfazer: volte o exe e o `tridx7.dll` pelos arquivos `.orig`; os sons, com `NocturneFix.exe --som-original`.

O renderizador é instalado com o nome `tridx7.dll` porque o jogo regrava `rendererDLLPath=tridx7.dll` ao sair das opções. Testado só no Linux/Wine (driver Wayland).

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

O DSOAL entra sem modificação a partir de `src/dsoal/` (não versionado; `dsound.dll` e `dsoal-aldrv.dll` da pasta Win32 do `DSOAL.zip` "latest-master" de [kcat/dsoal](https://github.com/kcat/dsoal/releases), conferidos por SHA-256 no `build.sh`; outra pasta com `DSOAL=`).

O patch oficial entra como um pacote de deltas (`src/v52delta.bin`) que **não fica no repositório**, porque contém dados do jogo. Para gerá-lo, você precisa dos arquivos da 1.0 e dos mesmos arquivos já na 1.00.52: `tools/mk_v52delta.py pasta_1.0 pasta_1.00.52 src/v52delta.bin` (veja [`docs/TECNICO.md`](docs/TECNICO.md)).

As correções do Blair Witch também entram como deltas (`src/bwdelta.bin`, só com os bytes das correções), gerados a partir dos três exes originais: `tools/mk_bwdelta.py vol1/nocturne.exe vol2/blairwitch2.exe vol3/bw3.exe src/bwdelta.bin`. A referência em Python é o [`tools/patch_bw.py`](tools/patch_bw.py); o `build.sh` compila também a variante do renderizador (`src/build_bw.sh`, `-DBW`).

Nada usa runtime C: tudo chama a API Win32 e o Direct3D 9 diretamente.

- [`src/fix/nocturnefix.c`](src/fix/nocturnefix.c): o patcher (embute o `tridx9.dll` e os deltas do patch oficial).
- [`src/fix/patchdata.h`](src/fix/patchdata.h): os bytes alterados no exe (v1.0 e v1.00.52) e os hashes, gerado por `tools/gen_patchdata.py`.
- [`src/fix/gunfx.h`](src/fix/gunfx.h): remaster dos sons de armas (reamostragem, EQ, excitador, compressor, convolução por FFT, sem libm) e a alteração reversível do `.POD`. Testável no Linux com [`tools/gunfx_cli.c`](tools/gunfx_cli.c); [`tools/gunfx_ref.sh`](tools/gunfx_ref.sh) é a referência em ffmpeg usada na calibração.
- [`src/tridx9/tridx9.c`](src/tridx9/tridx9.c): o renderizador Direct3D 9 (mesma interface `APIDLL*` do original).
- [`src/asm/`](src/asm): código em assembly x86 injetado no exe (limitador de FPS, menu de resolução).
- [`tools/patch_nocturne.py`](tools/patch_nocturne.py): versão de referência do patch em Python (as duas versões do exe); `tools/mkcaves.py` monta as caves de `src/asm/` por versão.
- [`tools/mkdelta.py`](tools/mkdelta.py) / [`tools/mk_v52delta.py`](tools/mk_v52delta.py): formato de delta próprio usado para o patch oficial.

Detalhes técnicos de cada bug e de cada endereço estão em [`docs/TECNICO.md`](docs/TECNICO.md).

## Aviso legal

Projeto de fã, sem relação com a Terminal Reality, a Gathering of Developers ou os atuais detentores dos direitos. *Nocturne* é propriedade dos respectivos donos. Este repositório contém apenas o patcher (licença MIT) e **não distribui nenhum arquivo do jogo**. O executável publicado embute o DSOAL e o OpenAL Soft (LGPL, de Chris Robinson e colaboradores), sem modificação, com licenças e links do código-fonte em `licenses/DSOAL-LICENCAS.txt`. O executável publicado inclui, como deltas, as alterações do patch oficial 1.00.52, distribuído gratuitamente pela Gathering of Developers em 2000. Use apenas com uma cópia que você possua.

---

## English

**NocturneFix** is a single-file patcher (~3 MB) for **Nocturne (1999)**, original English CD, v1.0 (`nocturne.exe` SHA-256 `216205a0…3a844`) or official patch 1.00.52 (`333e12d1…7325`). It runs natively on **Windows** and on **Linux through Wine**.

**Fixes:**
0. **Official 1.00.52 patch built in** (Gathering of Developers, Jan 2000): story script fixes, Act 1 ambient sound, audio mixing. Applied by the patcher itself (no need for the old installer, which crashes under Wine), with SHA-256 checks on every file; missing (minimal install) or modded files are left alone.
1. Crash on startup with modern DirectDraw/Wine (8-bit primary surface created with `DDSCAPS_3DDEVICE`).
2. Extremely slow loads, menus and transitions: the game's QPC timer dropped the fractional part on every call, so the clock nearly stopped on fast CPUs. (1.6.3 fixes a bug in earlier versions of this fix: the clock overflowed and stopped after ~30 minutes, freezing the game e.g. when closing the pause menu.)
3. Intro video removed.
4. No frame limit and busy-waiting everywhere: adds a **60 FPS limiter** and yielding waits (menu went from 41 W/100 °C to 9 W/61 °C in testing).
5. Options menu now lists 640×480 up to 1920×1200 (filtered by your desktop size).
6. "Skip cinematic" no longer freezes the game forever on cutscenes that have no skip point (an original bug: the fallback fast-forward stopped updating animations, so the cutscene never ended).
6b. Closing the window (Alt+F4/X) no longer crashes the game on exit (it drew one more frame after the window was destroyed); it now quits right away.
6c. 3D audio (Nocturne and Blair Witch I–III) is now heard from the **character** instead of the fixed camera (listener moved to the hero, keeping the camera orientation so left/right still match the screen): sounds next to the Stranger no longer sound far away or jump around on every camera cut.
7. **New Direct3D 9 renderer (`tridx9.dll`)** written from scratch to replace the original DirectX 7 one, removing its 1024-line limit: the game runs at up to **1920×1200** (the cap comes from the game executable's own 1200-row tables).
8. Better image out of the box: the 640×480 pre-rendered backgrounds are upscaled with bicubic + adaptive sharpening (AMD CAS style), plus 16x anisotropic filtering and vsync. The artifact rows/columns at the edges of the original backgrounds (thin light stripes on the right/top when upscaled) are hidden (`d3d9TrimEdges=0` turns it off). Optional `d3d9Sharpen`/`d3d9Upscale`/`d3d9Aniso`/`d3d9VSync` keys in `system\render.ini`.

**Supported executables:** the fix was developed and tested **only** with the original English CD `nocturne.exe` (v1.0 or official patch 1.00.52) and, for **Blair Witch**, the executables from the **LGU Repack by Bladez1992 (Volumes I thru III)**, English (SHA-256 `c30b8ba3…` / `2b7d2c49…` / `a4f181f2…`, full hashes in the Portuguese section). The patcher checks SHA-256 first; any other executable (other languages, cracked/no-CD, other revisions or repacks) is refused without changing anything. There are no plans to test every executable out there.

**Blair Witch Volume I, II and III** (same engine, English versions) are supported since 1.6: put `NocturneFix.exe` in the volume's folder and run it. It patches the exe (8-bit crash, timer/slow loads, 60 FPS limiter, resolution menu up to 1920×1200, closing the window now quits instead of leaving the game running invisibly, no crash when a voice line is replayed before it ends) and installs a Blair Witch build of the Direct3D 9 renderer **as `tridx7.dll`** (the game rewrites `rendererDLLPath` to `tridx7.dll`), which also fixes black characters under Wine. Originals are kept as `.orig`. Tested on Linux/Wine only.

**Remastered weapon sounds (1.7)** in all four games: the 22 kHz mono gunshots get a synthesized low-end punch, a restored crack (harmonic exciter, saturation, compression) and a ~2.5 s environment tail (convolution), at 48 kHz, level-matched and still mono for 3D positioning. Nothing is shipped: the patcher processes the WAVs already in your game's `.POD`, appends the new ones to the end of the file and repoints only the table entries. `NocturneFix.exe --som-original` restores the original table (kept in `*.POD.nfsom`) and truncates the file back.

**General effects (1.8):** impacts, doors, hits, falls, creatures and footsteps get more body and weight at the original level (no added treble, no tail); weather/ambience (wind, rain, water, crickets, fire) gets a gentle low-end lift, loop-safe, and with DSOAL the ambient loops become enveloping stereo (right ear = same loop shifted by half a cycle); WAV music gets a light remaster and, where it is not 3D-positioned, a mono-compatible stereo widening (Lauridsen). Speech is left alone.

**Speech (1.9):** the dialogue loader prefers `sound\<line>.wav` over `.mp3`, so the patcher decodes each MP3 line (minimp3, public domain), treats the voice at its original sample rate (less mud, 3 kHz presence, gentle compression), levels every line to the game's median speech level (±9 dB cap) and stores it as WAV, renaming the table entry `.MP3` → `.WAV` and commenting out the MP3-only `length` in its `.SFX`. Reversible with `--som-original`; speech `.POD`s grow by a few hundred MB.

**Per-scene reverb (1.8):** the engine switches the EAX reverb on every camera cut from the scene's `.set` file, but the designers only filled 61 of Nocturne's 1,534 cameras and none of Blair Witch's 2,455. The patcher fills the other 1,473 (Nocturne) and 2,423 (Blair Witch I–III, [`tools/reverb_bw.txt`](tools/reverb_bw.txt)) with a matching preset (room, corridor, cave, hangar, street, forest...), chosen from each camera's pre-rendered background ([`tools/reverb_noc.txt`](tools/reverb_noc.txt)); reversible with `--som-original`.

**Modern audio (1.7):** installs unmodified [DSOAL](https://github.com/kcat/dsoal) builds (DirectSound3D/EAX on top of OpenAL Soft, LGPL; commit `7ce0fbd`, OpenAL Soft 1.25.2 `f9745d281`; licenses and source links in `DSOAL-LICENCAS.txt`): 48 kHz output with `bsinc24` resampling, the game's hardware audio path enabled in its ini, and on Wine an `AppDefaults` `dsound=native,builtin` override. Playing on headphones? Run `NocturneFix.exe --fone` for HRTF (binaural 3D sound); `--caixas` turns it off. `--som-original` removes it all.

Running a newer `NocturneFix.exe` over an older install upgrades it automatically (including to 1.00.52). The renderer also recovers from Direct3D 9 device loss (alt-tab) and keeps CPU usage on par with the original renderer.

**Usage:** download `NocturneFix.exe` from [Releases](../../releases/latest), put it in the game folder and run it (Linux: `wine NocturneFix.exe` using the game's prefix). The official executable without fixes is kept as `nocturne.exe.orig` (and the 1.0 one as `nocturne.exe.v10`); the patcher installs `tridx9.dll` and sets the resolution from your screen. On Wine it also sets `csmt=0` and the `wayland,x11` graphics driver. `tridx9.dll` has been tested on Linux/Wine only so far; device-loss recovery (alt-tab) is implemented but has only been exercised with a forced-reset test, so Windows reports are welcome.

**Build:** `cd src && ./build.sh` (clang + lld + llvm + Wine headers, no MinGW needed).

No game files are distributed. Use your own legally owned copy.
