from PIL import Image
import numpy as np
box=(930,335,1110,665)
def load(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)[box[1]:box[3], box[0]:box[2]]
def split(a):
    R,G,B=a[:,:,0],a[:,:,1],a[:,:,2]
    grass=(G>R+12)&(G>B+20)
    sky=(B>R+18)&(B>150)
    body=~(grass|sky)
    L=0.299*R+0.587*G+0.114*B
    return body,L,R,G,B
print(f"{'光位':8s}{'档':6s}{'暗部L':>7s}{'暗部S':>7s}{'整体L':>7s}{'高光L':>7s}")
for pos,lab in [("0_front","正面"),("1_side","侧光"),("2_back","逆光")]:
    for pre,mode in [("T","off"),("N","NPR")]:
        a=load(rf"D:\Evil Luce\import\{pre}_{pos}.jpg"); body,L,R,G,B=split(a)
        Lb=L[body]; 
        idx=np.argsort(Lb)
        dark=idx[:max(1,int(len(idx)*0.30))]; hi=idx[int(len(idx)*0.85):]
        mx=np.maximum.reduce([R[body],G[body],B[body]]); mn=np.minimum.reduce([R[body],G[body],B[body]])
        S=np.where(mx>0,(mx-mn)/np.maximum(mx,1),0)
        print(f"{lab:8s}{mode:6s}{Lb[dark].mean():7.1f}{S[dark].mean():7.3f}{Lb.mean():7.1f}{Lb[hi].mean():7.1f}")
