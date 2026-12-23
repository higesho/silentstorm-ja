"""検索式の署名を、実行中のメモリの写し work/mem.bin（0x400000 から）で作る → src/sigs.h
 (名前, 目的の番地, 種類, オペランドの値)  種類 0=関数の先頭 / 1=命令の中の 4 バイト値（変数の番地）"""
import capstone,struct
from capstone.x86 import *
M=open('work/mem.bin','rb').read(); B=0x400000; T0,T1=0x401000,0x427f5f; TX=M[T0-B:T1-B]
cs=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); cs.detail=True
SIG=[('CONV',0x410c10,0,0),('WIDTH',0x40ff90,0,0),('WRAP',0x410070,0,0),('PUTC',0x412440,0,0),('DRAWS',0x410260,0,0),('TALK',0x410560,0,0),('SAY',0x410450,0,0),('VOICE',0x41b920,0,0),
('V_DEST',0x410cb2,1,0x507664),('V_FONTS',0x41248a,1,0x5048e8),('V_CS',0x412483,1,0x507da2),('V_POS',0x410073,1,0x505202),('V_BUF',0x410098,1,0x505760),
('V_SBUF',0x41026c,1,0x5090e0),('V_CENTER',0x410783,1,0x5092b1),('V_X',0x412569,1,0x504c5c),('V_Y',0x41245c,1,0x506de4),('V_RIGHT',0x412573,1,0x50767e),
('V_TY',0x41076c,1,0x507450),('V_ACTOR',0x410451,1,0x5092fa),('V_SRC',0x4104ea,1,0x505bd0),('V_FIRST',0x412523,1,0x50573c),('V_VS',0x41260c,1,0x507440),('V_VTOP',0x412620,1,0x506e02),('V_VH',0x412704,1,0x506e06),
('V_TALKY',0x4105f9+4,1,0x505730),('V_TALKX',0x4105d8+3,1,0x507fc0),('V_STATE',0x4106f2,1,0x503baa),('V_DELAY',0x4106e4,1,0x506dea),('V_NOTEXT',0x41090f,1,0x5078f8),('V_TX',0x410775,1,0x504bd0)]
def ins(a,n=60):
    r=[]
    for i in cs.disasm(M[a-B:a-B+n*8],a):
        r.append(i)
        if len(r)>=n: break
    return r
def masked(i):
    b=list(i.bytes); m=[1]*len(b)
    if i.group(X86_GRP_CALL) or i.group(X86_GRP_JUMP):
        if len(b)>=5 and b[0] in(0xe8,0xe9): m[1:5]=[0]*4
        elif len(b)==6 and b[0]==0x0f: m[2:6]=[0]*4
    for off,sz in((i.disp_offset,i.disp_size),(i.imm_offset,i.imm_size)):
        if off and sz==4:
            v=struct.unpack_from('<I',bytes(b),off)[0]
            if B<=v<0x56a000: m[off:off+4]=[0]*4
    return b,m
def hits(p,m):
    import re
    rx=b''.join(re.escape(bytes([c])) if k else b'.' for c,k in zip(p,m)); return [x.start() for x in re.finditer(b'(?='+rx+b')',TX,re.S)]
out=[]
for n,a,k,v in SIG:
    L=ins(a); tgt=0
    if k:
        # 目的の値を持つ最初の命令まで進む
        for q in range(12):
            b=bytes(L[q].bytes); o=b.find(struct.pack('<I',v))
            if o>=0: tgt=sum(len(x.bytes) for x in L[:q])+o; break
        else: raise SystemExit('値がない '+n)
    p=[];m=[]
    for i in L:
        x,y=masked(i); p+=x;m+=y
        if len(p)>=max(tgt+4,20) and sum(m)>=14 and hits(p,m)==[a-T0]: break
    else: raise SystemExit('一意にならない '+n)
    out.append((n,' '.join('%02x'%c if j else '??' for c,j in zip(p,m)),tgt,k,a)); print(n,len(p),sum(m))
with open('src/sigs.h','w',encoding='utf-8') as f:
    f.write('/* tools/mksig.py が作る。手で直さない */\n#pragma once\ntypedef struct { const char *name, *pat; int off, kind; } Sig;\nenum { '+', '.join('S_'+o[0] for o in out)+', S_COUNT };\n#ifdef SIGS_TABLE\nstatic const Sig g_sigs[S_COUNT] = {\n')
    for n,p,t,k,a in out: f.write('    { "%s", "%s", %d, %d },\n'%(n,p,t,k))
    f.write('};\n#endif\n')
