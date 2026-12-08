# -*- coding: utf-8 -*-
import io
p = r"D:\Evil Luce\Docs\NPR_Outline_Notes.md"
s = io.open(p, encoding="utf-8").read()

add = """

---

## 21. 主菜单 82 帧常驻内存 → 4 槽环形缓冲

### 21.1 问题与原始方案

- 素材 `OutPut/resources/Animation/1.png … 82.png`，磁盘 59.4 MB，单张 1280×720 → 解码后 **3.686 MB/帧**。
- 改造前：`g_menu.frames` 是 `std::vector<ImageData>`，启动即把 82 帧全解出来常驻 → **302 MB**，一直留到进程退出（`ReleaseMenuPlayer` 只在退出时调一次）。
  GPU 侧本来就只有 1 张纹理（这点早就做了），所以省不掉的是 CPU 这 302 MB。
- 原方案 B：进游戏时释放、回菜单时"主线程切图 + 后台线程解码"重载。
  → 代价是回菜单首帧要等解码，且重载期间要处理"没有帧可播"的空窗。

### 21.2 采用方案：固定 4 槽环形 + 常驻解码线程

`MenuPlayer` 换成环形缓冲，内存 302 MB → **14.1 MB**，且回菜单**零等待**：

| 字段 | 含义 |
|---|---|
| `slot[4]` / `slotFor[4]` | 4 个帧槽；`slotFor[s]>=0` 表示这槽装的是第几帧，`-1` = 空/缺图 |
| `produced` / `used` | 单调计数：解码线程推到第几张 / 播放线程消费到第几张；`produced-used<4` 才允许继续解 |
| `frameCv` | 槽满时挂起解码线程，播放线程 `notify_all` 唤醒 |
| `composite` | 每帧重写的同步合成缓冲（3.7 MB，保留） |

解码线程按 `n % frameLimit` 循环取文件名，**永不停止**，只在槽满时阻塞 —— 播放节奏和"82 帧全在内存"完全一致（每轮 1 帧 + `SDL_Delay(40)`）。

播放侧 `PullMenuFrame()`：拿到 `used` 那一帧就 `memcpy` + 贴 9 个图标按钮；**还没解出来就保持上一张**（画面不闪、不卡）。

### 21.3 进出游戏

| 时机 | 调用 | 行为 |
|---|---|---|
| 点手柄 `goto main_game` 前 | `PauseMenuPlayer()` | 置 `loaderCancel` → `notify` → `join` → 清空 4 槽（14 MB 归还） |
| `main_menu:` 标签（含从游戏返回） | `ResumeMenuPlayer(dev)` | 同步重解第 1 帧（≈15 ms）→ `EnsureMenuGPU` → `StartMenuLoader()`；**幂等**，启动时线程已在跑就空转 |
| 进程退出 | `ReleaseMenuPlayer(dev)` | 先 `join` **再** swap 槽位 —— 顺序反了就是数据竞争 |

`composite`（3.7 MB）在暂停时**不清**，所以回菜单的 15 ms 里屏幕上是上一帧静帧，不会黑。

### 21.4 实测（同一 exe，`Start-Process` + `GetProcessMemoryInfo`）

| 阶段 | WS | Private | HUD RAM |
|---|---|---|---|
| 菜单 t=3s（改造后） | **234.8 MB** | 359.0 MB | 235.71 MB |
| 菜单 t=10s | 234.5 MB | 358.8 MB | — |
| 进游戏 t=+6s | **215.1 MB** | 414.0 MB | **216.15 MB** |
| ESC 回菜单 t=+2.5s | 238.1 MB | 436.6 MB | — |
| **改造前** 菜单 t=4~24s | 491~505 MB | 623.4 MB | — |
| **改造前** 进游戏 | — | — | **487~502 MB** |

- 菜单期净省 **≈ 270 MB**（505 → 235）。
- 进游戏后 HUD 从 487~502 MB 降到 **216 MB**，省掉的就是那 302 MB 帧缓存。
- 回菜单 WS 回到 238 MB、两帧差 5.86（>0.5 说明动画在播）、日志有 `[menu] 回主菜单：首帧已恢复`。
- 游戏内 Private 414 MB > 菜单 362 MB 是**进场区块/云层**分配，与菜单无关（进场后 14 s 稳定不涨）。

### 21.5 复现

```powershell
& $py menu_mem.py     # 菜单 3/6/10/16s + 进游戏 +2/6/14s 采样，并抓 menu_a/menu_b 比对是否在播
& $py menu_round.py   # 菜单 → 游戏 → ESC 回菜单 往返
```

日志会打 `[menu] 环形缓冲 4 槽（每槽 3.5 MB，合计 14.1 MB），播放 82 帧（原方案 82 帧全驻留 = 288.3 MB）`。
"""

if "## 21. 主菜单 82 帧常驻内存" not in s:
    s = s.rstrip("\n") + add
    io.open(p, "w", encoding="utf-8").write(s)
    print("appended")
else:
    print("already there")
