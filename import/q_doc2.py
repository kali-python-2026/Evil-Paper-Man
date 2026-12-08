# -*- coding: utf-8 -*-
p=r"D:\Evil Luce\Docs\NPR_Outline_Notes.md"
doc = """

---

## 20. "掉最深 mip" 结案：这条路径上根本没有 mip

### 20.1 三处硬事实（都在当前代码里，可逐行核对）

| 位置 | 事实 | 后果 |
| --- | --- | --- |
| `CreateAndUploadTexture`（Common.h 2147-2155） | `texInfo.num_levels = 1`，`usage` 只有 `SDL_GPU_TEXTUREUSAGE_SAMPLER` | 纹理只分配 level 0，**不存在 mip 链**，也没有任何 mip 生成 pass（SDL_GPU 不会自动生成） |
| `CreateSampler`（Common.h 2115-2133） | `min_lod = 0.0f`、`max_lod = 0.0f` | 硬件把隐式 LOD 钳到 0 → 采样永远取 level 0 |
| 图集加载（Common.h 3249-3261） | 角色图集（含 `paperdoll_atlas.png`）走的就是上面这个函数 | 上面两条对它同样成立 |

三条叠加的结论：`Sample` 与 `SampleLevel(…, 0)` 在语义上完全等价，连"远距离变糊"这条路都断着——图集永远是点采 + 双线性放大。

### 20.2 实测：把两者放在同一次实验里比

复刻当年的实验条件：`paperdoll_parts.json` 里把 arm 的 `rect` 改成 body 格 `[0,0,320,480]`（`piv=(0.413,0.742)`、`aux=1`，日志确认三层都是 `rect=(0.000,0.000,0.500,0.500)`），只改 HLSL 的采样函数，各拍一张。

| 对比 | 角色区平均差 | p99 | >8 的像素 |
| --- | --- | --- | --- |
| **同 build 重跑两次（噪声基线）** | 0.174 | 2.0 | 208 |
| `SampleLevel(…,0)` vs `Sample` | **0.182** | **2.0** | 213 |
| `SampleLevel(…,0)` vs `Sample`（第二次） | 0.080 | 0.0 | 81 |

差异落在噪声基线里（噪声来自每次启动随机化的草风 `g_windSeed`，不是采样）。而且**两个版本都没有复现出灰块**：arm 指到 body 格之后，画面上就是"同一张画被画了两遍"，肉眼和单层无差别。

### 20.3 当年那个灰块，为什么也不可能是 mip

按当时那张 `T_armbody.png` 反推：露切在屏幕上约 300 px 高，对应 480 texel → 1.6 texel/px → 隐式 LOD = log2(1.6) ≈ **0.7**。就算真有完整 mip 链，取的也是 level 0/1 的混合，绝不可能糊成"整片均值灰"——那需要 LOD ≈ 7~8，等价于角色只有 2~3 px 高。而 LOD 要跳到 7，只能是 UV 导数爆炸（UV 不连续），那画出来是**沿三角形的条纹/斑点**，不是一块跟轮廓走的平滑灰块。

所以"掉到最深 mip"这个归因站不住。更符合现象的读法是当时的 UV 构造本身有问题：`cellUv` 还是按视图号拼 2×2 格子算的，`pdRect` 只接了一半，于是 arm 层采到了"大半个图集"这种范围——采到的是跟角色轮廓同源、但被拉到接近均值的东西。这一段没有 VCS 可查、当天的 exp 值也没留档，**成因无法复盘**；能复盘的是它不是 mip。

### 20.4 处理

- 分件路径的 `SampleLevel(albedoSamp, cellUv, 0.0f)` **已撤掉**，两句合成一句 `albedoTex.Sample(albedoSamp, cellUv)`（旧的视图路径本来就是 `Sample`，现在两条路一致）。重建后 `pixel.cso` 56284 → 56196 B。
- 守卫没动：`num_levels = 1` + `max_lod = 0` 留着，等于把"图集永久点采"钉死。真要给图集加 mip，必须同时做两件事：按格 padding 后再生成 mip（否则子矩形在粗级会串到隔壁格），并把 `max_lod` 放开——这两件是绑定的，单放开 `max_lod` 只会换来串色。
- 顺带记一条：地面/草皮那套 `REPEAT` 采样器（Common.h 2556-2570）同样是 `si{}` 零初始化 → `max_lod = 0`，也是点采。它靠 `REPEAT` 平铺本来就吃不掉 mip，先不管。

### 20.5 复现命令

```powershell
# 1) 备份 json，把 arm 的 rect 指到 body 格
# 2) 采样函数切换：HLSL 第 881-884 行的 bFinal 采样
# 3) 各拍一张，比角色区（已剔草绿像素）
& $py pd_shot.py G_a.png LUCE_PD=1 LUCE_PD_ANGLE=0
```
"""
open(p,"a",encoding="utf-8").write(doc)
print("appended")
