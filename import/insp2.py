from PIL import Image
import numpy as np, os, glob
dirs=[r"D:\Evil Luce\x64\Release\textures", r"D:\Evil Luce\import"]
for d in dirs:
    print("==",d)
    for p in sorted(glob.glob(os.path.join(d,"*.png"))):
        im=Image.open(p)
        if im.width*im.height>40000000: 
            print("%-30s %5dx%-5d (大图跳过统计)"%(os.path.basename(p),im.width,im.height)); continue
        a=np.asarray(im.convert("RGBA")); al=a[:,:,3]
        print("%-30s %5dx%-5d %-4s alpha mid=%d"%(os.path.basename(p),im.width,im.height,im.mode,((al>0)&(al<255)).sum()))
