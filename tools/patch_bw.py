#!/usr/bin/env python3
"""Correções do NocturneFix portadas para Blair Witch Volume I, II e III (mesmo motor do Nocturne, Terminal Reality).
 1) primária 8bpp sem DDSCAPS_3DDEVICE (crash em drivers/Wine sem wrapper)
 2) timer QPC absoluto (o original soma deltas truncados -> loadings/transições lentos em CPUs rápidas)
 4) limitador de 60 FPS no message pump + Sleep(1) na espera ativa de teclado (CPU/GPU no máximo à toa)
 5) texto '3D API : DirectX 7' -> 'DirectX 9' no menu (Vol. I/II; o III não mostra a API)
 6) menu: 'Resolution : WxH' real e botão percorrendo 640x480..1920x1200 (cabendo no desktop)
 7) fechar a janela encerra o jogo (antes o processo ficava rodando invisível, preso no laço do menu)
 8) som: fala em streaming tocada de novo antes de acabar (ex.: clicar várias vezes na banheira com o Doc,
    Vol. I) não derruba mais o jogo com 'refCount for streaming Sfx ... > 1' (bug original de SfxSlot::kill)
As caves vão numa seção nova '.nfix' (RWX) no fim do exe: não há padding livre suficiente no código (BW3: 9 bytes).
O limitador é o mesmo src/asm/cave.s do Nocturne, montado com os endereços de cada jogo.
uso: patch_bw.py exe_original saida.exe"""
import sys, os, struct, hashlib, subprocess, tempfile
V = {
 'c30b8ba37ea7a2aa': dict(nome='Blair Witch Volume I - Rustin Parr', P8=(0x5ac584, 'eax'), TINIT=(0x5b221c, 0x2c9a5a0), TMOVS=0x5b2447,
     TADD=0x5b24c7, PRESENT=0x5acff0, PUMP=0x5b24f0, TBP=0x5d0450, TGT=0x5d0458, SLEEP=0x5d0658,
     RES=dict(CFG=0x61d95c, BUF=0x1d1eeb8, SPRINTF=0x5bfb40, LABELHOOK=0x50acda, LABELRET=0x50ad09, JTAB=0x50aa70, CASE0=0x50aeb5,
              SWEND=0x50aef2, DIR=0x1d1ee8c, LL=0x5d05f8, GPA=0x5d05c8)),
 '2b7d2c49a1d61277': dict(nome='Blair Witch Volume II - The Legend of Coffin Rock', P8=(0x588c29, 'ebx'), TINIT=(0x58e7dc, 0x2662d60), TMOVS=0x58ea07,
     TADD=0x58ea87, PRESENT=0x589560, PUMP=0x58eab0, TBP=0x5c8444, TGT=0x5c844c, SLEEP=0x5c8644,
     RES=dict(CFG=0x616494, BUF=0x1d06150, SPRINTF=0x5b7790, LABELHOOK=0x4ec184, LABELRET=0x4ec1b3, JTAB=0x4ebee0, CASE0=0x4ec3f9,
              SWEND=0x4ec46d, DIR=0x1d0612c, LL=0x5c85e4, GPA=0x5c85b8)),
 'a4f181f28de7cb82': dict(nome='Blair Witch Volume III - The Elly Kedward Tale', P8=(0x579e34, 'eax'), TINIT=(0x58049c, 0x2d202b0), TMOVS=0x5806c7,
     TADD=0x580747, PRESENT=0x57a8a0, PUMP=0x580770, TBP=0x5b3450, TGT=0x5b3458, SLEEP=0x5b3658,
     RES=dict(CFG=0x5fe9dc, BUF=0x1d73800, SPRINTF=0x5a28c0, LABELHOOK=0x4e87ea, LABELRET=0x4e8819, JTAB=0x4e8580, CASE0=0x4e8a0b,
              SWEND=0x4e8a48, DIR=0x1d737d4, LL=0x5b35f8, GPA=0x5b35c8)),
}
WAIT = 0x403301          # call pump na espera ativa (igual nos três)
ASMDIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'asm')

