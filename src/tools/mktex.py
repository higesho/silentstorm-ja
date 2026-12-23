"""画像に焼き込まれた語 6 枚を、日本語で一から描き起こす（元の絵は使わない）。 build/tex/番号.bin"""
import struct,os,random,sys
from PIL import Image,ImageDraw,ImageFont,ImageFilter,ImageChops
H=os.path.dirname(os.path.abspath(__file__));O=H+'/../build/tex/';os.makedirs(O,exist_ok=True)
FT='NotoSansMonoCJKjp-Bold.otf'
FT=sys.argv[1] if len(sys.argv)>1 else FT
def word(sz,s,box,fat=0,seed=1,wear=1,sx=1.0,sy=1.0):
    """字の形（L）。box=(幅,高さ) に収める。かすれを入れる"""
    S=4;f=ImageFont.truetype(FT,400);b=f.getbbox(s,stroke_width=fat*4)
    m=Image.new('L',(b[2]-b[0],b[3]-b[1]));ImageDraw.Draw(m).text((-b[0],-b[1]),s,255,f,stroke_width=fat*4)
    w,h=box;k=min(w*S/m.width,h*S/m.height);m=m.resize((min(int(m.width*k*sx),w*S),min(h*S,int(m.height*k*sy))),Image.LANCZOS)
    r=random.Random(seed);d=ImageDraw.Draw(m)
    if wear:
        for _ in range(int(m.width*m.height/9000*wear)):
            x,y=r.randrange(m.width),r.randrange(m.height);a=r.choice((1,1,2,2,3,4,6))
            d.ellipse((x,y,x+a*r.choice((1,1,2)),y+a),0)
        for _ in range(int(4*wear)):
            x,y=r.randrange(m.width),r.randrange(m.height);d.line((x,y,x+r.randrange(20,90),y+r.randrange(-4,5)),0,2)
    o=Image.new('L',(sz[0]*S,sz[1]*S));o.paste(m,((o.width-m.width)//2,(o.height-m.height)//2))
    return o
def comp(mask,edge,fc,ec,sz):
    m=mask.resize(sz,Image.LANCZOS);e=edge.resize(sz,Image.LANCZOS)
    a=ImageChops.lighter(m,e);rgb=Image.composite(Image.new('RGB',sz,fc),Image.new('RGB',sz,ec),m);rgb.putalpha(a);return rgb
def grow(m,n): return m.filter(ImageFilter.MaxFilter(n))
def dxt1(im):
    """1 色目・2 色目・中間・透明の 4 段。縁の濃さは 128 で切る"""
    w,h=im.size;p=im.load();o=b''
    c5=lambda c:(c[0]>>3)<<11|(c[1]>>2)<<5|c[2]>>3
    for by in range(0,h,4):
        for bx in range(0,w,4):
            q=[p[bx+x,by+y] for y in range(4) for x in range(4)];s=[c for c in q if c[3]>=128]
            if not s:o+=struct.pack('<HHI',0,0,0xffffffff);continue
            lo=min(s,key=lambda c:sum(c[:3]));hi=max(s,key=lambda c:sum(c[:3]));a,b=c5(lo),c5(hi)
            if a>b:a,b,lo,hi=b,a,hi,lo
            mid=tuple((x+y)//2 for x,y in zip(lo,hi));bits=0
            for i,c in enumerate(q):
                if c[3]<128:k=3
                else:k=min(range(3),key=lambda j:sum((c[n]-(lo,hi,mid)[j][n])**2 for n in range(3)))
                bits|=k<<(2*i)
            o+=struct.pack('<HHI',a,b,bits)
    return o
def save(i,im,kind):
    im.save(O+'%d.png'%i);w,h=im.size;f=im.transpose(Image.FLIP_TOP_BOTTOM)
    P=list(im.getdata());n=len(P);avg=[sum(c[j]*c[3]//255 for c in P)//n for j in(2,1,0)]+[sum(c[3] for c in P)//n]
    
    if kind==6: f.putdata([(r*a//255,g*a//255,b*a//255,a) for r,g,b,a in f.getdata()])   # 色には濃さを掛けておく
    d=dxt1(f) if kind==1 else f.tobytes('raw','BGRA')
    open(O+'%d.bin'%i,'wb').write(b'MMP\0'+struct.pack('<I4B3I',kind,*avg,w,h,1)+d)
def big(i,s,sz,fc,ec,box,seed,sy=1):
    m=word(sz,s,box,3,seed,sy=sy);save(i,comp(m,grow(m,17),fc,ec,sz),1)
big(2453,'一時停止',(256,128),(158,28,28),(52,6,6),(238,80),3,1.3)
big(2597,'勝利',(512,128),(92,140,20),(30,48,6),(230,92),5)
def stamp(i,s,sz,col,box,ang,frame,alpha,seed):
    m=word(sz,s,box,0,seed,.3)
    if frame:
        d=ImageDraw.Draw(m);x,y=m.width/2,m.height/2;w,h=frame[0]*2,frame[1]*2;d.rounded_rectangle((x-w,y-h,x+w,y+h),16,None,255,13)
    m=m.rotate(ang,Image.BICUBIC).resize(sz,Image.LANCZOS).point(lambda v:v*alpha//255)
    o=Image.new('RGB',sz,col);o.putalpha(m);save(i,o,6)
stamp(3995,'承認',(103,115),(28,78,20),(84,42),-12,(96,48),225,7)
stamp(3997,'戦死',(103,104),(140,18,18),(92,52),5,None,220,9)
def btn(i,s,seed):
    sz=(216,47);r=random.Random(seed);S=(216,47)
    n=Image.new('L',(216,47));n.putdata([r.randrange(256) for _ in range(216*47)]);n=n.filter(ImageFilter.GaussianBlur(1.2))
    bg=Image.new('RGB',S,(0,0,0));q=bg.load();N=n.load()
    for y in range(47):
        for x in range(216):
            e=min(x-4,y-4,211-x,42-y)
            if e<0:continue
            v=max(8,34-max(0,6-e)*4)+(N[x,y]-128)//9;q[x,y]=(max(0,v+3),max(0,v+1),max(0,v-1))
    m=word(S,s,(176,29),2,seed,.7);g=grow(m,9).filter(ImageFilter.GaussianBlur(3)).resize(S,Image.LANCZOS)
    bg.paste((8,5,3),(0,0,216,47),g);bg.paste((232,170,130),(0,0,216,47),m.resize(S,Image.LANCZOS))
    a=Image.new('L',S);ImageDraw.Draw(a).rectangle((4,4,211,42),255);bg.putalpha(a);save(i,bg,6)
btn(2457,'戦闘開始',11);btn(2052,'ターン終了',13)
