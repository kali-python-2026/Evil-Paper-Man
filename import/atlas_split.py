"""方向二最小验证：把 yae_atlas 的 albedo 拆成「纯色 + 明暗层」可行吗？
不写进引擎，纯离线度量：
 1) 烘进去的明暗有多深（s = L / 局部亮部基准 的分布）
 2) 明暗是否伴随色相偏移（决定要不要给每个分区配一个 shadow 色）
 3) 用 3 档 toon ramp 重建，和原图差多少（决定平涂化的视觉代价）
"""
from PIL import Image
import numpy as np

P = r"D:\Evil Luce\x64\Release\textures\yae_atlas.png"
im = Image.open(P).convert("RGBA")
a = np.array(im).astype(np.float32)
rgb = a[:, :, :3] / 255.0
alpha = a[:, :, 3] / 255.0
H, W = alpha.shape
mask = alpha > 0.5

def to_lin(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)

lin = to_lin(rgb)
L = 0.2126 * lin[:, :, 0] + 0.7152 * lin[:, :, 1] + 0.0722 * lin[:, :, 2]

# 可分离盒式模糊，近似"局部亮部基准"
def boxblur(x, r):
    k = 2 * r + 1
    c = np.cumsum(np.pad(x, ((0, 0), (r + 1, r)), mode="edge"), axis=1)
    x = (c[:, k:] - c[:, :-k]) / k
    c = np.cumsum(np.pad(x, ((r + 1, r), (0, 0)), mode="edge"), axis=0)
    return (c[k:, :] - c[:-k, :]) / k

def win_max(x, r):
    # 用多次膨胀近似局部最大值
    out = x.copy()
    for i in range(r):
        out = np.maximum(out, np.roll(out, 1, 1)); out = np.maximum(out, np.roll(out, -1, 1))
        out = np.maximum(out, np.roll(out, 1, 0)); out = np.maximum(out, np.roll(out, -1, 0))
    return out

base = window_max_max = None
base = win_max(boxblur(L, 12), 24)      # 局部亮部基准（≈这一块最亮的纯色）
base = np.maximum(base, 1e-4)
s = np.clip(L / base, 0, 1.6)

# 逐象限统计
names = ["左上 脸", "右上 服饰", "左下 头发", "右下 皮肤"]
for i, nm in enumerate(names):
    y0, y1 = (0, H // 2) if i < 2 else (H // 2, H)
    x0, x1 = (0, W // 2) if i % 2 == 0 else (W // 2, W)
    m = mask[y0:y1, x0:x1]
    ss = s[y0:y1, x0:x1][m]
    if ss.size == 0: continue
    q = np.percentile(ss, [5, 25, 50, 75, 95])
    print(f"{nm:8s} px {m.sum():7d}  s 分位 5/25/50/75/95 = "
          f"{q[0]:.2f}/{q[1]:.2f}/{q[2]:.2f}/{q[3]:.2f}/{q[4]:.2f}   s<0.7 占 {(ss<0.7).mean()*100:5.1f}%")

# 色相 / 饱和度随 s 的变化（判断明暗是否带色彩偏移）
mx = lin.max(axis=2); mn = lin.min(axis=2)
S = np.where(mx > 1e-5, (mx - mn) / np.maximum(mx, 1e-5), 0)
R, G, B = lin[:, :, 0], lin[:, :, 1], lin[:, :, 2]
hue = np.zeros_like(L)
d = mx - mn + 1e-8
hue = np.where(mx == R, ((G - B) / d) % 6, np.where(mx == G, (B - R) / d + 2, (R - G) / d + 4)) * 60

def patch_stats(name, y0, x0, n=128):
    sl = (slice(y0, y0 + n), slice(x0, x0 + n))
    m = mask[sl]
    if m.sum() < n * n * 0.3:
        print(f"{name}: 覆盖率不足 {m.sum()*100//(n*n)}%"); return
    ss, SS, HH = s[sl][m], S[sl][m], hue[sl][m]
    dark = ss < 0.75; lite = ss > 0.95
    line = f"{name:10s} 覆盖 {m.sum()*100//(n*n):3d}%  s {np.percentile(ss,5):.2f}~{np.percentile(ss,95):.2f}  S均值 {SS.mean():.2f}  "
    if dark.sum() > 30 and lite.sum() > 30:
        dh = np.abs((HH[dark].mean() - HH[lite].mean() + 180) % 360 - 180)
        line += f"暗部S {SS[dark].mean():.2f} vs 亮部S {SS[lite].mean():.2f}  色相差 {dh:5.1f}°  暗部占比 {dark.mean()*100:.0f}%"
    else:
        line += "暗/亮样本不足"
    print(line)

# 手选 4 个代表块（坐标已按 2048 图核对：脸/白裙/头发/腿）
patch_stats("脸-额头", 240, 430)
patch_stats("白裙", 190, 1130)
patch_stats("头发", 1220, 180)
patch_stats("腿-皮肤", 1300, 1370)
