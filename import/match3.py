from PIL import Image
import numpy as np
Image.MAX_IMAGE_PIXELS=None
T=r"D:\Evil Luce\x64\Release\textures"
cell=np.asarray(Image.open(rf"{T}\sdf_char_final.png").convert("RGBA")).astype(np.uint8)[480:960,:320,:]
m0=cell[:,:,3]>127
ys0,xs0=np.where(m0); b0=(xs0.min(),ys0.min(),xs0.max(),ys0.max())
h0=b0[3]-b0[1]; w0=b0[2]-b0[0]
print("cell bbox",b0,"w,h",w0,h0)
im=Image.open(rf"{T}\sdf_char.png"); W,H=im.size; cw,ch=W//2,H//2
for gy in range(2):
    for gx in range(2):
        sub=im.crop((gx*cw,gy*ch,gx*cw+cw,gy*ch+ch)).convert("RGBA")
        a=np.asarray(sub)[:,:,3]>127
        ys,xs=np.where(a)
        if len(xs)==0: continue
        bw,bh=xs.max()-xs.min()+1, ys.max()-ys.min()+1
        crop=sub.crop((xs.min(),ys.min(),xs.max()+1,ys.max()+1))
        s=h0/bh
        rz=crop.resize((max(1,int(round(bw*s))),h0),Image.LANCZOS)
        m=np.asarray(rz)[:,:,3]>127
        # 对齐左上、按 bbox 左上对 bbox 左上
        canvas=np.zeros((480,320),bool)
        ox=b0[0]; oy=b0[1]
        w_=min(m.shape[1],320-ox); h_=min(m.shape[0],480-oy)
        canvas[oy:oy+h_, ox:ox+w_]=m[:h_,:w_]
        iou=(canvas&m0).sum()/max(1,(canvas|m0).sum())
        print("cell(%d,%d) bbox %dx%d aspect %.2f  -> IoU %.4f"%(gx,gy,bw,bh,bw/bh,iou))
print("cell aspect %.2f"%(w0/h0))
