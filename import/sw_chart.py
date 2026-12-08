import math
from PIL import Image, ImageDraw, ImageFont
W,H=980,640
im=Image.new("RGB",(W,H),(22,22,29)); d=ImageDraw.Draw(im)
try: F=ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc",18); FS=ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc",14)
except: F=ImageFont.load_default(); FS=F
panels=[("A 匀速 4帧 / 125ms 定格",[(0,0),(-5.33,125),(-10.67,250),(-16,375)],500,(120,170,255)),
        ("B 顿挫 4帧 / 150,150,70,70ms",[(-16,0),(-5,300),(0,370)],440,(255,190,90)),
        ("C 16帧 62ms（引擎插值参考）",None,992,(120,235,160))]
T=1200; L=150; R=W-40
def X(t,cyc): return L+(R-L)*t/cyc
ph=H//3
for i,(name,keys,cyc,col) in enumerate(panels):
    top=i*ph+56; bot=(i+1)*ph-26
    d.text((24,top-30),name,fill=(230,230,235),font=F)
    d.line([(L,bot),(R,bot)],fill=(60,60,74)); d.line([(L,top),(L,bot)],fill=(60,60,74))
    for a in (0,-8,-16):
        y=top+(bot-top)*(-a/16.0)
        d.line([(L,y),(R,y)],fill=(40,40,52)); d.text((L-96,y-6),f"{a}°",fill=(150,150,165),font=FS)
    for c in range(3):
        if keys is not None:
            xs=[];ys=[]
            seq=keys+[(keys[0][0],cyc)]
            for j in range(len(seq)-1):
                a0,t0=seq[j]; a1,t1=seq[j+1]
                if j>0: xs.append(X(c*cyc+t0,3*cyc)); ys.append(top+(bot-top)*(-a0/16.0))
                xs.append(X(c*cyc+t0,3*cyc)); ys.append(top+(bot-top)*(-a0/16.0))
                xs.append(X(c*cyc+t1,3*cyc)); ys.append(top+(bot-top)*(-a0/16.0))
            d.line(list(zip(xs,ys)),fill=col,width=3)
        else:
            pts=[]
            for k in range(200):
                t=(c*cyc+cyc*k/199.0)
                a=-16*(0.5-0.5*math.cos(2*math.pi*(t%cyc)/cyc))
                pts.append((X(t,3*cyc),top+(bot-top)*(-a/16.0)))
            d.line(pts,fill=col,width=3)
    for c in range(1,3):
        d.line([(X(c*cyc,3*cyc),top),(X(c*cyc,3*cyc),bot)],fill=(52,52,66))
d.text((24,H-22),"横轴 = 时间（3 个循环，虚线=循环边界）；纵轴 = 手臂角度",fill=(140,140,155),font=FS)
im.save(r"D:\Evil Luce\import\loop_timing.png")
print(im.size)


