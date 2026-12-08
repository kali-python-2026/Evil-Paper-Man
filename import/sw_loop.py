"""4 帧后摆循环：接受脏色，只验节奏。输出 loop_a / loop_b / loop_smooth 三个 GIF + 帧表。"""
import numpy as np
from PIL import Image, ImageDraw
from collections import deque

SRC=r"D:\Evil Luce\x64\Release\textures\sdf_char_final.png"
OUT=r"D:\Evil Luce\import"
cell_img=Image.open(SRC).convert("RGBA")
CW,CH=cell_img.width//2,cell_img.height//2
cell=np.asarray(cell_img).astype(np.int16)[CH:,:,:].copy()
R,G,B,A=cell[...,0],cell[...,1],cell[...,2],cell[...,3]
H,W=A.shape

def dil(m,n):
    o=m.copy()
    for _ in range(n):
        g=o.copy(); g[1:]|=o[:-1]; g[:-1]|=o[1:]; g[:,1:]|=o[:,:-1]; g[:,:-1]|=o[:,1:]; o=g
    return o

warm=(A>128)&(R>195)&(B>145)&((R-B)>=12)&(G>180)
lab=np.zeros((H,W),np.int32); cur=0; best=None
for y0 in range(H):
    for x0 in range(W):
        if warm[y0,x0] and lab[y0,x0]==0:
            cur+=1; q=deque([(y0,x0)]); lab[y0,x0]=cur; pts=[]
            while q:
                y,x=q.popleft(); pts.append((y,x))
                for dy,dx in ((1,0),(-1,0),(0,1),(0,-1)):
                    ny,nx=y+dy,x+dx
                    if 0<=ny<H and 0<=nx<W and warm[ny,nx] and lab[ny,nx]==0:
                        lab[ny,nx]=cur; q.append((ny,nx))
            if len(pts)>800 and min(p[0] for p in pts)<185:
                if best is None or len(pts)>best[0]: best=(len(pts),cur)
core=lab==best[1]; red=(R>100)&(R-B>55)&(G<100)
arm=dil(core,3)&(A>16)&~red
ys,xs=np.where(arm); top=ys.min()
PX=float(xs[ys<=top+6].mean()); PY=float(top+6)

# 补画兜底
work=cell.copy(); work[arm]=0
lum=0.2126*work[...,0]+0.7152*work[...,1]+0.0722*work[...,2]
seed=(work[...,3]>16)&(lum>=55)
filled=work.copy(); dist=np.full((H,W),-1,np.int32); q=deque()
for y in range(H):
    for x in range(W):
        if arm[y,x]:
            for dy,dx in ((1,0),(-1,0),(0,1),(0,-1)):
                ny,nx=y+dy,x+dx
                if 0<=ny<H and 0<=nx<W and seed[ny,nx]:
                    dist[y,x]=1; filled[y,x]=work[ny,nx]; q.append((y,x)); break
while q:
    nxt=deque()
    while q:
        y,x=q.popleft()
        for dy,dx in ((1,0),(-1,0),(0,1),(0,-1)):
            ny,nx=y+dy,x+dx
            if 0<=ny<H and 0<=nx<W and arm[ny,nx] and dist[ny,nx]==-1:
                dist[ny,nx]=1; filled[ny,nx]=filled[y,x]; nxt.append((ny,nx))
    q=nxt
body=Image.fromarray(filled.astype(np.uint8),"RGBA")
piece=Image.fromarray(cell.astype(np.uint8),"RGBA")
piece.putalpha(Image.fromarray(np.where(arm,cell[...,3],0).astype(np.uint8),"L"))

BOX=(28,14,210,478); S=2
def frame(ang,bob=0.0):
    rot=piece.rotate(ang,center=(PX,PY),resample=Image.BICUBIC,fillcolor=(0,0,0,0))
    comp=Image.alpha_composite(body,rot)
    bg=Image.new("RGBA",(W,H),(22,22,29,255))
    lay=Image.new("RGBA",(W,H),(0,0,0,0)); lay.alpha_composite(comp)
    bg.alpha_composite(lay,(0,int(round(bob))))
    d=ImageDraw.Draw(bg)
    d.line([(0,470),(W,470)],fill=(44,44,56,255),width=1)
    return bg.convert("RGB").crop(BOX).resize(((BOX[2]-BOX[0])*S,(BOX[3]-BOX[1])*S),Image.NEAREST)

def gif(name,frames,durs):
    pal=frames[0].quantize(colors=128,method=Image.MEDIANCUT)
    fr=[f.quantize(palette=pal,dither=Image.NONE) for f in frames]
    fr[0].save(rf"{OUT}\{name}.gif",save_all=True,append_images=fr[1:],duration=durs,loop=0,optimize=False)
    print(name,"->",len(fr),"帧",sum(durs),"ms/循环")

# A 匀速 4 帧
A=[0,-5.33,-10.67,-16]
gif("loop_a_uniform",[frame(a) for a in A],[125]*4)
# B 顿挫：极值停 1 帧 + 上下浮动
B=[(-16,1.5),(-16,1.5),(-5,0.5),(0,0)]
gif("loop_b_hold",[frame(a,b) for a,b in B],[150,150,70,70])
# C 60fps 平滑对照（引擎里若插值）
import math
Cs=[]
N=16
for i in range(N):
    t=i/N
    a=-16*(0.5-0.5*math.cos(2*math.pi*t))
    Cs.append((a,1.2*(0.5-0.5*math.cos(4*math.pi*t))))
gif("loop_c_smooth",[frame(a,b) for a,b in Cs],[62]*N)
# 帧表
sheet=Image.new("RGB",(frames_w:=0,0)) if False else None
fr=[frame(a,b) for a,b in B]
w,h=fr[0].size
sh=Image.new("RGB",(w*4+30,h+26),(24,24,30)); d=ImageDraw.Draw(sh)
for i,(im,(a,b)) in enumerate(zip(fr,B)):
    sh.paste(im,(i*(w+10),26)); d.text((i*(w+10)+6,8),f"F{i} {a:.0f}deg bob{b:+.1f}",fill=(235,235,235))
sh.save(rf"{OUT}\loop_b_frames.jpg",quality=92)
print("sheet",sh.size)
