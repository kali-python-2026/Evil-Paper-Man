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
    # 绕 Y 转 yaw，然后抬 elev 的斜视角，正交投影到屏幕
    cy, sy = np.cos(yaw), np.sin(yaw)
    x = p[:, 0] * cy - p[:, 2] * sy
    z = p[:, 0] * sy + p[:, 2] * cy
    ce, se = np.cos(elev), np.sin(elev)
    sy_ = p[:, 1] * ce - z * se      # 屏幕竖直
    depth = p[:, 1] * se + z * ce    # 越大越远
    return x, sy_, depth

def draw_rock(pos, nrm, idx, size=360, yaw=0.6, elev=0.55, bg=(18, 20, 26)):
    img = Image.new("RGB", (size, size), bg)
    dr = ImageDraw.Draw(img)
    light = np.array([0.42, 0.82, 0.38]); light /= np.linalg.norm(light)
    x, y, depth = project(pos, yaw, elev)
    mx = max(np.abs(x).max(), np.abs(y).max()) * 1.08
    sx = (x / mx) * (size * 0.44) + size / 2
    syp = -(y / mx) * (size * 0.44) + size * 0.55
    tris = [
        (idx[t, 0], idx[t, 1], idx[t, 2], (depth[idx[t, 0]] + depth[idx[t, 1]] + depth[idx[t, 2]]) / 3.0)
        for t in range(len(idx))
    ]
    tris.sort(key=lambda q: -q[3])
    for a, b, c, dz in tris:
        n = nrm[a]
        s = max(0.0, float(np.dot(n, light)))
        # 赛璐璐观感：阶跃上色 + 暗面偏蓝紫
        lit = 1.0 if s > 0.55 else (0.62 if s > 0.22 else 0.34)
        base = np.array([0.46, 0.47, 0.50])
        col = np.where(s > 0.22, base * (0.55 + 0.75 * lit), base * np.array([0.80, 0.82, 1.12]) * 0.62)
        col = tuple(int(min(255, v * 255)) for v in col)
        poly = [(float(sx[a]), float(syp[a])), (float(sx[b]), float(syp[b])), (float(sx[c]), float(syp[c]))]
        dr.polygon(poly, fill=col, outline=(10, 10, 12))
    # 地面参考线（y=0）
    return img

names = ["rock0", "rock1", "rock2", "rock3"]
tiles = []
for name in names:
    pos, nrm, idx = load(rf"D:\Evil Luce\x64\Release\meshes\{name}.Model")
    im = draw_rock(pos, nrm, idx)
    tiles.append(im)
    print(name, "tris", len(idx), "h=%.3f" % (pos[:, 1].max() - pos[:, 1].min()),
          "w=%.3f d=%.3f" % (pos[:, 0].max() - pos[:, 0].min(), pos[:, 2].max() - pos[:, 2].min()),
          "底部最小y=%.3f" % pos[:, 1].min())
out = Image.new("RGB", (360 * 4 + 30, 390), (0, 0, 0))
for i, im in enumerate(tiles):
    out.paste(im, (i * 370, 0))
out.save(r"D:\Evil Luce\import\rock_proc_preview.png")
print("saved")
