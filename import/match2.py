from PIL import Image
import numpy as np, time
Image.MAX_IMAGE_PIXELS=None
T=r"D:\Evil Luce\x64\Release\textures"
cell=np.asarray(Image.open(rf"{T}\sdf_char_final.png").convert("RGBA")).astype(int)[480:960,:320,:]
m0=cell[:,:,3]>127
for f in ["sdf_char_views.png","sdf_char.png"]:
    im=Image.open(rf"{T}\{f}"); W,H=im.size; cw,ch=W//2,H//2
    print(f,W,H,"cell",cw,ch)
    best=None
    for gy in range(2):
        for gx in range(2):
            sub=im.crop((gx*cw,gy*ch,gx*cw+cw,gy*ch+ch)).convert("RGBA").resize((320,480),Image.LANCZOS)
            a=np.asarray(sub).astype(int)
            m=a[:,:,3]>127
            iou=(m&m0).sum()/max(1,(m|m0).sum())
            rgbd=np.abs(a[:,:,:3]-cell[:,:,:3]).mean()
            print("  cell(%d,%d) IoU %.4f  RGB mean diff %.1f  alpha px %d"%(gx,gy,iou,rgbd,m.sum()))
