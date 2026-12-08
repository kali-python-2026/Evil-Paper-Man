"""SA0（高光乘 ramp）vs SA1（高光加法层）同机位对比：数值 + 三联拼图。"""
from PIL import Image, ImageDraw
import numpy as np

BOX = (920, 320, 1140, 690)


def load(p):
    return np.array(Image.open(p).convert("RGB")).astype(np.float32) / 255.0


def lum(x):
    return 0.2126 * x[..., 0] + 0.7152 * x[..., 1] + 0.0722 * x[..., 2]


ref = load(r"D:\Evil Luce\import\SA0_0_front_off.png")
sat = ref.max(axis=2) - ref.min(axis=2)
mask = np.zeros(sat.shape, bool)
x0, y0, x1, y1 = BOX
mask[y0:y1, x0:x1] = (sat[y0:y1, x0:x1] > 0.06) | (lum(ref)[y0:y1, x0:x1] > 0.72)

print(f"角色掩码 {mask.sum()} px")
print(f"{'光位':<8}{'ΔL均值':>8}{'>+3':>7}{'>+8':>7}{'>+16':>7}{'过曝前':>8}{'过曝后':>8}{'变暗px':>8}")
for t in ("0_front", "1_side", "2_back"):
    a = load(rf"D:\Evil Luce\import\SA0_{t}_on.png")
    b = load(rf"D:\Evil Luce\import\SA1_{t}_on.png")
    d = (lum(b) - lum(a))[mask] * 255.0
    ob = (a.max(axis=2)[mask] > 0.97).mean()
    oa = (b.max(axis=2)[mask] > 0.97).mean()
    print(f"{t:<8}{d.mean():>8.2f}{(d > 3).mean():>7.1%}{(d > 8).mean():>7.1%}"
          f"{(d > 16).mean():>7.1%}{ob:>8.2%}{oa:>8.2%}{(d < -2).mean():>8.1%}")

# 三联：SA0 | SA1 | 差异放大
rows = []
for t in ("0_front", "1_side", "2_back"):
    a = Image.open(rf"D:\Evil Luce\import\SA0_{t}_on.png").crop(BOX)
    b = Image.open(rf"D:\Evil Luce\import\SA1_{t}_on.png").crop(BOX)
    la, lb = np.array(a).astype(np.float32), np.array(b).astype(np.float32)
    diff = np.clip((lb - la) * 4 + 0.5, 0, 255).astype(np.uint8)
    d = Image.fromarray(diff)
    row = Image.new("RGB", (a.width * 3 + 12, a.height), (255, 255, 255))
    row.paste(a, (0, 0)); row.paste(b, (a.width + 6, 0)); row.paste(d, (2 * (a.width + 6), 0))
    rows.append(row)

w = rows[0].width
h = sum(r.height for r in rows) + 16
out = Image.new("RGB", (w, h), (255, 255, 255))
y = 0
for r in rows:
    out.paste(r, (0, y)); y += r.height + 8
out.resize((int(w * 1.3), int(h * 1.3))).save(r"D:\Evil Luce\import\SA_tri.jpg", quality=93)
print("拼图", out.size)
