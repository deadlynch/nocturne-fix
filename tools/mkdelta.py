#!/usr/bin/env python3
"""Delta binário simples (formato próprio do NocturneFix): novo = sequência de COPY(off,len) do arquivo antigo
e ADD(bytes). Casamento guloso com ressincronização por índice de blocos do arquivo antigo; suficiente para os arquivos
do Nocturne, que só têm trechos inseridos/alterados."""
import struct
K = 16          # chave do índice
STEP = 32       # o índice guarda posições do arquivo antigo a cada STEP bytes
def common(a, i, b, j):
    """comprimento do trecho igual a partir de a[i:] e b[j:]"""
    L = 0
    while i + L < len(a) and j + L < len(b):
        s = min(65536, len(a) - i - L, len(b) - j - L)
        if a[i+L:i+L+s] == b[j+L:j+L+s]: L += s; continue
        lo, hi = 0, s                                   # prefixo lo igual, hi diferente
        while hi - lo > 1:
            m = (lo + hi) // 2
            if a[i+L:i+L+m] == b[j+L:j+L+m]: lo = m
            else: hi = m
        return L + lo
    return L
def delta(old, new):
    idx = {}
    for k in range(0, len(old) - K, STEP): idx.setdefault(old[k:k+K], k)
    ops = []; add = bytearray(); i = j = 0; N = len(new)
    def flush():
        if add: ops.append(('A', bytes(add))); add.clear()
    while i < N:
        L = common(new, i, old, j)
        if L >= K:
            flush(); ops.append(('C', j, L)); i += L; j += L; continue
        # substituição curta: mesmo alinhamento logo adiante (endereços alterados no exe, etc.)
        hit = -1
        for d in range(1, 9):
            if new[i+d:i+d+K] == old[j+d:j+d+K] and len(new[i+d:i+d+K]) == K: hit = d; break
        if hit > 0:
            add += new[i:i+hit]; i += hit; j += hit; continue
        # ressincroniza pelo índice: a chave new[i:i+K] bate com uma posição alinhada do antigo
        k = idx.get(new[i:i+K], -1)
        if k >= 0:
            b = 0                                       # estende para trás sobre o ADD pendente
            while b < len(add) and k - b - 1 >= 0 and add[-1-b] == old[k-b-1]: b += 1
            if b: del add[len(add)-b:]; i -= b; k -= b
            j = k; continue
        add.append(new[i]); i += 1
    flush()
    return ops
def encode(ops):
    out = bytearray()
    for op in ops:
        if op[0] == 'C': out += b'C' + struct.pack('<II', op[1], op[2])
        else: out += b'A' + struct.pack('<I', len(op[1])) + op[1]
    return bytes(out + b'E')
def apply(old, d):
    out = bytearray(); p = 0
    while d[p:p+1] != b'E':
        t = d[p:p+1]
        if t == b'C': o, l = struct.unpack_from('<II', d, p+1); out += old[o:o+l]; p += 9
        else: l = struct.unpack_from('<I', d, p+1)[0]; out += d[p+5:p+5+l]; p += 5 + l
    return bytes(out)
if __name__ == '__main__':
    import sys, time
    for o, n in zip(sys.argv[1::2], sys.argv[2::2]):
        a = open(o, 'rb').read(); b = open(n, 'rb').read(); t = time.time()
        d = encode(delta(a, b)); assert apply(a, d) == b
        print('%-22s delta %9d bytes  (%.1fs)' % (o.split('/')[-1], len(d), time.time() - t))
