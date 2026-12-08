# -*- coding: utf-8 -*-
p=r"D:\Evil Luce\Docs\NPR_Outline_Notes.md"
lines=open(p,encoding="utf-8").read().split("\n")
def setline(i,txt):
    print("old L%d: %s"%(i+1, lines[i][:40]))
    lines[i]=txt
setline(611, "### 16.5 mip 幽灵（已结案，见 §20）")
setline(613, "把 arm 的 `rect` 临时指到 body 格拍 `T_armbody.png`，胸口浮出一块**半透明灰块、轮廓跟着身体走**，灰度/alpha 与「body 格均值 (143,102,104) / alpha 0.3002」吻合，当时的判断是「第 1 层往后的采样掉到了最深 mip」。分件路径当场改成 `albedoTex.SampleLevel(albedoSamp, cellUv, 0.0f)`，灰块消失（`z_lod0.png`）。")
setline(615, "**这个判断是错的**：这张图集从头到尾只有 1 级 mip（`num_levels = 1`、`usage` 只有 `SAMPLER`、采样器 `min_lod = max_lod = 0`），结构上没有「最深 mip」可掉。§20 记录了实测：`Sample` 与 `SampleLevel(…,0)` 逐像素等价，差异落在同 build 重跑的噪声里。所以当时的绕过已撤销，分件路径恢复 `Sample`。")
open(p,"w",encoding="utf-8").write("\n".join(lines))
print("done")
