from PIL import Image
import numpy as np
def st(p,box):
    a=np.array(Image.open(p).convert("RGB")).astype(np.float32)[box[1]:box[3],box[0]:box[2]]
    L=0.299*a[:,:,0]+0.587*a[:,:,1]+0.114*a[:,:,2]
    mx=a.max(2); mn=a.min(2); S=np.where(mx>0,(mx-mn)/np.maximum(mx,1),0)
    return L.mean(), S.mean()
sleeve=(1008,415,1075,470); face=(965,375,1010,415); dress=(985,470,1055,560)
print("对比：off(T) / NPR旧(N) / NPR加薄纱权重(W)")
for lab,box in [("薄纱袖",sleeve),("脸",face),("白裙",dress)]:
    for pos in ["0_front","1_side","2_back"]:
        lo,so=st(rf"D:\Evil Luce\import\T_{pos}.jpg",box)
        ln,sn=st(rf"D:\Evil Luce\import\N_{pos}.jpg",box)
        lw,sw=st(rf"D:\Evil Luce\import\W_{pos}.jpg",box)
        print(f"{lab:4s}{pos:8s} off L{lo:6.1f} S{so:.3f} | 旧NPR ΔL{ln-lo:+5.1f} ΔS{sn-so:+.3f} | 新NPR ΔL{lw-lo:+5.1f} ΔS{sw-so:+.3f}")
