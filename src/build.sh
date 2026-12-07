#!/bin/bash
# Compila tridx9.dll e NocturneFix.exe no Linux, sem MinGW.
# Requer: clang, lld (lld-link), llvm (llvm-dlltool, llvm-rc) e os headers do Windows que vêm com o Wine
# (/usr/include/wine/windows), usados para o d3d9.h.
# O patch oficial 1.00.52 entra como pacote de deltas (não versionado, gerado por tools/mk_v52delta.py):
#   V52DELTA=/caminho/v52delta.bin ./build.sh   (padrão: src/v52delta.bin)
# As correções dos exes do Blair Witch idem (tools/mk_bwdelta.py com os exes originais):
#   BWDELTA=/caminho/bwdelta.bin                 (padrão: src/bwdelta.bin)
# O DSOAL (dsound.dll + dsoal-aldrv.dll, 32 bits) entra sem modificação, conferido por SHA-256:
#   DSOAL=/pasta/com/as/dlls                     (padrão: src/dsoal; DSOAL.zip "latest-master" de github.com/kcat/dsoal, Win32)
set -e; cd "$(dirname "$0")"
WINEINC=${WINEINC:-/usr/include/wine}
V52DELTA=${V52DELTA:-v52delta.bin}
[ -f "$V52DELTA" ] || { echo "falta o v52delta.bin (patch oficial 1.00.52): gere com tools/mk_v52delta.py ou defina V52DELTA="; exit 1; }
BWDELTA=${BWDELTA:-bwdelta.bin}
[ -f "$BWDELTA" ] || { echo "falta o bwdelta.bin (exes do Blair Witch): gere com tools/mk_bwdelta.py ou defina BWDELTA="; exit 1; }

echo "== tridx9.dll (renderizador Direct3D 9)"
( cd tridx9
  for l in k32 u32 d3d9; do llvm-dlltool -m i386 -k -d $l.def -l $l.lib; done
  clang --target=i686-pc-windows-msvc -O2 -msse2 -mfpmath=sse -ffreestanding -fno-builtin -fno-stack-protector \
        -fms-extensions -isystem $WINEINC/msvcrt -isystem $WINEINC/windows -w -c tridx9.c -o tridx9.obj
  lld-link /dll /entry:DllMainCRTStartup /nodefaultlib /base:0x10000000 /def:tridx9.def /out:tridx9.dll \
           tridx9.obj k32.lib u32.lib d3d9.lib /safeseh:no )

echo "== tridx9bw.dll (variante Blair Witch)"
./build_bw.sh >/dev/null

echo "== embutindo tridx9.dll e tridx9bw.dll no patcher"
python3 - <<'PY'
for src, hdr, sym in (('tridx9/tridx9.dll', 'fix/tridx9_dll.h', 'TRIDX9_DLL'), ('tridx9/tridx9bw.dll', 'fix/tridx9bw_dll.h', 'TRIDX9BW_DLL')):
    b = open(src, 'rb').read()
    rows = ',\n'.join(','.join(str(x) for x in b[i:i+40]) for i in range(0, len(b), 40))
    open(hdr, 'w').write('/* %s embutido (gerado por build.sh) */\nstatic const unsigned char %s[%d]={\n%s};\n' % (src, sym, len(b), rows))
PY

DSOAL=${DSOAL:-dsoal}
( cd "$DSOAL" && sha256sum -c --quiet ) <<'SHA' || { echo "DSOAL ausente ou diferente do esperado em $DSOAL (veja licenses/DSOAL-LICENCAS.txt)"; exit 1; }
fe37c211807f46a5cd4c29ccf125578c4a49b0828091c4fc0de0a90e1debe8ef  dsound.dll
0649356eea9c4e86dc48d38aaf6c43041d901b0fc6c49ccabcd929086604e227  dsoal-aldrv.dll
SHA
cp "$DSOAL/dsound.dll" "$DSOAL/dsoal-aldrv.dll" fix/
cp ../licenses/DSOAL-LICENCAS.txt fix/
grep -hv "^#" ../tools/reverb_*.txt > fix/reverb.txt
cp "$V52DELTA" fix/v52delta.bin
cp "$BWDELTA" fix/bwdelta.bin

echo "== NocturneFix.exe"
( cd fix
  for l in kernel32 user32 advapi32 comdlg32; do llvm-dlltool -m i386 -k -d $l.def -l $l.lib; done
  llvm-rc /fo res.res res.rc
  clang --target=i686-pc-windows-msvc -Os -ffreestanding -fno-builtin -fno-stack-protector -mno-sse -Ishim \
        -Wno-incompatible-library-redeclaration -c nocturnefix.c -o nocturnefix.obj
  lld-link /subsystem:console,5.01 /entry:mainCRTStartup /nodefaultlib /out:NocturneFix.exe nocturnefix.obj res.res \
           kernel32.lib user32.lib advapi32.lib comdlg32.lib /safeseh:no /dynamicbase /nxcompat )
ls -l tridx9/tridx9.dll fix/NocturneFix.exe
