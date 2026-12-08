import numpy as np
from PIL import Image
for name in ("fv0_0.jpg","dw_n80.jpg"):
    im=np.asarray(Image.open("D:/Evil Luce/import/"+name).convert("RGB")).astype(np.int16)
    r,g,b=im[:,:,0],im[:,:,1],im[:,:,2]
    sky=(b>r+20)&(b>140)
    grass=(g>r-5)&(g>80)
    body=(~sky)&(~grass)
    win=body[:,820:1130].sum(1)
    rows=np.nonzero(win>15)[0]
    rows=rows[(rows>250)&(rows<1060)]
    print(name,"角色行",rows.min(),rows.max(),"高",rows.max()-rows.min(),
          "| 480 缩放",round((rows.max()-rows.min())/480,2))
    cols=body[rows.min():rows.max()].sum(0)
    cs=np.nonzero(cols>8)[0]
    print("   列",cs.min(),cs.max(),"宽",cs.max()-cs.min(),"| 320 缩放",round((cs.max()-cs.min())/320,2))
