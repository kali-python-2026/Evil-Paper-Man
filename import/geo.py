from PIL import Image
import numpy as np
T=r"D:\Evil Luce\x64\Release\textures"
for n in ["paperdoll_body","paperdoll_arm","paperdoll_sash"]:
    a=np.asarray(Image.open(rf"{T}\{n}.png").convert("RGBA"))
    al=a[:,:,3]; ys,xs=np.where(al>16)
    print("%-16s %dx%d  bbox x[%d,%d] y[%d,%d]  n=%d"%(n,a.shape[1],a.shape[0],xs.min(),xs.max(),ys.min(),ys.max(),len(xs)))
at=np.asarray(Image.open(rf"{T}\paperdoll_atlas.png").convert("RGBA"))
print("atlas",at.shape)
for name,r in [("body",(0,0,320,480)),("arm",(320,0,320,480)),("sash",(0,480,320,480))]:
    x,y,w,h=r; sub=at[y:y+h,x:x+w,3]
    print("  atlas %-5s n=%d"%(name,int((sub>16).sum())))
# 整图 640x480 里，右半 320..640 有没有内容
for n in ["paperdoll_body","paperdoll_arm","paperdoll_sash"]:
    a=np.asarray(Image.open(rf"{T}\{n}.png").convert("RGBA"))[:,:,3]
    print("%-16s 左半 n=%d 右半 n=%d"%(n,int((a[:,:320]>16).sum()),int((a[:,320:]>16).sum())))
