import math, json
import numpy as np
from PIL import Image, ImageDraw, ImageFont
T=r"D:\Evil Luce\x64\Release\textures"; OUT=r"D:\Evil Luce\import"
L={k:Image.open(rf"{T}\paperdoll_{k}.png").convert("RGBA") for k in ("body","arm","sash")}
meta=json.load(open(rf"{T}\paperdoll_parts.json",encoding="utf-8"))
PX,PY=meta["pivot"]; W,H=L["body"].size
F=ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc",20)

def comp(t,TP=992.0,amp=-16.0,bob=1.2):
    th=amp*(1-math.cos(2*math.pi*(t/TP)))/2
    dy=bob*(1-math.cos(4*math.pi*(t/TP)))/2
    rot=L["arm"].rotate(th,center=(PX,PY),resample=Image.BICUBIC,fillcolor=(0,0,0,0))
    o=Image.new("RGBA",(W,H),(0,0,0,0))
    for lay in (L["body"],rot,L["sash"]): o=Image.alpha_composite(o,lay)
    if dy>=0.5:
        s=Image.new("RGBA",(W,H),(0,0,0,0)); s.alpha_composite(o,(0,int(round(dy)))); o=s
    return o,th

# 三层展示
BOX=(28,14,210,478); S=2
tiles=[]
for k,lab in (("body","body 身体层（含补画）"),("arm","arm 手臂层（绕 %d,%d 转）"%(PX,PY)),("sash","sash 绶带条（永远最前）")):
    bg=Image.new("RGBA",(W,H),(22,22,29,255)); bg.alpha_composite(L[k])
    tiles.append((bg.convert("RGB").crop(BOX).resize(((BOX[2]-BOX[0])*S,(BOX[3]-BOX[1])*S),Image.NEAREST),lab))
tw,th_=tiles[0][0].size
sh=Image.new("RGB",(tw*3+24,th_+34),(20,20,26)); d=ImageDraw.Draw(sh)
for i,(im,lab) in enumerate(tiles):
    sh.paste(im,(i*(tw+12),34)); d.text((i*(tw+12)+6,6),lab,fill=(235,235,235),font=F)
sh.save(rf"{OUT}\pd_layers.jpg",quality=92); print("layers",sh.size)

# 循环 GIF
frames=[]
N=16
for i in range(N):
    im,th_=comp(440.0*i/N*2.25)   # t 走完一个循环
    o=Image.new("RGBA",(W,H),(22,22,29,255)); o.alpha_composite(im)
    dd=ImageDraw.Draw(o); dd.line([(0,470),(W,470)],fill=(44,44,56,255),width=1)
    frames.append(o.convert("RGB").crop(BOX).resize(((BOX[2]-BOX[0])*S,(BOX[3]-BOX[1])*S),Image.NEAREST))
pal=frames[0].quantize(colors=200,method=Image.MEDIANCUT)
fr=[f.quantize(palette=pal,dither=Image.NONE) for f in frames]
fr[0].save(rf"{OUT}\loop_d_layers.gif",save_all=True,append_images=fr[1:],duration=62,loop=0,optimize=False)
print("gif ok",N,"帧")
