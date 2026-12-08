# -*- coding: utf-8 -*-
"""露切分件：软边重出（并可指定输出分辨率）

流程：
  1. 读三张定稿（640x480 画布、内容只在左 320）→ 裁到 320x480
  2. RGB 先向外做最近邻色扩张（bleed），避免半透明边缘和黑色相混出暗边
  3. 掩码 SS 倍最近邻放大 → 高斯软化 → 回缩到目标分辨率 → 得到亚像素 alpha
  4. 拼图集 + 写 json（atlas / rect / pivot 按目标分辨率缩放）

用法：python pd_soft.py [cellW]      # cellW 默认 320，即只做软边、不改分辨率
"""
import sys, json
import numpy as np
from PIL import Image, ImageFilter
from collections import deque

T = r"D:\Evil Luce\x64\Release\textures"
CELL_W = int(sys.argv[1]) if len(sys.argv) > 1 else 320
CELL_H = CELL_W * 3 // 2          # 320x480 的比例，1.5
SS = 4                            # 超采样倍数（掩码在 SS 倍上做软化）
SIGMA = 1.0                       # 软化半径（SS 像素）；1.0 ≈ 0.25 cell px

parts = {}
for n in ("body", "arm", "sash"):
    a = np.asarray(Image.open(rf"{T}\paperdoll_{n}.png").convert("RGBA")).astype(np.uint8)
    parts[n] = a[:, :320, :]                      # 裁掉右侧空画布
H, W = parts["body"].shape[:2]
assert (W, H) == (320, 480), (W, H)


def bleed(rgb, alpha):
    """把透明区的 RGB 用最近的不透明像素填上（BFS），避免双线性采样出黑边。"""
    out = rgb.copy()
    known = alpha > 8
    dist = np.where(known, 0, -1)
    q = deque()
    ys, xs = np.where(known)
    for y, x in zip(ys, xs):
        q.append((y, x))
    while q:
        nxt = deque()
        while q:
            y, x = q.popleft()
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                ny, nx = y + dy, x + dx
                if 0 <= ny < H and 0 <= nx < W and dist[ny, nx] == -1:
                    dist[ny, nx] = 0
                    out[ny, nx] = out[y, x]
                    nxt.append((ny, nx))
        q = nxt
    return out


def soft_alpha(mask):
    """mask(bool) → 目标分辨率下带亚像素边缘的 alpha(0..1)"""
    m = (mask.astype(np.uint8) * 255)
    big = np.asarray(Image.fromarray(m, "L").resize((W * SS, H * SS), Image.NEAREST))
    big = np.asarray(Image.fromarray(big, "L").filter(ImageFilter.GaussianBlur(SIGMA))).astype(np.float32) / 255.0
    im = Image.fromarray((big * 255).astype(np.uint8), "L").resize((CELL_W, CELL_H), Image.BOX)
    return np.asarray(im).astype(np.float32) / 255.0


out = {}
for n, a in parts.items():
    rgb = a[..., :3]
    al = a[..., 3]
    rgb_b = bleed(rgb, al)
    aa = soft_alpha(al > 127)
    big = Image.fromarray(rgb_b, "RGB").resize((CELL_W, CELL_H), Image.NEAREST)
    arr = np.dstack([np.asarray(big), (np.clip(aa, 0, 1) * 255).astype(np.uint8)])
    out[n] = arr.astype(np.uint8)
    mid = int(((arr[..., 3] > 0) & (arr[..., 3] < 255)).sum())
    print("%-5s %dx%d  不透明 %d  半透明(软边) %d" % (n, CELL_W, CELL_H,
          int((arr[..., 3] == 255).sum()), mid))

for n in ("body", "arm", "sash"):
    Image.fromarray(out[n], "RGBA").save(rf"{T}\paperdoll_{n}.png")

AW, AH = CELL_W * 2, CELL_H * 2
atlas = Image.new("RGBA", (AW, AH), (0, 0, 0, 0))
atlas.paste(Image.fromarray(out["body"], "RGBA"), (0, 0))
atlas.paste(Image.fromarray(out["arm"], "RGBA"), (CELL_W, 0))
atlas.paste(Image.fromarray(out["sash"], "RGBA"), (0, CELL_H))
atlas.save(rf"{T}\paperdoll_atlas.png")
print("atlas %dx%d" % (AW, AH))

js = json.load(open(rf"{T}\paperdoll_parts.json", encoding="utf-8"))
sc = CELL_W / 320.0
js["atlas"] = [AW, AH]
js["canvas"] = [CELL_W, CELL_H]
js["note"] = "rect/pivot 单位是 cell 像素；引擎按 json 的 atlas 尺寸归一化，改分辨率只需改这里"
# 规范值固定在 320 空间，再整体乘 sc —— 不能拿现有 json 里的值乘，否则 320/640 反复跑会叠乘
CANON = {"body": ([0, 0, 320, 480], [160.0, 240.0]),
         "arm":  ([320, 0, 320, 480], [132.3, 124.0]),
         "sash": ([0, 480, 320, 480], [160.0, 240.0])}
for p in js["parts"]:
    (r, v) = CANON[p["name"]]
    p["rect"] = [int(round(r[0] * sc)), int(round(r[1] * sc)), int(round(r[2] * sc)), int(round(r[3] * sc))]
    p["pivot"] = [round(v[0] * sc, 1), round(v[1] * sc, 1)]
js["scale"] = "cell %dx%d = 1.70 m，1 cell px = %.2f mm" % (CELL_W, CELL_H, 1700.0 / CELL_H)
open(rf"{T}\paperdoll_parts.json", "w", encoding="utf-8").write(json.dumps(js, ensure_ascii=False, indent=2))
print("json ok: atlas", js["atlas"], "rect0", js["parts"][0]["rect"], "piv1", js["parts"][1]["pivot"])
