#!/usr/bin/env python3
"""Gera src/fix/patchdata.h: hashes e bytes alterados por tools/patch_nocturne.py em cada versão suportada.
uso: gen_patchdata.py nocturne_v1.0.exe nocturne_v1.00.52.exe"""
import sys, os, hashlib, importlib.util
here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('pn', os.path.join(here, 'patch_nocturne.py')); pn = importlib.util.module_from_spec(spec); spec.loader.exec_module(pn)
arr = lambda b: '{' + ','.join('0x%02x' % x for x in b) + '}'
out = ['/* gerado por tools/gen_patchdata.py: patches 1-6 para nocturne.exe v1.0 (CD) e v1.00.52 (patch oficial) */',
       'typedef struct { unsigned off, len; const unsigned char *o, *n; } PATCH;',
       'typedef struct { const char *nome; unsigned size; unsigned char sha_orig[32], sha_patched[32]; unsigned count; const PATCH *p; } VERSAO;']
vers = []
for tag, path in (('V10', sys.argv[1]), ('V52', sys.argv[2])):
    a = open(path, 'rb').read(); nome, b = pn.patch(a); assert len(a) == len(b)
    runs = []; i = 0
    while i < len(a):
        if a[i] != b[i]:
            j = i
            while j < len(a) and (a[j] != b[j] or (j + 8 < len(a) and a[j+1:j+8] != b[j+1:j+8])): j += 1
            runs.append((i, j - i)); i = j
        else: i += 1
    for k, (o, l) in enumerate(runs):
        out.append('static const unsigned char %s_O%d[]=%s; static const unsigned char %s_N%d[]=%s;' % (tag, k, arr(a[o:o+l]), tag, k, arr(b[o:o+l])))
    out.append('static const PATCH %s_P[]={%s};' % (tag, ','.join('{%#x,%d,%s_O%d,%s_N%d}' % (o, l, tag, k, tag, k) for k, (o, l) in enumerate(runs))))
    vers.append('{"%s",%du,%s,%s,%d,%s_P}' % (nome, len(a), arr(hashlib.sha256(a).digest()), arr(hashlib.sha256(b).digest()), len(runs), tag))
    print(nome, len(runs), 'trechos', hashlib.sha256(b).hexdigest()[:16])
out.append('static const VERSAO VERSOES[]={\n ' + ',\n '.join(vers) + '};')
open(os.path.join(here, '..', 'src', 'fix', 'patchdata.h'), 'w').write('\n'.join(out) + '\n')
