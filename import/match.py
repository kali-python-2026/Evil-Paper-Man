from PIL import Image
import numpy as np
T=r"D:\Evil Luce\x64\Release\textures"
cell=np.asarray(Image.open(rf"{T}\sdf_char_final.png").convert("RGBA")).astype(int)[480:960,:320,:]
hi=Image.open(rf"{T}\sdf_char_1view_backup.png").convert("RGBA")
print("hi",hi.size)
small=np.asarray(hi.reduce(16)).astype(int)
print("reduced",small.shape)
d=np.abs(small-cell)
print("max",d.max(),"mean",d.mean().round(2),"px>8",int((d.max(axis=2)>8).sum()))
