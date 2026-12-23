"""会話の頁の変わり目を文の切れ目に合わせる。 paged.py ja.tsv 出力.tsv
Sentinels の会話の窓は 1 頁 5 行（実機で確認。本編は 3 行）。
5 行に収まらない会話だけ、文の切れ目で頁が替わるよう <br> で埋める。1 行は全角 21 字ぶん。"""
import sys,os,json,re
from PIL import ImageFont
H=os.path.dirname(os.path.abspath(__file__));X=H+'/../text/'
F=ImageFont.truetype(H+'/../test/game/SilentStorm_JP/bold.ttf',100)
LW=21.0;N=5
W=lambda s:F.getlength(s)/100
NG='、。，．・？！ー」』）…‥ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮ'
def lines(s):
    n=1;w=0;i=0
    for i,c in enumerate(s):
        x=W(c)
        if w+x>LW: n+=1;w=x+(W(s[i-1]) if c in NG and i else 0)
        else: w+=x
    return n
def paged(s):
    if '<' in s or '\\n' in s or '\\r' in s: return s
    out=[]
    while lines(s)>N:
        best=None
        for pat in (r'(?:……|[。！？])[」』）]?(?![。！？…」』）])',r'[、]'):
            c=[m.end() for m in re.finditer(pat,s) if N-2<=lines(s[:m.end()])<=N]
            if c: best=c[-1];break
        if best is None: raise ValueError(s)
        a=s[:best];s=s[best:]
        out.append(a+'<br>'*(N+1-lines(a)))
    return ''.join(out)+s
if __name__=='__main__':
    U=json.load(open(X+'units.json',encoding='utf-8'));D={i for u in U if u['kind'] in('dialog','talk') for i in u['ids']}
    n=0;o=[];v='-v' in sys.argv
    for l in open(sys.argv[1],encoding='utf-8').read().split('\n'):
        c=l.split('\t')
        if len(c)==3 and int(c[0]) in D and not re.match('アハトゥング|ヤー、大佐|アプヴェーア第II課の分隊長(である|として)',c[2]):  # 場内放送は会話の窓ではない
            t=paged(c[2])
            if t!=c[2]:
                n+=1;c[2]=t
                if v: print(c[0],t)
        o.append('\t'.join(c))
    open(sys.argv[2],'w',encoding='utf-8',newline='\n').write('\n'.join(o));print('頁を直した会話',n)
