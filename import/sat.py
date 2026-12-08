from PIL import Image
import numpy as np
def hsv(im,box,tag):
    a=np.array(im.crop(box)).astype(np.float32)/255.0
    mx=a.max(2); mn=a.min(2); s=np.where(mx>1e-4,(mx-mn)/np.maximum(mx,1e-4),0)
    L=(0.2126*a[...,0]+0.7152*a[...,1]+0.0722*a[...,2])*255
    print(f"{tag:14s} L {L.mean():6.1f}  S {s.mean():.2f}")
    return L.mean(),s.mean()
im=Image.open(r"D:\Evil Luce\import\menu_fix.jpg").convert("RGB")
print("=== Luce（角色完全绕开曝光/ACES/雾）===")
c=[hsv(im,(1040,760,1058,788),"角色大腿"),hsv(im,(1032,362,1056,396),"角色脸"),hsv(im,(1090,300,1150,420),"角色裙"),hsv(im,(545,320,640,430),"左角色裙子")]
b=[hsv(im,(1180,880,1240,930),"草地近"),hsv(im,(600,860,700,920),"草地近2"),hsv(im,(300,560,420,610),"草地中"),hsv(im,(760,470,860,500),"草地中2")]
print(f"角色 L {np.mean([x[0] for x in c]):.0f} / 背景 L {np.mean([x[0] for x in b]):.0f} = {np.mean([x[0] for x in c])/np.mean([x[0] for x in b]):.2f}")
print(f"角色 S {np.mean([x[1] for x in c]):.2f} / 背景 S {np.mean([x[1] for x in b]):.2f}")
