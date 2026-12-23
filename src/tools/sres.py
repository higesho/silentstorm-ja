import struct,sys,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from chunk import items
class Res:
    """magic, u32 目次位置, 本体..., 目次{1:{1:{1:id 2:(off,size)}*, 2:{1:id 2:filetime}*}}"""
    def __init__(s,p):
        s.f=open(p,'rb'); o=struct.unpack('<I',s.f.read(8)[4:])[0]
        s.f.seek(0,2); n=s.f.tell(); s.f.seek(o); t=s.f.read(); s.n=n; s.o=o; s.t=t; s.e={}
        r=items(t); r=[x for x in r if x[0]==1][0]
        for k,a,b in items(t,r[1],r[2]):
            if k==1:
                L=items(t,a,b)
                for p1,q in zip(L[::2],L[1::2]): s.e[struct.unpack_from('<I',t,p1[1])[0]]=struct.unpack_from('<II',t,q[1])
    def get(s,i):
        a,n=s.e[i]; s.f.seek(a+8 if s.rel else a); return s.f.read(n)
    rel=False
