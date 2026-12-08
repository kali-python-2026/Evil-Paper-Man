from PIL import Image
import numpy as np
at=np.asarray(Image.open(r"D:\Evil Luce\x64\Release\textures\paperdoll_atlas.png").convert("RGBA")).astype(float)
def cellmean(cx,cy):
    c=at[cy*480:(cy+1)*480, cx*320:(cx+1)*320]
    a=c[:,:,3:4]/255.0
    rgb=(c[:,:,:3]*a).sum((0,1))/max(a.sum(),1e-6)
    return rgb, a.mean()
print("body cell mean rgb", cellmean(0,0))
print("arm  cell mean rgb", cellmean(1,0))
A=np.asarray(Image.open(r"D:\Evil Luce\import\A0.png").convert("RGB")).astype(int)
B=np.asarray(Image.open(r"D:\Evil Luce\import\T_armbody.png").convert("RGB")).astype(int)
for (x,y) in [(800,470),(820,500),(790,430),(810,560)]:
    print((x,y), "A0",tuple(A[y,x]), "T",tuple(B[y,x]))
