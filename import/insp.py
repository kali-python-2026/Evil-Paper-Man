from PIL import Image
import numpy as np, os
files=["sdf_char.png","sdf_char_final.png","sdf_char_final_hand.png","view90.png","view45.png","view2_cell.png",
       "paperdoll_body.png","paperdoll_arm.png","paperdoll_sash.png","paperdoll_atlas.png","design_src.png"]
for f in files:
    p=os.path.join(r"D:\Evil Luce\import",f)
    if not os.path.exists(p): print(f,"MISSING"); continue
    im=Image.open(p); a=np.asarray(im.convert("RGBA"))
    al=a[:,:,3]
    soft=((al>0)&(al<255)).sum()
    print("%-26s %5dx%-5d %s  alpha: 0=%d 255=%d mid=%d" % (f,im.width,im.height,im.mode,(al==0).sum(),(al==255).sum(),soft))
