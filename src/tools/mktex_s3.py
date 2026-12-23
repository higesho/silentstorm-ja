"""Sentinels だけにある印 2 枚（7903 承認、7904 戦死）を描く。描き方は本編の mktex.py と同じ。 出力 build/tex/番号.bin"""
import os
H=os.path.dirname(os.path.abspath(__file__));s=open(H+'/mktex.py',encoding='utf-8').read()
s=s[:s.index("big(2453")]+s[s.index("def stamp("):s.index("stamp(3995")]
exec(compile(s.replace("H=os.path.dirname(os.path.abspath(__file__));",""),'mktex','exec'))
def put(i,t,sz,col,box,ang,frame,alpha,seed,c):
    """c=印の中心。元の絵と同じ所に置く"""
    m=word((sz[0]*2,sz[1]*2),t,box,0,seed,.3)
    if frame:
        d=ImageDraw.Draw(m);x,y=m.width/2,m.height/2;w,h=frame[0]*2,frame[1]*2;d.rounded_rectangle((x-w,y-h,x+w,y+h),16,None,255,13)
    m=m.rotate(ang,Image.BICUBIC).resize((sz[0]*2,sz[1]*2),Image.LANCZOS).point(lambda v:v*alpha//255)
    k=Image.new('L',sz);k.paste(m,(int(c[0]-sz[0]),int(c[1]-sz[1])))
    o=Image.new('RGB',sz,col);o.putalpha(k);save(i,o,6)
put(7903,'承認',(115,107),(24,140,168),(74,30),-13,(86,36),235,7,(47,73))
put(7904,'戦死',(115,107),(168,22,18),(86,50),5,None,230,9,(61,53))
