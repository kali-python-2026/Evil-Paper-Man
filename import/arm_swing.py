"""整臂绕肩摆动：补画兜底 + 分区错层统计（披肩尾=合法遮挡，绶带/裙=非法）"""
import numpy as np
from PIL import Image, ImageDraw
from collections import deque

SRC=r"D:\Evil Luce\x64\Release\textures\sdf_char_final.png"
OUT=r"D:\Evil Luce\import"
im=Image.open(SRC).convert("RGBA"); a=np.asarray(im).astype(np.int16)
CW,CH=im.width//2,im.height//2
cell=a[CH:,:,:].copy()
R,G,B,A=cell[...,0],cell[...,1],cell[...,2],cell[...,3]
A0=A.copy(); H,W=A.shape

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
red=(R>100)&(R-B>55)&(G<100)
arm=dil(core,3)&(A>16)&~red
ys,xs=np.where(arm); top=ys.min()
PX=float(xs[ys<=top+6].mean()); PY=float(top+6)
print(f"枢轴 ({PX:.0f},{PY:.0f})  臂 {int(arm.sum())} px")

# 补画（最近邻，墨线不当种子）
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
    if not q: break
    nxt=deque()
    while q:
        y,x=q.popleft()
        for dy,dx in ((1,0),(-1,0),(0,1),(0,-1)):
            ny,nx=y+dy,x+dx
            if 0<=ny<H and 0<=nx<W and arm[ny,nx] and dist[ny,nx]==-1:
                dist[ny,nx]=1; filled[ny,nx]=filled[y,x]; nxt.append((ny,nx))
    q=nxt
print("补画覆盖", int((arm&(np.any(filled!=work,axis=2))).sum()), "px")

piece=Image.fromarray(cell.astype(np.uint8),"RGBA")
piece.putalpha(Image.fromarray(np.where(arm,cell[...,3],0).astype(np.uint8),"L"))
base_img=Image.fromarray(filled.astype(np.uint8),"RGBA")
res=[]
for ang in (0,-8,-12,-16,-20,-25,8,12,16,20):
    rot_arm=piece.rotate(ang,center=(PX,PY),resample=Image.BICUBIC,fillcolor=(0,0,0,0))
    comp=Image.alpha_composite(base_img,rot_arm)
    c=np.asarray(comp).astype(np.int16)
    hole=(A0>16)&(c[...,3]<=16)
    newred=(c[...,0]>100)&((c[...,0]-c[...,2])>55)&(c[...,1]<100)&(c[...,3]>16)
    lost_red=red&~newred
    lt=lost_red.copy(); lt[:,130:]=False
    ls=lost_red.copy(); ls[:,:130]=False
    res.append((ang,int(hole.sum()),int(lt.sum()),int(ls.sum())))
    bg=Image.new("RGBA",cell.shape[1::-1] and (W,H),(26,26,34,255)); bg.alpha_composite(comp)
    bg.convert("RGB").resize((W*3,H*3),Image.NEAREST).save(rf"{OUT}\sw_{ang}.png")
print(f"{'角度':>5} {'露底':>6} {'盖披肩尾(合法)':>14} {'盖绶带(非法)':>12}")
for ang,h,lt,ls in res: print(f"{ang:>5} {h:>6} {lt:>14} {ls:>12}")

