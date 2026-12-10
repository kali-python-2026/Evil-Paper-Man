# 素材来源与合规说明（Evil Paper Man）

本工程是从 `D:\Evil Luce` 拆出来的商用版本。原则：**代码可以带，素材只带能证明授权的**。
下面列出"老工程里存在、但没有搬过来"的文件，以及不搬的理由，留档备查。

## 一、没有搬的素材

### 1. 主菜单动画帧（82 张）
- 原路径：`OutPut\resources\Animation\1.png` ~ `82.png`（38.6 MB）
- 性质：主菜单背景动画的逐帧截图，画面内容是《转生重骑士》的动画角色
- 结论：**未授权复制 + 信息网络传播**，商用即侵权；非商用也不免责
- 处置：不搬。将来用 Scanf 重画，或换成原创动画帧

### 2. 主菜单按钮图标（14 张）
- 原路径：`OutPut\resources\Desktop\`
- 明细：
  - `gift / shopping-cart / settings / gamepad / crossed-eye / sign-out-alt / angle-up / list / rotate-right / undo-alt` —— Flaticon 免费档（CC BY 类）
  - `SET.png` —— 锈齿轮，XMP 元数据被 Windows 照片查看器洗过，原始来源不明
  - `6.png`（手绘云）、`12.png`（描边箭头）—— 无元数据，来源不明
  - `Luce.png` —— 《转生重骑士》角色整帧，带背景
- 结论：Flaticon 免费档本身允许商用，但要求**署名**，且**不得把图标本身再分发**（放进游戏包里再发布，严格说就是再分发）；后四张来源不明；`Luce.png` 是明确的角色侵权
- 处置：全部不搬。本工程用程序化占位图标顶上（`button.cpp` 的 `MakePlaceholderIcon`）

### 3. 八重神子模型与纹理
- 原路径：`x64\Release\meshes\yae.Model`、`yae_spa.Model`；`x64\Release\textures\yae_atlas.png`、`yae_ramp.png`、`yae_spa.png`、`yae_atlas_flat.png`
- 来源：MMD `.pmx`（爱给网），角色为《原神》八重神子
- 结论：角色形象与模型版权归 miHoYo，**无论是否收费都不能随游戏发行**；MMD 模型站点的"可下载"不等于授权商用
- 处置：不搬。代码里 `shape==28` 的渲染分支留着（将来换自己的模型直接用）
- 注意：同一目录里的 slime_body.glb / slime_eye.glb 是你自己 Blender 做的原创模型，**已搬入**并实测渲染正常
- 同一目录下的 `slime_body.glb` / `slime_eye.glb` 是你自己 Blender 做的原创模型，**已搬入**（见第二节）

### 4. 其它贴图
- 原路径：`x64\Release\textures\`（23 张，27.9 MB），含 `e.png / r.png / 1.png / height.png / normal / roughness / metallic / paperdoll_atlas / sdf_char* / luce_frames / grass / flower / cloud / tallgrass …`
- 结论：来源未逐张核实；`luce_frames`、`paperdoll_atlas`、`sdf_char*` 直接是角色美术，其余多为网络找的材质图
- 处置：整目录不搬。引擎对每张都有程序化兜底（棋盘格 / 波浪法线 / 平粗糙度），实测地面、天空、草木都能正常出画面

### 5. 音乐
- 原路径：`OutPut\resources\Music\MAIN.wav`（30.3 MB）+ `MAIN.text`
- 结论：来源不明的 BGM，商用不能带
- 处置：不搬；`Music::Play` 加载失败只打日志，静音继续

### 6. 图标文件（.ico）
- 原路径：`Luce\Luce.ico`（117 KB）
- 结论：内嵌进 exe 的图标，授权未确认
- 处置：不搬，`Evil Paper Man` 没有 `.rc`，exe 用系统默认图标
- `Scanf\Printf.ico`（74 KB）随 `Scanf` 工程一起搬入，是它原本就在用的小图标；商用前建议用 Scanf 自己重画一个再替换
- `Start Game\Start Game.ico`：**已换成你自己拍的手柄照片**（多尺寸 16/24/32/48/64/128/256，由 PIL 从 `start_game_icon_src.png` 生成），原 `Start_Game.ico` 备份为 `Start Game.old.ico` 未参与编译
  - 风险点：照片是你拍的，著作权没问题；但画面里是机械师（MACHENIKE）的实物产品，顶部印着该品牌标识，把第三方品牌产品照片当自己软件的识别符号，商用阶段有商标/暗示合作的风险
  - 因此另备了 `Start Game.alt.ico`（原创线稿手柄，深色底，无任何文字与品牌标识），商用直接换它：改 `Start Game.rc` 那一行文件名 + 重编 `Start Game` 即可

### 7. 入口工程
- `Start_Game`（Windows 子系统 + 日志落盘的发布入口）→ 已搬入，改名 **`Start Game`**（目录 `Start Game\`、源文件 `Start Game.cpp`、exe `Start Game.exe`），日志仍写 `OutPut\logs\start_game.log`
- `Scanf`（你的色块绘图工具）→ 已搬入 `Scanf\`，源码、`.rc`、`.ico` 原样，无改动
- 两者都已进新解决方案，Release x64 编译并实机跑通

## 二、搬了的东西（可以商用）

| 内容 | 依据 |
| --- | --- |
| 全部 C++ 源码、HLSL 着色器、Python 脚本 | 你自己写的 |
| 得意黑 SmileySans-Oblique.ttf | SIL OFL 1.1，`© 2022-2024 atelierAnchor`，无 Reserved Font Name，允许商用与嵌入 |
| SDL3 / SDL3_image / SDL3_ttf / SDL3_mixer / SDL3_net | zlib 许可 |
| FreeType | FTL / GPLv2 双许可，选 FTL |
| libpng | libpng-2.0 |
| Brotli、bzip2、zlib | 各自宽松许可 |
| Box2D | MIT |
| fmt | MIT |
| 史莱姆模型 `slime_body.glb` / `slime_eye.glb`、`rock.glb` | 你自己用 Blender 做的原创模型，随 `assets/` 搬入 |
| 许可清单 `THIRD_PARTY_NOTICES.txt` | 已在 `OutPut\resources\licenses\` |

**义务**：随游戏分发时带上 `THIRD_PARTY_NOTICES.txt` 和 `LICENSE-FONT-SmileySans.txt`；不单独售卖字体；游戏内保留得意黑署名（主菜单右上角已有）。

## 三、商用前还要做的事

1. 主菜单帧/图标、角色美术、地面贴图、BGM 全部换成原创或已购授权
2. ~~如果继续用 Flaticon 图标~~ → **已解决**：本工程 `resources/Desktop/` 下 9 张按钮图标是作者自绘的 1000×1000 PNG，不来自 Flaticon 或任何图标库，因此没有署名义务、也不受"不得再分发图标本身"限制；`THIRD_PARTY_NOTICES.txt` 里原来的 Flaticon 段已整段替换为"本项目作者自绘"。§1.2 记的那批 512×512 Flaticon 图标只在 Evil Luce 老工程里，没有随本工程发布
3. 加自己的 `.ico` 与版本信息（`.rc`）
4. 名字已经断开与动画角色的关联（Evil Luce → Evil Paper Man），但角色形象本身也要彻底换掉
