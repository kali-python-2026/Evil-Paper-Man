from PIL import Image
import numpy as np
def L(a): return 0.299*a[:,:,0]+0.587*a[:,:,1]+0.114*a[:,:,2]
def load(p): return np.array(Image.open(p).convert("RGB")).astype(np.float32)
box=(930,335,1110,665)
def bodyL(a):
    s=a[box[1]:box[3], box[0]:box[2]]
    R,G,B=s[:,:,0],s[:,:,1],s[:,:,2]
    m=~(((G>R+12)&(G>B+20))|((B>R+18)&(B>150)))
    return L(s)[m].mean()
regions={"天空":(250,80,850,260),"远树带":(300,380,850,450),"中景草":(150,520,420,620),"近景草":(700,820,1100,980)}
for pos,lab in [("0_front","正面"),("1_side","侧光"),("2_back","逆光")]:
    for pre,mode in [("T","off"),("N","NPR")]:
        a=load(rf"D:\Evil Luce\import\{pre}_{pos}.jpg"); cl=bodyL(a)
        row=f"{lab:4s}{mode:4s} 角色L {cl:6.1f} |"
        for rn,(x0,y0,x1,y1) in regions.items():
            bl=L(a[y0:y1,x0:x1]).mean(); row+=f" {rn} {bl:5.1f}→{cl/bl:4.2f}"
        print(row)
