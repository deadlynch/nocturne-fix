#!/bin/bash
# Compila tridx9bw.dll: o tridx9 com -DBW, para Blair Witch Vol. I-III (53 exports do tridx7 do BW).
# Instalar: copiar como tridx9.dll na pasta de cada volume e apontar rendererDLLPath=tridx9.dll no system/nocturne.ini.
set -e; cd "$(dirname "$0")/tridx9"
WINEINC=${WINEINC:-/usr/include/wine}
for l in k32 u32 d3d9; do llvm-dlltool -m i386 -k -d $l.def -l $l.lib; done
clang --target=i686-pc-windows-msvc -O2 -msse2 -mfpmath=sse -ffreestanding -fno-builtin -fno-stack-protector \
      -fms-extensions -isystem $WINEINC/msvcrt -isystem $WINEINC/windows -w -DBW -c tridx9.c -o tridx9bw.obj
lld-link /dll /entry:DllMainCRTStartup /nodefaultlib /base:0x10000000 /def:tridx9bw.def /out:tridx9bw.dll \
         tridx9bw.obj k32.lib u32.lib d3d9.lib /safeseh:no
ls -l tridx9bw.dll
