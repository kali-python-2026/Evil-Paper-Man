from PIL import Image
import numpy as np
def st(p,box):
    a=np.array(Image.open(p).convert("RGB")).astype(np.float32)[box[1]:box[3],box[0]:box[2]]
    L=0.299*a[:,:,0]+0.587*a[:,:,1]+0.114*a[:,:,2]
    mx=a.max(2); mn=a.min(2); S=np.where(mx>0,(mx-mn)/np.maximum(mx,1),0)
    return L.mean(), S.mean()
sleeve=(1008,415,1075,470); dress=(985,470,1055,560); face=(965,375,1010,415)
print("off / 旧NPR / +薄纱跳floor(W) / +薄纱收轮廓光(X)")
for lab,box in [("薄纱袖",sleeve),("白裙",dress),("脸",face)]:
    for pos in ["0_front","1_side","2_back"]:
        lo,so=st(rf"D:\Evil Luce\import\T_{pos}.jpg",box)
        r=[]
        for pre in ("N","W","X"):
            l,s=st(rf"D:\Evil Luce\import\{pre}_{pos}.jpg",box); r.append(f"ΔL{l-lo:+5.1f} ΔS{s-so:+.3f}")
        print(f"{lab:4s}{pos:8s} off L{lo:6.1f} S{so:.3f} | " + " | ".join(r))
