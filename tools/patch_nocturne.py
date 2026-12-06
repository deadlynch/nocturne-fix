#!/usr/bin/env python3
# Nocturne (1999) - patches p/ Wine/PCs modernos. Aceita o exe v1.0 (CD original) e v1.00.52 (patch oficial nocpatch2).
#  1) primária 8bpp sem DDSCAPS_3DDEVICE (wined3d recusa P8 como render target -> crash em setpal)
#  2) timer QPC: retorna ticks absolutos desde o início (o original somava deltas truncados por chamada,
#     e com polling rápido o relógio do jogo quase parava -> loadings/transições/fades lentíssimos)
#  3) sem vídeo de abertura (opening.avi): call playVideo -> NOPs
#  4) limitador de 60 FPS no present + Sleep(1) na espera ativa (caves no padding da AUTO; AUTO vira RWX)
#  5) menu de opções: texto 'Resolution : WxH' real e botão percorrendo 640x480..1920x1200 (>1024 linhas só com tridx9.dll)
#  6) 'Skip cinematic' sem ponto de pulo não entra mais no avanço rápido sem render (travava para sempre)
#  7) fechar a janela (Alt+F4/X) encerra o jogo: WM_DESTROY chamava PostQuitMessage e o laço ainda desenhava um
#     quadro com a janela destruída (Lock em superfície nula -> page fault); agora ExitProcess(0), como no Blair Witch
#  8) som 3D: o ouvinte (IDirectSound3DListener) ficava na posição da câmera fixa; agora fica no herói
#     (com a orientação da câmera, então esquerda/direita seguem a tela). Sem herói (menus), volta para a câmera.
# As caves (C abaixo) são montadas de src/asm/*.s por tools/mkcaves.py; na v1.0 o LABELHEX mantém os bytes
# legados de src/asm/res.s (inclui código morto do botão antigo) para o exe sair idêntico ao das versões anteriores.
# uso: patch_nocturne.py nocturne.exe saida.exe
import sys,struct,hashlib
V={
 '216205a09fb00008b37f115820e82c588d083873a34164f41c4d353761a3a844': dict(nome='1.0', dg=(0x576000,0x174200),
   P8=0x551e99, P8RET=0x551e9e, TINIT=0x55769c, TSTART=0x2e05cb0, TMOVS=0x5578ce, TADD=0x557940, VIDEO=(0x4c8372,'e809100900'),
   PRESENT=0x552780, WAIT=(0x403fa1,'e8aa391500'), LABELHOOK=0x4cf551, CFG=0x5b8094, JTAB=(0x4cf280,0x4cf7ab), SKIP=0x49e0cc,
   CYCOLD='c70200050000c7420400040000e95efdffffc7420400030000c70200040000e94cfdffff81ff2c0100007512c74004f0000000c70040010000e932fdffff81ff800100007512c74004f0000000c70040010000e918fdffff81ffe00100007512c7400480010000c70000020000e9fefcffff81ff580200000f84e5fcffff81ff0003000075c0c7400458020000c70020030000e9d8fcffff8b1594805b008b4a0481f9f00000007512c70200020000c742048001'),
 '333e12d182294b13ded2ffca4c51828dff663c6c420a8c6c673efbae4b0d7325': dict(nome='1.00.52', dg=(0x577000,0x175400),
   P8=0x552fd9, P8RET=0x552fde, TINIT=0x55882c, TSTART=0x2de07d0, TMOVS=0x558a5e, TADD=0x558ad0, VIDEO=(0x4c8bb2,'e859190900'),
   PRESENT=0x553910, WAIT=(0x403fa1,'e83a4b1500'), LABELHOOK=0x4d0353, CFG=0x5b9354, JTAB=(0x4d0050,0x4d05b5), SKIP=0x49e3d0,
   CYCOLD='c70200050000c7420400040000e944fdffffc7420400030000c70200040000e932fdffff81fe2c0100007512c74004f0000000c70040010000e918fdffff81fe800100007512c74004f0000000c70040010000e9fefcffff81fee00100007512c7400480010000c70000020000e9e4fcffff81fe580200000f84cbfcffff81fe0003000075c0c7400458020000c70020030000e9befcffff8b1554935b008b720481fef00000007512c70200020000c742048001'),
}
C={"1.0": {"CAVE8": 5716608, "LIM": 5716640, "LABEL": 5716800, "CYCLE": 5044913, "A_TAB": 5797128, "A_FMT": 5797200, "A_SU32": 5797219, "LIMHEX": "0000000000000000908db4260000000060833da03a57000075206a01ff15e4435700c705a03a570001000000ff15ec4357008d0440a3a43a5700ff15ec4357008d04408b0da43a570029c17e1989c831d2b903000000f7f185c075014050ff15b8455700ebd481f96affffff7d05a3a43a57008305a43a570032615356575589e5e960ecfdff66902e8db42600000000e81b3efeff606a01ff15b845570061c3", "LABELHEX": "a194805b00ff7004ff30685075580068503bcc01e897effeff83c410e91fbaf5ff8b1594805b00b906000000803d95fb5b00397505b909000000beffffffff31c08b3cc5087558003b3a750e8b3cc50c7558003b7a04750289c64039c872e2833d2c3bcc010174094639ce720a31f6eb064e79038d71ff8b04f50875580089028b04f50c755800894204e952bcf5ff", "CYCLEHEX": "53556863755800e8e3300800686e75580050e8e830080083c40c81ec9c000000c74424249c000000546afe6a00ffd08b5c246c8b6c247081c49c0000008b1594805b008d3d0875580083ceff31c08b0cc73b0a750b8b4cc7043b4a04750289c6403c0972e96a09833d2c3bcc0101740a4683fe09720a31f6eb064e79036a085e8b04f739d877198b4cf70439e9771181f9000400007610803d95fb5b00397407ff0c2475c2eb058902894a04585d5be9bcfcffff"}, "1.00.52": {"CAVE8": 5721120, "LIM": 5721152, "LABEL": 5721312, "CYCLE": 5048533, "A_TAB": 5801691, "A_FMT": 5801763, "A_SU32": 5801782, "LIMHEX": "0000000000000000908db4260000000060833d404c57000075206a01ff15e4535700c705404c570001000000ff15ec5357008d0440a3444c5700ff15ec5357008d04408b0d444c570029c17e1989c831d2b903000000f7f185c075014050ff15b8555700ebd481f96affffff7d05a3444c57008305444c570032615356575589e5e950ecfdff66902e8db42600000000e80b3efeff606a01ff15b855570061c3", "LABELHEX": "a154935b00ff7004ff30682387580068805bcc01e897effeff83c410e981b6f5ff", "CYCLEHEX": "53556836875800e84f340800684187580050e85434080083c40c81ec9c000000c74424249c000000546afe6a00ffd08b5c246c8b6c247081c49c0000008b1554935b008d3ddb86580083ceff31c08b0cc73b0a750b8b4cc7043b4a04750289c6403c0972e96a09833d5c5bcc0101740a4683fe09720a31f6eb064e79036a085e8b04f739d877198b4cf70439e9771181f9000400007610803d850e5c00397407ff0c2475c2eb058902894a04585d5be9a2fcffff"}}

