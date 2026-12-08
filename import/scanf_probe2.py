import os
from PIL import Image
OUT = r"D:\Evil Luce\import"
def bbox(path, pred, x0=0, x1=1380, y0=70, y1=900):
    im = Image.open(os.path.join(OUT, path)).convert("RGB")
    px = im.load(); xs=[]; ys=[]
    for y in range(y0, y1):
        for x in range(x0, min(x1, im.width)):
            r,g,b = px[x,y]
            if pred(r,g,b): xs.append(x); ys.append(y)
    return (min(xs),min(ys),max(xs),max(ys)) if xs else None
A = bbox("align4_before.png", lambda r,g,b: 100<r<175 and 30<g<80 and 30<b<85, 0, 1380, 300, 600)
B = bbox("align4_after2.png", lambda r,g,b: r>200 and g<120 and b<120, 0, 1380, 300, 600)
print("zoom16 画前:", A); print("zoom16 画后:", B)
if A and B: print("差:", [B[i]-A[i] for i in range(4)])
