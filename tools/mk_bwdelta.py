#!/usr/bin/env python3
"""Gera o pacote de deltas dos exes do Blair Witch Vol. I-III (original -> corrigido por patch_bw.py) que o
NocturneFix embute (recurso 102). Mesmo formato do pacote do patch 1.00.52 (ver mk_v52delta.py): só leva os
bytes das nossas correções; o resto é copiado do exe do próprio usuário.
uso: mk_bwdelta.py exe_vol1 exe_vol2 exe_vol3 saida.bin   (exes ORIGINAIS)"""
import sys, os, struct, hashlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkdelta, patch_bw
NOMES = ['nocturne.exe', 'blairwitch2.exe', 'bw3.exe']
*exes, outp = sys.argv[1:5]
out = bytearray(b'NFD1' + struct.pack('<I', len(NOMES)))
for nome, p in zip(NOMES, exes):
    a = open(p, 'rb').read(); _, b = patch_bw.patch(a)
    ops = mkdelta.delta(a, b); d = mkdelta.encode(ops); assert mkdelta.apply(a, d) == b
    novos = sum(len(o[1]) for o in ops if o[0] == 'A')
    out += nome.encode().ljust(32, b'\0') + hashlib.sha256(a).digest() + hashlib.sha256(b).digest() + struct.pack('<II', len(b), len(d)) + d
    print('%-16s delta %6d bytes (novos %5d) %s -> %s' % (nome, len(d), novos, hashlib.sha256(a).hexdigest()[:8], hashlib.sha256(b).hexdigest()[:8]))
open(outp, 'wb').write(out); print('total', len(out))
