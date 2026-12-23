"""BIZ UDPGothic（OFL）を必要な字だけにして改名する。 mkfont.py 出力フォルダ 訳tsv...（字を集める元。無ければ全部の字）"""
import sys,os
from fontTools.ttLib import TTFont
from fontTools import subset
H=os.path.dirname(os.path.abspath(__file__));F=H+'/../work/fonts/'
out=sys.argv[1];cs=set(range(0x20,0x7f))|set(range(0x3000,0x3100))|set(map(ord,'、。「」『』（）！？…‥―—～・％“”‘’←→↑↓×÷±°'))
for p in sys.argv[2:]: cs|=set(map(ord,open(p,encoding='utf-8').read()))
for n,src in(('Text','BIZUDPGothic-Regular.ttf'),('Bold','BIZUDPGothic-Bold.ttf'),('Head','BIZUDPGothic-Bold.ttf')):
    f=TTFont(F+src)
    if len(sys.argv)>2:
        o=subset.Options();o.layout_features=[];o.hinting=True;o.name_IDs=['*'];o.notdef_outline=True
        s=subset.Subsetter(o);s.populate(unicodes=cs);s.subset(f)
    for r in list(f['name'].names):
        if r.nameID in(1,4,16): f['name'].setName('SSJP '+n,r.nameID,r.platformID,r.platEncID,r.langID)
        elif r.nameID in(3,6): f['name'].setName('SSJP-'+n,r.nameID,r.platformID,r.platEncID,r.langID)
        elif r.nameID in(2,17): f['name'].setName('Regular',r.nameID,r.platformID,r.platEncID,r.langID)
    f['OS/2'].usWeightClass=400;f['OS/2'].fsSelection=0x40;f['head'].macStyle=0
    f.save(out+'/'+n.lower()+'.ttf');print(n,os.path.getsize(out+'/'+n.lower()+'.ttf'))
