from PIL import Image
import os, time

src = r"D:\Evil Luce\OutPut\resources\Animation"
dst = r"D:\Evil Luce\import\anim_jpg"
os.makedirs(dst, exist_ok=True)

t0 = time.perf_counter()
total = 0
for i in range(1, 83):
    p = os.path.join(src, f"{i}.png")
    im = Image.open(p).convert("RGB")
    q = os.path.join(dst, f"{i}.jpg")
    im.save(q, quality=90, subsampling=0)
    total += os.path.getsize(q)
t1 = time.perf_counter()
print("jpg total MB %.1f, convert %.1f s" % (total / 1048576, t1 - t0))
