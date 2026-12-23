"""sentinels.db を表として読む"""
import struct,sys,os
sys.path.insert(0,os.path.dirname(__file__))
from chunk import items
DB=os.path.join(os.path.dirname(__file__),'..','..','sentinels.db')
class Table: pass
def load(path=DB):
    d=open(path,'rb').read(); T={}
    top=items(d)
    body=[t for t in top if t[0]==2][-1]
    for i,a,b in items(d,body[1],body[2]):
        s=items(d,a,b); t=Table(); t.off=a
        t.id=struct.unpack_from('<I',d,s[0][1])[0]
        if len(s)<2: t.cols=[]; t.rows=[]; t.parts=[]; T[t.id]=t; continue
        p=items(d,s[1][1],s[1][2]); t.parts=[x[0] for x in p]
        g={x[0]:x for x in p}
        t.cols=[]
        for _,x,y in items(d,g[5][1],g[5][2]):
            c={q[0]:d[q[1]:q[2]] for q in items(d,x,y)}
            t.cols.append((c[2].decode('latin1'),struct.unpack('<I',c[3])[0]))
        def nums(k,f):
            r=[]
            if k not in g: return r
            for _,x,y in items(d,g[k][1],g[k][2]):
                q={z[0]:z for z in items(d,x,y)}
                r.append(struct.unpack('<%d%s'%((q[2][2]-q[2][1])//4,f),d[q[2][1]:q[2][2]]) if 2 in q and q[2][2]>q[2][1] else ())
            return r
        t.ints=nums(2,'I'); t.flts=nums(3,'f'); t.strs=[]
        if 4 in g:
            for _,x,y in items(d,g[4][1],g[4][2]):
                t.strs.append([d[v:w].decode('utf-16le') for _,v,w in (items(d,x,y) or [])])
        t.scols=[c for c,k in t.cols if k==3]; t.icols=[c for c,k in t.cols if k==0]
        t.raw7=g.get(7)
        T[t.id]=t
    return T
