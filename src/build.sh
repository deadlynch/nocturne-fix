#!/bin/bash
# compila o NocturneFix.exe no Linux (clang + lld-link + llvm-dlltool/llvm-rc), sem mingw
set -e; cd "$(dirname "$0")"
# requer: clang, lld (lld-link), llvm (llvm-dlltool, llvm-rc)
for l in kernel32 user32 advapi32 comdlg32; do llvm-dlltool -m i386 -k -d $l.def -l $l.lib; done
llvm-rc /fo res.res res.rc
clang --target=i686-pc-windows-msvc -Os -ffreestanding -fno-builtin -fno-stack-protector -mno-sse -c nocturnefix.c -o nocturnefix.obj -Wall -Wno-incompatible-library-redeclaration
lld-link /subsystem:console,5.01 /entry:mainCRTStartup /nodefaultlib /out:NocturneFix.exe nocturnefix.obj res.res kernel32.lib user32.lib advapi32.lib comdlg32.lib /safeseh:no /dynamicbase /nxcompat
