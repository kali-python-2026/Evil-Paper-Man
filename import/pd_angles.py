import math, json
from PIL import Image, ImageDraw, ImageFont
T=r"D:\Evil Luce\x64\Release\textures"; OUT=r"D:\Evil Luce\import"
L={k:Image.open(rf"{T}\paperdoll_{k}.png").convert("RGBA") for k in ("body","arm","sash")}
meta=json.load(open(rf"{T}\paperdoll_parts.json",encoding="utf-8")); PX,PY=meta["pivot"]; W,H=L["body"].size
F=ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc",22)
def comp(th):
    rot=L["arm"].rotate(th,center=(PX,PY),resample=Image.BICUBIC,fillcolor=(0,0,0,0))
    o=Image.new("RGBA",(W,H),(0,0,0,0))
    for lay in (L["body"],rot,L["sash"]): o=Image.alpha_composite(o,lay)
    return o
box=(55,110,205,300); Z=5
tiles=[]
for th in (0,-8,-16):
    o=Image.new("RGBA",(W,H),(22,22,29,255)); o.alpha_composite(comp(th))
    tiles.append((o.convert("RGB").crop(box).resize(((box[2]-box[0])*Z,(box[3]-box[1])*Z),Image.NEAREST),f"{th} deg"))
tw,th_=tiles[0][0].size
sh=Image.new("RGB",(tw*3+24,th_+36),(20,20,26)); d=ImageDraw.Draw(sh)
for i,(im,lab) in enumerate(tiles):
    sh.paste(im,(i*(tw+12),36)); d.text((i*(tw+12)+6,6),lab,fill=(235,235,235),font=F)
sh.save(rf"{OUT}\pd_angles.jpg",quality=93); print(sh.size)
# 透明度检查：-16° 时手臂层内是否有洞
import numpy as np
a=np.asarray(L["arm"]); print("arm 层 alpha 覆盖",int((a[...,3]>16).sum()),"px")
