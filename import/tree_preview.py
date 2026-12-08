import struct
import numpy as np
from PIL import Image, ImageDraw

VSTRIDE = 44

def load(path):
    with open(path, "rb") as f:
        data = f.read()
    magic, ver, vc, ic, vstr, istr, vfmt, resv = struct.unpack_from("<8I", data, 0)
    assert magic == 0x4253484D and vstr == VSTRIDE, (hex(magic), vstr)
    verts = np.frombuffer(data, dtype=np.float32, count=vc * 11, offset=32).reshape(vc, 11)
    idx = np.frombuffer(data, dtype=np.uint32, count=ic, offset=32 + vc * VSTRIDE).reshape(-1, 3)
    return verts[:, 0:3].astype(np.float64), verts[:, 3:6].astype(np.float64), idx

def project(p, yaw, elev):
    cy, sy = np.cos(yaw), np.sin(yaw)
    x = p[:, 0] * cy - p[:, 2] * sy
    z = p[:, 0] * sy + p[:, 2] * cy
    ce, se = np.cos(elev), np.sin(elev)
    syy = p[:, 1] * ce - z * se
    depth = p[:, 1] * se + z * ce
    return x, syy, depth

def render(parts, size=420, yaw=0.6, elev=0.30, bg=(18, 20, 26)):
    """parts: [(pos, nrm, idx, base_color, kind)] kind: 'trunk' / 'leaf'"""
    img = Image.new("RGB", (size, size), bg)
    dr = ImageDraw.Draw(img)
    light = np.array([0.42, 0.82, 0.38]); light /= np.linalg.norm(light)

    allp = np.vstack([p[0] for p in parts])
    mx = max(np.abs(allp[:, 0]).max(), np.abs(allp[:, 2]).max(), allp[:, 1].max()) * 1.05
    tris = []
    for pos, nrm, idx, base, kind in parts:
        x, y, depth = project(pos, yaw, elev)
        sx = (x / mx) * (size * 0.42) + size / 2
        syp = -(y / mx) * (size * 0.42) + size * 0.86
        for t in range(len(idx)):
            a, b, c = idx[t]
            tris.append((a, b, c,
                         (depth[a] + depth[b] + depth[c]) / 3.0,
                         nrm[a], base, kind, sx, syp))
    tris.sort(key=lambda q: -q[3])

    for a, b, c, dz, n, base, kind, sx, syp in tris:
        s = max(0.0, float(np.dot(n, light)))
        if kind == "trunk":     # vr=1 木头：暗暖褐 / 亮黄
            col = base * np.array([1.08, 1.00, 0.86]) if s > 0.33 else base * np.array([0.46, 0.38, 0.34])
        else:                   # vr=4 树叶：暗冷青 / 亮黄绿
            col = base * np.array([0.98, 1.00, 0.78]) if s > 0.49 else base * np.array([0.34, 0.46, 0.58])
        col = tuple(int(min(255, v * 255)) for v in col)
        poly = [(float(sx[a]), float(syp[a])), (float(sx[b]), float(syp[b])), (float(sx[c]), float(syp[c]))]
        dr.polygon(poly, fill=col, outline=(12, 12, 14))
    # 地面：y=0 一条参考横线
    gy = size * 0.86
    dr.line([(0, gy), (size, gy)], fill=(40, 70, 40), width=2)
    return img

TRUNK = np.array([0.42, 0.32, 0.25])
LEAF = np.array([0.40, 0.62, 0.30])

tiles = []
stats = []
for name, base, kind in [
    ("tree0_trunk", TRUNK, "trunk"), ("tree0_leaf", LEAF, "leaf"),
    ("tree1_trunk", TRUNK * 0.92, "trunk"), ("tree1_leaf", LEAF * 0.90 + np.array([0.02, 0.0, 0.03]), "leaf"),
]:
    p, n, i = load(rf"D:\Evil Luce\x64\Release\meshes\{name}.Model")
    stats.append((name, len(i), p[:, 1].max(), p[:, 0].min(), p[:, 0].max(), p[:, 2].min(), p[:, 2].max()))

# 每个 seed 一张：干 + 叶 合成，两个视角
out = Image.new("RGB", (420 * 4 + 30, 420), (0, 0, 0))
for k, seed in enumerate(["tree0", "tree1"]):
    tp, tn, ti = load(rf"D:\Evil Luce\x64\Release\meshes\{seed}_trunk.Model")
    lp, ln, li = load(rf"D:\Evil Luce\x64\Release\meshes\{seed}_leaf.Model")
    tb = TRUNK if seed == "tree0" else TRUNK * 0.92
    lb = LEAF if seed == "tree0" else LEAF * 0.90 + np.array([0.02, 0.0, 0.03])
    for v, yaw in enumerate([0.6, 2.3]):
        im = render([(tp, tn, ti, tb, "trunk"), (lp, ln, li, lb, "leaf")], yaw=yaw)
        out.paste(im, ((k * 2 + v) * 430, 0))

out.save(r"D:\Evil Luce\import\tree_preview.png")
for s in stats:
    print("%-13s tris=%4d  topY=%.3f  x[%.3f,%.3f] z[%.3f,%.3f]" % s)
print("saved")
