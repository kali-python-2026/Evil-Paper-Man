"""ramp 图集度量：RP1(ramp 行0~3) vs RP0(解析式) 应当≈0；RP2(分区色相) vs RP0 看色相改动幅度。
用法: python ramp_metric.py
"""
import numpy as np
from PIL import Image

BOX = (930, 335, 1110, 665)          # 角色框
FACE = (965, 375, 1010, 415)
SKIRT = (985, 470, 1055, 560)        # 白裙
RED = (960, 520, 1000, 600)          # 红摆
VEIL = (1008, 415, 1075, 470)        # 薄纱袖
TAGS = ["0_front", "1_side", "2_back", "3_reset"]


def load(p):
    return np.asarray(Image.open(p).convert("RGB")).astype(np.float32)


def L(a):
    return 0.2126 * a[..., 0] + 0.7152 * a[..., 1] + 0.0722 * a[..., 2]


def charmask(a):
    mx = a.max(2); mn = a.min(2)
    sat = (mx - mn) / np.maximum(mx, 1)
    return (sat > 0.06) | (L(a) > 0.72 * 255)


rows = []
for tag in TAGS:
    h = load(rf"D:\Evil Luce\import\RPH_{tag}.png")
    b = load(rf"D:\Evil Luce\import\RP0_{tag}.png")
    r1 = load(rf"D:\Evil Luce\import\RP1_{tag}.png")
    r2 = load(rf"D:\Evil Luce\import\RP2_{tag}.png")

    x0, y0, x1, y1 = BOX
    m = charmask(b[y0:y1, x0:x1])
    sub = lambda im: im[y0:y1, x0:x1]

    def cmp(ref, cur, name, mask=m):
        d = np.abs(cur - ref)
        dL = (L(cur) - L(ref))[mask]
        dE = d.mean(2)[mask]
        over = ((cur.max(2) >= 254) & mask).mean() * 100
        return (f"{name:>10}  ΔL {dL.mean():+5.2f}  |Δ| {dE.mean():5.2f}  "
                f"ΔE>8 {100*(dE>8).mean():4.1f}%  ΔE>20 {100*(dE>20).mean():4.1f}%  过曝 {over:4.2f}%")

    print(f"--- {tag}  角色 {m.sum()} px  L {L(b[y0:y1,x0:x1])[m].mean():.1f} ---")
    print(cmp(sub(b), sub(h), "硬→解析"))
    print(cmp(sub(b), sub(r1), "解析→R1"))
    print(cmp(sub(b), sub(r2), "解析→R2"))

    for nm, bx in [("脸", FACE), ("白裙", SKIRT), ("红摆", RED), ("薄纱", VEIL)]:
        fx0, fy0, fx1, fy1 = bx
        sl = np.s_[fy0:fy1, fx0:fx1]
        print(f"    {nm}: L 解析 {L(b[sl]).mean():6.1f}  R1 {L(r1[sl]).mean():6.1f}  R2 {L(r2[sl]).mean():6.1f}"
              f"   | R2色偏 {(r2[sl].mean((0,1))-b[sl].mean((0,1))).round(1)}")

# 三联拼图：解析 | R1 | R2（正面/侧光/逆光）
x0, y0, x1, y1 = (900, 310, 1140, 700)
cols = []
for tag in ["0_front", "1_side", "2_back"]:
    row = []
    for pre in ["RP0", "RP1", "RP2"]:
        im = Image.open(rf"D:\Evil Luce\import\{pre}_{tag}.png").convert("RGB").crop((x0, y0, x1, y1))
        row.append(im.resize((im.width * 2, im.height * 2), Image.NEAREST))
    cols.append(row)
w = sum(c.width for c in cols[0]); h = sum(r[0].height for r in cols)
out = Image.new("RGB", (w, h))
yy = 0
for row in cols:
    xx = 0
    for c in row:
        out.paste(c, (xx, yy)); xx += c.width
    yy += row[0].height
out.save(r"D:\Evil Luce\import\RP_tri.jpg", quality=94)
print("拼图 -> RP_tri.jpg", out.size)