def iat(d,name):
    """VA da entrada da IAT de uma função importada pelo nome"""
    pe=struct.unpack_from('<I',d,0x3c)[0]; ns=struct.unpack_from('<H',d,pe+6)[0]; oh=pe+24; so=oh+struct.unpack_from('<H',d,pe+20)[0]
    ib=struct.unpack_from('<I',d,oh+28)[0]; secs=[struct.unpack_from('<IIII',d,so+i*40+8) for i in range(ns)]
    def r2o(r):
        for vs,va,rs,ra in secs:
            if va<=r<va+max(vs,rs): return ra+r-va
    o=r2o(struct.unpack_from('<I',d,oh+104)[0])
    while True:
        olt,_,_,nm,ft=struct.unpack_from('<5I',d,o)
        if not nm: break
        k=0
        while True:
            e=struct.unpack_from('<I',d,r2o(olt or ft)+4*k)[0]
            if not e: break
            if not e&0x80000000 and d[r2o(e)+2:r2o(e)+3+len(name)]==name.encode()+b'\0': return ib+ft+4*k
            k+=1
        o+=20
    raise SystemExit('import %s não encontrado'%name)

def patch(d):
    d=bytearray(d); h=hashlib.sha256(d).hexdigest()
    if h not in V: raise SystemExit('versão inesperada do nocturne.exe (%s)'%h)
    v=V[h]; c=C[v['nome']]
    off=lambda va: va-0x401000+0x400                     # seção AUTO
    doff=lambda va: va-v['dg'][0]+v['dg'][1]             # seção DGROUP
    def put(va,old,new):
        o=off(va); ob,nb=bytes.fromhex(old),bytes.fromhex(new); assert d[o:o+len(ob)]==ob,hex(va); d[o:o+len(nb)]=nb
    rel=lambda frm,to: struct.pack('<i',to-(frm+5)).hex()
    # 1) 8bpp sem 3DDEVICE
    CAVE=c['CAVE8']; assert d[off(CAVE)-7:off(CAVE)+32]==bytes(39)
    cave=bytes.fromhex('83fb08bb186200007505bb18420000'); cave+=b'\xe9'+struct.pack('<i',v['P8RET']-(CAVE+len(cave)+5))
    put(CAVE,'00'*len(cave),cave.hex()); put(v['P8'],'bb18620000','e9'+rel(v['P8'],CAVE))
    # 2) timer absoluto
    put(v['TINIT'],'68'+struct.pack('<I',v['TSTART']+8).hex(),'68'+struct.pack('<I',v['TSTART']).hex())
    put(v['TMOVS'],'a5a5','9090'); put(v['TADD'],'01c6','89c6')
    # tempo absoluto estoura 32 bits após ~30 min e o FISTP dword congela em 0x80000000 (relógio parado -> esperas
    # infinitas, ex. ao fechar o menu de pausa): converte para 64 bits e usa os 32 baixos (dá a volta como o original)
    put(v['TADD']-8,'db5c24288b442428','df7c24188b442418')
    # 3) sem vídeo de abertura
    put(v['VIDEO'][0],v['VIDEO'][1],'90'*5)
    # 4) limitador de FPS / menos CPU
    LIM=c['LIMHEX']; put(c['LIM'],'00'*(len(LIM)//2),LIM)
    put(v['PRESENT'],'5356575589e5','e9'+rel(v['PRESENT'],c['LIM']+0x10)+'90')
    put(v['WAIT'][0],v['WAIT'][1],'e8'+rel(v['WAIT'][0],c['LIM']+0x90))
    pe=struct.unpack_from('<I',d,0x3c)[0]; sec=pe+24+struct.unpack_from('<H',d,pe+20)[0]
    assert d[sec:sec+4]==b'AUTO' and struct.unpack_from('<I',d,sec+36)[0]==0x60000020
    struct.pack_into('<I',d,sec+36,0xE0000020)
    # 5) menu de resolução
    put(c['LABEL'],'00'*(len(c['LABELHEX'])//2),c['LABELHEX'])
    put(v['LABELHOOK'],'a1'+struct.pack('<I',v['CFG']).hex(),'e9'+rel(v['LABELHOOK'],c['LABEL']))
    put(c['CYCLE'],v['CYCOLD'],c['CYCLEHEX'])
    put(v['JTAB'][0],struct.pack('<I',v['JTAB'][1]).hex(),struct.pack('<I',c['CYCLE']).hex())
    t=doff(c['A_TAB']); assert d[t:t+41]==b'Resolution : 320x240\x00Resolution : 400x300'
    tab=struct.pack('<18I',640,480,800,600,1024,768,1280,1024,1440,900,1600,900,1680,1050,1920,1080,1920,1200)
    d[t:t+len(tab)]=tab                       # máx. 1200 linhas: tabelas de linhas do exe têm 1200 entradas
    f=b'Resolution : %dx%d\x00'; d[doff(c['A_FMT']):doff(c['A_FMT'])+len(f)]=f
    s=b'user32.dll\x00EnumDisplaySettingsA\x00'; d[doff(c['A_SU32']):doff(c['A_SU32'])+len(s)]=s
    # 6) pulo de cinemática
    put(v['SKIP'],'85c00f94c0','31c0909090')
    # 7) WM_DESTROY: push 0; call cs:[PostQuitMessage] -> call cs:[ExitProcess] (mesmo tamanho)
    pqm=bytes.fromhex('6a002eff15')+struct.pack('<I',iat(d,'PostQuitMessage'))
    i=d.find(pqm); assert i>0 and d.find(pqm,i+1)<0, 'WM_DESTROY'
    d[i+5:i+9]=struct.pack('<I',iat(d,'ExitProcess'))
    # 8) ouvinte no herói. Local: a cópia da posição da câmera em CSound::updateListener (3 floats -> [esp+0x128..0x130])
    import re
    m=[x for x in re.finditer(rb'\xa1(....)\x89\x84\x24\x28\x01\x00\x00\xb8\1\x8b\x40\x04\x89\x84\x24\x2c\x01\x00\x00\xb8\1\x8b\x40\x08'
                              rb'\x8d\x94\x24\xa4\x00\x00\x00\x89\x84\x24\x30\x01\x00\x00',bytes(d),re.S)]
    assert len(m)==1,'ouvinte'
    site=m[0].start()-0x400+0x401000; cam=struct.unpack('<I',m[0].group(1))[0]; ret=site+len(m[0].group(0))
    # herói: lista e índice do herói local, como no texto de depuração 'Hero : %4.2f,...'
    hs=bytes(d).find(b'Hero : %4.2f'); hva=hs-v['dg'][1]+v['dg'][0]; hp=bytes(d).find(b'\x68'+struct.pack('<I',hva))
    h=[x for x in re.finditer(rb'\xa1(....)\x8b\x04\x85(....)\xdd\x05',bytes(d[hp-0xa0:hp]),re.S)]
    assert len(h)==1,'herói'
    idx,lst=struct.unpack('<I',h[0].group(1))[0],struct.unpack('<I',h[0].group(2))[0]
    # cave no fim da AUTO (após o menu de resolução)
    o=(off(c['LABEL'])+len(c['LABELHEX'])//2+31)&~15
    while any(d[o:o+0x70]): o+=16                                       # primeiro bloco livre de 0x70 bytes
    cv=o-0x400+0x401000
    p32=lambda x: struct.pack('<I',x&0xffffffff)
    heroi=(b'\x8b\x04\x85'+p32(lst)+b'\x85\xc0'                          # mov eax,[eax*4+lista]; test eax,eax
           +b'\x74%c'                                                         # jz cam  (preenchido abaixo)
           +b'\x8b\x48\x20\x89\x8c\x24\x28\x01\x00\x00'                  # x
           +b'\x8b\x48\x24\x89\x8c\x24\x2c\x01\x00\x00'                  # y
           +b'\x8b\x48\x28\x89\x8c\x24\x30\x01\x00\x00'                  # z
           +b'\xeb%c')                                                        # jmp fim
    camb=(b'\xa1'+p32(cam)+b'\x89\x84\x24\x28\x01\x00\x00'                # cam: posição da câmera (original)
          +b'\xa1'+p32(cam+4)+b'\x89\x84\x24\x2c\x01\x00\x00'
          +b'\xa1'+p32(cam+8)+b'\x89\x84\x24\x30\x01\x00\x00')
    ini=b'\xa1'+p32(idx)+b'\x83\xf8\x0f\x77%c'                            # mov eax,[idx]; cmp eax,15; ja cam
    heroi=heroi.replace(b'\xeb%c',b'\xeb'+bytes([len(camb)]))
    jz=heroi.index(b'\x74%c'); heroi=heroi[:jz]+b'\x74\x00'+heroi[jz+3:]; heroi=heroi[:jz+1]+bytes([len(heroi)-(jz+2)])+heroi[jz+2:]
    ini=ini.replace(b'\x77%c',b'\x77'+bytes([len(heroi)]))
    code=ini+heroi+camb+b'\x8d\x94\x24\xa4\x00\x00\x00'                   # fim: lea edx,[esp+0xa4]
    code+=b'\xe9'+struct.pack('<i',ret-(cv+len(code)+5))
    assert all(b==0 for b in d[o:o+len(code)+8]),'cave ocupada'
    d[o:o+len(code)]=code
    so=off(site); n=len(m[0].group(0))
    d[so:so+n]=b'\xe9'+struct.pack('<i',cv-(site+5))+b'\x90'*(n-5)
    return v['nome'],bytes(d)
if __name__=='__main__':
    nome,out=patch(open(sys.argv[1],'rb').read()); open(sys.argv[2],'wb').write(out)
    print('ok',nome,hashlib.sha256(out).hexdigest())
