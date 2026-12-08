from PIL import Image
import numpy as np
def L(n):
    return np.asarray(Image.open("D:/Evil Luce/import/%s.jpg" % n).convert("RGB")).astype(np.float32)
a = L("m16_front"); b = L("m16_up"); c = L("m16_down"); av = L("m15_up")
def scene_diff(x, y):
    d = np.abs(x - y)
    d[340:720, 700:920] = 0          # 挖掉角色
    d[:60, :] = 0; d[1040:, :] = 0; d[:, :30] = 0; d[:, 1160:] = 0
    return d.mean(), d.max(axis=2).mean()
print("front vs up   全场景差 %.2f / 峰值 %.1f" % scene_diff(a, b)[:2])
print("front vs down 全场景差 %.2f / 峰值 %.1f" % scene_diff(a, c)[:2])
print("up vs down    全场景差 %.2f / 峰值 %.1f" % scene_diff(b, c)[:2])
# 角色区域：只算和 front 比，逐行差异分布
for nm, x in (("up", b), ("down", c), ("old_up", av)):
    d = np.abs(a[340:720, 700:920] - x[340:720, 700:920]).max(axis=2)
    rows = np.where(d.mean(axis=1) > 8)[0]
    print(nm, "差异行范围", (rows.min() + 340, rows.max() + 340) if len(rows) else None,
          "行数", len(rows))
