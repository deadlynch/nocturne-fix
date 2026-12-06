#!/bin/bash
# Compila tridx9.dll e NocturneFix.exe no Linux, sem MinGW.
# Requer: clang, lld (lld-link), llvm (llvm-dlltool, llvm-rc) e os headers do Windows que vêm com o Wine
# (/usr/include/wine/windows), usados para o d3d9.h.
set -e; cd "$(dirname "$0")"
WINEINC=${WINEINC:-/usr/include/wine}

echo "== tridx9.dll (renderizador Direct3D 9)"
( cd tridx9
  for l in k32 u32 d3d9; do llvm-dlltool -m i386 -k -d $l.def -l $l.lib; done
  clang --target=i686-pc-windows-msvc -O2 -msse2 -mfpmath=sse -ffreestanding -fno-builtin -fno-stack-protector \
        -fms-extensions -isystem $WINEINC/msvcrt -isystem $WINEINC/windows -w -c tridx9.c -o tridx9.obj
  lld-link /dll /entry:DllMainCRTStartup /nodefaultlib /base:0x10000000 /def:tridx9.def /out:tridx9.dll \
           tridx9.obj k32.lib u32.lib d3d9.lib /safeseh:no )

echo "== embutindo tridx9.dll no patcher"
python3 - <<'PY'
b = open('tridx9/tridx9.dll', 'rb').read()
rows = ',\n'.join(','.join(str(x) for x in b[i:i+40]) for i in range(0, len(b), 40))
open('fix/tridx9_dll.h', 'w').write('/* tridx9.dll embutido (gerado por build.sh) */\nstatic const unsigned char TRIDX9_DLL[%d]={\n%s};\n' % (len(b), rows))
PY

echo "== NocturneFix.exe"
( cd fix
  for l in kernel32 user32 advapi32 comdlg32; do llvm-dlltool -m i386 -k -d $l.def -l $l.lib; done
  llvm-rc /fo res.res res.rc
  clang --target=i686-pc-windows-msvc -Os -ffreestanding -fno-builtin -fno-stack-protector -mno-sse \
        -Wno-incompatible-library-redeclaration -c nocturnefix.c -o nocturnefix.obj
  lld-link /subsystem:console,5.01 /entry:mainCRTStartup /nodefaultlib /out:NocturneFix.exe nocturnefix.obj res.res \
           kernel32.lib user32.lib advapi32.lib comdlg32.lib /safeseh:no /dynamicbase /nxcompat )
ls -l tridx9/tridx9.dll fix/NocturneFix.exe
