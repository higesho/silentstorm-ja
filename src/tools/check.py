"""訳の形式検査: python tools/check.py [チャンク名...]"""
import sys,os,re,glob,collections
H=os.path.dirname(os.path.abspath(__file__));X=os.path.join(H,'..','text')
TAG=re.compile(r'</?[A-Za-z][^<>]*>')
def tags(s): return collections.Counter(t for t in TAG.findall(s) if t!='<br>')
JA=re.compile('[ぁ-んァ-ヶ一-龥]')
def rd(p):
    r={}
    for l in open(p,encoding='utf-8-sig').read().split('\n'):
        c=l.split('\t')
        if len(c)>=2 and c[0].strip().isdigit(): r[int(c[0])]=c
    return r
def problems(en,ja):
    p=[]
    if not ja.strip(): return ['空']
    a,b=tags(en),tags(ja)
    if a!=b: p.append('タグ -%s +%s'%(dict(a-b),dict(b-a)))
    if '<' in TAG.sub('',ja) or '>' in TAG.sub('',ja): p.append('余分な<>')
    if en.count('⏎')!=ja.count('⏎'): p.append('⏎ %d→%d'%(en.count('⏎'),ja.count('⏎')))
    if en.count('\\n')!=ja.count('\\n'): p.append('\\n %d→%d'%(en.count('\\n'),ja.count('\\n')))
    if abs(en.count('<br>')-ja.count('<br>'))>2: p.append('<br> %d→%d'%(en.count('<br>'),ja.count('<br>')))
    if re.search('[А-яЁё가-힣]',ja): p.append('外国文字')
    if re.search('[ｦ-ﾟ]',ja): p.append('半角カナ')
    t=TAG.sub('',ja); te=TAG.sub('',en)
    if re.search('[a-z]{3,} [a-z]{2,} [a-z]{2,}',t): p.append('英文残り')
    if not JA.search(t) and re.search('[a-z]{3,}',te): p.append('日本語なし')
    return p
if __name__=='__main__':
    ns=sys.argv[1:] or sorted(os.path.basename(p)[:-4] for p in glob.glob(X+'/chunks/*.tsv'))
    tot=0
    for n in ns:
        C=rd(X+'/chunks/%s.tsv'%n);o=X+'/out/%s.tsv'%n
        if not os.path.exists(o): print(n,'出力なし');tot+=1;continue
        O=rd(o)
        for k,c in C.items():
            if k not in O: print(n,k,'欠落');tot+=1;continue
            for q in problems(c[3],O[k][1]): print(n,k,q,'|',O[k][1][:60]);tot+=1
        for k in O.keys()-C.keys(): print(n,k,'余分な鍵');tot+=1
    print('問題',tot)
