#!/usr/bin/env python3
# Nocturne (1999) v1.0 - patches p/ Wine/PCs modernos
#  1) primária 8bpp sem DDSCAPS_3DDEVICE (wined3d recusa P8 como render target -> crash em setpal)
#  3) sem vídeo de abertura (opening.avi): call playVideo em 0x4c8372 -> NOPs
#  4) limitador de 60 FPS em 0x552780 (present) + Sleep(1) na espera ativa de 0x403f50 (cave em 0x573aa0; AUTO vira RWX)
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
open(dst,'wb').write(d); print('ok',hashlib.sha256(d).hexdigest())
