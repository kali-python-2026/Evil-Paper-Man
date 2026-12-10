# Evil Paper Man

商用目标的新工程。架构与 Evil Luce 一致：**Common（Static Library）+ 三个 Application**，只是把有版权风险的素材全部摘掉了，代码和能自制的部分原样带过来。

四个工程：

| 工程 | 类型 | 作用 |
| --- | --- | --- |
| `Common` | Static Library | `Window.cpp` / `button.cpp` / `mainboards.cpp` / `Common.cpp` 编译进库 |
| `Evil Paper Man` | Console App | 调试入口，日志直接进终端（= 原 `Luce.exe`） |
| `Start Game` | Windows App | 发布入口，`/SUBSYSTEM:WINDOWS + /ENTRY:mainCRTStartup`，日志落盘到 `OutPut\logs\start_game.log`（原 `Start_Game`） |
| `Scanf` | Console App | 你自己的色块美术工具，用来画主菜单帧和图标 |

这一版的目标不是"能玩"，而是**在没有美术素材的情况下也能编译、能启动、能进游戏**——证明工程本身是干净的，剩下的只是内容。

---

## 目录

```
Evil Paper Man/
├─ Evil Paper Man.slnx          解决方案（只保留 x64 配置）
├─ Common/                      静态库：Window.cpp / button.cpp / mainboards.cpp / Common.cpp
├─ Evil Paper Man/              控制台程序：入口 Evil Paper Man.cpp（= 原 Luce.cpp）
├─ Start Game/                  Windows 子系统程序：入口 Start Game.cpp（= 原 Start_Game.cpp，日志落盘）
├─ Scanf/                       绘图工具：Scanf.cpp + Printf.rc/ico
├─ OutPut/
│  ├─ Kernel/                   全部源码（FrameWork 头文件 / MAIN 内核 / UI / Models / HLSL）
│  └─ resources/
│     ├─ Font/SmileySans-Oblique.ttf   得意黑（SIL OFL 1.1，可商用）
│     └─ licenses/THIRD_PARTY_NOTICES.txt
├─ x64/Release/                 构建产物：Evil Paper Man.exe / Start Game.exe / Scanf.exe + SDL3.dll + shaders/
├─ assets/                      史莱姆 / 石头的 GLB 源文件（你自己 Blender 做的，共 21 KB）
├─ import/                      460 个 Python 脚本（从 Evil Luce 原样搬来，含截图/测量/批处理工具）
├─ Docs/                        技术笔记、vcpkg 依赖清单、素材来源说明
└─ LICENSE-FONT-SmileySans.txt
```

## 构建

**依赖走 vcpkg，仓库里不带任何预编译库。**

```powershell
# 1) 装依赖（三元组 x64-windows-static，只装一次）
D:\vcpkg\vcpkg install sdl3 sdl3-image sdl3-ttf sdl3-mixer sdl3-net freetype libpng box2d fmt bzip2 zlib --triplet x64-windows-static

# 2) 编译
& "D:\visual studio\MSBuild\Current\Bin\MSBuild.exe" "D:\Evil Paper Man\Evil Paper Man.slnx" /p:Configuration=Release /p:Platform=x64 /m
```

- 三个 app 工程的 `.vcxproj` 里都有 `VcpkgRoot` 属性组：优先读环境变量 `VCPKG_ROOT`，没有就退回 `D:\vcpkg`；库目录自动指向 `installed\x64-windows-static\lib`（Debug 走 `debug\lib`），头文件指向 `installed\x64-windows-static\include`
- 工具集 `v145`、C++20、`/utf-8`、静态 CRT（`MultiThreaded`）
- 着色器在编译期由 `dxc.exe` 从 `OutPut\Kernel\HLSL File\vertex.hlsl` 生成到 `x64\Release\shaders\*.cso`
- **SDL3.dll 必须和 exe 放在同一目录**（已经放好）；静态 CRT 所以不需要 VC_redist
- 三个 exe 的输出目录都是 `x64\Release`；`Start Game` 引用了 `Evil Paper Man` 只为排序（两边的 `.cso` 写同一目录，并行会抢文件报 MSB8066）
- 运行：`Evil Paper Man.exe`（控制台版，日志直接看终端）或 `Start Game.exe`（发布版，无控制台，日志在 `OutPut\logs\start_game.log`）；主菜单按 **回车/空格** 或点左上角手柄图标进游戏

## 这一版刻意没搬的东西