def assemble(org, syms, asm='cave.s'):
    t = tempfile.mkdtemp()
    ds = sum([['--defsym', '%s=%d' % kv] for kv in syms.items()], [])
    subprocess.run(['as', '--32', '-o', t + '/c.o', os.path.join(ASMDIR, asm)] + ds, check=True)
    subprocess.run(['ld', '-m', 'elf_i386', '-e', '0', '-Ttext=%#x' % org, '-o', t + '/c.elf', t + '/c.o'], check=True)
    subprocess.run(['objcopy', '-O', 'binary', '-j', '.text', t + '/c.elf', t + '/c.bin'], check=True)
    return open(t + '/c.bin', 'rb').read()

def iat(d, nomes):
    """endereço (VA) da entrada da IAT de cada função importada pedida"""
    pe = struct.unpack_from('<I', d, 0x3c)[0]; opt = pe + 24; base = struct.unpack_from('<I', d, opt + 28)[0]
    n = struct.unpack_from('<H', d, pe + 6)[0]; so = opt + struct.unpack_from('<H', d, pe + 20)[0]
    secs = [struct.unpack_from('<IIII', d, so + 40 * i + 8) for i in range(n)]
    def o(rva):
        for vs, va, rs, ra in secs:
            if va <= rva < va + max(vs, rs): return ra + rva - va
    R = {}; k = o(struct.unpack_from('<I', d, opt + 104)[0])
    while struct.unpack_from('<I', d, k + 12)[0]:
        oft, ft = struct.unpack_from('<I', d, k)[0], struct.unpack_from('<I', d, k + 16)[0]; t = o(oft or ft); j = 0
        while struct.unpack_from('<I', d, t + 4 * j)[0]:
            e = struct.unpack_from('<I', d, t + 4 * j)[0]
            if not e & 0x80000000:
                nm = bytes(d[o(e) + 2:d.index(b'\0', o(e) + 2)]).decode()
                if nm in nomes: R[nm] = base + ft + 4 * j
            j += 1
        k += 20
    return R

