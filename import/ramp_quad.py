"""看 yae_atlas.png 四个象限各自是什么，给 ramp 行号定顺序。"""
from PIL import Image
import numpy as np

a = np.array(Image.open(r"D:\Evil Luce\x64\Release\textures\yae_atlas.png").convert("RGBA")).astype(np.float32) / 255.0
H, W = a.shape[:2]
print("atlas", W, H)

names = {(0, 0): "左上", (1, 0): "右上", (0, 1): "左下", (1, 1): "右下"}
for qy in (0, 1):
    for qx in (0, 1):
        sub = a[qy * H // 2:(qy + 1) * H // 2, qx * W // 2:(qx + 1) * W // 2]
        rgb, al = sub[..., :3], sub[..., 3]
        m = al > 0.5
        if m.sum() == 0:
            continue
        px = rgb[m]
        L = 0.2126 * px[:, 0] + 0.7152 * px[:, 1] + 0.0722 * px[:, 2]
        # 亮部/暗部各取一半看色相漂移
        hi = px[L > np.percentile(L, 70)]
        lo = px[L < np.percentile(L, 30)]
        print(f"{names[(qx, qy)]} 覆盖率 {m.mean():.1%}  中位色 {np.median(px, 0).round(3)}  "
              f"亮部 {hi.mean(0).round(3)}  暗部 {lo.mean(0).round(3)}  "
              f"L均值 {L.mean():.3f} p70 {np.percentile(L, 70):.3f}")
