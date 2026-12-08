"""露切分件：body / arm / sash 三层 + 元数据 + 离线自检"""
import json
import numpy as np
from PIL import Image
from collections import deque

SRC=r"D:\Evil Luce\x64\Release\textures\sdf_char_final.png"
OUT=r"D:\Evil Luce\x64\Release\textures"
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
core=lab==best[1]
red=(R>100)&(R-B>55)&(G<100)&(A>128)
arm=dil(core,3)&(A>16)&~red
ys,xs=np.where(arm); top=ys.min()
PX=float(xs[ys<=top+6].mean()); PY=float(top+6)

lum=0.2126*cell[...,0]+0.7152*cell[...,1]+0.0722*cell[...,2]
stripe=red&dil(arm,2)
ink=(lum<55)&(A>128)
stripe_solid=stripe|(ink&dil(stripe,2)&dil(arm,3))
print("手臂 %d px, 绶带条 %d px"%(int(arm.sum()),int(stripe_solid.sum())))

hole=arm|stripe_solid
work=cell.copy(); work[hole]=0
seed=(work[...,3]>16)&(lum>=55)&~hole
filled=work.copy(); dist=np.full((H,W),-1,np.int32); q=deque()
for y in range(H):
    for x in range(W):
        if hole[y,x]:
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
            if 0<=ny<H and 0<=nx<W and hole[ny,nx] and dist[ny,nx]==-1:
                dist[ny,nx]=1; filled[ny,nx]=filled[y,x]; nxt.append((ny,nx))
    q=nxt
body=filled.copy()

skin=(253,234,223)
arm_lay=cell.copy(); arm_lay[~arm]=0
arm_lay[stripe_solid&arm]=skin+(255,)
arm_lay[...,3]=np.where(arm,cell[...,3],0)

sash_lay=cell.copy(); sash_lay[~stripe_solid]=0
sash_lay[...,3]=np.where(stripe_solid,255,0)

for name,arr in (("paperdoll_body",body),("paperdoll_arm",arm_lay),("paperdoll_sash",sash_lay)):
    Image.fromarray(np.clip(arr,0,255).astype(np.uint8),"RGBA").save(rf"{OUT}\{name}.png")
    print(name,"saved")

b_img=Image.fromarray(np.clip(body,0,255).astype(np.uint8),"RGBA")
a_img=Image.fromarray(np.clip(arm_lay,0,255).astype(np.uint8),"RGBA")
s_img=Image.fromarray(np.clip(sash_lay,0,255).astype(np.uint8),"RGBA")

def compose(ang,bob=0.0):
    rot=a_img.rotate(ang,center=(PX,PY),resample=Image.BICUBIC,fillcolor=(0,0,0,0))
    out=Image.new("RGBA",(W,H),(0,0,0,0))
    out=Image.alpha_composite(out,b_img)
    out=Image.alpha_composite(out,rot)
    out=Image.alpha_composite(out,s_img)
    if bob:
        sh=Image.new("RGBA",(W,H),(0,0,0,0)); sh.alpha_composite(out,(0,int(round(bob)))); out=sh
    return out

c0=np.asarray(compose(0)).astype(np.int16)
diff=np.abs(c0-cell).sum(axis=2)
print("0° 自检：最大通道差 %d，差异像素(阈值>8) %d"%(int(diff.max()),int((diff>8).sum())))

meta={"cell":"sdf_char_final.png 的 view2 格 (0,1)","canvas":[W,H],
      "pivot":[round(PX,1),round(PY,1)],
      "layer_order":["paperdoll_body.png","paperdoll_arm.png（绕 pivot 旋转）","paperdoll_sash.png（永远最前、不转）"],
      "motion":{"T_ms":992,"theta_deg":-16,"bob_cellpx":1.2,
                "theta":"-16*(1-cos(2*pi*t/T))/2","dy":"1.2*(1-cos(4*pi*t/T))/2"},
      "scale":"cell 320x480 = 1.70 m，1 cell px = 3.54 mm"}
open(rf"{OUT}\paperdoll_parts.json","w",encoding="utf-8").write(json.dumps(meta,ensure_ascii=False,indent=2))
print("meta ok")
