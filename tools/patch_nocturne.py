#!/usr/bin/env python3
# Nocturne (1999) v1.0 - patches p/ Wine/PCs modernos
#  1) primária 8bpp sem DDSCAPS_3DDEVICE (wined3d recusa P8 como render target -> crash em setpal)
#  3) sem vídeo de abertura (opening.avi): call playVideo em 0x4c8372 -> NOPs
#  4) limitador de 60 FPS em 0x552780 (present) + Sleep(1) na espera ativa de 0x403f50 (cave em 0x573aa0; AUTO vira RWX)
#  5) menu de opções: texto 'Resolution : WxH' real e botão percorrendo 640x480..1920x1200 (>1024 linhas só com tridx9.dll)
#  6) 'Skip cinematic' sem ponto de pulo não entra mais no avanço rápido sem render (travava para sempre)
#  2) timer QPC: retorna ticks absolutos desde o início (o original somava deltas truncados por chamada,
#     e com polling rápido o relógio do jogo quase parava -> loadings/transições/fades lentíssimos)
import sys,struct,hashlib
src,dst=sys.argv[1],sys.argv[2]
d=bytearray(open(src,'rb').read())
assert hashlib.sha256(d).hexdigest()=='216205a09fb00008b37f115820e82c588d083873a34164f41c4d353761a3a844','versão inesperada'
off=lambda va: va-0x401000+0x400        # seção AUTO
def put(va,old,new):
    o=off(va); ob,nb=bytes.fromhex(old),bytes.fromhex(new); assert d[o:o+len(ob)]==ob,hex(va); d[o:o+len(nb)]=nb
# 1) 8bpp sem 3DDEVICE (code cave no padding da AUTO)
HOOK,CAVE,RET=0x551e99,0x573a80,0x551e9e
assert d[off(CAVE)-7:off(CAVE)+32]==bytes(39)
cave=bytes.fromhex('83fb08bb186200007505bb18420000')
cave+=b'\xe9'+struct.pack('<i',RET-(CAVE+len(cave)+5))
put(CAVE,'00'*len(cave),cave.hex())
put(HOOK,'bb18620000',('e9'+struct.pack('<i',CAVE-(HOOK+5)).hex()))
# 2) timer absoluto
put(0x55769c,'68b85ce002','68b05ce002')   # init: QPC inicial -> 0x2e05cb0 (início)
put(0x5578ce,'a5a5','9090')               # timer: não sobrescreve o início
put(0x557940,'01c6','89c6')               # timer: total = ticks desde o início (sem acumular)
# 3) pula o vídeo de abertura
put(0x4c8372,'e809100900','9090909090')
# 4) limitador de FPS / menos CPU
LIM=bytes.fromhex('0000000000000000908db4260000000060833da03a57000075206a01ff15e4435700c705a03a570001000000ff15ec4357008d0440a3a43a5700ff15ec4357008d04408b0da43a570029c17e1989c831d2b903000000f7f185c075014050ff15b8455700ebd481f96affffff7d05a3a43a57008305a43a570032615356575589e5e960ecfdff66902e8db42600000000e81b3efeff606a01ff15b845570061c3')       # montado de asm/cave.s em 0x573aa0
assert len(LIM)==0xa0
put(0x573aa0,'00'*len(LIM),LIM.hex())
put(0x552780,'5356575589e5','e9'+struct.pack('<i',0x573ab0-(0x552780+5)).hex()+'90')
put(0x403fa1,'e8aa391500','e8'+struct.pack('<i',0x573b30-(0x403fa1+5)).hex())
pe=struct.unpack_from('<I',d,0x3c)[0]; sec=pe+24+struct.unpack_from('<H',d,pe+20)[0]
assert d[sec:sec+4]==b'AUTO' and struct.unpack_from('<I',d,sec+36)[0]==0x60000020
struct.pack_into('<I',d,sec+36,0xE0000020)   # AUTO: +WRITE (variáveis do limitador)
# 5) menu de resolução
RES=bytes.fromhex('a194805b00ff7004ff30685075580068503bcc01e897effeff83c410e91fbaf5ff8b1594805b00b906000000803d95fb5b00397505b909000000beffffffff31c08b3cc5087558003b3a750e8b3cc50c7558003b7a04750289c64039c872e2833d2c3bcc010174094639ce720a31f6eb064e79038d71ff8b04f50875580089028b04f50c755800894204e952bcf5ff')       # montado de asm/res.s em 0x573b40
put(0x573b40,'00'*len(RES),RES.hex())
put(0x4cf551,'a194805b00','e9'+struct.pack('<i',0x573b40-(0x4cf551+5)).hex())
CYC=bytes.fromhex('53556863755800e8e3300800686e75580050e8e830080083c40c81ec9c000000c74424249c000000546afe6a00ffd08b5c246c8b6c247081c49c0000008b1594805b008d3d0875580083ceff31c08b0cc73b0a750b8b4cc7043b4a04750289c6403c0972e96a09833d2c3bcc0101740a4683fe09720a31f6eb064e79036a085e8b04f739d877198b4cf70439e9771181f9000400007610803d95fb5b00397407ff0c2475c2eb058902894a04585d5be9bcfcffff')   # montado de asm/cycle.s em 0x4cfab1 (ramo morto do case 0)
put(0x4cfab1,'c70200050000c7420400040000e95efdffffc7420400030000c70200040000e94cfdffff81ff2c0100007512c74004f0000000c70040010000e932fdffff81ff800100007512c74004f0000000c70040010000e918fdffff81ffe00100007512c7400480010000c70000020000e9fefcffff81ff580200000f84e5fcffff81ff0003000075c0c7400458020000c70020030000e9d8fcffff8b1594805b008b4a0481f9f00000007512c70200020000c742048001',CYC.hex())
put(0x4cf280,'abf74c00',struct.pack('<I',0x4cfab1).hex())            # switch case 0 -> novo botão
doff=lambda va: va-0x576000+0x174200                                   # seção DGROUP
old=d[doff(0x587508):doff(0x587508)+0x5b]
assert old.startswith(b'Resolution : 320x240\x00Resolution : 400x300')
tab=struct.pack('<18I',640,480,800,600,1024,768,1280,1024,1440,900,1600,900,1680,1050,1920,1080,1920,1200)   # máx. 1200 linhas: tabelas de linhas do exe (0x1bd0fa0/0x1bd2260) têm 1200 entradas
d[doff(0x587508):doff(0x587508)+len(tab)]=tab
fmt=b'Resolution : %dx%d\x00'
d[doff(0x587550):doff(0x587550)+len(fmt)]=fmt
strs=b'user32.dll\x00EnumDisplaySettingsA\x00'
d[doff(0x587563):doff(0x587563)+len(strs)]=strs
# 6) pulo de cinemática: nunca liga game+0xcc (modo de avanço rápido quebrado)
put(0x49e0cc,'85c00f94c0','31c0909090')
open(dst,'wb').write(d); print('ok',hashlib.sha256(d).hexdigest())
