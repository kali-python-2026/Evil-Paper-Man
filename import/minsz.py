from PIL import Image
import glob,os
f="D:/Evil Luce/OutPut/resources/Animation/1.png"
im=Image.open(f); print("size",im.size,"mode",im.mode,"bytes",os.path.getsize(f))
