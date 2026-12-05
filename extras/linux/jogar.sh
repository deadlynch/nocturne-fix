#!/bin/bash
# Lançador opcional para Linux + KDE Plasma (Wayland).
# Coloque este arquivo e o fundo.qml na pasta do jogo (ao lado do nocturne.exe).
#  - usa o driver Wayland do Wine (escala 640x480 / resolução do 3D para tela cheia)
#  - abre um fundo preto em tela cheia atrás do jogo (qml6)
#  - deixa o painel do Plasma em ocultação automática durante o jogo e restaura ao sair
# Uso: WINEPREFIX=~/.wine-nocturne ./jogar.sh
D=$(cd "$(dirname "$0")" && pwd)
export WINEDEBUG=${WINEDEBUG:--all}
PS(){ qdbus6 org.kde.plasmashell /PlasmaShell org.kde.PlasmaShell.evaluateScript "$1" 2>/dev/null; }
ORIG=$(PS 'print(panels().map(p=>p.hiding).join(","))')
restaura(){ kill $FUNDO 2>/dev/null; [ -n "$ORIG" ] && PS "var o='$ORIG'.split(','); panels().forEach((p,i)=>{ if(o[i]) p.hiding=o[i]; })"; }
trap restaura EXIT INT TERM
PS "panels().forEach(p=>p.hiding='autohide')"
command -v qml6 >/dev/null && { qml6 "$D/fundo.qml" >/dev/null 2>&1 & FUNDO=$!; sleep 1; }
cd "$D"
env -u DISPLAY wine nocturne.exe "$@"
