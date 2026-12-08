# -*- coding: utf-8 -*-
p=r"D:\Evil Luce\Docs\NPR_Outline_Notes.md"
doc = """
### 20.6 附：mip 的显存账，以及 LUT 为什么必须 mip-free

- 全 mip 链的总量是 `1 + 1/4 + 1/16 + … = 4/3`，即 **level 0 的 +33.3%**（非方图同样成立，每级面积都是上一级的 1/4）。
- Luce 的实数：`yae_ramp.png` 256×8 RGBA = **8 KiB** → 全链 10.67 KiB（+2.67 KiB）；`yae_atlas.png` 2048×2048 = 16 MiB → 21.3 MiB（**+5.3 MiB**）。所以真上 mip 的话，该算账的是 2048 那张，不是 LUT。
- 更实际的一层：D3D12 资源按 **64 KiB 粒度**落 heap。8 KiB 的 LUT 本来就占掉一个 64 KiB 切片，mip 链塞在同一片里 → **显存增量实测为 0**。小图谈 33% 没有意义。
- **LUT 不能开 mip，最硬的理由在 V 轴不在 U 轴**：`vertex.hlsl` L1078 是 `ruv = float2(nl9, (row + 0.5f) / 8.0f)`，纵轴是 8 行、每行 **1 px**。level 1（高 4 px）就开始把相邻分区行混起来，level 3（高 1 px）八个分区全塌成一行 —— 这比"U 轴硬边被糊"早得多、也严重得多。U 轴 256 px 要到 level 8 才塌，那时早该换方案了。
- 现状不用改：ramp 也走 `CreateAndUploadTexture`（`num_levels = 1`），采样器 `max_lod = 0`，结构上已经 mip-free。将来真要上 mip，给上传函数加一个 `wantMips` 参数，LUT / 遮罩 / 图集三类默认 false；ramp 若要双保险，就把 L1079 的 `Sample` 换成 `SampleLevel(rampSamp, ruv, 0.0f)` —— 这才是 `SampleLevel(0)` 该出场的地方。
"""
open(p,"a",encoding="utf-8").write(doc)
print("ok")
