#!/usr/bin/env python3
# Monta as code caves de src/asm/*.s para cada versão do exe (GNU as/ld, i386) e grava tools/caves.json,
# lido por tools/patch_nocturne.py. Os endereços A_* de cada versão foram achados por assinatura de bytes
# (relocações e rel32 mascarados) e conferidos no disassembly.
import subprocess,os,json,sys,tempfile
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','src'))
T=tempfile.mkdtemp()
V={
 '1.0': dict(CAVE8=0x573a80, LIM=0x573aa0, LABEL=0x573b40, CYCLE=0x4cfab1,
   A_TBP=0x5743e4,A_TGT=0x5743ec,A_SLEEP=0x5745b8,A_PRESENT_RET=0x552786,A_PUMP=0x557950,
   A_TAB=0x587508,A_FMT=0x587550,A_SU32=0x587563,A_SGSM=0x58756e,A_CFG=0x5b8094,A_BUF=0x1cc3b50,A_SPRINTF=0x562af0,
   A_LABEL_RET=0x4cf580,A_LOADLIB=0x552ba0,A_GETPROC=0x552bb0,A_DIR=0x1cc3b2c,A_RDLL5=0x5bfb95,A_SWITCH_END=0x4cf821),
 '1.00.52': dict(CAVE8=0x574c20, LIM=0x574c40, LABEL=0x574ce0, CYCLE=0x4d08d5,
   A_TBP=0x5753e4,A_TGT=0x5753ec,A_SLEEP=0x5755b8,A_PRESENT_RET=0x553916,A_PUMP=0x558ae0,
   A_TAB=0x5886db,A_FMT=0x5886db+0x48,A_SU32=0x5886db+0x5b,A_SGSM=0x5886db+0x66,A_CFG=0x5b9354,A_BUF=0x1cc5b80,A_SPRINTF=0x563c90,
   A_LABEL_RET=0x4d0382,A_LOADLIB=0x553d30,A_GETPROC=0x553d40,A_DIR=0x1cc5b5c,A_RDLL5=0x5c0e85,A_SWITCH_END=0x4d062b),
}
def asm(src,org,syms,tmp):
    ds=sum([['--defsym',f'{k}={v}'] for k,v in syms.items() if k.startswith('A_')],[])
    subprocess.run(['as','--32','-o',tmp+'.o',src]+ds,check=True)
    subprocess.run(['ld','-m','elf_i386','-e','0','-Ttext=%#x'%org,'-o',tmp+'.elf',tmp+'.o'],check=True)
    subprocess.run(['objcopy','-O','binary','-j','.text',tmp+'.elf',tmp+'.bin'],check=True)
    return open(tmp+'.bin','rb').read().hex()
out={}
for v,s in V.items():
    out[v]=dict(s, LIMHEX=asm('asm/cave.s',s['LIM'],s,os.path.join(T,'t_lim')),
                LABELHEX=asm('asm/label.s',s['LABEL'],s,os.path.join(T,'t_lab')),
                CYCLEHEX=asm('asm/cycle.s',s['CYCLE'],s,os.path.join(T,'t_cyc')))
json.dump(out,open('../tools/caves.json','w'),indent=1)
for v in out: print(v,len(out[v]['LIMHEX'])//2,len(out[v]['LABELHEX'])//2,len(out[v]['CYCLEHEX'])//2)