| 没搬 | 原因 |
| --- | --- |
| 主菜单 82 帧动画（`resources/Animation/*.png`） | 疑似动画截帧，来源与授权都无法证明 |
| 主菜单 14 张图标（老工程的 `resources/Desktop/*.png`） | 10 张来自 Flaticon 免费档（须署名、不得再分发图标本身），`Luce.png` 为《转生重骑士》角色，`SET/6/12` 来源不明。**本工程现用的 9 张是作者自绘的 1000×1000（`crossedeye/gamepad/gift/settings/shoppingcart/signoutalt/undoalt` 等），与 Flaticon 无关**，见 `THIRD_PARTY_NOTICES.txt` 的「UI 图标」段 |
| 八重神子模型与纹理（`meshes/yae.Model`、`yae_spa.Model`、`textures/yae_*`） | 《原神》角色 MMD 模型，miHoYo 版权，商业发行绝对不能用 |
| 全部地形/角色贴图（`textures/*`） | 来源未逐张核实，统一不搬；引擎自带程序化兜底 |
| 音乐（`resources/Music/MAIN.wav`） | 来源不明的 BGM |
| 所有 `.ico`（`Luce.ico`） | 内嵌图标未确认授权；`Start Game.ico` 已换成你自己拍的手柄照片，`Scanf` 仍用它自带的 `Printf.ico` |

## 缺素材时的兜底行为（本次新增）

1. **主菜单没有帧**：`Window.cpp` 的 `MakeMenuPlaceholder()` 生成一张 1280×720 竖向渐变当"第 0 帧"，按钮照正常流程合成上去——不再是黑屏。
2. **按钮缺图标**：`button.cpp` 的 `MakePlaceholderIcon()` 按名字画 512×512 白色线稿（礼盒/购物车/齿轮/闭眼/门+箭头/手柄），可见可点。
3. **角色没有贴图**：`Common.h` 的绘制循环里，`shape==30` 且 `g_sdfCharTexture`、`g_luceFrameTexture` 都为空时直接跳过——不会给你屏幕正中挡一块白板。
4. **模型/音乐缺失**：原有代码本来就是"日志 + 跳过"，实测不影响启动和渲染。

以后把真素材按同名放回 `OutPut\resources\...` 就会自动顶掉占位，无需改代码。

## 实测结果

- Release x64 编译通过（0 error，若干历史 warning：C5279 lambda、C4244 double→float）
- 主菜单正常出画面：标题 `Evil Paper Man`、左上角占用小字、右上角字体署名、6 个占位按钮
- 回车进游戏：天空/地面/枯树/高草/花都正常渲染，区块 67 个，FPS ≈ 256
- 八重神子不在（模型没搬）；史莱姆已搬入：半透明果冻 + 眼白/瞳孔 + 呼吸缩放都正常，把 `meshes/slime_*.Model` 删掉也能从 GLB 重新生成
- `Start Game.exe`（Windows 子系统）同样跑通：没有控制台窗口，从主菜单点手柄进游戏，画面一致、FPS ≈ 255，日志写到 `x64\Release\OutPut\logs\start_game.log`（主菜单帧缺失逐条打 `[menu] 找不到 xx.png，跳过这一帧`）
- `Scanf.exe` 跑通：中文界面、调色板、1000×1000 网格；字体走 `x64\Release\OutPut\resources\Font\`（这个目录要在 exe 旁边）

截图在 `import/menu2.jpg`、`import/game_slime.jpg`、`import/game_slime_glb.jpg`（Evil Paper Man）、`import/start_game_menu.jpg`、`import/start_game_ingame.jpg`（Start Game）、`import/scanf.jpg`（Scanf）。

## 接下来要你自己补的

1. 主菜单帧：用 Scanf 画好后放 `OutPut\resources\Animation\1..82.png`
2. 主菜单图标 + 游戏内按钮：放回 `OutPut\resources\Desktop\`
3. 角色美术：`textures\paperdoll_atlas.png` 或 `textures\sdf_char*.png`（走哪个分支见 `Common.h` 的 `PdParts()` / `SdfFinalMode()`）
4. 地面贴图：`textures\e.png / r.png / 1.png / height.png / roughness.png / metallic.png`
5. BGM：`OutPut\resources\Music\MAIN.wav`
6. 图标：`Start Game.ico` 现在是自拍手柄照片（含 `MACHENIKE` 字样，只当开发期占位）；商用建议换 `Start Game\Start Game.alt.ico`（原创线稿，不含任何品牌标识），改 `Start Game.rc` 里那一行文件名再编即可

## 已知小问题

- Debug 配置现在指向 `vcpkg\installed\x64-windows-static\debug\lib`，Release 已实测跑通，Debug 未逐个验证
- 资源路径有一层 `D:/Evil Paper Man/...` 的绝对兜底（原工程留下的习惯），换盘符或换目录要同步改 `Window.cpp`、`button.cpp`、`InputBox.hpp`、`LoadBox.hpp`

## 授权

- **代码**：MIT，见 `LICENSE`
- **美术/音频素材**：保留所有权利，见 `LICENSE-ASSETS.md`（防别人直接把素材搬去做别的游戏）
- 得意黑字体：SIL OFL 1.1，见 `LICENSE-FONT-SmileySans.txt`
- 第三方库与图标出处：`OutPut/resources/licenses/THIRD_PARTY_NOTICES.txt`
