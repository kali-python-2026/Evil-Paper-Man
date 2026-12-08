# -*- coding: utf-8 -*-
"""量补面层在平视/仰视下到底动了多少像素，并出差异图。"""
import numpy as np
from PIL import Image

def L(p):
    return np.asarray(Image.open(p).convert("RGB"), np.float32)

regions = {"整体": (8, 8, 1928, 1111), "头": (830, 430, 1030, 660), "裙摆": (840, 700, 1060, 940)}
base = {"mid": L("D:\\Luce\\import\\b1_mid.jpg"), "up": L("D:\\Luce\\import\\b1_up.jpg")}
for new in ("b3", "b4"):
    for t in ("mid", "up"):
        cur = L("D:\\Luce\\import\\%s_%s.jpg" % (new, t))
        line = []
        for k, b in regions.items():
            d = np.abs(cur[b[1]:b[3], b[0]:b[2]] - base[t][b[1]:b[3], b[0]:b[2]]).mean(axis=2)
            line.append("%s %5.2f" % (k, d.mean()))
        # 差异图（放大到看得清）
        b = regions["整体"]
        d = np.abs(cur - base[t]).mean(axis=2)
        dm = (d * 6).clip(0, 255).astype(np.uint8)
        Image.fromarray(dm).resize((960, 551), Image.LANCZOS).save(
            "D:\\Luce\\import\\diff_%s_%s.png" % (new, t))
        print(new, t, "|", "  ".join(line))
