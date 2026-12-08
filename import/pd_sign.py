import numpy as np
from PIL import Image, ImageDraw, ImageFont
P=r"D:\Evil Luce\x64\Release\textures"
body=Image.open(P+r"\paperdoll_body.png").convert("RGBA")
arm =Image.open(P+r"\paperdoll_arm.png").convert("RGBA")
sash=Image.open(P+r"\paperdoll_sash.png").convert("RGBA")
W,H=320,480
def warp_arm(deg_uv):
    # 与 shader 完全一致：uv 空间 y 向上，枢轴 (132, H-124)
    a=np.asarray(arm).astype(np.float32)
    ay=a[::-1]                      # 翻成 y 向上
    piv=np.array([132.0,H-124.0])
    th=np.deg2rad(deg_uv); ca,sa=np.cos(th),np.sin(th)
    yy,xx=np.mgrid[0:H,0:W]
    p=np.stack([xx+0.5,yy+0.5],-1).astype(np.float32)
    d=p-piv
    # 逆旋转（正向旋转是 d=(dx*ca-dy*sa, dx*sa+dy*ca)）
    s=np.stack([d[...,0]*ca+d[...,1]*sa, -d[...,0]*sa+d[...,1]*ca],-1)+piv
    sx=np.clip(s[...,0]-0.5,0,W-1); sy=np.clip(s[...,1]-0.5,0,H-1)
    x0=np.floor(sx).astype(int); y0=np.floor(sy).astype(int)
    x1=np.clip(x0+1,0,W-1); y1=np.clip(y0+1,0,H-1)
    fx=(sx-x0)[...,None]; fy=(sy-y0)[...,None]
    out=(ay[y0,x0]*(1-fx)*(1-fy)+ay[y0,x1]*fx*(1-fy)+ay[y1,x0]*(1-fx)*fy+ay[y1,x1]*fx*fy)
    return Image.fromarray(out.astype(np.uint8)[::-1])
def comp(deg):
    im=body.copy(); im.alpha_composite(warp_arm(deg)); im.alpha_composite(sash)
    return im
F=ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc",20)
outs=[("shader 同号 +16（当前引擎）",16),("shader 反号 −16（上一版引擎）",-16)]
ims=[comp(d) for _,d in outs]
S=2
bg=Image.new("RGB",(W*S*3+40,H*S+34),(24,24,30)); dr=ImageDraw.Draw(bg)
ref=Image.open(r"D:\Evil Luce\import\sw_-16.png").convert("RGB").crop((0,0,W,H))
for i,(im,(lab,_)) in enumerate(zip(ims,outs)):
    x=i*(W*S+12)
    c=Image.new("RGB",(W,H),(255,255,255)); c.paste(im,(0,0),im)
    bg.paste(c.resize((W*S,H*S),Image.NEAREST),(x,34)); dr.text((x+4,8),lab,fill=(240,240,240),font=F)
bg.save(r"D:\Evil Luce\import\pd_sign_check.jpg",quality=93); print(bg.size)
