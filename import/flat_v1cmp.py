from PIL import Image
import numpy as np

def lum(p):
    x = np.array(Image.open(p).convert("RGB")).astype(np.float32) / 255.0
    return 0.2126 * x[..., 0] + 0.7152 * x[..., 1] + 0.0722 * x[..., 2]

ref = np.array(Image.open(r"D:\Evil Luce\import\MG_0_front_off.png").convert("RGB")).astype(np.float32) / 255.0
sat = ref.max(axis=2) - ref.min(axis=2)
mask = np.zeros(sat.shape, bool)
mask[335:665, 930:1110] = (sat[335:665, 930:1110] > 0.06) | (lum(r"D:\Evil Luce\import\MG_0_front_off.png")[335:665, 930:1110] > 0.72)

print("v1（均值未对齐，等比提亮版）")
for p in ("FL_0_front_off", "FL_0_front_on"):
    L = lum(rf"D:\Evil Luce\import\{p}.png")[mask]
    print(f"  {p:<16} L均值 {L.mean():.3f}  过曝(>0.97) {(L>0.97).mean():.1%}")

# 脸区放大三联
box = (955, 360, 1030, 435)
ims = [Image.open(p).crop(box) for p in (
    r"D:\Evil Luce\import\MG_0_front_off.png",
    r"D:\Evil Luce\import\FL2_0_front_off.png",
    r"D:\Evil Luce\import\FL2_0_front_on.png")]
w, h = ims[0].size
out = Image.new("RGB", (w * 3 + 10, h), (255, 255, 255))
for i, im in enumerate(ims):
    out.paste(im, (i * (w + 5), 0))
out.resize((out.width * 5, out.height * 5), Image.LANCZOS).save(r"D:\Evil Luce\import\FL2_face.jpg", quality=95)
print(out.size)