def patch(d):
    d = bytearray(d); h = hashlib.sha256(d).hexdigest()
    v = V.get(h[:16])
    if not v: raise SystemExit('exe não reconhecido (%s)' % h)
    pe = struct.unpack_from('<I', d, 0x3c)[0]; opt = pe + 24; n = struct.unpack_from('<H', d, pe + 6)[0]
    so = opt + struct.unpack_from('<H', d, pe + 20)[0]; ib = struct.unpack_from('<I', d, opt + 28)[0]
    img = struct.unpack_from('<I', d, opt + 56)[0]
    assert d[so + 40 * n:so + 40 * n + 40] == bytes(40) and so + 40 * (n + 1) <= struct.unpack_from('<I', d, opt + 60)[0]
    SEC = ib + img; RAW = len(d); assert RAW % 0x200 == 0
    off = lambda va: va - 0x401000 + 0x400
    def put(va, old, new):
        o = off(va); ob, nb = bytes.fromhex(old), bytes.fromhex(new); assert d[o:o + len(ob)] == ob, hex(va); d[o:o + len(nb)] = nb
    rel = lambda frm, to: struct.pack('<i', to - (frm + 5)).hex()
    cave = bytearray()
    # 1) 8bpp: mov reg,0x6218 -> 0x4218 quando ebx (bpp) == 8
    p8, reg = v['P8']; mov = {'eax': 'b8', 'ebx': 'bb'}[reg]
    c8 = bytes.fromhex('83fb08' + mov + '18620000' + '7505' + mov + '18420000')
    c8 += b'\xe9' + struct.pack('<i', (p8 + 5) - (SEC + len(c8) + 5))
    cave += c8
    put(p8, mov + '18620000', 'e9' + rel(p8, SEC))
    # 4) limitador (cave.s em SEC+0x40: vars, limit em +0x10, waitpump em +0x90)
    LIM = SEC + 0x40
    lim = assemble(LIM, dict(A_TBP=v['TBP'], A_TGT=v['TGT'], A_SLEEP=v['SLEEP'], A_PRESENT_RET=v['PRESENT'] + 6, A_PUMP=v['PUMP']))
    cave += bytes(0x40 - len(cave)) + lim
    put(v['PRESENT'], '5356575589e5', 'e9' + rel(v['PRESENT'], LIM + 0x10) + '90')
    put(WAIT, 'e8' + rel(WAIT, v['PUMP']), 'e8' + rel(WAIT, LIM + 0x90))
    # 2) timer absoluto
    a, start = v['TINIT']
    put(a, '68' + struct.pack('<I', start + 8).hex(), '68' + struct.pack('<I', start).hex())
    put(v['TMOVS'], 'a5a5', '9090'); put(v['TADD'], '01c6', '89c6')
    # sem estouro após ~30 min: FISTP qword em área livre da pilha e usa os 32 bits baixos (antes o relógio parava)
    put(v['TADD'] - 8, 'db5c24208b442420', 'df7c24108b442410')
    # 5) menu de opções: rótulo da API (o tridx9 é instalado como tridx7.dll; o jogo mapeia API <-> nome da DLL)
    i = d.find(b'3D API : DirectX 7\x00')
    if i >= 0: d[i + 17] = ord('9')
    # 6) menu de resolução: texto real 'Resolution : WxH' e botão percorrendo 640x480..1920x1200 (src/asm/bwres.s)
    r = v['RES']; RES = SEC + ((len(cave) + 15) & ~15)
    res = assemble(RES, dict(A_CFG=r['CFG'], A_BUF=r['BUF'], A_SPRINTF=r['SPRINTF'], A_LABEL_RET=r['LABELRET'], A_DIR=r['DIR'],
                             A_SWEND=r['SWEND'], A_LOADLIB=r['LL'], A_GETPROC=r['GPA']), 'bwres.s')
    cave += bytes(RES - SEC - len(cave)) + res
    put(r['LABELHOOK'], 'a1' + struct.pack('<I', r['CFG']).hex(), 'e9' + rel(r['LABELHOOK'], RES))
    put(r['JTAB'], struct.pack('<I', r['CASE0']).hex(), struct.pack('<I', RES + 0x40).hex())
    # 7) fechar a janela (Alt+F4/X): WM_DESTROY fazia só PostQuitMessage e o laço do menu nunca lê o pedido ->
    #    o processo ficava rodando sem janela. Agora encerra o processo (o jogo nunca chama DestroyWindow sozinho).
    f = iat(d, {'PostQuitMessage', 'ExitProcess'})
    pat = bytes.fromhex('6a00bb01000000') + b'\x2e\xff\x15' + struct.pack('<I', f['PostQuitMessage'])
    assert d.count(pat) == 1; i = d.find(pat)
    d[i:i + 14] = bytes.fromhex('6a00') + b'\x2e\xff\x15' + struct.pack('<I', f['ExitProcess']) + b'\x90' * 5
    # 8) SfxSlot::kill: se o stream ainda é usado por outro canal, só libera este canal (antes: erro fatal);
    #    e a checagem do índice do canal dono do stream deixa de ser fatal (o último canal fecha o stream normalmente)
    pat = bytes.fromhex('83be5401000000742356b8')            # cmp [esi+154h],0 ; jz +23h ; push esi ; mov eax,...
    assert d.count(pat) == 1; i = d.find(pat)
    skip = d.find(bytes.fromhex('c78318010000' + '00000000'), i, i + 0x100)   # mov [ebx+118h],0 (fim da função)
    mis = d.find(bytes.fromhex('3b8660010000' + '74'), i, i + 0x80)          # cmp eax,[esi+160h] ; jz
    assert skip > 0 and mis > 0
    va = lambda o: o - 0x400 + 0x401000
    d[i + 9:i + 14] = b'\xe9' + struct.pack('<i', va(skip) - (va(i + 9) + 5))   # no lugar do push/erro fatal
    d[mis + 6] = 0xeb                                                         # jz -> jmp
    # 9) som 3D: o ouvinte ficava na câmera fixa; agora no herói local (orientação continua a da câmera).
    #    No CSound::updateListener a posição vem de 'mov esi,câmera; movsd x3': troca o mov por uma chamada que devolve
    #    em esi a posição do herói (+0x20) ou, sem herói, a da câmera.
    import re
    va = lambda o: o - 0x400 + 0x401000
    cp = [x for x in re.finditer(rb'\xb9\x0a\x00\x00\x00\x8d\x7c\x24.\xbe(....)\xf3\xa5', bytes(d), re.S)]
    sit = [x for x in re.finditer(rb'\x8d\xbc\x24(....)\xbe(....)\xa5\xa5\xa5\x8d\xbc\x24', bytes(d), re.S)
           if any(0x80 <= c.start() - x.start() <= 0x120 for c in cp)]
    assert len(sit) == 1, 'ouvinte'
    site = va(sit[0].start() + 7); cam = struct.unpack('<I', sit[0].group(2))[0]
    hs = d.find(b'Hero : %4.2f'); hva = next(ib + va_ + hs - ra for vs, va_, rs, ra in
               [struct.unpack_from('<IIII', d, so + 40 * k + 8) for k in range(n)] if ra <= hs < ra + rs)
    hp = d.find(b'\x68' + struct.pack('<I', hva)); hr = [x for x in re.finditer(rb'\xa1(....)\x8b\x04\x85(....)', bytes(d[hp - 0xc0:hp]), re.S)]
    assert len(hr) == 1, 'herói'
    idx, lst = struct.unpack('<I', hr[0].group(1))[0], struct.unpack('<I', hr[0].group(2))[0]
    OUV = SEC + ((len(cave) + 15) & ~15)
    ouv = (b'\xa1' + struct.pack('<I', idx) + b'\x83\xf8\x0f\x77\x0f'          # mov eax,[idx]; cmp eax,15; ja cam
           + b'\x8b\x04\x85' + struct.pack('<I', lst) + b'\x85\xc0\x74\x04'      # mov eax,[eax*4+lista]; test; jz cam
           + b'\x8d\x70\x20\xc3'                                              # lea esi,[eax+20h]; ret
           + b'\xbe' + struct.pack('<I', cam) + b'\xc3')                        # cam: mov esi,câmera; ret
    cave += bytes(OUV - SEC - len(cave)) + ouv
    if not os.environ.get('SEM_OUVINTE'): put(site, 'be' + struct.pack('<I', cam).hex(), 'e8' + rel(site, OUV))
    # seção nova
    raw = bytes(cave) + bytes((-len(cave)) % 0x200)
    sec = b'.nfix\0\0\0' + struct.pack('<IIIIIIHHI', 0x1000, img, len(raw), RAW, 0, 0, 0, 0, 0xE0000020)
    d[so + 40 * n:so + 40 * n + 40] = sec
    struct.pack_into('<H', d, pe + 6, n + 1); struct.pack_into('<I', d, opt + 56, img + 0x1000)
    assert len(cave) <= 0x1000
    struct.pack_into('<I', d, opt + 64, 0)            # checksum (não verificado para exe)
    return v['nome'], bytes(d + raw)

if __name__ == '__main__':
    nome, out = patch(open(sys.argv[1], 'rb').read()); open(sys.argv[2], 'wb').write(out)
    print('ok', nome, hashlib.sha256(out).hexdigest()[:16])
