"""检查色块角色图集里"手"是不是纯色块：在 view90 那一格里找肤色区域，数它的唯一 RGB 数。
用法: python hand_probe.py
"""
import numpy as np
from PIL import Image

p = r"D:\Evil Luce\x64\Release\textures\sdf_char_final.png"
im = Image.open(p)
print("atlas", im.size, im.mode)
a = np.asarray(im.convert("RGB")).astype(np.int16)
al = np.asarray(im.convert("RGBA"))[..., 3]

CW, CH = im.width // 2, im.height // 2          # 2×2 格：正面 / 45° / 90° / 空
print("cell", CW, CH)

for name, (cx, cy) in {"view0": (0, 0), "view1": (1, 0), "view2": (0, 1)}.items():
    c = a[cy * CH:(cy + 1) * CH, cx * CW:(cx + 1) * CW]
    ca = al[cy * CH:(cy + 1) * CH, cx * CW:(cx + 1) * CW]
    body = ca > 128
    if body.sum() == 0:
        print(name, "空"); continue
    px = c[body]
    # 肤色：亮、低饱和、偏暖
    skin = (px[:, 0] > 195) & (px[:, 1] > 180) & (px[:, 2] > 165) & \
           (px[:, 0] > px[:, 2]) & (px.max(1) - px.min(1) < 45)
    sp = px[skin]
    uniq, cnt = np.unique(sp, axis=0, return_counts=True)
    order = np.argsort(-cnt)
    print(f"\n{name}: 不透明 {body.sum()} px, 肤色候选 {skin.sum()} px ({100*skin.mean():.1f}% of body), "
          f"唯一色 {len(uniq)}")
    for k in order[:5]:
        print("    ", uniq[k], cnt[k])

# 把 view2（90° 侧身）那一格的肤色区域框出来，存图给人看
cx, cy = 0, 1
c = a[cy * CH:(cy + 1) * CH, cx * CW:(cx + 1) * CW]
ca = al[cy * CH:(cy + 1) * CH, cx * CW:(cx + 1) * CW]
body = ca > 128
px = c[body]
m = np.zeros(body.shape, bool)
skin = (px[:, 0] > 195) & (px[:, 1] > 180) & (px[:, 2] > 165) & \
       (px[:, 0] > px[:, 2]) & (px.max(1) - px.min(1) < 45)
m[body] = skin
ys, xs = np.where(m)
print("\nview2 肤色 bbox:", xs.min(), ys.min(), xs.max(), ys.max())
out = np.zeros((CH, CW, 3), np.uint8)
out[m] = c[m].astype(np.uint8)
Image.fromarray(out).save(r"D:\Evil Luce\import\hand_mask.png")
print("肤色掩码 -> hand_mask.png")
