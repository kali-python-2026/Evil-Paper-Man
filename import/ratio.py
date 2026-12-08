from PIL import Image
import numpy as np
im=np.array(Image.open(r"D:\Evil Luce\import\menu_fix.jpg").convert("RGB")).astype(np.float32)
def s(box,tag):
    a=im[box[1]:box[3],box[0]:box[2]].reshape(-1,3)
    L=a.mean(1)
    print(f"{tag:12s} RGB {a.mean(0).round(1)} L mean {L.mean():6.1f} p5-p95 {np.percentile(L,5):.0f}-{np.percentile(L,95):.0f}")
    return L.mean()
ch1=s((1040,760,1060,790),"右角色大腿")
ch2=s((1030,360,1060,400),"右角色脸")
bg1=s((1180,880,1240,930),"草地上")
bg2=s((660,760,720,800),"草地上2")
bg3=s((700,430,760,470),"远处地面")
bg4=s((1150,330,1210,370),"远景树")
print()
print("角色/背景 = ", round((ch1+ch2)/2/ ((bg1+bg2+bg3+bg4)/4), 2))
