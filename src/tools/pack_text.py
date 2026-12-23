"""作業用の訳（ID<TAB>英文<TAB>訳、\\n \\r\\n \\t は記号）→ 配布用 text.tsv（ID<TAB>英文の FNV1a32<TAB>訳）。
 pack_text.py 出力 入力...  後の入力が優先
字の並び text/order.txt も更新し、#ORDER 行として先頭に書く。並びは公開後に変えない（新しい字を末尾に足すだけ。
 セーブが文字を絵の中の座標で持つため、並びが変わると前の版のセーブの文字が化ける）"""
import sys,os
ORD=os.path.dirname(os.path.abspath(__file__))+'/../text/order.txt'
U={'n':'\n','r':'\r','t':'\t','\\':'\\'}
def unesc(s):
    o=[];i=0
    while i<len(s):
        if s[i]=='\\' and i+1<len(s) and s[i+1] in U: o.append(U[s[i+1]]);i+=2
        else: o.append(s[i]);i+=1
    return ''.join(o)
def esc(s): return s.replace('\\','\\\\').replace('\n','\\n').replace('\r','\\r').replace('\t','\\t')
def fnv(b):
    h=2166136261
    for x in b: h=((h^x)*16777619)&0xffffffff
    return h
def pack(out,ins):
    R={}
    for p in ins:
        for l in open(p,encoding='utf-8-sig').read().split('\n'):
            c=l.rstrip('\r').split('\t')
            if len(c)>=3 and c[0].isdigit() and c[2]:
                en=unesc(c[1]);ja=unesc(c[2])
                if en!=ja: R[(int(c[0]),fnv(en.encode('utf-16le')))]=ja
    o=open(ORD,encoding='utf-8').read() if os.path.exists(ORD) else ''
    new=sorted({c for v in R.values() for c in v if '\u2010'<=c<'\ufff0'}-set(o),key=lambda c:(not '\u3040'<=c<'\u3100',c))
    o+=''.join(new);open(ORD,'w',encoding='utf-8',newline='').write(o);print('字の並び',len(o),'新',len(new))
    open(out,'w',encoding='utf-8',newline='\n').write('#ORDER\t'+o+'\n'+''.join('%d\t%08x\t%s\n'%(k[0],k[1],esc(v)) for k,v in sorted(R.items())))
    return len(R)
if __name__=='__main__': print(pack(sys.argv[1],sys.argv[2:]))
