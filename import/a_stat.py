from PIL import Image
import numpy as np
for n in ["paperdoll_body","paperdoll_arm","paperdoll_sash"]:
    p=r"D:\Evil Luce\x64\Release\textures\%s.png"%n
    a=np.asarray(Image.open(p).convert("RGBA")).astype(int)
    al=a[:,:,3]
    print(n, "alpha>250:",int((al>250).sum()), " 0<alpha<=250:",int(((al>0)&(al<=250)).sum()), " ==0:",int((al==0).sum()),
          " 中间 alpha 均值:", round(float(al[(al>0)&(al<=250)].mean()) if ((al>0)&(al<=250)).sum() else 0,1))
    idx=np.where((al>0)&(al<=60))
    if len(idx[0]): print("   低alpha样例 rgb:", [tuple(a[y,x,:3]) for y,x in list(zip(*idx))[:4]])
