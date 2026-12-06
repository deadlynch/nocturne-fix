#!/usr/bin/env python3
"""Gera o pacote de deltas 1.0 -> 1.00.52 (patch oficial nocpatch2) que o NocturneFix embute e aplica com código
próprio (sem o RTPatch). Precisa dos arquivos originais da 1.0 e dos mesmos arquivos já na 1.00.52
(obtidos uma vez aplicando o nocpatch2.exe; ver docs/TECNICO.md).
uso: mk_v52delta.py pasta_v1.0 pasta_v1.00.52 saida.bin
formato: "NFD1" u32 n; n x { char nome[32]; u8 sha_antigo[32]; u8 sha_novo[32]; u32 tam_novo; u32 tam_delta; delta }
delta: 'C' u32 off u32 len (copia do antigo) | 'A' u32 len bytes (insere) | 'E' (fim)"""
import sys, os, struct, hashlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkdelta
FILES = ['nocturne.exe', 'tri3dfx.dll', 'ACT1.POD', 'ACT2.POD', 'act2snd.pod', 'ACT4.POD', 'enemy.pod', 'SOUND.POD']
a_dir, b_dir, outp = sys.argv[1:4]
out = bytearray(b'NFD1' + struct.pack('<I', len(FILES)))
for f in FILES:
    a = open(os.path.join(a_dir, f), 'rb').read(); b = open(os.path.join(b_dir, f), 'rb').read()
    d = mkdelta.encode(mkdelta.delta(a, b)); assert mkdelta.apply(a, d) == b
    out += f.encode().ljust(32, b'\0') + hashlib.sha256(a).digest() + hashlib.sha256(b).digest() + struct.pack('<II', len(b), len(d)) + d
    print('%-12s %9d' % (f, len(d)))
open(outp, 'wb').write(out); print('total', len(out), hashlib.sha256(out).hexdigest()[:16])
