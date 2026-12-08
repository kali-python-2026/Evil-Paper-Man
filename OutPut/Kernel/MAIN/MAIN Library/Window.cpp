// ============================================================================
// Window.cpp —— 窗口 / 主循环 / 主菜单 / UI 面板，引擎的"外壳"全在这一层
//
// 它不碰渲染细节（那是 Common.h 的 RenderFrame），只负责：
//   拿到窗口和 GPU 设备 → 建管线 → 建几何 → 按状态机在"主菜单"和"游戏"之间来回跳。
//
// ---- 文件结构（从下往上：工具 → 初始化 → 主循环 → 主菜单 → 析构）----
//   §1  主菜单播放器（MenuPlayer 环形缓冲 + 后台解码线程）       ~22 行起
//   §2  设置页 UI（SDL_ttf 文字层 / 描边文字 / HUD 小字）        ~262 行起
//   §3  多存档位（Save World/World archive N 的读写 + 回收站删除）~574 行起
//   §4  设置落盘（save/keybind.ini 的存 / 读 / 命中测试）         ~810 行起
//   §5  init_method()     SDL + 设备 + 四套管线 + 几何缓存         ~1199 行
//   §6  MAIN_RUN()        状态机主循环（本文件的核心）             ~1393 行
//   §7  event_method()    空壳（事件轮询已经并进 MAIN_RUN）        ~2729 行
//   §8  init_Game_main_menu() 贴图 / 菜单动画 / 按钮回调 / 手柄 / 音乐 ~2735 行
//   §9  ~Window_debug()   逆序释放（顺序错了会崩，见函数内注释）    ~2889 行
//
// ---- MAIN_RUN 的状态机（用 goto 实现，没有单独的 State enum）----
//
//      main_menu:  ←──────────┐            ←──────────┐
//         │ 进游戏             │               │ 返回主菜单  │
//         ↓ (Start_a_new_Game) │               │ (Back_to   │
//      main_game:              │               │  main_menu)│
//         └── 撤销键 / 撤销按钮 / 手柄撤销 ─────┴───────────┘
//
//   两个 label 各带一个 while (M_running) 循环。goto 只在"整体切换"时用一次，
//   循环内部不再跳——想加新界面（比如大地图）就再加一个 label + 一个循环。
//   注意：goto 不能跳过带初始化的局部变量声明，所以菜单相关的变量都声明在 main_menu: 之前。
//
// ---- 三条容易踩的约定 ----
//   * 所有屏幕坐标都要乘 menuScaleX/Y（窗口坐标 → 画面像素），否则 125% DPI 下点不准。
//   * 打开了 SDL_StartTextInput 就必须在关闭那条路径上配 SDL_StopTextInput，漏了会导致
//     中文输入法把后续按键全吃掉、WASD 失灵。
//   * 存档面板 / 加载面板吃事件时用 `consumed = true; continue;` 跳过后面的引擎调用，
//     不能让一次点击既关面板又触发转视角。
// ============================================================================

#ifndef NOMINMAX
#define NOMINMAX   // 别让 windows.h 的 min/max 宏踩 std::min / std::max
#endif
#include "../MAIN Header/Window.hpp"
#include <windows.h>     // SHFileOperationW 走 Windows 回收站
#include <shellapi.h>
#include <algorithm>
#include <fstream>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <thread>        // 主菜单剩余帧走后台解码，别卡住首帧
#include <mutex>
#include <atomic>
#include <condition_variable>   // 环形缓冲：槽满时挂起解码线程

SDL5::Window_debug::Window_debug(int W, int H) : Window_Width(W), Window_Height(H)
{}


// ---------- 主菜单播放器：82 帧只用 1 张 GPU 纹理 ----------
// 原先每帧一张 1920×1080 纹理（82 张 ≈ 650 MB 显存），到 82 帧时主场景会整体变黑：
// 显存里塞满这 82 张大图之后，主 pass 采样读回全 0，只剩描边壳可见（实测 40 帧正常、82 帧全黑）。
// 现在反过来：CPU 侧存 82 帧 RGBA，GPU 侧只留一张纹理，每帧覆盖上传 + blit 到交换链。
// 启动只同步解第 1 帧就先推一帧上屏（实测 0.5 s 出画面），其余 81 帧由后台线程补，主线程从不等解码。
namespace
{
    struct MenuPlayer
    {
        // 环形缓冲：只在内存里留 kSlots 帧，解码线程跟在播放点后面往前推。
        // 82 帧全驻留是 82 × 3.69 MB ≈ 302 MB；4 槽 ≈ 14.8 MB，播放节奏一模一样。
        static constexpr int kSlots = 4;

        ImageData slot[kSlots];                        // 环形槽；只有 slotFor[s] >= 0 时内容有效
        int       slotFor[kSlots]{ -1, -1, -1, -1 };   // 槽里装的是第几帧（0 起；-1 = 空/缺图）
        ImageData composite;                           // 同步合成缓冲：当前帧 + 图标按钮（每帧重写）
        SDL_GPUTexture* tex = nullptr;                 // GPU 侧：唯一一张，每帧覆盖
        SDL_GPUTransferBuffer* tbuf = nullptr;
        Uint32 tbufSize = 0;
        int width = 0;
        int height = 0;

        int frameLimit = 0;                            // 播放长度：帧号 1..frameLimit 循环
        int produced = 0;                              // 解码线程已推进到第几张（单调递增）
        int used = 0;                                  // 播放线程已消费到第几张（单调递增）
        std::mutex framesMutex;                        // 护 slotFor / produced / used
        std::condition_variable frameCv;               // 槽满时挂起解码线程
        std::thread loader;
        std::atomic<bool> loaderCancel{ false };
        std::atomic<bool> loaderDone{ false };

        int  Total() const { return frameLimit; }
        bool HasComposite() const { return !composite.pixels.empty(); }
    };

    MenuPlayer g_menu;

    // 解第 i 帧（文件名 i.png）：候选路径和原来一致，返回 false 表示这张缺了
    bool LoadMenuFramePNG(int i, ImageData& out)
    {
        namespace fs = std::filesystem;
        const std::string name = std::to_string(i) + ".png";
        // 优先 720p 版（Animation_720）：单帧 1280×720×4 = 3.69 MB。
        // 代价：blit 满屏时放大 1.5×（LINEAR）。要回到 1080p 原图设 CUTEKALI_MENU_FULL=1。
        //static const bool fullRes = [] { const char* e = std::getenv("CUTEKALI_MENU_FULL"); return e && e[0] == '1'; }();
        const std::string dir = "Animation/";
        const std::string candidates[] =
        {
            "OutPut/resources/" + dir + name,
            "../../OutPut/resources/" + dir + name,
            "D:/Evil Paper Man/OutPut/resources/" + dir + name,
            "D:/Evil Paper Man/CuteKali/resources/" + dir + name,   // 主角改名后的素材目录
            "D:/Evil Paper Man/Luce/resources/" + dir + name,       // 旧目录，兼容用
        };

        std::string path;
        for (const std::string& c : candidates)
            if (fs::exists(c)) { path = c; break; }

        if (path.empty())
        {
            SDL_Log("[menu] 找不到 %s，跳过这一帧", name.c_str());
            return false;
        }

        out = EnGine::LoadImageRGBA(path.c_str());
        if (out.pixels.empty())
        {
            SDL_Log("[menu] %s 解码失败", path.c_str());
            return false;
        }
        return true;
    }

    // 解码线程：只在环形缓冲里维持 kSlots 帧，播放线程消费一张才往前解一张。
    void StartMenuLoader()
    {
        if (g_menu.loader.joinable() || g_menu.frameLimit <= 0) return;
        g_menu.loaderDone = false;
        g_menu.loaderCancel = false;
        g_menu.loader = std::thread([]()
        {
            for (;;)
            {
                int n = 0, s = 0;
                {
                    std::unique_lock<std::mutex> lk(g_menu.framesMutex);
                    g_menu.frameCv.wait(lk, [] {
                        return g_menu.loaderCancel.load() ||
                               (g_menu.produced - g_menu.used) < MenuPlayer::kSlots;
                    });
                    if (g_menu.loaderCancel.load()) return;
                    n = g_menu.produced;
                    s = n % MenuPlayer::kSlots;
                }

                ImageData f;
                const bool ok = LoadMenuFramePNG((n % g_menu.frameLimit) + 1, f);

                {
                    std::lock_guard<std::mutex> lk(g_menu.framesMutex);
                    if (ok) g_menu.slot[s] = std::move(f);
                    g_menu.slotFor[s] = ok ? n : -1;
                    ++g_menu.produced;      // 缺图也前进，别把整条流水线卡死
                }
                g_menu.frameCv.notify_all();
            }
        });
    }

    // 进游戏时调用：停线程、清空环形槽（只留 composite 那张，返回菜单时不黑屏）
    void PauseMenuPlayer()
    {
        if (g_menu.loader.joinable())
        {
            {
                std::lock_guard<std::mutex> lk(g_menu.framesMutex);
                g_menu.loaderCancel = true;
            }
            g_menu.frameCv.notify_all();
            g_menu.loader.join();
        }

        std::lock_guard<std::mutex> lk(g_menu.framesMutex);
        for (int s = 0; s < MenuPlayer::kSlots; ++s)
        {
            g_menu.slot[s].pixels.clear();
            g_menu.slot[s].pixels.shrink_to_fit();
            g_menu.slotFor[s] = -1;
        }
        g_menu.produced = 0;
        g_menu.used = 0;
        g_menu.loaderCancel = false;
        g_menu.loaderDone = false;
    }

    bool EnsureMenuGPU(SDL_GPUDevice* device, int w, int h);   // 定义在下面（上传纹理那一段）

    // 回主菜单时调用：重解第 1 帧（约 15 ms）再起线程；已经在跑就什么都不做
    void ResumeMenuPlayer(SDL_GPUDevice* device)
    {
        if (g_menu.loader.joinable() || g_menu.frameLimit <= 0) return;

        ImageData first;
        if (LoadMenuFramePNG(1, first))
        {
            {
                std::lock_guard<std::mutex> lk(g_menu.framesMutex);
                g_menu.slot[0] = std::move(first);
                g_menu.slotFor[0] = 0;
                g_menu.produced = 1;
                g_menu.used = 0;
            }
            if (device && EnsureMenuGPU(device, g_menu.slot[0].width, g_menu.slot[0].height))
                SDL_Log("[menu] 回主菜单：首帧已恢复");
        }
        StartMenuLoader();
    }

    // 释放整个菜单播放器：先停后台线程，再释放 GPU 资源和 CPU 帧缓存。
    // 顺序不能反 —— 线程还在写槽时 swap 掉就是数据竞争。
    void ReleaseMenuPlayer(SDL_GPUDevice* device)
    {
        if (g_menu.loader.joinable())
        {
            {
                std::lock_guard<std::mutex> lk(g_menu.framesMutex);
                g_menu.loaderCancel = true;
            }
            g_menu.frameCv.notify_all();
            g_menu.loader.join();
        }
        if (!device) return;
        if (g_menu.tex) { SDL_ReleaseGPUTexture(device, g_menu.tex); g_menu.tex = nullptr; }
        if (g_menu.tbuf) { SDL_ReleaseGPUTransferBuffer(device, g_menu.tbuf); g_menu.tbuf = nullptr; g_menu.tbufSize = 0; }
        for (int s = 0; s < MenuPlayer::kSlots; ++s)
        {
            std::vector<unsigned char>().swap(g_menu.slot[s].pixels);
            g_menu.slotFor[s] = -1;
        }
        std::vector<unsigned char>().swap(g_menu.composite.pixels);
        g_menu.width = g_menu.height = 0;
    }

    // 主菜单「隐藏界面」开关（闭眼按钮 / F1 / Ctrl+Z 都能翻它）。
    // 做法是每帧把**其它**按钮的 rect 清 0（不画也不命中），位置比例（kDefs 里的 xRatio/yRatio）
    // 一个字都不改 —— 下一帧 LayoutMenuButtons 照常按比例算回来，所以随时能恢复，
    // 不会像"把比例写成 -1000"那样把唯一的位置数据源毁掉。
    // 闭眼按钮自己永不隐藏，否则屏幕上就没有回来的入口了。
    bool g_menuUiHidden = false;
    const int kMenuEyeIndex = 5;   // kDefs 里 crossed-eye 的下标

    // 一帧菜单 = 当前动画帧（拷进 composite）+ 9 个图标按钮
    ImageData& CompositeMenuFrame(const ImageData& src, const std::vector<SDL5::MenuButton>& buttons,
                                  int layoutW, int layoutH)
    {
        if ((int)g_menu.composite.width != src.width || (int)g_menu.composite.height != src.height ||
            g_menu.composite.pixels.size() != src.pixels.size())
        {
            g_menu.composite.width = src.width;
            g_menu.composite.height = src.height;
            g_menu.composite.channels = src.channels;
            g_menu.composite.pixels.resize(src.pixels.size());
        }
        std::memcpy(g_menu.composite.pixels.data(), src.pixels.data(), src.pixels.size());

        // 按钮 rect 是按「菜单内容矩形」(layoutW×layoutH，已扣掉上屏黑边) 排的，
        // 而合成画布跟着菜单帧尺寸走（720p 版是 1280×720）→ 这里按比例缩一次，
        // kx = 帧宽/内容宽 = 1/fitS，缩完再上屏恰好抵消，屏幕上按钮才是设计尺寸、位置也对得上。
        // 16:9 下 layoutW 就是窗口宽度，kx = 1.5（1080p），和以前一致。
        const float kx = (layoutW > 0) ? (float)g_menu.composite.width / (float)layoutW : 1.0f;
        const float ky = (layoutH > 0) ? (float)g_menu.composite.height / (float)layoutH : 1.0f;

        for (const SDL5::MenuButton& b : buttons)
            if (!b.iconPixels.empty())
            {
                SDL5::MenuButton sc = b;
                sc.rect.x *= kx;
                sc.rect.y *= ky;
                sc.rect.w *= kx;
                sc.rect.h *= ky;

                // 按下反馈：pressAnim 从 1 衰减到 0，比例 1 - (1-0.88)*p²（按下瞬间 88%，随后二次曲线回弹）
                if (sc.pressAnim > 0.0f)
                {
                    const float p = std::min(sc.pressAnim, 1.0f);
                    const float s = 1.0f - (1.0f - SDL5::kPressSquash) * p * p;
                    const float cx = sc.rect.x + sc.rect.w * 0.5f;
                    const float cy = sc.rect.y + sc.rect.h * 0.5f;
                    sc.rect.w *= s;
                    sc.rect.h *= s;
                    sc.rect.x = cx - sc.rect.w * 0.5f;
                    sc.rect.y = cy - sc.rect.h * 0.5f;
                }

                SDL5::BlendMenuButton(g_menu.composite.pixels.data(), g_menu.composite.width,
                                      g_menu.composite.height, sc);
            }

        return g_menu.composite;
    }

    // 取下一帧做合成：有新帧就 memcpy + 贴按钮；还没解出来就保持上一张（画面不闪）
    bool PullMenuFrame(const std::vector<SDL5::MenuButton>& buttons, int layoutW, int layoutH)
    {
        if (g_menu.frameLimit <= 0) return false;
        std::unique_lock<std::mutex> lk(g_menu.framesMutex);
        if (g_menu.produced <= g_menu.used) return false;          // 解码还没跟上

        const int n = g_menu.used;
        const int s = n % MenuPlayer::kSlots;
        if (g_menu.slotFor[s] != n)                                // 这张缺图：跳过，别停住
        {
            ++g_menu.used;
            g_menu.frameCv.notify_all();
            return false;
        }

        CompositeMenuFrame(g_menu.slot[s], buttons, layoutW, layoutH);
        ++g_menu.used;
        g_menu.frameCv.notify_all();
        return true;
    }

    // ---------------- 无菜单帧时的占位画布 ----------------
    // 新工程（Evil Paper Man）不带动画帧素材，g_menu.composite 会一直是空的：
    // 主菜单就会整屏黑，按钮只剩命中区、看不见。这里造一张 1280×720 的竖向渐变
    // 当"第 0 帧"，按钮照样按 1280/窗口宽 的比例合成进去 —— 和真实 720p 帧完全同一套流程，
    // 所以将来把美术帧换回来时这段自动被跳过（HasComposite() 为真）。
    ImageData MakeMenuPlaceholder()
    {
        const int W = 1280, H = 720;
        ImageData img;
        img.width = W;
        img.height = H;
        img.channels = 4;
        img.pixels.assign((size_t)W * (size_t)H * 4u, 0);

        for (int y = 0; y < H; ++y)
        {
            const float v = (float)y / (float)(H - 1);            // 0 顶 → 1 底
            const float r0 = 16.0f + 30.0f * v;                   // 上深下略亮：暗蓝 → 灰蓝
            const float g0 = 20.0f + 34.0f * v;
            const float b0 = 32.0f + 52.0f * v;
            uint8_t* row = img.pixels.data() + (size_t)y * (size_t)W * 4u;
            for (int x = 0; x < W; ++x)
            {
                const float nx = (float)x / (float)(W - 1) - 0.5f;
                const float vig = 1.0f - 0.45f * (nx * nx * 4.0f);  // 两侧压暗，像个舞台
                row[(size_t)x * 4u + 0u] = (uint8_t)std::clamp(r0 * vig, 0.0f, 255.0f);
                row[(size_t)x * 4u + 1u] = (uint8_t)std::clamp(g0 * vig, 0.0f, 255.0f);
                row[(size_t)x * 4u + 2u] = (uint8_t)std::clamp(b0 * vig, 0.0f, 255.0f);
                row[(size_t)x * 4u + 3u] = 255;
            }
        }
        return img;
    }

    // ---------------- 齿轮占位图标（SET.png 缺失时用） ----------------
    // 和主菜单那 9 张图标同规格：256×256 RGBA，白色 + alpha 遮罩。
    // 交给 SDL5::BuildMenuButtonTextures 走"平时只有白色剪影、悬停浮出淡蓝底板"那套烘焙，
    // 所以本仓不带美术素材时，游戏内右上角的齿轮照样看得见、点得着。
    ImageData MakeGearIcon(int size = 256)
    {
        ImageData img;
        img.width = size;
        img.height = size;
        img.channels = 4;
        img.pixels.assign((size_t)size * (size_t)size * 4u, 0);

        const float cx = (float)size * 0.5f;
        const float cy = (float)size * 0.5f;
        const float rHub   = (float)size * 0.135f;   // 中心孔半径
        const float rBody  = (float)size * 0.300f;   // 轮盘半径
        const float rTooth = (float)size * 0.445f;   // 齿尖半径
        const float kTeeth = 8.0f;                   // 8 个齿
        const float kTwoPi = 6.2831853f;
        const int S = 3;                             // 每像素 3×3 超采样，抗锯齿

        for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
        {
            int cov = 0;
            for (int sy = 0; sy < S; ++sy)
            for (int sx = 0; sx < S; ++sx)
            {
                const float px = (float)x + ((float)sx + 0.5f) / (float)S - cx;
                const float py = (float)y + ((float)sy + 0.5f) / (float)S - cy;
                const float r = std::sqrt(px * px + py * py);

                if (r < rHub) continue;                      // 中心孔：透明
                if (r <= rBody) { ++cov; continue; }         // 轮盘：实心
                if (r > rTooth) continue;                    // 齿外：透明

                // 齿：把一圈切成 kTeeth 等分，每份中间 40% 是齿（两边留空当齿槽）
                const float t = std::atan2(py, px) / (kTwoPi / kTeeth);
                const float f = t - std::floor(t);
                if (f < 0.30f || f > 0.70f) continue;
                ++cov;
            }
            if (cov == 0) continue;

            uint8_t* p = img.pixels.data() + ((size_t)y * (size_t)size + (size_t)x) * 4u;
            p[0] = 255;
            p[1] = 255;
            p[2] = 255;
            p[3] = (uint8_t)std::clamp((float)cov / (float)(S * S) * 255.0f, 0.0f, 255.0f);
        }
        return img;
    }

    // ---------------- 设置页（齿轮图标打开）：文字层缓存 + 每帧混合 ----------------
    // 文字用 SDL_ttf 光栅化成贴图再 blit 到透明画布上（和 "Hello world" 那条路径完全一样），
    // 只构建一次，尺寸变了才重建；每帧只需要把这张画布 alpha 混合到菜单帧上。
    TTF_Font* g_settingsFont = nullptr;
    TTF_Font* g_settingsHintFont = nullptr;        // 底部提示用的小号字（设计尺寸 30px）
    SDL_Surface* g_settingsSurface = nullptr;
    SDL_Surface* g_tipSurface = nullptr;           // 点"查看"后弹的版本提示条
    SDL_Surface* g_hudSurface = nullptr;           // 画面内的占用小字（游戏左下角 / 主菜单右下角）
    std::string  g_hudText;                        // 这张画布对应的那行字，没变就不重建
    TTF_Font*    g_hudFont = nullptr;
    // 游戏内 HUD 的悬浮提示（头像 / 血条）：和占用小字同一套画法，但自己缓存一张画布，
    // 免得和每秒跳数字的 g_hudSurface 互相顶掉、每帧重烘。
    SDL_Surface* g_hoverTipSurface = nullptr;
    std::string  g_hoverTipText;
    // 游戏内世界时钟（齿轮左边那块「第 N 天 HH:MM」）：同样自己一份画布缓存，
    // 只有文字变了（跨过一分钟 / 暂停状态切换）才重烘 + 重传纹理
    SDL_Surface* g_clockSurface = nullptr;
    std::string  g_clockText;
    // 主菜单那份 HUD 单独一套：合成帧只有 1280×720，26px 直接画进去会被整帧放大 1.5× 上屏，
    // 所以按 uiScale 另开一档 26*k 的字；游戏内那个纹理仍用上面的 26px 原尺寸，互不影响
    SDL_Surface* g_menuHudSurface = nullptr;
    std::string  g_menuHudText;
    TTF_Font*    g_menuHudFont = nullptr;
    float        g_menuHudScale = -1.0f;           // 菜单这份字号对应的缩放
    // 主菜单右上角那行字体署名（得意黑 = SIL OFL 1.1，随分发要带版权与许可声明）。
    // 和左上角占用小字一样是「一张画布 + 深底 + 1px 描边」，只是自己单独一份，
    // 免得被每秒跳数字的占用小字顶掉每帧重烘。
    SDL_Surface* g_creditsSurface = nullptr;
    TTF_Font*    g_creditsFont = nullptr;
    float        g_creditsScale = -1.0f;           // 这号署名字对应的缩放
    float        g_creditsSurfaceScale = -2.0f;    // 这张画布是用哪个缩放烘的
    bool         g_ttfReady = false;               // TTF_Init + 字体路径只做一次
    std::string  g_fontPath;                       // FindSettingsFontPath 命中的那份字体
    float        g_settingsFontScale = -1.0f;      // 当前字号对应的缩放（帧宽 / 窗口像素宽）
    float        g_tipFontScale = -1.0f;           // 版本提示条那张表面用的是哪个缩放
    int g_settingsW = 0;
    int g_settingsH = 0;
    int g_settingsRev = -1;                        // 和 Window_debug::M_settingsRev 对比

    // 找中文字体：按「部署目录 → 源码树相对路径 → 绝对路径兜底」依次试，
    // 命中第一个存在的就返回；全都没有返回空串（调用方据此跳过文字绘制）
    static std::string FindSettingsFontPath()
    {
        namespace fs = std::filesystem;
        const std::string candidates[] =
        {
            "OutPut/resources/Font/SmileySans-Oblique.ttf",
            "resources/Font/SmileySans-Oblique.ttf",
            "../../../resources/Font/SmileySans-Oblique.ttf",
            "D:/Evil Paper Man/OutPut/resources/Font/SmileySans-Oblique.ttf",
        };
        for (const std::string& p : candidates)
            if (fs::exists(p)) return p;
        return std::string();
    }

    // 保证设置页两档字体可用（46px 正文 / 30px 提示）。
    // TTF 库 + 字体路径只准备一次（设置页 / HUD 小字共用）
    static bool EnsureTtf()
    {
        if (g_ttfReady) return true;

        g_fontPath = FindSettingsFontPath();
        if (g_fontPath.empty())
        {
            SDL_Log("[settings] 找不到字体文件，设置页文字不显示");
            return false;
        }
        if (!TTF_Init())
        {
            SDL_Log("[settings] TTF_Init 失败: %s", SDL_GetError());
            return false;
        }
        g_ttfReady = true;
        return true;
    }

    // 设置页字体。46px（正文）/ 30px（提示）是「1920 宽窗口」下的设计字号，
    // 但真正被画进去的是菜单合成帧（720p 动画 = 1280×720），所以字号要乘 scale
    // （= 帧宽 / 窗口像素宽，1080p 窗口是 0.667）。不缩就会出现「字按 1.5× 画进
    // 1280 宽的画布」——右列被裁、第 5/6 行跑到画外、滑块也跟着错位。
    static bool EnsureSettingsFont(float scale = 1.0f)
    {
        if (scale <= 0.0f) scale = 1.0f;
        if (g_settingsFont && std::fabs(g_settingsFontScale - scale) < 0.01f) return true;

        if (!EnsureTtf()) return false;

        // 窗口尺寸变了（720p ↔ 1080p）→ 字号跟着换，旧的先关掉
        if (g_settingsFont) { TTF_CloseFont(g_settingsFont); g_settingsFont = nullptr; }
        if (g_settingsHintFont) { TTF_CloseFont(g_settingsHintFont); g_settingsHintFont = nullptr; }
        g_settingsFontScale = scale;

        g_settingsFont = TTF_OpenFont(g_fontPath.c_str(), 46.0f * scale);
        g_settingsHintFont = TTF_OpenFont(g_fontPath.c_str(), 30.0f * scale);   // 提示小字（失败不影响主文字）
        if (!g_settingsFont)
        {
            SDL_Log("[settings] TTF_OpenFont 失败: %s", SDL_GetError());
            return false;
        }
        return true;
    }

    // 描边文字：先黑后白，白字压在一圈偏移的黑字上，亮画面上也读得清。
    // align：0 左对齐 / 1 右对齐 / 2 居中（都相对 penX）。
    // outline 是描边半径（像素）：偏移网格共 (2r+1)² 个位置，去掉中心那一个，
    // 所以 outline=2 时实际盖 24 张黑字（不是注释里说的 8 张，那是 outline=1 的情形）。
    static void DrawTextOutlinedWith(SDL_Surface* canvas, TTF_Font* font, const char* text,
                                     int penX, int penY, int align, SDL_Color color, int outline)
    {
        if (!canvas || !font || !text || !text[0]) return;

        SDL_Color ink{ 10, 12, 18, 255 };
        SDL_Surface* sWhite = TTF_RenderText_Blended(font, text, 0, color);
        if (!sWhite) return;

        int x = penX;
        if (align == 1) x = penX - sWhite->w;
        else if (align == 2) x = penX - sWhite->w / 2;

        SDL_Surface* sInk = (outline > 0) ? TTF_RenderText_Blended(font, text, 0, ink) : nullptr;
        if (sInk)
        {
            SDL_SetSurfaceBlendMode(sInk, SDL_BLENDMODE_BLEND);
            // 在 [-r, +r] 的方形网格里逐点盖黑字，跳过中心（中心留给白字），
            // 叠出来就是一圈均匀的黑边
            for (int oy = -outline; oy <= outline; ++oy)
                for (int ox = -outline; ox <= outline; ++ox)
                {
                    if (!ox && !oy) continue;
                    SDL_Rect dst{ x + ox, penY + oy, 0, 0 };
                    SDL_BlitSurface(sInk, nullptr, canvas, &dst);
                }
            SDL_DestroySurface(sInk);
        }

        SDL_SetSurfaceBlendMode(sWhite, SDL_BLENDMODE_BLEND);
        SDL_Rect dst{ x, penY, 0, 0 };
        SDL_BlitSurface(sWhite, nullptr, canvas, &dst);
        SDL_DestroySurface(sWhite);
    }

    // 设置页正文：46px 冷白 + 2px 黑描边
    static void DrawTextOutlined(SDL_Surface* canvas, const char* text, int penX, int penY, int align)
    {
        DrawTextOutlinedWith(canvas, g_settingsFont, text, penX, penY, align,
                             SDL_Color{ 236, 242, 255, 255 }, 2);
    }

    // 底部提示 / 版本条用的小字：淡一点、描边细一圈
    static void DrawHintText(SDL_Surface* canvas, const char* text, int penX, int penY, int align)
    {
        DrawTextOutlinedWith(canvas, g_settingsHintFont, text, penX, penY, align,
                             SDL_Color{ 205, 216, 238, 255 }, 1);
    }

    // ---------------- 画面内的占用小字（HUD） ----------------
    // 一行「CPU 型号 | 显存 | 内存」，26px 白字 + 1px 暗描边，亮背景上也读得清。
    // 主菜单把它混进 CPU 帧的右下角（左下角被图标占着）；游戏里把它传成一张小纹理贴左下角。
    static bool EnsureHudFont()
    {
        if (g_hudFont) return true;
        if (!EnsureTtf()) return false;                       // 字体库 / 字体路径都复用设置页那套

        g_hudFont = TTF_OpenFont(g_fontPath.c_str(), 26.0f);
        if (!g_hudFont) SDL_Log("[hud] 小字字体打开失败: %s", SDL_GetError());
        return g_hudFont != nullptr;
    }

    // 同一条字复用同一张画布；文字变了（每秒的占用数字在跳）才重画
    static SDL_Surface* BuildHudSurface(const std::string& text)
    {
        if (text.empty() || !EnsureHudFont()) return nullptr;
        if (g_hudSurface && g_hudText == text) return g_hudSurface;

        if (g_hudSurface) { SDL_DestroySurface(g_hudSurface); g_hudSurface = nullptr; }

        int tw = 0, th = 0;
        if (!TTF_GetStringSize(g_hudFont, text.c_str(), 0, &tw, &th)) return nullptr;

        const int margin = 6;                                  // 给 1px 描边留白
        g_hudSurface = SDL_CreateSurface(tw + margin * 2, th + margin * 2, SDL_PIXELFORMAT_RGBA32);
        if (!g_hudSurface) return nullptr;
        // 半透明深底：主菜单的动画画面很花，纯描边字压在彩图上不好读
        SDL_FillSurfaceRect(g_hudSurface, nullptr, SDL_MapSurfaceRGBA(g_hudSurface, 10, 12, 20, 170));

        DrawTextOutlinedWith(g_hudSurface, g_hudFont, text.c_str(), margin, margin, 0,
                             SDL_Color{ 226, 236, 255, 255 }, 1);
        g_hudText = text;
        return g_hudSurface;
    }

    // 主菜单那份 HUD 的字号：换分辨率（合成帧尺寸变了）就按新的 k 重开一档
    static bool EnsureMenuHudFont(float scale)
    {
        const float k = (scale > 0.0f) ? scale : 1.0f;
        if (g_menuHudFont && std::fabs(g_menuHudScale - k) < 0.01f) return true;
        if (!EnsureTtf()) return false;

        if (g_menuHudFont) { TTF_CloseFont(g_menuHudFont); g_menuHudFont = nullptr; }
        g_menuHudScale = k;

        float px = 26.0f * k;                       // 1280 帧里 17.3px，放大 1.5× 后屏幕上正好 26px
        if (px < 10.0f) px = 10.0f;
        g_menuHudFont = TTF_OpenFont(g_fontPath.c_str(), px);
        if (!g_menuHudFont) SDL_Log("[hud] 菜单小字字体打开失败: %s", SDL_GetError());
        return g_menuHudFont != nullptr;
    }

    // 和 BuildHudSurface 同一套画法，只是字号 / 留白 / 内缩都乘了 k
    static SDL_Surface* BuildMenuHudSurface(const std::string& text, float scale)
    {
        if (text.empty()) return nullptr;
        const float k = (scale > 0.0f) ? scale : 1.0f;
        const bool scaleChanged = !g_menuHudSurface || std::fabs(g_menuHudScale - k) >= 0.01f;
        if (!EnsureMenuHudFont(k)) return nullptr;
        if (!scaleChanged && g_menuHudText == text) return g_menuHudSurface;

        if (g_menuHudSurface) { SDL_DestroySurface(g_menuHudSurface); g_menuHudSurface = nullptr; }

        int tw = 0, th = 0;
        if (!TTF_GetStringSize(g_menuHudFont, text.c_str(), 0, &tw, &th)) return nullptr;

        int margin = (int)(6.0f * k);               // 给描边留白，跟着字号一起缩
        if (margin < 3) margin = 3;

        g_menuHudSurface = SDL_CreateSurface(tw + margin * 2, th + margin * 2, SDL_PIXELFORMAT_RGBA32);
        if (!g_menuHudSurface) return nullptr;
        SDL_FillSurfaceRect(g_menuHudSurface, nullptr, SDL_MapSurfaceRGBA(g_menuHudSurface, 10, 12, 20, 170));

        DrawTextOutlinedWith(g_menuHudSurface, g_menuHudFont, text.c_str(), margin, margin, 0,
                             SDL_Color{ 226, 236, 255, 255 }, 1);
        g_menuHudText = text;
        return g_menuHudSurface;
    }

    // ---------------- 主菜单右上角：字体署名（OFL 义务） ----------------
    // 得意黑是按 SIL OFL 1.1 用的，随软件分发必须带版权行与许可声明。
    // 一整页"关于"太重，就一行 20px 小字贴在右上角；条款全文已经落在
    // resources/licenses/THIRD_PARTY_NOTICES.txt（最后一章）。
    // 位置选右上角：右下角是动画自带字幕、左下角是图标排、左上角已给占用小字占了。
    static const char* kCreditsLine = "得意黑 Smiley Sans  © atelierAnchor, SIL OFL 1.1";

    static bool EnsureCreditsFont(float scale)
    {
        const float k = (scale > 0.0f) ? scale : 1.0f;
        if (g_creditsFont && std::fabs(g_creditsScale - k) < 0.01f) return true;
        if (!EnsureTtf()) return false;

        if (g_creditsFont) { TTF_CloseFont(g_creditsFont); g_creditsFont = nullptr; }
        g_creditsScale = k;

        float px = 20.0f * k;                     // 屏幕上 20px，比左上角那行 26px 的占用小字小一号
        if (px < 9.0f) px = 9.0f;
        g_creditsFont = TTF_OpenFont(g_fontPath.c_str(), px);
        if (!g_creditsFont) SDL_Log("[credits] 署名小字字体打开失败: %s", SDL_GetError());
        return g_creditsFont != nullptr;
    }

    static SDL_Surface* BuildMenuCreditSurface(float scale)
    {
        const float k = (scale > 0.0f) ? scale : 1.0f;
        if (!EnsureCreditsFont(k)) return nullptr;
        if (g_creditsSurface && std::fabs(g_creditsSurfaceScale - k) < 0.01f) return g_creditsSurface;

        if (g_creditsSurface) { SDL_DestroySurface(g_creditsSurface); g_creditsSurface = nullptr; }

        int tw = 0, th = 0;
        if (!TTF_GetStringSize(g_creditsFont, kCreditsLine, 0, &tw, &th)) return nullptr;

        int padX = (int)(10.0f * k + 0.5f);       // 给 1px 描边 + 一点内边距
        if (padX < 4) padX = 4;
        int padY = (int)(5.0f * k + 0.5f);
        if (padY < 2) padY = 2;

        g_creditsSurface = SDL_CreateSurface(tw + padX * 2, th + padY * 2, SDL_PIXELFORMAT_RGBA32);
        if (!g_creditsSurface) return nullptr;
        // 半透明深底：动画画面很花，纯描边字压上去读不清（和占用小字同一个色）
        SDL_FillSurfaceRect(g_creditsSurface, nullptr,
                            SDL_MapSurfaceRGBA(g_creditsSurface, 10, 12, 20, 150));

        DrawTextOutlinedWith(g_creditsSurface, g_creditsFont, kCreditsLine, padX, padY, 0,
                             SDL_Color{ 205, 216, 238, 235 }, 1);
        g_creditsSurfaceScale = k;
        return g_creditsSurface;
    }

    // ---- 左上角头像右边那三条圆角状态条：CPU 烘一张透明底位图，交给 material 6 的屏幕方片 ----
    // 尺寸是 1080p 下的设计值：高 15、间距 9、圆角 5、黑边 2px；最上面那条 460 长，
    // 下面两条一样长、都是最上面那条的 2/3（306）。每个像素 4×4 超采样，圆角 / 边框带抗锯齿。
    // hpRatio（0..1）只影响最上面那条：黑边和"空槽"始终占满 460，粉色只填到这一比例那么长，
    // 所以生命值一掉，血条一眼就能看出短了。下面两条不读比例，永远满格。
    static ImageData BuildTopBarsImage(float hpRatio = 1.0f)
    {
        const int kBarH = 15, kGap = 9, kRadius = 5, kBorder = 2;
        const int kTopW = 460;
        const int kSubW = (kTopW * 2 + 1) / 3;             // 306，2/3 取整
        const int W = kTopW;
        const int H = kBarH * 3 + kGap * 2;                // 63

        const float hp = std::min(std::max(hpRatio, 0.0f), 1.0f);
        // 粉色填到的 x（含 2px 黑边内缩）：0 时全空，1 时贴到右内沿
        const float xCut = (float)kBorder + ((float)kTopW - 2.0f * (float)kBorder) * hp;
        const unsigned char kSlot[3] = { 58, 44, 52 };     // 空槽色（暗玫红）

        ImageData img;
        img.width = W;
        img.height = H;
        img.channels = 4;
        img.pixels.assign((size_t)W * (size_t)H * 4u, 0);

        struct Bar { int w; unsigned char c0[3]; unsigned char c1[3]; bool grad; };
        const Bar bars[3] =
        {
            { kTopW, { 255, 168, 202 }, { 255, 168, 202 }, false },   // 0 粉
            { kSubW, {  26, 170, 190 }, { 176, 246, 248 }, true  },   // 1 渐青（左深右浅）
            { kSubW, { 138,  90,  54 }, { 138,  90,  54 }, false },   // 2 棕
        };

        const int S = 4;                                   // 每像素 4×4 采样
        const int total = S * S;

        for (int b = 0; b < 3; ++b)
        {
            const int y0 = b * (kBarH + kGap);
            const int x1 = bars[b].w;
            const int yEnd = y0 + kBarH;
            const float cx = (float)x1 * 0.5f;
            const float cy = (float)(y0 + yEnd) * 0.5f;
            const float hw = (float)x1 * 0.5f - (float)kRadius;
            const float hh = (float)kBarH * 0.5f - (float)kRadius;

            for (int y = y0; y < yEnd; ++y)
            for (int x = 0; x < x1; ++x)
            {
                int covFill = 0, covEdge = 0;
                float rSum = 0.0f, gSum = 0.0f, bSum = 0.0f;

                for (int sy = 0; sy < S; ++sy)
                for (int sx = 0; sx < S; ++sx)
                {
                    const float px = (float)x + ((float)sx + 0.5f) / (float)S;
                    const float py = (float)y + ((float)sy + 0.5f) / (float)S;

                    // 圆角矩形的有符号距离：<0 在里面
                    const float qx = std::fabs(px - cx) - hw;
                    const float qy = std::fabs(py - cy) - hh;
                    const float ox = std::max(qx, 0.0f);
                    const float oy = std::max(qy, 0.0f);
                    const float d = std::sqrt(ox * ox + oy * oy)
                                  + std::min(std::max(qx, qy), 0.0f) - (float)kRadius;

                    if (d >= 0.0f) continue;                       // 圆角外面
                    if (d > -(float)kBorder) { ++covEdge; continue; }   // 黑边那一圈

                    ++covFill;
                    float t = bars[b].grad ? (px - 0.0f) / (float)x1 : 0.0f;
                    t = std::min(std::max(t, 0.0f), 1.0f);
                    float cr = (float)bars[b].c0[0] + ((float)bars[b].c1[0] - (float)bars[b].c0[0]) * t;
                    float cg = (float)bars[b].c0[1] + ((float)bars[b].c1[1] - (float)bars[b].c0[1]) * t;
                    float cb = (float)bars[b].c0[2] + ((float)bars[b].c1[2] - (float)bars[b].c0[2]) * t;

                    // 最上面那条：粉色只在 xCut 左边，右边是空槽
                    if (b == 0 && px > xCut)
                    {
                        cr = (float)kSlot[0];
                        cg = (float)kSlot[1];
                        cb = (float)kSlot[2];
                    }

                    rSum += cr;
                    gSum += cg;
                    bSum += cb;
                }

                const int cov = covFill + covEdge;
                if (cov <= 0) continue;

                // 描边按纯黑算：填充色和 0 按各覆盖数加权
                const float fr = (covFill > 0) ? rSum / (float)covFill : 0.0f;
                const float fg = (covFill > 0) ? gSum / (float)covFill : 0.0f;
                const float fb = (covFill > 0) ? bSum / (float)covFill : 0.0f;

                unsigned char* d = img.pixels.data() + ((size_t)y * (size_t)W + (size_t)x) * 4u;
                d[0] = (unsigned char)((fr * (float)covFill + 0.0f) / (float)cov);
                d[1] = (unsigned char)((fg * (float)covFill + 0.0f) / (float)cov);
                d[2] = (unsigned char)((fb * (float)covFill + 0.0f) / (float)cov);
                d[3] = (unsigned char)((255 * cov + total / 2) / total);
            }
        }

        return img;
    }

    // 血条纹理的建立 / 重烘：比例没变就直接返回（每帧调用也没开销），变了才重传一张
    static float g_topBarsRatio = -1.0f;      // 上次烘位图时用的生命值比例
    static void UploadTopBars(SDL_GPUDevice* device, float hpRatio)
    {
        if (!device) return;
        const float hp = std::min(std::max(hpRatio, 0.0f), 1.0f);
        if (g_topBarsTexture && std::fabs(g_topBarsRatio - hp) < 0.001f) return;

        ImageData bars = BuildTopBarsImage(hp);
        if (bars.pixels.empty()) return;

        SDL_GPUTexture* tex = nullptr;
        if (!EnGine::CreateAndUploadTexture(device, bars, tex)) return;
        if (g_topBarsTexture) SDL_ReleaseGPUTexture(device, g_topBarsTexture);
        g_topBarsTexture = tex;
        g_topBarsW = bars.width;
        g_topBarsH = bars.height;
        g_topBarsRatio = hp;
    }

    // 游戏里用：这张画布逐行拷成 ImageData，再换掉上一张 HUD 纹理（每秒最多一次，别每秒几百张漏显存）
    static void UploadHudTexture(SDL_GPUDevice* device, const std::string& text)

    {
        if (!device) return;
        SDL_Surface* s = BuildHudSurface(text);
        if (!s) return;

        ImageData img;
        img.width = s->w;
        img.height = s->h;
        img.channels = 4;
        img.pixels.resize((size_t)s->w * (size_t)s->h * 4u);
        const Uint8* src = (const Uint8*)s->pixels;
        for (int r = 0; r < s->h; ++r)
            std::memcpy(img.pixels.data() + (size_t)r * (size_t)s->w * 4u,
                        src + (size_t)r * (size_t)s->pitch, (size_t)s->w * 4u);

        if (g_hudTexture) { SDL_ReleaseGPUTexture(device, g_hudTexture); g_hudTexture = nullptr; }
        if (!EnGine::CreateAndUploadTexture(device, img, g_hudTexture)) return;
        g_hudW = s->w;
        g_hudH = s->h;
    }

    // ---- 悬浮提示（游戏内）：鼠标压在头像 / 最上面那条血条上时，头像下方出现一行字 ----
    // 画法和占用小字完全一致（26px 白字 + 1px 深描边 + 半透明深底），只是自己一份缓存：
    // 文字换了才重烘 surface，再重传一张纹理。
    static SDL_Surface* BuildHoverTipSurface(const std::string& text)
    {
        if (text.empty() || !EnsureHudFont()) return nullptr;
        if (g_hoverTipSurface && g_hoverTipText == text) return g_hoverTipSurface;

        if (g_hoverTipSurface) { SDL_DestroySurface(g_hoverTipSurface); g_hoverTipSurface = nullptr; }

        int tw = 0, th = 0;
        if (!TTF_GetStringSize(g_hudFont, text.c_str(), 0, &tw, &th)) return nullptr;

        const int margin = 6;                                  // 给 1px 描边留白
        g_hoverTipSurface = SDL_CreateSurface(tw + margin * 2, th + margin * 2, SDL_PIXELFORMAT_RGBA32);
        if (!g_hoverTipSurface) return nullptr;
        SDL_FillSurfaceRect(g_hoverTipSurface, nullptr, SDL_MapSurfaceRGBA(g_hoverTipSurface, 10, 12, 20, 190));

        DrawTextOutlinedWith(g_hoverTipSurface, g_hudFont, text.c_str(), margin, margin, 0,
                             SDL_Color{ 226, 236, 255, 255 }, 1);
        g_hoverTipText = text;
        return g_hoverTipSurface;
    }

    static void UploadHoverTipTexture(SDL_GPUDevice* device, const std::string& text)
    {
        if (!device || text.empty()) return;
        SDL_Surface* s = BuildHoverTipSurface(text);
        if (!s) return;

        ImageData img;
        img.width = s->w;
        img.height = s->h;
        img.channels = 4;
        img.pixels.resize((size_t)s->w * (size_t)s->h * 4u);
        const Uint8* src = (const Uint8*)s->pixels;
        for (int r = 0; r < s->h; ++r)
            std::memcpy(img.pixels.data() + (size_t)r * (size_t)s->w * 4u,
                        src + (size_t)r * (size_t)s->pitch, (size_t)s->w * 4u);

        if (g_tipTexture) { SDL_ReleaseGPUTexture(device, g_tipTexture); g_tipTexture = nullptr; }
        if (!EnGine::CreateAndUploadTexture(device, img, g_tipTexture)) return;
        g_tipW = s->w;
        g_tipH = s->h;
    }

    // ---- 世界时钟（游戏内 HUD，齿轮左边）：第 N 天 + 24 小时制钟点，暂停时后缀「（暂停）」 ----
    // 画法和悬浮提示同一套（26px 白字 + 1px 深描边 + 半透明深底），底色比提示略亮一点，
    // 因为它是常驻的，太黑会像"缺一块"。文字位图只在字符串变化时重烘。
    static SDL_Surface* BuildClockSurface(const std::string& text)
    {
        if (text.empty() || !EnsureHudFont()) return nullptr;
        if (g_clockSurface && g_clockText == text) return g_clockSurface;

        if (g_clockSurface) { SDL_DestroySurface(g_clockSurface); g_clockSurface = nullptr; }

        int tw = 0, th = 0;
        if (!TTF_GetStringSize(g_hudFont, text.c_str(), 0, &tw, &th)) return nullptr;

        const int padX = 12;                                   // 左右留白（比提示宽一点，像一块牌子）
        const int padY = 6;
        g_clockSurface = SDL_CreateSurface(tw + padX * 2, th + padY * 2, SDL_PIXELFORMAT_RGBA32);
        if (!g_clockSurface) return nullptr;
        SDL_FillSurfaceRect(g_clockSurface, nullptr,
                            SDL_MapSurfaceRGBA(g_clockSurface, 16, 20, 30, 205));

        DrawTextOutlinedWith(g_clockSurface, g_hudFont, text.c_str(), padX, padY, 0,
                             SDL_Color{ 236, 242, 255, 255 }, 1);
        g_clockText = text;
        return g_clockSurface;
    }

    static void UploadClockTexture(SDL_GPUDevice* device, const std::string& text)
    {
        if (!device || text.empty()) return;
        SDL_Surface* s = BuildClockSurface(text);
        if (!s) return;

        ImageData img;
        img.width = s->w;
        img.height = s->h;
        img.channels = 4;
        img.pixels.resize((size_t)s->w * (size_t)s->h * 4u);
        const Uint8* src = (const Uint8*)s->pixels;
        for (int r = 0; r < s->h; ++r)
            std::memcpy(img.pixels.data() + (size_t)r * (size_t)s->w * 4u,
                        src + (size_t)r * s->pitch, (size_t)s->w * 4u);

        if (g_clockTexture) { SDL_ReleaseGPUTexture(device, g_clockTexture); g_clockTexture = nullptr; }
        if (!EnGine::CreateAndUploadTexture(device, img, g_clockTexture)) return;
        g_clockW = s->w;
        g_clockH = s->h;
    }

    // 菜单帧在窗口里实际显示的那块矩形：和 PresentMenuFrameCPU 的 aspect-fit 完全同一套公式
    // （s = min(pxW/帧宽, pxH/帧高)，居中，多出来的部分上下或左右留黑边）。
    // 16:9 窗口里 dx=dy=0、s = pxH/720，和以前按整窗排是等价的；非 16:9 才有黑边。
    static void GetMenuContentRect(int pxW, int pxH, int& cx, int& cy, int& cw, int& ch, float& fitS)
    {
        const int fw = (g_menu.composite.width  > 0) ? (int)g_menu.composite.width  : 1280;
        const int fh = (g_menu.composite.height > 0) ? (int)g_menu.composite.height : 720;
        fitS = std::min((float)pxW / (float)fw, (float)pxH / (float)fh);
        if (!(fitS > 0.0f)) fitS = 1.0f;
        cw = (int)((float)fw * fitS + 0.5f);
        ch = (int)((float)fh * fitS + 0.5f);
        cx = (pxW - cw) / 2;
        cy = (pxH - ch) / 2;
    }

    // 设置页的坐标空间 = 菜单合成帧，不是窗口像素。
    // 合成帧是 720p 动画帧（1280×720），最后 aspect-fit 上屏（1920×1080 = 1.5×，非 16:9 还带黑边）；
    // 所以叠在上面的 UI 必须按帧尺寸排版、字号也要按 uiScale 缩，否则整块会放大 1.5× 并顶出画布。
    // 现在三个参数都跟「内容矩形」走：
    //   offX/offY = 内容矩形左上角（窗口物理像素），uiScale = 帧宽 / 内容宽（= 1/fitS）
    //   窗口像素 → 帧坐标：frame = (mousePx - off) * uiScale
    // 16:9 时 off=0、uiScale = 帧宽/窗口宽（老值），行为不变。
    static void GetMenuUiSpace(int cx, int cy, int cw, int ch,
                               int& uiW, int& uiH, float& uiScale, int& offX, int& offY)
    {
        uiW = (int)g_menu.composite.width;
        uiH = (int)g_menu.composite.height;
        offX = cx;
        offY = cy;
        if (uiW <= 0 || uiH <= 0) { uiW = cw; uiH = ch; uiScale = 1.0f; return; }
        uiScale = (cw > 0) ? (float)uiW / (float)cw : 1.0f;
    }

    // 设置页的行布局（像素坐标，和滑块共用同一套）
    static void SettingsRowPos(int W, int H, int index, int& xLeft, int& xRight, int& y)
    {
        xLeft = (int)(W * 0.20f);
        xRight = (int)(W * 0.63f);
        y = (int)(H * 0.19f + H * 0.100f * index);
    }

    // ---------------- 两套文案：0 = 中文，1 = English ----------------
    static const char* kRootLeft[2][5] =
    {
        { "音量", "按键绑定", "语言", "手柄绑定", "版本" },
        { "Volume", "Key Bindings", "Language", "Gamepad", "Version" },
    };
    static const char* kRootRight[2][5] =
    {
        { "", "设置", "中文", "设置", "查看" },
        { "", "Setup", "English", "Setup", "View" },
    };
    static const char* kKeysLeft[2][5] =
    {
        { "前进", "后退", "左移", "右移", "撤销" },
        { "Forward", "Back", "Left", "Right", "Undo" },
    };
    static const char* kEditing[2] = { "按下新键…", "Press a key..." };
    static const char* kEditingPad[2] = { "按下手柄按钮…", "Press a button..." };

    // 设置页右列要显示什么：键盘名表 / 手柄按钮表 / 谁正在等输入 / 手柄状态行
    struct SettingsView
    {
        const std::string* binds = nullptr;   // 键盘 5 个显示名
        int editing = -1;                     // 键盘：正在等按键的行
        const int* padBinds = nullptr;        // 手柄 5 个按钮枚举（SDL_GamepadButton）
        int padEditing = -1;                  // 手柄：正在等按钮的行
        const char* padStatus = nullptr;      // 手柄页底部状态行（已连接 / 未检测到）
    };

    static bool BuildSettingsSurface(int W, int H, int rev, int lang, int page, const SettingsView& v,
                                     float fontScale = 1.0f)
    {
        if (W <= 0 || H <= 0) return false;
        if (!EnsureSettingsFont(fontScale)) return false;

        // 语言 / 子页 / 绑定的键名 / 是否在等输入 / 手柄连接状态 / 字号缩放，任何一项变了都要重建
        if (g_settingsSurface && g_settingsW == W && g_settingsH == H && g_settingsRev == rev &&
            std::fabs(g_settingsFontScale - fontScale) < 0.01f)
            return true;

        if (g_settingsSurface) { SDL_DestroySurface(g_settingsSurface); g_settingsSurface = nullptr; }

        g_settingsSurface = SDL_CreateSurface(W, H, SDL_PIXELFORMAT_RGBA32);
        if (!g_settingsSurface)
        {
            SDL_Log("[settings] 创建画布失败: %s", SDL_GetError());
            return false;
        }
        SDL_FillSurfaceRect(g_settingsSurface, nullptr, 0u);   // 全透明底
        g_settingsW = W;
        g_settingsH = H;
        g_settingsRev = rev;

        const int L = (lang == 1) ? 1 : 0;

        int xl = 0, xr = 0, y = 0;
        if (page == 0)
        {
            for (int i = 0; i < 5; ++i)
            {
                SettingsRowPos(W, H, i, xl, xr, y);
                DrawTextOutlined(g_settingsSurface, kRootLeft[L][i], xl, y, 0);
                if (kRootRight[L][i][0] != '\0')
                    DrawTextOutlined(g_settingsSurface, kRootRight[L][i], xr, y, 0);
            }
            SettingsRowPos(W, H, 5, xl, xr, y);
            DrawHintText(g_settingsSurface,
                L ? "Drag the slider to set volume   |   Esc to close"
                  : "拖动滑块调音量   |   Esc 关闭", xl, y, 0);
        }
        else if (page == 1)
        {
            for (int i = 0; i < 5; ++i)
            {
                SettingsRowPos(W, H, i, xl, xr, y);
                DrawTextOutlined(g_settingsSurface, kKeysLeft[L][i], xl, y, 0);
                const char* val = (v.editing == i) ? kEditing[L] : v.binds[i].c_str();
                DrawTextOutlined(g_settingsSurface, val, xr, y, 0);
            }
            SettingsRowPos(W, H, 5, xl, xr, y);
            DrawHintText(g_settingsSurface,
                L ? "Click a key name to rebind   |   Esc to go back"
                  : "点右侧键名可重新绑定   |   Esc 返回", xl, y, 0);
        }
        else
        {
            // 手柄页：左列动作名，右列按钮名；下面两行小字是连接状态 + 操作提示
            for (int i = 0; i < 5; ++i)
            {
                SettingsRowPos(W, H, i, xl, xr, y);
                DrawTextOutlined(g_settingsSurface, kKeysLeft[L][i], xl, y, 0);
                const char* val = (v.padEditing == i) ? kEditingPad[L]
                                                      : SDL5::Gamepad::ButtonName(v.padBinds[i]);
                DrawTextOutlined(g_settingsSurface, val, xr, y, 0);
            }
            SettingsRowPos(W, H, 5, xl, xr, y);
            if (v.padStatus) DrawHintText(g_settingsSurface, v.padStatus, xl, y, 0);
            SettingsRowPos(W, H, 6, xl, xr, y);
            DrawHintText(g_settingsSurface,
                L ? "Click a button name to rebind   |   Esc to go back"
                  : "点右侧按钮名可重新绑定   |   Esc 返回", xl, y, 0);
        }

        SDL_Log("[settings] 设置页文字层已重建（%dx%d, lang=%d, page=%d, 字号 %.2f）",
                W, H, lang, page, fontScale);
        return true;
    }

    // 右列值的实际矩形（外扩 12/10px 当命中范围；12 是 1920 空间的设计值，乘字号缩放落回合成帧）
    static bool SettingsValueRect(int W, int H, int page, int lang, int row,
                                  const SettingsView& v, SDL_Rect& out)
    {
        if (!g_settingsFont) return false;
        if (row < 0 || row >= 5) return false;
        const int L = (lang == 1) ? 1 : 0;

        const char* txt = nullptr;
        if (page == 0) { txt = kRootRight[L][row]; if (!txt[0]) return false; }
        else if (page == 1) { txt = (v.editing == row) ? kEditing[L] : v.binds[row].c_str(); }
        else                { txt = (v.padEditing == row) ? kEditingPad[L]
                                                         : SDL5::Gamepad::ButtonName(v.padBinds[row]); }
        if (!txt || !txt[0]) return false;

        int tw = 0, th = 0;
        if (!TTF_GetStringSize(g_settingsFont, txt, 0, &tw, &th)) return false;

        int xl = 0, xr = 0, y = 0;
        SettingsRowPos(W, H, row, xl, xr, y);
        const float k = (g_settingsFontScale > 0.0f) ? g_settingsFontScale : 1.0f;
        const int padX = (int)(12.0f * k + 0.5f);
        const int padY = (int)(10.0f * k + 0.5f);
        out = SDL_Rect{ xr - padX, y - padY, tw + padX * 2, th + padY * 2 };
        return true;
    }

    // ---------------- 多存档位：Save World/World archive N ----------------
    // 每保存一次就新建一个目录，里面两样东西：
    //   savegame.ini  —— 名字 / 相机位置朝向 / 本局时长 / 时间戳 / 区块数
    //   world.world   —— 当时的区块快照（WRLD v1，和 save/N.world 同一套格式）
    struct SaveSlotInfo
    {
        bool        exists = false;
        int         index = 0;
        std::string dir;
        std::string id;                 // 存档编号：0000-0000-0001 / 0000-0000-0002
        std::string name = "未命名存档";
        float       x = 0.0f, y = 0.0f, z = 0.0f;
        float       yaw = 0.0f, pitch = 0.0f;
        double      playTime = 0.0;
        double      worldTime = -1.0;   // 世界时间（秒，ReadArchive 里由 day/phase 换算好）：-1 = 没有时间信息 → 读档保持当前值
        int         day = 0;            // 第几天（day= / phase= 是主格式）；0 = 这一行不存在
        double      phase = -1.0;       // 日内相位 0..1（0 = 午夜，0.5 = 正午）；-1 = 这一行不存在
        float       hp = -1.0f;         // CuteKali 生命值；老存档没写这一行 → -1 = 不覆盖（保持当前值）
        std::string savedAt;
        size_t      chunks = 0;
        size_t      blocks = 0;
    };

    inline constexpr const char* kSaveWorldRoot = "Save World";
    inline constexpr const char* kArchivePrefix = "World archive ";
    // 把一个目录整个送进 Windows 系统回收站（资源管理器里右键「还原」就能拿回来）。
    // FOF_ALLOWUNDO：走回收站而不是真删；FOF_NOCONFIRMATION / FOF_NOERRORUI / FOF_SILENT：
    // 不再弹系统确认框、错误框和进度条，提示交给游戏面板自己显示。
    static bool SendDirToSystemRecycleBin(const std::string& dir, std::string& err)
    {
        std::error_code ec;
        if (!std::filesystem::exists(dir, ec))
        {
            err = "目录不存在";
            return false;
        }

        std::string abs = std::filesystem::absolute(dir, ec).string();
        std::replace(abs.begin(), abs.end(), '/', '\\');

        std::wstring w;
        w.reserve(abs.size() + 1);
        for (char ch : abs) w.push_back((wchar_t)ch);
        w.push_back(L'\0');            // pFrom 必须有一个额外的 \0 结尾

        SHFILEOPSTRUCTW op{};
        op.wFunc  = FO_DELETE;
        op.pFrom  = w.c_str();
        op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;

        const int rc = SHFileOperationW(&op);
        if (rc != 0 || op.fAnyOperationsAborted)
        {
            char buf[96];
            std::snprintf(buf, sizeof(buf), "SHFileOperation 返回 0x%08X", rc);
            err = buf;
            return false;
        }
        return true;
    }

    // 第 index 档的目录相对路径："Save World/World archive N"
    static std::string ArchiveDir(int index)
    {
        return std::string(kSaveWorldRoot) + "/" + kArchivePrefix + std::to_string(index);
    }

    // 存档编号：第 1 个 0000-0000-0001，第 2 个 0000-0000-0002（前两段固定，尾段是目录序号）
    static std::string ArchiveId(int index)
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "0000-0000-%04d", index);
        return std::string(buf);
    }

    // 面板里敲的编号 → 目录序号：支持 "0000-0000-0004"、"0004"、"4"，认最后一段数字
    static int ParseArchiveIndex(const std::string& s)
    {
        const size_t dash = s.find_last_of('-');
        // 有连字符就取最后一段，没有就整串当数字
        const char* p = (dash == std::string::npos) ? s.c_str() : s.c_str() + dash + 1;
        while (*p == '0') ++p;              // 跳过前导零
        return *p ? std::atoi(p) : 0;       // 全是零 / 空串 → 0，调用方按"编号非法"处理
    }

    // 秒数 → "HH:MM:SS"；超过 99:59:59 或负数一律归零，避免面板显示溢出格式
    static std::string PlayTimeText(double sec)
    {
        if (sec < 0.0 || sec > 359999.0) sec = 0.0;   // 99:59:59 封顶，别写出怪数
        const int total = (int)sec;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", total / 3600, (total / 60) % 60, total % 60);
        return std::string(buf);
    }

    // 本地时间戳 "YYYY-MM-DD HH:MM"，写进 savegame.ini 的 saved 字段
    static std::string NowStamp()
    {
        const std::time_t now = std::time(nullptr);
        std::tm tmv{};
        if (const std::tm* lt = std::localtime(&now)) tmv = *lt;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
                      tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min);
        return std::string(buf);
    }

    // Save World 下已存在的最大编号（没有就 0）
    static int MaxArchiveIndex()
    {
        std::error_code ec;
        if (!std::filesystem::exists(kSaveWorldRoot, ec)) return 0;

        int maxIdx = 0;
        for (const std::filesystem::directory_entry& e : std::filesystem::directory_iterator(kSaveWorldRoot, ec))
        {
            if (!e.is_directory(ec)) continue;
            const std::string nm = e.path().filename().string();
            const size_t pre = std::string(kArchivePrefix).size();
            if (nm.size() <= pre || nm.compare(0, pre, kArchivePrefix) != 0) continue;
            const int idx = std::atoi(nm.c_str() + pre);
            if (idx > maxIdx) maxIdx = idx;
        }
        return maxIdx;
    }

    static SaveSlotInfo ReadArchive(int index)
    {
        SaveSlotInfo info;
        if (index <= 0) return info;

        info.dir = ArchiveDir(index);
        std::ifstream f(info.dir + "/savegame.ini");
        if (!f.is_open()) return info;

        std::string line;
        while (std::getline(f, line))
        {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            const std::string key = line.substr(0, eq);
            const std::string val = line.substr(eq + 1);
            if (key == "id")          info.id = val;
            else if (key == "name")   info.name = val;
            else if (key == "x")      info.x = (float)std::atof(val.c_str());
            else if (key == "y")      info.y = (float)std::atof(val.c_str());
            else if (key == "z")      info.z = (float)std::atof(val.c_str());
            else if (key == "yaw")    info.yaw = (float)std::atof(val.c_str());
            else if (key == "pitch")  info.pitch = (float)std::atof(val.c_str());
            else if (key == "time")   info.playTime = std::atof(val.c_str());
            else if (key == "day")    info.day = std::atoi(val.c_str());
            else if (key == "phase")  info.phase = std::atof(val.c_str());
            else if (key == "world")  info.worldTime = std::atof(val.c_str());
            else if (key == "hp")     info.hp = (float)std::atof(val.c_str());
            else if (key == "saved")  info.savedAt = val;
            else if (key == "chunks") info.chunks = (size_t)std::atoi(val.c_str());
            else if (key == "blocks") info.blocks = (size_t)std::atoi(val.c_str());
        }
        // 时间有两种存法：
        //   新格式 day= + phase=  → 第几天 / 日内相位，跟日长解耦（改 WORLD_DAY_SECONDS 读回来钟点不变）
        //   老格式只有 world=     → 旧日长下的绝对秒，只能照原样当秒用
        if (info.day >= 1 && info.phase >= 0.0)
        {
            const double ph = std::min(std::max(info.phase, 0.0), 0.999999);
            info.worldTime = (double)(info.day - 1) * EnGine::WORLD_DAY_SECONDS + ph * EnGine::WORLD_DAY_SECONDS;
        }
        info.index = index;
        if (info.id.empty()) info.id = ArchiveId(index);   // 老存档没写 id 就按序号补
        info.exists = true;
        return info;
    }

    static SaveSlotInfo LatestArchive()
    {
        const int n = MaxArchiveIndex();
        return (n > 0) ? ReadArchive(n) : SaveSlotInfo{};
    }

    // 新开一个存档位：World archive (Max+1)，写 savegame.ini + world.world
    static bool WriteArchive(EnGine::WorldStream& world, const std::string& name, double playTime, int& outIndex)
    {
        std::error_code ec;
        std::filesystem::create_directories(kSaveWorldRoot, ec);

        outIndex = MaxArchiveIndex() + 1;
        const std::string dir = ArchiveDir(outIndex);
        std::filesystem::create_directories(dir, ec);
        if (ec)
        {
            SDL_Log("[save] 建目录失败 %s（%s）", dir.c_str(), ec.message().c_str());
            return false;
        }

        size_t nb = 0;
        for (const EnGine::WorldChunk& c : world.loaded) nb += c.blocks.size();

        std::ofstream f(dir + "/savegame.ini", std::ios::trunc);
        if (!f.is_open())
        {
            SDL_Log("[save] 写不进 %s/savegame.ini", dir.c_str());
            return false;
        }
        f << "# Evil Paper Man 存档 " << outIndex << "（游戏内面板写入，可直接改）\n";
        f << "slot=" << outIndex << "\n";
        f << "id=" << ArchiveId(outIndex) << "\n";
        f << "name=" << (name.empty() ? "未命名存档" : name) << "\n";
        f << "x=" << EnGine::g_camPos.x << "\n";
        f << "y=" << EnGine::g_camPos.y << "\n";
        f << "z=" << EnGine::g_camPos.z << "\n";
        f << "yaw=" << EnGine::g_yaw << "\n";
        f << "pitch=" << EnGine::g_pitch << "\n";
        f << "time=" << playTime << "\n";
        // 世界时间存「第几天 + 日内相位」，不存绝对秒：日长（WORLD_DAY_SECONDS）以后怎么调，
        // 读回来都还是存档那一刻的钟点；昼夜渲染直接拿 phase 当光照相位。
        f << "day=" << EnGine::WorldDay() << "\n";
        f << "phase=" << EnGine::WorldDayPhase() << "\n";
        f << "world=" << EnGine::g_worldTime << "\n";   // 冗余的绝对秒（老版本读档用，也方便手改/排查）
        f << "hp=" << g_cuteKaliHp << "\n";                 // CuteKali 当前生命值（血条 + 提示都读这一个值）
        f << "saved=" << NowStamp() << "\n";
        f << "chunks=" << world.loaded.size() << "\n";
        f << "blocks=" << nb << "\n";
        f.close();

        // 世界数据：当前已加载区块的二进制快照
        if (!world.WriteFileAbs(dir + "/world.world", world.loaded))
            SDL_Log("[save] 世界快照写失败 %s/world.world", dir.c_str());

        return true;
    }

    // 面板四行填真实值：世界坐标 / 本局时长 / 最新存档（编号 + 时间）/ 状态胶囊
    static void RefreshInputBox(SDL5::InputBox& box, double playTime, bool fillName = false, int index = 0)
    {
        const SaveSlotInfo sv = (index > 0) ? ReadArchive(index) : LatestArchive();
        char buf[96];
        std::snprintf(buf, sizeof(buf), "X %d   Z %d",
                      (int)EnGine::g_camPos.x, (int)EnGine::g_camPos.z);
        box.rowValues[0] = buf;
        box.rowValues[1] = PlayTimeText(playTime);
        if (sv.exists)
        {
            // "YYYY-MM-DD HH:MM" 只留 MM-DD HH:MM，面板一行放得下
            const std::string stamp = (sv.savedAt.size() >= 16) ? sv.savedAt.substr(5) : sv.savedAt;
            box.rowValues[2] = stamp;                                  // 只留时间，编号单独占第四行
            box.statusText = sv.id;                                    // 0000-0000-000N
            box.hasSave = true;
            if (fillName && box.text.empty()) box.text = sv.name;   // 只在打开面板时回填名字
        }
        else
        {
            box.rowValues[2] = "还没有存档";
            box.statusText = "0000-0000-0000";      // 还没分配编号
            box.hasSave = false;
        }
    }

    // ---------------- 设置落盘：save/keybind.ini ----------------
    // 纯文本 8 行，放在运行目录（x64\Release）的 save 文件夹里；文件不在就按默认值跑
    static void ApplyBindings(SDL5::Window_debug& win)
    {
        // 前 4 项直接接到引擎的移动键上，改完下一次按键就生效
        EnGine::g_bindForward = win.M_bindScancode[0];
        EnGine::g_bindBack    = win.M_bindScancode[1];
        EnGine::g_bindLeft    = win.M_bindScancode[2];
        EnGine::g_bindRight   = win.M_bindScancode[3];

        // 显示名跟着扫描码走（物理键位，不受输入法影响）
        for (int i = 0; i < 5; ++i)
        {
            const SDL_Keycode kc = SDL_GetKeyFromScancode(win.M_bindScancode[i], SDL_KMOD_NONE, false);
            win.M_keyBindings[i] = SDL_GetKeyName(kc);
        }
    }

    static void SaveSettings(const SDL5::Window_debug& win)
    {
        std::ofstream f("save/keybind.ini", std::ios::trunc);
        if (!f.is_open())
        {
            SDL_Log("[settings] 写不进 save/keybind.ini（save 目录存在吗？）");
            return;
        }

        f << "# Evil Paper Man 设置（设置页自动写入，可直接改）\n";
        f << "language=" << win.M_language << "\n";
        f << "volume=" << win.M_volumeSlider.Value() << "\n";
        for (int i = 0; i < 5; ++i)
            f << "slot" << i << "=" << (int)win.M_bindScancode[i] << "\n";
        for (int i = 0; i < 5; ++i)
            f << "pad" << i << "=" << win.M_padBindings[i] << "\n";

        SDL_Log("[settings] 已保存 save/keybind.ini（lang=%d, volume=%.2f, 前进=%s）",
                win.M_language, win.M_volumeSlider.Value(), win.M_keyBindings[0].c_str());
    }

    static void LoadSettings(SDL5::Window_debug& win)
    {
        std::ifstream f("save/keybind.ini");
        if (!f.is_open())
        {
            SDL_Log("[settings] 没有 save/keybind.ini，使用默认设置");
            return;
        }

        std::string line;
        while (std::getline(f, line))
        {
            if (line.empty() || line[0] == '#') continue;
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;

            const std::string key = line.substr(0, eq);
            const std::string val = line.substr(eq + 1);

            if (key == "language")
            {
                win.M_language = (std::strtol(val.c_str(), nullptr, 10) != 0) ? 1 : 0;
            }
            else if (key == "volume")
            {
                win.M_volumeSlider.SetValue((float)std::atof(val.c_str()), false);
            }
            else if (key.rfind("slot", 0) == 0)
            {
                const int idx = (int)std::strtol(key.c_str() + 4, nullptr, 10);
                if (idx >= 0 && idx < 5)
                    win.M_bindScancode[idx] = (SDL_Scancode)std::strtol(val.c_str(), nullptr, 10);
            }
            else if (key.rfind("pad", 0) == 0)
            {
                const int idx = (int)std::strtol(key.c_str() + 3, nullptr, 10);
                const long b = std::strtol(val.c_str(), nullptr, 10);
                if (idx >= 0 && idx < 5 && b >= 0 && b < SDL_GAMEPAD_BUTTON_COUNT)
                    win.M_padBindings[idx] = (int)b;
            }
        }
        SDL_Log("[settings] 已读入 save/keybind.ini（lang=%d, volume=%.2f）",
                win.M_language, win.M_volumeSlider.Value());
    }

    static int SettingsValueRowAt(int W, int H, int page, int lang, const SettingsView& v,
                                  float mx, float my)
    {
        for (int i = 0; i < 5; ++i)
        {
            SDL_Rect r{};
            if (!SettingsValueRect(W, H, page, lang, i, v, r)) continue;
            if (mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h) return i;
        }
        return -1;
    }

    // 点一下右列的值：根页切语言 / 进键盘页 / 进手柄页 / 弹版本；子页进入"等输入"状态
    static bool SettingsClickAt(SDL5::Window_debug& win, int W, int H, float mx, float my)
    {
        SettingsView v;
        v.binds = win.M_keyBindings;
        v.editing = win.M_bindEditing;
        v.padBinds = win.M_padBindings;
        v.padEditing = win.M_padEditing;

        const int row = SettingsValueRowAt(W, H, win.M_settingsPage, win.M_language, v, mx, my);
        if (row < 0) return false;

        if (win.M_settingsPage == 0)
        {
            // 根页右列 5 行的含义（左列只有名字，点的是右边这一格）：
            //   0 音量   —— 这一格其实是滑块，走到这里说明滑块没吃到事件，直接忽略
            //   1 设置   —— 进键盘绑定页
            //   2 中文/English —— 直接切语言（立刻写盘）
            //   3 设置   —— 进手柄绑定页
            //   4 查看   —— 弹版本提示条 4 秒
            switch (row)
            {
            case 1:
                win.M_settingsPage = 1;
                win.M_bindEditing = -1;
                win.M_settingsRev++;
                SDL_Log("[settings] 进入按键绑定页");
                break;
            case 2:
                win.M_language = win.M_language ? 0 : 1;
                win.M_settingsRev++;
                SDL_Log("[settings] 语言 → %s", win.M_language ? "English" : "Chinese");
                SaveSettings(win);
                break;
            case 3:
                win.M_settingsPage = 2;
                win.M_padEditing = -1;
                win.M_settingsRev++;
                SDL_Log("[settings] 进入手柄绑定页（当前手柄：%s）", win.M_pad.Name());
                break;
            case 4:
                win.M_tipUntil = SDL_GetTicks() + 4000;
                SDL_Log("[settings] 版本 → 弹出提示条");
                break;
            default:
                return false;
            }
        }
        else if (win.M_settingsPage == 1)
        {
            win.M_bindEditing = row;
            win.M_settingsRev++;
            SDL_Log("[settings] 等待新按键（第 %d 行）", row);
        }
        else
        {
            if (!win.M_pad.Connected())
            {
                SDL_Log("[settings] 没有手柄，先插一个再绑");
                return true;   // 吃掉点击，别停在"等按钮"上挂着
            }
            win.M_padEditing = row;
            win.M_settingsRev++;
            SDL_Log("[settings] 等待手柄按钮（第 %d 行）", row);
        }
        return true;
    }

    // 滑块就摆在"音量"这一行的右列。
    // 垂直居中用的是 46px（正文行高）而不是滑块的 20px：slider 的 y 必须让轨道
    // 正落在正文那行的视觉中线上，否则滑块会明显偏上、看起来像悬在文字上面。
    // 宽度取屏宽 22%，和右列起点 xRight 对齐（设置页右列就是从这里开始的）。
    // W/H 是合成帧尺寸，fontScale = 帧宽/窗口像素宽（46px 是 1920 宽下的设计字号，得一起缩）。
    static void LayoutSettingsSlider(SDL5::Slider& slider, int W, int H, float fontScale)
    {
        const float k = (fontScale > 0.0f) ? fontScale : 1.0f;
        const float h = 20.0f * k;                  // 轨道高也按同一比例缩，否则比字还高
        int xLeft = 0, xRight = 0, y = 0;
        SettingsRowPos(W, H, 0, xLeft, xRight, y);
        slider.SetRect(SDL_FRect{ (float)xRight, (float)y + (46.0f * k - h) * 0.5f, (float)(W * 0.22f), h });
    }

    // 任意一张 RGBA 表面按 alpha 混合到帧上（左上角落在 ox, oy）
    // 这里做的是"直通 alpha"混合（不是预乘）：d = d*(1-a) + s*a，结果 alpha 直接写死 255，
    // 因为 frame 是最终要上屏的整屏底图，它本身没有透明度可言。
    // alpha==0 的像素直接 continue —— 设置页那张文字层 90% 以上是透明，跳过能省掉大部分乘法。
    static void BlendSurfaceAt(ImageData& frame, SDL_Surface* src, int ox, int oy)
    {
        if (!src) return;
        const uint8_t* sp = static_cast<const uint8_t*>(src->pixels);
        const int spitch = src->pitch;

        for (int y = 0; y < src->h; ++y)
        {
            const int dy = oy + y;
            if (dy < 0 || dy >= frame.height) continue;
            const uint8_t* srow = sp + (size_t)y * (size_t)spitch;
            uint8_t* drow = frame.pixels.data() + (size_t)dy * frame.width * 4u;

            for (int x = 0; x < src->w; ++x)
            {
                const int dx = ox + x;
                if (dx < 0 || dx >= frame.width) continue;
                const uint8_t* s = srow + (size_t)x * 4u;
                const uint8_t alpha = s[3];
                if (alpha == 0) continue;               // 大部分像素透明，直接跳过

                const float a = (float)alpha / 255.0f;
                uint8_t* d = drow + (size_t)dx * 4u;
                d[0] = (uint8_t)((float)d[0] * (1.0f - a) + (float)s[0] * a);
                d[1] = (uint8_t)((float)d[1] * (1.0f - a) + (float)s[1] * a);
                d[2] = (uint8_t)((float)d[2] * (1.0f - a) + (float)s[2] * a);
                d[3] = 255;
            }
        }
    }

    // 可点值行悬停：文字下面压一条暖白线（鼠标到手，知道能点）
    // 15 / 3 / 12 都是 1920 空间的设计值，乘 g_settingsFontScale 才能落回合成帧尺寸
    static void DrawHotUnderline(ImageData& frame, const SDL_Rect& r)
    {
        const float k = (g_settingsFontScale > 0.0f) ? g_settingsFontScale : 1.0f;
        int thick = (int)(3.0f * k + 0.5f);
        if (thick < 2) thick = 2;                       // 1280 帧里至少 2px，放大后才看得见
        const int inset = (int)(12.0f * k + 0.5f);
        const int y0 = r.y + r.h - (int)(15.0f * k + 0.5f);   // r.h = th + 20k → 线压在字底 5k 处
        for (int t = 0; t < thick; ++t)
        {
            const int y = y0 + t;
            if (y < 0 || y >= frame.height) continue;
            uint8_t* row = frame.pixels.data() + (size_t)y * (size_t)frame.width * 4u;
            for (int x = r.x + inset; x < r.x + r.w - inset; ++x)
            {
                if (x < 0 || x >= frame.width) continue;
                uint8_t* d = row + (size_t)x * 4u;
                d[0] = 255; d[1] = 236; d[2] = 168; d[3] = 255;
            }
        }
    }

    // 版本提示条：一行字 + 半透明深底，建成一张小表面缓存起来
    // fontScale 跟着设置页的字号缩放走（提示条也是叠在合成帧上，别按 1920 的字号画）
    static void EnsureTipSurface(float fontScale = 1.0f)
    {
        if (g_tipSurface && std::fabs(g_tipFontScale - fontScale) < 0.01f) return;
        if (!EnsureSettingsFont(fontScale) || !g_settingsHintFont) return;

        if (g_tipSurface) { SDL_DestroySurface(g_tipSurface); g_tipSurface = nullptr; }
        g_tipFontScale = fontScale;

        std::string text = std::string("Evil Paper Man   v0.1.0   |   ")
                         + (DEBUG ? "Debug" : "Release") + " x64   |   built " + __DATE__;

        int tw = 0, th = 0;
        if (!TTF_GetStringSize(g_settingsHintFont, text.c_str(), 0, &tw, &th)) return;

        const int padX = (int)(30 * fontScale), padY = (int)(16 * fontScale);
        g_tipSurface = SDL_CreateSurface(tw + padX * 2, th + padY * 2, SDL_PIXELFORMAT_RGBA32);
        if (!g_tipSurface) return;
        SDL_FillSurfaceRect(g_tipSurface, nullptr, 0u);

        SDL_Rect body{ 0, 0, g_tipSurface->w, g_tipSurface->h };
        SDL_FillSurfaceRect(g_tipSurface, &body, SDL_MapSurfaceRGBA(g_tipSurface, 10, 12, 20, 205));

        SDL_Rect edge{ 0, 0, g_tipSurface->w, 1 };
        SDL_FillSurfaceRect(g_tipSurface, &edge, SDL_MapSurfaceRGBA(g_tipSurface, 236, 242, 255, 110));
        edge = SDL_Rect{ 0, g_tipSurface->h - 1, g_tipSurface->w, 1 };
        SDL_FillSurfaceRect(g_tipSurface, &edge, SDL_MapSurfaceRGBA(g_tipSurface, 236, 242, 255, 110));

        DrawHintText(g_tipSurface, text.c_str(), padX, padY, 0);
        SDL_Log("[settings] 版本提示条已生成（%dx%d）", g_tipSurface->w, g_tipSurface->h);
    }

    static void OverlaySettings(ImageData& frame, SDL5::Slider& slider,
                                const SDL_Rect* hotRect, Uint64 tipUntil, float fontScale = 1.0f)
    {
        BlendSurfaceAt(frame, g_settingsSurface, 0, 0);
        slider.Blend(frame.pixels.data(), frame.width, frame.height, frame.width * 4);
        if (hotRect && hotRect->w > 0) DrawHotUnderline(frame, *hotRect);

        if (tipUntil)
        {
            EnsureTipSurface(fontScale);
            if (g_tipSurface)
            {
                const int ox = (frame.width - g_tipSurface->w) / 2;
                const int oy = (int)(frame.height * 0.78f);
                BlendSurfaceAt(frame, g_tipSurface, ox, oy);
            }
        }
    }

    // 设置页打开时，鼠标只让滑块先吃；没被吃掉才继续走值行 / 按钮 / 空白区
    // 参数是「合成帧尺寸 + 字号缩放」，鼠标坐标也已经换算到这个空间里
    static bool SettingsConsumesMouse(const SDL_Event& e, int uiW, int uiH, float fontScale, int page,
                                      SDL5::Slider& slider, float mouseX, float mouseY)
    {
        if (page == 0) LayoutSettingsSlider(slider, uiW, uiH, fontScale);   // 音量行右侧有滑块
        else           slider.rect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f };  // 按键页不摆

        return slider.HandleEvent(e, mouseX, mouseY);
    }

    // 一张纹理 + 一条复用上传缓冲；尺寸变了（换分辨率）就重建
    bool EnsureMenuGPU(SDL_GPUDevice* device, int w, int h)
    {
        if (w <= 0 || h <= 0) return false;

        if (g_menu.tex && g_menu.width == w && g_menu.height == h)
            return true;

        if (g_menu.tex) { SDL_ReleaseGPUTexture(device, g_menu.tex); g_menu.tex = nullptr; }

        SDL_GPUTextureCreateInfo texInfo{};
        texInfo.type = SDL_GPU_TEXTURETYPE_2D;
        texInfo.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        texInfo.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        texInfo.width = (Uint32)w;
        texInfo.height = (Uint32)h;
        texInfo.layer_count_or_depth = 1;
        texInfo.num_levels = 1;
        texInfo.sample_count = SDL_GPU_SAMPLECOUNT_1;
        g_menu.tex = SDL_CreateGPUTexture(device, &texInfo);
        if (!g_menu.tex) return false;

        const Uint32 need = (Uint32)(w * h * 4);
        if (!g_menu.tbuf || g_menu.tbufSize < need)
        {
            if (g_menu.tbuf) SDL_ReleaseGPUTransferBuffer(device, g_menu.tbuf);
            SDL_GPUTransferBufferCreateInfo tbufInfo{};
            tbufInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
            tbufInfo.size = need;
            g_menu.tbuf = SDL_CreateGPUTransferBuffer(device, &tbufInfo);
            g_menu.tbufSize = need;
            if (!g_menu.tbuf) return false;
        }

        g_menu.width = w;
        g_menu.height = h;
        return true;
    }

    // 一帧：覆盖上传到唯一那张纹理 → 同一个命令行缓冲里 blit 到交换链（等比居中，留黑边）
    void PresentMenuFrameCPU(SDL_GPUDevice* device, SDL_Window* window, const ImageData& img)
    {
        if (!device || !window || img.width <= 0 || img.height <= 0 || img.pixels.empty()) return;
        if (!EnsureMenuGPU(device, img.width, img.height)) return;

        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device);
        if (!cmd) return;

        // 先把新帧写进上传缓冲，再拷到纹理（cycle = true：允许驱动在上一帧还在用时换一块）
        void* mapped = SDL_MapGPUTransferBuffer(device, g_menu.tbuf, true);
        if (!mapped) { SDL_SubmitGPUCommandBuffer(cmd); return; }
        std::memcpy(mapped, img.pixels.data(), (size_t)img.width * (size_t)img.height * 4u);
        SDL_UnmapGPUTransferBuffer(device, g_menu.tbuf);

        SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);

        SDL_GPUTextureTransferInfo src{};
        src.transfer_buffer = g_menu.tbuf;
        src.offset = 0;
        src.pixels_per_row = (Uint32)img.width;
        src.rows_per_layer = (Uint32)img.height;

        SDL_GPUTextureRegion dst{};
        dst.texture = g_menu.tex;
        dst.mip_level = 0;
        dst.layer = 0;
        dst.x = 0; dst.y = 0; dst.z = 0;
        dst.w = (Uint32)img.width;
        dst.h = (Uint32)img.height;
        dst.d = 1;

        SDL_UploadToGPUTexture(copyPass, &src, &dst, true);
        SDL_EndGPUCopyPass(copyPass);

        SDL_GPUTexture* swap = nullptr;
        Uint32 sw = 0, sh = 0;
        if (!SDL_AcquireGPUSwapchainTexture(cmd, window, &swap, &sw, &sh) || !swap)
        {
            SDL_SubmitGPUCommandBuffer(cmd);
            return;
        }

        Uint32 dw = sw, dh = sh, dx = 0, dy = 0;
        {
            const float sx = (float)sw / (float)img.width;
            const float sy = (float)sh / (float)img.height;
            const float s = sx < sy ? sx : sy;
            dw = (Uint32)((float)img.width * s + 0.5f);
            dh = (Uint32)((float)img.height * s + 0.5f);
            dx = (sw - dw) / 2;
            dy = (sh - dh) / 2;
        }

        SDL_GPUBlitInfo info{};
        info.source.texture = g_menu.tex;
        info.source.w = (Uint32)img.width;
        info.source.h = (Uint32)img.height;
        info.destination.texture = swap;
        info.destination.x = dx;
        info.destination.y = dy;
        info.destination.w = dw;
        info.destination.h = dh;
        info.load_op = SDL_GPU_LOADOP_CLEAR;
        info.clear_color = SDL_FColor{ 0.0f, 0.0f, 0.0f, 1.0f };
        info.filter = SDL_GPU_FILTER_LINEAR;
        info.flip_mode = SDL_FLIP_NONE;
        info.cycle = false;

        SDL_BlitGPUTexture(cmd, &info);
        SDL_SubmitGPUCommandBuffer(cmd);
    }
}


// ========== 初始化：从 SDL_Init 一路做到"几何缓冲全部就绪" ==========
// 返回值语义：false = 致命错误，调用方直接不跑主循环（每个失败分支都会把自己已经建的资源反注册干净）。
//
// 哪些失败致命、哪些只降级，这里是有取舍的：
//   * 窗口 / GPU 设备 / ClaimWindow   → 致命
//   * 主 pass 管线                     → 致命（没有它什么都画不出来）
//   * 阴影管线                         → 致命（RenderFrame 的 pass 1 会绑它）
//   * 描边管线（墨线 / 亮边）           → 降级，只打日志：没有描边照样能玩
//   * spa 高光管线                      → 降级：只有八重神子的头发少一层
// 注意顺序：MSAA 采样数必须在 CreatePipeline 之前确定（管线创建时就把 sample count 烘进去了，
// 之后改 g_msaaSamples 不会生效）。
bool SDL5::Window_debug::init_method()
{
	// ---------- 1. SDL 初始化 + 窗口 ----------
	SDL_Init(SDL_INIT_VIDEO);

	M_Window_Pointer = SDL_CreateWindow("Evil Paper Man", Window_Width, Window_Height, SDL_WINDOW_RESIZABLE);

	// ---------- 2. 创建 GPU 设备（D3D12 / DXIL） ----------
	M_GPUDevice_Pointer = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXIL, DEBUG, "direct3d12");
	if (!M_GPUDevice_Pointer)
	{
		SDL_Log("CreateGPUDevice failed: %s", SDL_GetError());
		SDL_DestroyWindow(M_Window_Pointer);
		SDL_Quit();
		return false;
	}

	// ✅ 新
	if (!SDL_ClaimWindowForGPUDevice(M_GPUDevice_Pointer, M_Window_Pointer))
	{
		SDL_Log("ClaimWindow failed: %s", SDL_GetError());
		SDL_DestroyGPUDevice(M_GPUDevice_Pointer);
		SDL_DestroyWindow(M_Window_Pointer);
		SDL_Quit();
		return false;
	}

	// ---------- 3. 装载着色器 ----------
	M_vertex_shader_Pointer = EnGine::LoadVertexShader(M_GPUDevice_Pointer, "shaders/vertex.cso");
	M_Pixel_shader_Pointer = EnGine::LoadPixelShader(M_GPUDevice_Pointer, "shaders/pixel.cso");


	if (!M_vertex_shader_Pointer || !M_Pixel_shader_Pointer)
	{
		LOG_E("Shader 装载失败: vs=%p ps=%p (%s)");
		SDL_Log("Shader 装载失败: vs=%p ps=%p (%s)", M_vertex_shader_Pointer, M_Pixel_shader_Pointer, SDL_GetError());
		if (M_vertex_shader_Pointer) SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_vertex_shader_Pointer);
		if (M_Pixel_shader_Pointer) SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_Pixel_shader_Pointer);
		SDL_DestroyGPUDevice(M_GPUDevice_Pointer);
		SDL_DestroyWindow(M_Window_Pointer);
		SDL_Quit();
		return false;
	}
	SDL_Log("Shaders OK: vs=%p ps=%p", M_vertex_shader_Pointer, M_Pixel_shader_Pointer);

	// ---------- 4. 交换链格式 + 创建管线（含深度状态） ----------
	M_swapchainFormat_enum = SDL_GetGPUSwapchainTextureFormat(M_GPUDevice_Pointer, M_Window_Pointer);

	// 分别探测颜色格式与深度格式的 MSAA 支持，取两者交集的最大采样数：4x → 2x → 1x
	bool color4 = SDL_GPUTextureSupportsSampleCount(M_GPUDevice_Pointer, M_swapchainFormat_enum, SDL_GPU_SAMPLECOUNT_4);
	bool depth4 = SDL_GPUTextureSupportsSampleCount(M_GPUDevice_Pointer, EnGine::g_depthFormat, SDL_GPU_SAMPLECOUNT_4);
	bool color2 = SDL_GPUTextureSupportsSampleCount(M_GPUDevice_Pointer, M_swapchainFormat_enum, SDL_GPU_SAMPLECOUNT_2);
	bool depth2 = SDL_GPUTextureSupportsSampleCount(M_GPUDevice_Pointer, EnGine::g_depthFormat, SDL_GPU_SAMPLECOUNT_2);
	SDL_Log("MSAA support - color 4x:%d 2x:%d | depth 4x:%d 2x:%d", color4, color2, depth4, depth2);

	if (color4 && depth4)
		EnGine::g_msaaSamples = SDL_GPU_SAMPLECOUNT_4;
	else if (color2 && depth2)
		EnGine::g_msaaSamples = SDL_GPU_SAMPLECOUNT_2;
	else
		EnGine::g_msaaSamples = SDL_GPU_SAMPLECOUNT_1;
	const char* msaaName =
		EnGine::g_msaaSamples == SDL_GPU_SAMPLECOUNT_8 ? "8x" :
		EnGine::g_msaaSamples == SDL_GPU_SAMPLECOUNT_4 ? "4x" :
		EnGine::g_msaaSamples == SDL_GPU_SAMPLECOUNT_2 ? "2x" : "1x";
	SDL_Log("MSAA samples: %s", msaaName);

	M_Pipeline_Pointer = EnGine::CreatePipeline(M_GPUDevice_Pointer, M_vertex_shader_Pointer, M_Pixel_shader_Pointer, M_swapchainFormat_enum,SDL_GPU_TEXTUREFORMAT_D32_FLOAT);

	// 硬保护：管线拿不到就直接退出。以前只 log 一句就继续，
	// 后面 SDL_BindGPUGraphicsPipeline(pass, nullptr) 会在驱动内部空指针崩（0xC0000005）
	if (!M_Pipeline_Pointer)
	{
		SDL_Log("Pipeline 创建失败，退出: %s", SDL_GetError());
		SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_Pixel_shader_Pointer);
		SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_vertex_shader_Pointer);
		SDL_DestroyGPUDevice(M_GPUDevice_Pointer);
		SDL_DestroyWindow(M_Window_Pointer);
		SDL_Quit();
		return false;
	}

	// ---------- 3b. 阴影深度 pass 着色器 + 管线 ----------
	M_shadowVS_Pointer = EnGine::LoadShadowVertexShader(M_GPUDevice_Pointer, "shaders/shadow_vs.cso");
	M_shadowPS_Pointer = EnGine::LoadShadowPixelShader(M_GPUDevice_Pointer, "shaders/shadow_ps.cso");
	if (!M_shadowVS_Pointer || !M_shadowPS_Pointer)
	{
		SDL_Log("Shadow shader 装载失败: vs=%p ps=%p (%s)", M_shadowVS_Pointer, M_shadowPS_Pointer, SDL_GetError());
		if (M_shadowVS_Pointer) SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_shadowVS_Pointer);
		if (M_shadowPS_Pointer) SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_shadowPS_Pointer);
		SDL_ReleaseGPUGraphicsPipeline(M_GPUDevice_Pointer, M_Pipeline_Pointer);
		SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_shadowPS_Pointer);
		SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_shadowVS_Pointer);
		SDL_DestroyGPUDevice(M_GPUDevice_Pointer);
		SDL_DestroyWindow(M_Window_Pointer);
		SDL_Quit();
		return false;
	}

	M_shadowPipeline_Pointer = EnGine::CreateShadowPipeline(M_GPUDevice_Pointer, M_shadowVS_Pointer, M_shadowPS_Pointer, SDL_GPU_TEXTUREFORMAT_D32_FLOAT);

	// 同理：阴影管线为空同样直接退出，避免 pass 1 里绑空指针
	if (!M_shadowPipeline_Pointer)
	{
		SDL_Log("Shadow pipeline 创建失败，退出: %s", SDL_GetError());
		SDL_ReleaseGPUGraphicsPipeline(M_GPUDevice_Pointer, M_Pipeline_Pointer);
		SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_shadowPS_Pointer);
		SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_shadowVS_Pointer);
		SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_Pixel_shader_Pointer);
		SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_vertex_shader_Pointer);
		SDL_DestroyGPUDevice(M_GPUDevice_Pointer);
		SDL_DestroyWindow(M_Window_Pointer);
		SDL_Quit();
		return false;
	}

	// ---------- 3c. 描边 pass 着色器 + 管线（墨线 + 亮边两层） ----------
	M_outlineVs_Pointer = EnGine::LoadOutlineVertexShader(M_GPUDevice_Pointer, "shaders/outline_vs.cso");
	M_outlinePs_Pointer = EnGine::LoadOutlinePixelShader(M_GPUDevice_Pointer, "shaders/outline_ps.cso");
	M_outlineBrightPs_Pointer = EnGine::LoadOutlineBrightPixelShader(M_GPUDevice_Pointer, "shaders/outline_bright_ps.cso");
	if (!M_outlineVs_Pointer || !M_outlinePs_Pointer || !M_outlineBrightPs_Pointer)
	{
		SDL_Log("Outline shader 装载失败（描边关闭，其余照常运行）: vs=%p ps=%p bright=%p (%s)",
			M_outlineVs_Pointer, M_outlinePs_Pointer, M_outlineBrightPs_Pointer, SDL_GetError());
		if (M_outlineVs_Pointer) { SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_outlineVs_Pointer); M_outlineVs_Pointer = nullptr; }
		if (M_outlinePs_Pointer) { SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_outlinePs_Pointer); M_outlinePs_Pointer = nullptr; }
		if (M_outlineBrightPs_Pointer) { SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_outlineBrightPs_Pointer); M_outlineBrightPs_Pointer = nullptr; }
	}
	else
	{
		M_outlinePipeline_Pointer = EnGine::CreateOutlinePipeline(M_GPUDevice_Pointer, M_outlineVs_Pointer, M_outlinePs_Pointer, M_swapchainFormat_enum,
			SDL_GPU_TEXTUREFORMAT_D32_FLOAT);
		if (!M_outlinePipeline_Pointer)
			SDL_Log("Outline pipeline 创建失败（描边关闭）: %s", SDL_GetError());

		M_outlineBrightPipeline_Pointer = EnGine::CreateOutlinePipeline(M_GPUDevice_Pointer, M_outlineVs_Pointer, M_outlineBrightPs_Pointer, M_swapchainFormat_enum,
			SDL_GPU_TEXTUREFORMAT_D32_FLOAT);
		if (!M_outlineBrightPipeline_Pointer)
			SDL_Log("Outline bright pipeline 创建失败（亮边关闭）: %s", SDL_GetError());

		SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_outlineVs_Pointer);
		SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_outlinePs_Pointer);
		SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_outlineBrightPs_Pointer);
	}

	{
		SDL_GPUShader* spaVs = EnGine::LoadVertexShader(M_GPUDevice_Pointer, "shaders/vertex.cso");
		SDL_GPUShader* spaPs = EnGine::LoadSpaPixelShader(M_GPUDevice_Pointer, "shaders/spa_ps.cso");
		if (spaVs && spaPs)
		{
			M_spaPipeline_Pointer = EnGine::CreateSpaPipeline(M_GPUDevice_Pointer, spaVs, spaPs, M_swapchainFormat_enum,
				SDL_GPU_TEXTUREFORMAT_D32_FLOAT);
			if (!M_spaPipeline_Pointer)
				SDL_Log("Spa pipeline 创建失败（高光层关闭）: %s", SDL_GetError());
		}
		else
		{
			SDL_Log("Spa shader 装载失败（高光层关闭）: vs=%p ps=%p (%s)", spaVs, spaPs, SDL_GetError());
		}
		if (spaVs) SDL_ReleaseGPUShader(M_GPUDevice_Pointer, spaVs);
		if (spaPs) SDL_ReleaseGPUShader(M_GPUDevice_Pointer, spaPs);
	}

	// ---------- 3e. 半透明管线（史莱姆 / material 18） ----------
	// 复用主 pass 的同一对着色器（PS 里多一条 material==18 分支），只有管线状态不同：
	// 不写深度、只画前半壳、标准 alpha 混合 —— 见 Common.h 的 CreateTransparentPipeline。
	{
		M_slimePipeline_Pointer = EnGine::CreateTransparentPipeline(M_GPUDevice_Pointer,
			M_vertex_shader_Pointer, M_Pixel_shader_Pointer, M_swapchainFormat_enum,
			SDL_GPU_TEXTUREFORMAT_D32_FLOAT);
		if (M_slimePipeline_Pointer)
			SDL_Log("[slime] 半透明管线已创建");
		else
			SDL_Log("[slime] 半透明管线创建失败（史莱姆不画）: %s", SDL_GetError());
	}
	// ---------- 5. 各几何生成一套顶点/索引缓冲 ----------
	// 0 = 草方块地面
	// 1 = 末影人躯干+头   2 = 左腿  3 = 右腿   4 = 左臂  5 = 右臂  6 = 眼睛
	// 7 = 黄金方块
	// 8 = 高草丛（十字交叉面片，alpha 抠出草叶）
	// 9 = 天空穹顶（半径 150 的球壳内壁，渐变天空）
	// 10 = 世界里的黄金方块（区块随机生成的，单独一套网格 + 金块贴图）
	// 11 = 泥土方块（1×1×1 独立模型，六面用草方块图集里的泥土象限）
	// 12 = 世界里随机生成的高草丛（区块网格，一整套十字面片塞进同一个缓冲，一个 draw call）
	// 13 = 花（一格高的十字面片，MC 红罂粟贴图，alpha 抠出花瓣）
	// 14 = 世界里随机生成的花（区块网格，所有花塞进同一个缓冲，一个 draw call）
	// 18 = 一朵云（4 块方块拼成，摆在天空里）
	// 19 = 整片随机生成的云层（按 28 米一格的绝对格号随机铺，全部合进一个缓冲，一个 draw call）
	// 20 = UI 文字方片（屏幕空间单位四边形，material 6；贴图在启动时由 SDL3_ttf 烘出来）
	// 21 = 矮草丛（方块方舟风格的厚叶片草，原点一丛，静态摆放用）
	// 22 = 世界里的矮草丛（区块网格，几千丛合进一个缓冲，一个 draw call）
	// 23 = 世界地面顶面（世界坐标 UV + 专用无缝草皮，整片草地一个 draw call）
	//      草格 / 泥格 / 金格的顶面都在这一套里 —— 三条边界在片元里按世界等值线切，不再按格分套
	// 24 = 史莱姆身体（Blender 导出的 slime_body.glb，material 18 半透明果冻）
	// 25 = 史莱姆眼球（slime_eye.glb 单位球，material 15 的 tint 换白/黑 → 眼白 / 瞳孔）
	// 30 = 纸片人（单位方片，公告板 + 片元里 SDF 现画的正面/侧面/背面三向纸片，material 10）
	// 31 = 控制点探针（1×1 方片，公告板 + 片元里对 10 个控制点做真透视投影，material 11）
	//      [ / ] 改仰角 φ，松手 5 秒后自动慢扫；灰细线是 φ=0 的正视参考，蓝点是投影后的控制点






	return true;
}


// ========== 主循环 ==========
// 由两个 goto 目标（main_menu / main_game）组成的状态机，每个各带一个 while (M_running)。
// 一次调用会一直跑到玩家关窗口为止，中途在主菜单↔游戏之间反复跳而不返回。
//
// 这个函数里各段的职责划分：
//   * 进 main_game 之前：建几何缓存（Mesh_Bin 读盘或现场生成）→ 上传世界网格 → 建贴图 →
//     摆好静态实例 → 算一遍世界石头。这些都只做一次，之后靠 Update 增量维护。
//   * main_menu 循环：动画帧解码/合成/上传 + 设置页叠加 + 按钮命中和点击。
//   * main_game 循环：事件（含两个面板吃掉键鼠）→ dt 推进 → 相机跟随 → 区块流式 →
//     拼 drawList → RenderFrame → 撤销键返回。
//   * 存档读写（doLoadArchive / doDeleteArchive）是 main_game 里的两个 lambda，
//     因为它们要用 UploadWorldMesh 和 RefreshRockInstances —— 那是上一段建的捕获。
bool SDL5::Window_debug::MAIN_RUN()
{


    UI::mainboards_class sysinfo;

    {
        // 全部几何走 Mesh_Bin 缓存：第一次运行时生成 + 写盘，之后直接读盘上传 GPU
        namespace fs = std::filesystem;
        if (!fs::exists(EnGine::MESH_BIN_DIR)) fs::create_directories(EnGine::MESH_BIN_DIR);

        // 地面：区块流式加载（20×20 一块，太远的换出到 save/0.world，走回去再读回来）
        EnGine::EnsureCameraPos();   // 先把相机摆到开场位置，区块要按它来播撒
        world.Init(EnGine::g_camPos.x, EnGine::g_camPos.z);

        // 泥土方块：1×1×1 立方体，六面都是草方块图集里的泥土象限
        EnGine::LoadOrBuildMeshBuffers(M_GPUDevice_Pointer, EnGine::MeshPath("dirt_block").c_str(),
            [](std::vector<Vertex>& v, std::vector<uint32_t>& i) { EnGine::GenerateDirtBlock(v, i, 1.0f); },
            geom[11].vbuf, geom[11].ibuf, geom[11].indexCount);

        // 天空穹顶：半径 150，48×24 分段（约 1200 顶点，只有一次绘制，成本可忽略）
        EnGine::LoadOrBuildMeshBuffers(M_GPUDevice_Pointer, EnGine::MeshPath("sky_dome").c_str(),
            [](std::vector<Vertex>& v, std::vector<uint32_t>& i) { EnGine::GenerateSkyDome(v, i, 150.0f, 48, 24); },
            geom[9].vbuf, geom[9].ibuf, geom[9].indexCount);

        // UI 文字方片：一块单位四边形（x,y ∈ [-1,1]），实际大小/位置每帧用 model 矩阵摆
        EnGine::LoadOrBuildMeshBuffers(M_GPUDevice_Pointer, EnGine::MeshPath("text_quad").c_str(),
            [](std::vector<Vertex>& v, std::vector<uint32_t>& i) { GenerateTextQuad(v, i); },
            geom[20].vbuf, geom[20].ibuf, geom[20].indexCount);

        // 纸片人：一块 4 顶点 / 6 索引的单位方片（宽 0.5、高 1，脚底在 y=0）。
        // 真正的形状在 ps_main 的 material==10 分支里用距离场现画，所以这里没有任何贴图或骨骼。
        EnGine::LoadOrBuildMeshBuffers(M_GPUDevice_Pointer, EnGine::MeshPath("paper_doll").c_str(),
            [](std::vector<Vertex>& v, std::vector<uint32_t>& i) { EnGine::GeneratePaperDoll(v, i); },
            geom[30].vbuf, geom[30].ibuf, geom[30].indexCount);

        // 控制点探针：1×1 正方片（不是纸片人的 0.5:1 竖条，方片是 1:1 圆点才不会被压扁）。
        // 形状全在 ps_main 的 material==11 分支里：脸方片 4 角 + 两只眼三角 3×2 个控制点做透视投影。
        EnGine::LoadOrBuildMeshBuffers(M_GPUDevice_Pointer, EnGine::MeshPath("tri_probe").c_str(),
            [](std::vector<Vertex>& v, std::vector<uint32_t>& i) { EnGine::GenerateTriProbe(v, i); },
            geom[31].vbuf, geom[31].ibuf, geom[31].indexCount);

        // ---- 八重神子：外部 MMD .pmx 模型（爱给网）离线熔成 44 字节 Vertex 写进 meshes/yae.Model
        {
            const std::string meshPath = EnGine::MeshPath("yae");
            EnGine::LoadOrBuildMeshBuffers(M_GPUDevice_Pointer, meshPath.c_str(),
                [](std::vector<Vertex>& v, std::vector<uint32_t>& i)
                {
                    SDL_Log("[import] meshes/yae.Model 缺失，请先跑 import/yae/pmx_to_model.py");
                },
                geom[28].vbuf, geom[28].ibuf, geom[28].indexCount, &geomCenter[28]);
            SDL_Log("[import] 八重神子模型已加载：%d 索引", (int)geom[28].indexCount);
        }

        // ---- 八重神子的 spa 高光层：只含「髪+ / 前髪+」那 10,128 面，几何与头发重合，靠加法混合叠上去
        {
            const std::string spaPath = EnGine::MeshPath("yae_spa");
            EnGine::LoadOrBuildMeshBuffers(M_GPUDevice_Pointer, spaPath.c_str(),
                [](std::vector<Vertex>& v, std::vector<uint32_t>& i)
                {
                    SDL_Log("[import] meshes/yae_spa.Model 缺失，请先跑 import/yae/pmx_to_model.py");
                },
                geom[29].vbuf, geom[29].ibuf, geom[29].indexCount, &geomCenter[29]);
            SDL_Log("[import] 八重神子 spa 层已加载：%d 索引", (int)geom[29].indexCount);
        }

        // ---- 石头（shape 26 / 27 / 15 / 16，material 15）：4 种程序化石形 ----
        // 顶点不读任何资产：BuildRockProcedural 用固定 seed 现算（二十面体细分 → 噪声推挤 →
        // 3 次半空间切割 → 底压平 → 归一化 1 米高），同一 seed 永远生成同一颗。
        // 世界里撒几十颗时靠"格号当 seed + 4 种石形轮换"来避免重复（见 World_Stream.h 的
        // CollectRockInstances）。四套网格各占一个空闲几何槽（26 是原来那颗 GLB 石头的槽）。
        // 缓存名用 rock0..rock3，跟旧的 rock.Model 分开：算法改过，别让旧缓存冒充新形状。
        {
            struct RockMeshSpec { const char* cache; uint32_t seed; int slot; };
            static const RockMeshSpec kRockMeshes[4] = {
                { "rock0", 0x5EED0011u, 26 },
                { "rock1", 0x5EED0022u, 27 },
                { "rock2", 0x5EED0033u, 15 },
                { "rock3", 0x5EED0044u, 16 }
            };
            for (int r = 0; r < 4; ++r)
            {
                const uint32_t sd = kRockMeshes[r].seed;
                const int slot = kRockMeshes[r].slot;
                EnGine::LoadOrBuildMeshBuffers(M_GPUDevice_Pointer, EnGine::MeshPath(kRockMeshes[r].cache).c_str(),
                    [sd](std::vector<Vertex>& v, std::vector<uint32_t>& i)
                    {
                        EnGine::BuildRockProcedural(sd, v, i, 1.0f);   // 归一化 1 米，实际大小交给实例 scale
                    },
                    geom[slot].vbuf, geom[slot].ibuf, geom[slot].indexCount, &geomCenter[slot]);
                SDL_Log("[rock] %s 已加载：%d 索引 / %d 三角形",
                        kRockMeshes[r].cache, (int)geom[slot].indexCount, (int)(geom[slot].indexCount / 3));
            }
        }

        // ---- 树（shape 2/3 树干 + 4/5 叶团，material 15 的 vr=1 木头 / vr=4 树叶）----
        // 一棵树 = 两套网格两次 draw，因为一个 ModelInstance 只有一个 tint：
        // 合成一套网格就只能给树干和叶子同一个颜色（树干发绿或叶子发褐）。
        // 两套网格都按"整棵树 1 米高"归一化（BuildTreeProcedural 对干+叶一起求包围盒），
        // 所以同一棵树的干与叶必须用同一个 pos / yaw / scale 成对推送 —— 见 World_Stream::CollectTreeInstances。
        // 缓存名带 tree0/tree1 前缀：算法改了要让旧缓存失效，别复用 rock* 的名字。
        {
            struct TreeMeshSpec { const char* cache; uint32_t seed; int part; int slot; };
            static const TreeMeshSpec kTreeMeshes[4] = {
                { "tree0_trunk", 0x7EE00011u, EnGine::TreePart_Trunk,  2 },
                { "tree0_leaf",  0x7EE00011u, EnGine::TreePart_Leaves, 4 },
                { "tree1_trunk", 0x7EE00022u, EnGine::TreePart_Trunk,  3 },
                { "tree1_leaf",  0x7EE00022u, EnGine::TreePart_Leaves, 5 }
            };
            for (int t = 0; t < 4; ++t)
            {
                const uint32_t sd = kTreeMeshes[t].seed;
                const int pt = kTreeMeshes[t].part;
                const int slot = kTreeMeshes[t].slot;
                EnGine::LoadOrBuildMeshBuffers(M_GPUDevice_Pointer, EnGine::MeshPath(kTreeMeshes[t].cache).c_str(),
                    [sd, pt](std::vector<Vertex>& v, std::vector<uint32_t>& i)
                    {
                        EnGine::BuildTreeProcedural(sd, pt, v, i, 1.0f);   // 归一化 1 米，实际树高交给实例 scale
                    },
                    geom[slot].vbuf, geom[slot].ibuf, geom[slot].indexCount, &geomCenter[slot]);
                SDL_Log("[tree] %s 已加载：%d 索引 / %d 三角形",
                        kTreeMeshes[t].cache, (int)geom[slot].indexCount, (int)(geom[slot].indexCount / 3));
            }
        }

        // ---- 枯树（shape 6/7，material 15 的 vr=5）----
        // 只有一套网格（主干 + 断枝一次画完），不像活树要干/叶拆两半：
        // 枯树没有叶子，唯一需要第二种颜色的是"断口"，那用 uv.x=1 在片元里打标解决
        // （见 Model_DeadTree.h 的文件头）。两个 seed 出两种枯形，靠哈希轮换。
        // 缓存名 dead0/dead1：算法改了换名字让旧 .Model 失效，别复用 tree* / rock*。
        {
            struct DeadMeshSpec { const char* cache; uint32_t seed; int slot; };
            static const DeadMeshSpec kDeadMeshes[2] = {
                { "dead0b", 0xDEAD0011u, 6 },    // b 后缀 = 第二版几何（枝细长、折角加大），旧 dead0/dead1 作废
                { "dead1b", 0xDEAD0022u, 7 }
            };
            for (int d = 0; d < 2; ++d)
            {
                const uint32_t sd = kDeadMeshes[d].seed;
                const int slot = kDeadMeshes[d].slot;
                EnGine::LoadOrBuildMeshBuffers(M_GPUDevice_Pointer, EnGine::MeshPath(kDeadMeshes[d].cache).c_str(),
                    [sd](std::vector<Vertex>& v, std::vector<uint32_t>& i)
                    {
                        EnGine::BuildDeadTreeProcedural(sd, v, i, 1.0f);   // 归一化 1 米，实际树高交给实例 scale
                    },
                    geom[slot].vbuf, geom[slot].ibuf, geom[slot].indexCount, &geomCenter[slot]);
                SDL_Log("[dead] %s 已加载：%d 索引 / %d 三角形",
                        kDeadMeshes[d].cache, (int)geom[slot].indexCount, (int)(geom[slot].indexCount / 3));
            }
        }

        // ---- 史莱姆（第一只怪物）：Blender 导出的两个 GLB → 两个几何槽 ----
        //   geom[24] 身体：assets/slime_body.glb（162 顶点 / 320 三角形，平滑法线、平底、下半身外扩）
        //   geom[25] 眼球：assets/slime_eye.glb（42 顶点 / 80 三角形，单位球，眼白和瞳孔共用）
        // 走的是石头那条 GLB→顶点→.Model 缓存的通道（Gltf::ImportGLB 只做 X/Z 居中 + 脚底落地 + 等比缩放），
        // 但**不重拆硬边**：果冻要平滑法线，拆边会让赛璐璐台阶碎成一片片小平面。
        // 缓存名 slime_body / slime_eye：将来改造型只要换个名字，旧 .Model 不会被当成新的用。
        {
            struct SlimeMeshSpec { const char* cache; const char* glb; float height; int slot; };
            static const SlimeMeshSpec kSlimeMeshes[2] = {
                { "slime_body", "assets/slime_body.glb", 1.00f, 24 },   // 归一化 1 米高，大小交给实例 scale
                { "slime_eye",  "assets/slime_eye.glb",  1.00f, 25 },
            };
            for (int s = 0; s < 2; ++s)
            {
                const std::string glb = kSlimeMeshes[s].glb;
                const float hgt = kSlimeMeshes[s].height;
                const int slot = kSlimeMeshes[s].slot;
                EnGine::LoadOrBuildMeshBuffers(M_GPUDevice_Pointer, EnGine::MeshPath(kSlimeMeshes[s].cache).c_str(),
                    [glb, hgt](std::vector<Vertex>& v, std::vector<uint32_t>& i)
                    {
                        EnGine::Gltf::ImportGLB(glb.c_str(), v, i, /*atlasQuads*/0, hgt);
                    },
                    geom[slot].vbuf, geom[slot].ibuf, geom[slot].indexCount, &geomCenter[slot]);
                SDL_Log("[slime] %s 已加载：%d 索引 / %d 三角形",
                        kSlimeMeshes[s].cache, (int)geom[slot].indexCount, (int)(geom[slot].indexCount / 3));
            }
        }
    }


    // ---------- 5b. 把"在内存里的区块"拼成网格传到 GPU ----------
    // 六套网格：geom[0] 草/泥土侧面（同一张图集）、geom[10] 黄金、geom[12] 高草丛、geom[14] 花（后两者 alpha 裁剪）、
    //           geom[22] 矮草丛（实心厚叶片、不透明，哑光材质）、
    //           geom[23] 地面顶面（草 / 泥 / 金共用，交界在片元按等值线切）
    // 区块集合一变（生成 / 换出 / 读回）就整份重建 —— 20 格才触发一次，代价可以接受
    auto UploadWorldMesh = [&]()
        {
            std::vector<Vertex> gv, ov, tv, fv, uvv, gdv;
            std::vector<uint32_t> gi, oi, ti, fi, uvi, gdi;
            world.BuildMesh(gv, gi, ov, oi, tv, ti, fv, fi, uvv, uvi, gdv, gdi);

            EnGine::ReleaseMeshBuffers(M_GPUDevice_Pointer, geom[0].vbuf, geom[0].ibuf);
            geom[0].indexCount = 0;
            if (!gv.empty() && !gi.empty())
            {
                uint32_t vc = 0;
                geom[0].vbuf = EnGine::CreateAndUploadVertexBuffer(M_GPUDevice_Pointer, gv, vc);
                geom[0].ibuf = EnGine::CreateAndUploadIndexBuffer(M_GPUDevice_Pointer, gi, geom[0].indexCount);
            }

            EnGine::ReleaseMeshBuffers(M_GPUDevice_Pointer, geom[10].vbuf, geom[10].ibuf);
            geom[10].indexCount = 0;
            if (!ov.empty() && !oi.empty())
            {
                uint32_t vc = 0;
                geom[10].vbuf = EnGine::CreateAndUploadVertexBuffer(M_GPUDevice_Pointer, ov, vc);
                geom[10].ibuf = EnGine::CreateAndUploadIndexBuffer(M_GPUDevice_Pointer, oi, geom[10].indexCount);
            }

            EnGine::ReleaseMeshBuffers(M_GPUDevice_Pointer, geom[12].vbuf, geom[12].ibuf);
            geom[12].indexCount = 0;
            if (!tv.empty() && !ti.empty())
            {
                uint32_t vc = 0;
                geom[12].vbuf = EnGine::CreateAndUploadVertexBuffer(M_GPUDevice_Pointer, tv, vc);
                geom[12].ibuf = EnGine::CreateAndUploadIndexBuffer(M_GPUDevice_Pointer, ti, geom[12].indexCount);
            }

            EnGine::ReleaseMeshBuffers(M_GPUDevice_Pointer, geom[14].vbuf, geom[14].ibuf);
            geom[14].indexCount = 0;
            if (!fv.empty() && !fi.empty())
            {
                uint32_t vc = 0;
                geom[14].vbuf = EnGine::CreateAndUploadVertexBuffer(M_GPUDevice_Pointer, fv, vc);
                geom[14].ibuf = EnGine::CreateAndUploadIndexBuffer(M_GPUDevice_Pointer, fi, geom[14].indexCount);
            }

            EnGine::ReleaseMeshBuffers(M_GPUDevice_Pointer, geom[22].vbuf, geom[22].ibuf);
            geom[22].indexCount = 0;
            if (!uvv.empty() && !uvi.empty())
            {
                uint32_t vc = 0;
                geom[22].vbuf = EnGine::CreateAndUploadVertexBuffer(M_GPUDevice_Pointer, uvv, vc);
                geom[22].ibuf = EnGine::CreateAndUploadIndexBuffer(M_GPUDevice_Pointer, uvi, geom[22].indexCount);
            }

            // 地面顶面：单独一套网格 + 单独一张无缝贴图（世界坐标 UV），所以多一个 draw call。
            // 草格 / 泥格 / 金格的顶面全都在这一套里：三条边界由片元按世界等值线切（曲线），
            // 所以"泥土顶面""金块顶面"那两套网格已经取消了，土面/金面贴图改从 t7 / t8 混进来。
            EnGine::ReleaseMeshBuffers(M_GPUDevice_Pointer, geom[23].vbuf, geom[23].ibuf);
            geom[23].indexCount = 0;
            if (!gdv.empty() && !gdi.empty())
            {
                uint32_t vc = 0;
                geom[23].vbuf = EnGine::CreateAndUploadVertexBuffer(M_GPUDevice_Pointer, gdv, vc);
                geom[23].ibuf = EnGine::CreateAndUploadIndexBuffer(M_GPUDevice_Pointer, gdi, geom[23].indexCount);
            }

            SDL_Log("[world] 网格三角数：草/泥土外沿 %zu | 黄金外沿 %zu | 高草 %zu | 花 %zu | 矮草丛 %zu | 地面顶面 %zu",
                gi.size() / 3, oi.size() / 3, ti.size() / 3, fi.size() / 3, uvi.size() / 3,
                gdi.size() / 3);
        };
    UploadWorldMesh();

    // 位置哈希：同一个格号永远得到同一朵云，重拼前后完全一致
    auto CloudHash = [](int a, int b, int c) -> float
        {
            uint32_t h = (uint32_t)(a * 374761393 + b * 668265263 + c * 2246822519);
            h = (h ^ (h >> 13)) * 1274126177u;
            h ^= (h >> 16);
            return (float)(h & 0xFFFFFFu) / 16777216.0f;
        };

    auto BuildCloudMesh = [&]()
        {
            std::vector<Vertex> cv;
            std::vector<uint32_t> ci;
            int boxes = 0;

            cloudCellX = (int)std::floor(EnGine::g_camPos.x / CLOUD_CELL);
            cloudCellZ = (int)std::floor(EnGine::g_camPos.z / CLOUD_CELL);

            for (int dz = -CLOUD_RANGE; dz <= CLOUD_RANGE; ++dz)
                for (int dx = -CLOUD_RANGE; dx <= CLOUD_RANGE; ++dx)
                {
                    const int cx = cloudCellX + dx;
                    const int cz = cloudCellZ + dz;
                    if (CloudHash(cx, cz, 11) > CLOUD_DENSITY) continue;   // 这格没云

                    // 格子中心：用绝对世界坐标（cx * CELL），不是相对相机，云才钉在世界里
                    const float wx = (float)cx * CLOUD_CELL + CLOUD_CELL * 0.5f;
                    const float wz = (float)cz * CLOUD_CELL + CLOUD_CELL * 0.5f;

                    const int puffs = 3 + (int)(CloudHash(cx, cz, 23) * 4.0f);   // 每团 3~6 块
                    for (int p = 0; p < puffs; ++p)
                    {
                        const float ox = (CloudHash(cx, cz, 31 + p) - 0.5f) * CLOUD_CELL * 0.70f;
                        const float oz = (CloudHash(cx, cz, 47 + p) - 0.5f) * CLOUD_CELL * 0.70f;
                        const float w = 6.0f + CloudHash(cx, cz, 61 + p) * 8.0f;   // 宽 6~14
                        const float d = 5.0f + CloudHash(cx, cz, 73 + p) * 7.0f;   // 深 5~12
                        const float hh = 2.8f + CloudHash(cx, cz, 89 + p) * 2.4f;   // 厚 2.8~5.2
                        const float y = CLOUD_Y + (CloudHash(cx, cz, 97 + p) - 0.5f) * 4.0f;
                        EnGine::AppendBox(cv, ci,
                            Vec3(wx + ox - w * 0.5f, y, wz + oz - d * 0.5f),
                            Vec3(wx + ox + w * 0.5f, y + hh, wz + oz + d * 0.5f));
                        ++boxes;
                    }
                }

            EnGine::ReleaseMeshBuffers(M_GPUDevice_Pointer, geom[19].vbuf, geom[19].ibuf);
            geom[19].indexCount = 0;
            if (!cv.empty() && !ci.empty())
            {
                uint32_t vc = 0;
                geom[19].vbuf = EnGine::CreateAndUploadVertexBuffer(M_GPUDevice_Pointer, cv, vc);
                geom[19].ibuf = EnGine::CreateAndUploadIndexBuffer(M_GPUDevice_Pointer, ci, geom[19].indexCount);
            }
            SDL_Log("[cloud] 云层重拼：格 %d,%d 附近 %d 块云方块 / %zu 三角形",
                cloudCellX, cloudCellZ, boxes, ci.size() / 3);
        };
    BuildCloudMesh();

    // ---------- 6. 纹理 + 采样器（全局 g_albedoTexture / g_albedoSampler） ----------
    EnGine::LoadIMAGE(M_GPUDevice_Pointer);

    // ---------- 6a0. 桌面图片：OutPut/resources/Desktop/CuteKali.png ----------
    // 路径按 exe 的工作目录试三处：部署目录 resources/…、源码树 ../../OutPut/resources/…
    // 都找不到就用绝对路径兜底；缺失就整张不画（不影响别的 UI）
    // 只画这一张：以前并排的 1.png（爱心）/ 2.png（胃）/ 3.png（脑）已经不用了。
    // 文件名跟着主角走：先找 CuteKali.png，老素材还叫 Luce.png 时也认（第二遍兜底）。
    {
        namespace fs = std::filesystem;
        static const char* kDesktopFiles[kDesktopImageCount] = { "CuteKali.png" };
        static const char* kDesktopLegacyNames[] = { "Luce.png" };   // 旧主角名的素材，兼容用
        for (int i = 0; i < kDesktopImageCount; ++i)
        {
            std::vector<std::string> names{ kDesktopFiles[i] };
            for (const char* legacy : kDesktopLegacyNames)
                names.push_back(legacy);

            std::string name = names.front();
            std::string path;
            for (const std::string& n : names)
            {
                const std::string candidates[] =
                {
                    "resources/Desktop/" + n,
                    "../../OutPut/resources/Desktop/" + n,
                    "D:/Evil Paper Man/OutPut/resources/Desktop/" + n,
                };
                for (const std::string& c : candidates)
                    if (fs::exists(c)) { path = c; name = n; break; }
                if (!path.empty()) break;
            }

            if (path.empty())
            {
                SDL_Log("[image] 找不到 %s，跳过这张", names.front().c_str());
                continue;
            }

            ImageData img = EnGine::LoadImageRGBA(path.c_str());
            if (img.pixels.empty())
            {
                SDL_Log("[image] %s 解码失败", path.c_str());
                continue;
            }

            EnGine::CreateAndUploadTexture(M_GPUDevice_Pointer, img, g_desktopTexture[i]);
            g_desktopW[i] = img.width;
            g_desktopH[i] = img.height;
            SDL_Log("[image] 已载入 %s（%dx%d）", path.c_str(), img.width, img.height);
        }
    }

    // （原来的 "Hello world" 标题文字已经去掉了：UI 只用面板 / HUD 这些真需要的字）

    // ---------- 6a1. 头像右边那三条圆角状态条：烘一次位图 → 上传一张纹理 ----------
    // 位置在 RenderFrame 里按头像右边缘算，这里只管位图的颜色和长度；
    // 最上面那条按生命值比例填粉，游戏循环里每帧比对，比例变了就重烘。
    {
        const float maxHp = (g_cuteKaliHpMax > 0.0f) ? g_cuteKaliHpMax : 100.0f;
        UploadTopBars(M_GPUDevice_Pointer, g_cuteKaliHp / maxHp);
        if (g_topBarsTexture)
            SDL_Log("[ui] 头像右侧状态条已生成（%dx%d，生命值 %d/%d）",
                g_topBarsW, g_topBarsH, (int)(g_cuteKaliHp + 0.5f), (int)(maxHp + 0.5f));
    }

    Uint64 lastCounter = SDL_GetPerformanceCounter();

    // ---------- 6b. 场景模型实例列表：每个实例一份世界矩阵，并指定自己的几何类型 ----------
    // 末影人由一个躯干+头、两条腿、两条臂、一只眼睛共 6 个实例拼成，共用同一套底座变换
    std::vector<ModelInstance> instances =
    {
        { { 0.0f, -0.7f, 0.0f }, 0.0f, 0.0f, 1.00f, 0, 8 }, // 0 草方块地面（世界区块合批网格，赛璐璐色阶 + 墨线）
        // 泥土方块：不属于世界生成的那一颗早就删掉了，泥土只由区块生成的顶面网格（shape 23）呈现 ——
        // 草格和泥格的顶面共用这一套，交界在片元按等值线切
        // 高草丛 / 花 / 矮草丛都不再有固定摆放的那几丛，全部只由下面的世界随机生成网格提供
        // 世界随机生成的花：网格里已按世界坐标摆好，instance 只负责往下压 0.7
        { { 0.0f, -0.7f, 0.0f }, 0.0f, 0.0f, 1.00f, 14, 4 }, // 19 花地面
        // 天空：半径 150 的球壳，material 5 = 天空渐变。放最后画——它最远，
        // 深度测试会把已经画过的地面/模型保留下来，只补满空着的像素
        { { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 1.00f, 9, 5 }, // 24 天空穹顶
        // 区块里随机生成的黄金方块：和草方块同一层高度（顶面 y = -0.7），单独一套网格 + 金块贴图
        { { 0.0f, -0.7f, 0.0f }, 0.0f, 0.0f, 1.00f, 10, 3 }, // 25 黄金方块地面
        // 世界随机生成的高草丛：网格里已经按世界坐标摆好，instance 只负责往下压 0.7（草根踩在草皮顶面）
        { { 0.0f, -0.7f, 0.0f }, 0.0f, 0.0f, 1.00f, 12, 8 }, // 26 高草丛地面
        // 云：整片随机云层（网格里已是绝对世界坐标，实例只负责原点上摆）
        { { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 1.00f, 19, 3 }, // 28 随机云层
        // 材质 3 = 哑光：草叶不该有塑料高光
        // 世界随机生成的矮草丛：网格里已经按世界坐标摆好，instance 只负责往下压 0.7（草根踩在草皮顶面）
        { { 0.0f, -0.7f, 0.0f }, 0.0f, 0.0f, 1.00f, 22, 8 }, // 35 矮草丛地面
        // 世界地面顶面：网格里已是绝对世界坐标（y=0），实例只负责往下压 0.7 和地面齐平
        // 贴图和别的方块不同：整张 256×256 无缝草皮 + REPEAT 采样，UV 走世界坐标 → 每 8 格才重复一次。
        // 这套网格同时盖住草格 / 泥格 / 金格，三种交界都在片元里按世界等值线切
        // （土面从 t7 混进来、金面从 t8），所以这里不再需要单独的"泥土顶面""金块顶面"实例。
        { { 0.0f, -0.7f, 0.0f }, 0.0f, 0.0f, 1.00f, 23, 8 }, // 36 世界地面顶面（草 / 泥 / 金）
        // 雷电将军（shape 26）与甘雨（shape 27）的实例已按要求移除：模型只保留在磁盘缓存里，
        // 场景里不再绘制。要恢复就取消注释这两行，并把下面 5b 段的导入块一并恢复。
        // { { 1.45f, -0.7f, 0.55f }, 0.55f, 0.0f, 1.00f, 26, 3 }, // 39 雷电将军
        // { { 2.75f, -0.7f, 0.40f }, 3.55f, 0.0f, 1.00f, 27, 3 }, // 40 甘雨
        // 八重神子（MMD .pmx 导入 → .Model 缓存）：身高 1.66 米、脚底 y=0，站在原雷电将军附近
        { { 0.55f, -0.7f, 0.45f }, 0.0f, 0.0f, 1.00f, 28, 9 }, // 41 八重神子（material 9 = 角色赛璐璐 + 墨线/亮边）
        // material 15 家族（shape 26 = 程序化低模硬边网格）：
        // 同一份几何 + 同一段着色器，只靠 tint（基础色）和 variant（参数表）分出四种道具。
        // 这就是"加新材质 ID"的替代方案：以后木头/陶/铁件一律走这里，不再占 16、17 号槽。
        // 【手摆的那 5 颗石头（42~46：石头/木头/陶器/铁件/远景大石）已按要求删掉】——
        // 世界里的石头改由 World_Stream::CollectRockInstances 按区块随机生成，
        // 每帧在 RenderFrame 之前拼进绘制表（见下面 drawList），不在这里写死。
        // 纸片人（material 10 的 SDF 现画版）已按要求删掉：那个占位人偶不再进实例表。
        // 同一个位置现在交给「色块角色」（material 12）：一块 quad + 一张距离场图集，
        // 28 层纯色块在片元里按序合成，按住 [ / ] 时靠真投影反解做仰视。
        // 补面层（material 13）：正片背后 8cm 的第二块竖直板，只装"仰视才看得见的内侧"
        // （下巴底 / 裙内衬 / 帽檐内侧，图集尾 3 格）。位置/缩放和角色完全一致，
        // 后退量在 VS 里按相机水平前向算，所以不需要另外摆位；平视时 alpha=0 自动隐藏。
        // 排在角色前面：它更远，先画才不会把正片透成半透明。
        { { -0.70f, -0.7f, 0.30f }, 0.0f, 0.0f, 1.70f, 30, 13 }, // 42a 补面层
        { { -0.70f, -0.7f, 0.30f }, 0.0f, 0.0f, 1.70f, 30, 12 }, // 42 色块角色（material 12 = 距离场图集拼出来的角色）
        // 分件模式（CUTEKALI_PD=1）：上面两行在下面被剔掉，换成同一位置的 3 块共面竖板。
        // pitch 字段在这里当「层号」用（0=身体 1=手臂 2=绶带条），材质 12 只在公告板上用 yaw/pitch，
        // 竖直立板不看这两个值，所以借它传层号不会串。绘制顺序就是表里的顺序 = 叠放顺序。
        // 控制点探针（material 11）不在这张实例表里：它改由屏幕空间的固定方片绘制
        // （见 Common.h 的「控制点探针：屏幕方片」一段），这样 p 的横纵像素密度严格 1:1，
        // 仰视变形不会被方片的透视比例干扰。俯仰角仍由 [ / ] 控制。
        // ---- 史莱姆（第一只怪物）：1 个身体 + 2 个眼白 + 2 个瞳孔 = 5 条实例 ----
        // 身体 material 18（半透明果冻，最后一批画、不写深度）；眼白/瞳孔 material 15（石头那套赛璐璐，
        // 靠 tint 分出白和黑）—— 眼珠是不透明体，先画；果冻后画混上去，于是眼睛"泡在胶里"。
        // 位置：站在 CuteKali 对面偏右、靠近相机一侧（相机默认在 -Z 方向 5 米处看向 +Z）。
        { { 1.15f, -0.7f, -1.10f }, 0.0f, 0.0f, 0.62f, 24, 18, { 0.20f, 0.66f, 0.70f } }, // 43 史莱姆身体（青绿果冻）
        { { 1.00f, -0.378f, -1.375f }, 0.0f, 0.0f, 0.150f, 25, 15, { 0.97f, 0.98f, 0.99f } }, // 44 左眼白
        { { 1.30f, -0.378f, -1.375f }, 0.0f, 0.0f, 0.150f, 25, 15, { 0.97f, 0.98f, 0.99f } }, // 45 右眼白
        { { 1.00f, -0.378f, -1.450f }, 0.0f, 0.0f, 0.062f, 25, 15, { 0.06f, 0.08f, 0.12f } }, // 46 左瞳孔
        { { 1.30f, -0.378f, -1.450f }, 0.0f, 0.0f, 0.062f, 25, 15, { 0.06f, 0.08f, 0.12f } }, // 47 右瞳孔
    };
    // 分件模式（CUTEKALI_PD=1）：剔掉整片正片 + 补面层，换成同一位置的三块共面竖板。
    // pitch 当层号用（0=身体 1=手臂 2=绶带条）；竖直立板不看 yaw/pitch，借它传参不会串。
    // 表里的顺序就是绘制顺序，也就是叠放顺序：body → arm → sash。
    if (EnGine::PdParts())
    {
        instances.erase(std::remove_if(instances.begin(), instances.end(),
            [](const ModelInstance& m) { return m.shape == 30; }), instances.end());
        if (EnGine::g_cuteKaliFrameTexture)
        {
            // 帧图示例：同一位置换成"一块贴帧图集的纸片"（material 14）。
            // Q / E 只改采样格（Common.h 的 g_cuteKaliFrameIndex），几何、位置、缩放都不动。
            // 原来的分件纸片人素材还在磁盘上，没删；把这张图集挪走就会自动退回纸片人。
            instances.push_back({ { -0.70f, -0.7f, 0.30f }, 0.0f, 0.0f, 1.70f, 30, 14 });
            SDL_Log("[frame] 帧图模式：CuteKali 改用 textures/cuteKali_frames.png（%d 帧），按住 Q 倒序 / E 正序换帧",
                    EnGine::CUTEKALI_FRAME_COUNT);
        }
        else
        {
            // 部件表来自 textures/paperdoll_parts.json（每块自带 rect/pivot/rot），
            // 这里只负责"摆位置 + 编层号"，不再硬编码 3 层。
            const auto& parts = EnGine::PdPartList();
            for (size_t i = 0; i < parts.size(); ++i)
                instances.push_back({ { -0.70f, -0.7f, 0.30f }, 0.0f, (float)i, 1.70f, 30, 12 });
            SDL_Log("[pd] 分件模式：%d 层（%s），角度 %.1f°", (int)parts.size(),
                    parts.empty() ? "-" : parts[0].name, EnGine::PdAngle());
        }
    }

    // 天空穹顶的实例下标：按 shape==9 现查，不写死数字（实例表插删过东西，下标整体错过一次）
    int skyIdx = -1;
    for (size_t i = 0; i < instances.size(); ++i)
        if (instances[i].shape == 9) { skyIdx = (int)i; break; }

    // ---------- 6c. 世界随机石头 / 树：区块一变就整份重算 ----------
    // 石头和树都不进上面的静态实例表（表里已经写死"这一颗在哪儿"，而它们是满地撒的）。
    // 单独两张实例表，只在区块集合变化时重算（开场 / 走位换块 / 读档），
    // 每帧再和静态表拼成 drawList 一起交给 RenderFrame。
    // 为什么"重算"而不是"增量维护"：CollectRockInstances / CollectTreeInstances 都是纯函数
    // （区块号 + 格号当种子），重算结果和上一次必然一致，所以读档后不会多一棵也不会少一棵。
    std::vector<ModelInstance> rockInsts;
    std::vector<ModelInstance> treeInsts;   // 树是成对入表（干 + 叶），所以大小 = 树的数量 × 2
    std::vector<ModelInstance> deadInsts;   // 枯树一棵一条（单网格），跟 treeInsts 分开存：配对口径不同，混在一起日志会算错
    auto RefreshPropInstances = [&]()
        {
            rockInsts.clear();
            world.CollectRockInstances(rockInsts);
            treeInsts.clear();
            world.CollectTreeInstances(treeInsts);
            deadInsts.clear();
            world.CollectDeadTreeInstances(deadInsts);
            SDL_Log("[prop] 石头 %d 颗 / 树 %d 棵 / 枯树 %d 棵 / 区块 %d 个",
                    (int)rockInsts.size(), (int)(treeInsts.size() / 2), (int)deadInsts.size(),
                    (int)world.loaded.size());
            // 枯树单独报一条最近的：枯树是"死区"的信号物，位置错了整片氛围就不对，
            // 光看截图查不出它和活树是不是重叠（都是褐色细长的东西）
            if (!deadInsts.empty())
            {
                int bi = 0;
                float bd = 1e9f;
                for (int i = 0; i < (int)deadInsts.size(); ++i)
                {
                    const float dx = deadInsts[i].position.x - EnGine::g_camPos.x;
                    const float dz = deadInsts[i].position.z - EnGine::g_camPos.z;
                    const float d2 = dx * dx + dz * dz;
                    if (d2 < bd) { bd = d2; bi = i; }
                }
                const ModelInstance& m = deadInsts[bi];
                SDL_Log("[dead] 最近一棵 shape %d (%.1f, %.1f) 高 %.2f 米 距 %.1f 米 色 %.2f/%.2f/%.2f",
                        m.shape, m.position.x, m.position.z, m.scale,
                        std::sqrt(bd), m.tint.x, m.tint.y, m.tint.z);
            }
            // 区块指纹 + 石头校验和：
            //   石头是"区块集合"的纯函数，所以只要指纹一样，校验和就必须一样（存档/换出读回都靠这条）。
            //   走远（区块换出写盘）再走回（从 0.world 读回）时，这两行就是"石头有没有变"的判据。
            {
                double fp = 0.0;
                for (const EnGine::WorldChunk& c : world.loaded)
                    fp += (double)c.cx * 7919.0 + (double)c.cz * 104729.0;
                double sum = 0.0;
                for (const ModelInstance& m : rockInsts)
                    sum += (double)m.position.x * 7919.0 + (double)m.position.z * 104729.0
                         + (double)m.scale * 31.0 + (double)m.yaw;
                SDL_Log("[rock] 区块指纹 %.2f / 石头校验和 %.4f", fp, sum);
            }
            // 树的校验和单独一条：树是成对入表的，位置/朝向/高度必须成对一致，
            // 干叶一旦错位，屏幕上就是"树干和叶团分家"，靠日志能一眼看出来。
            if (!treeInsts.empty())
            {
                double tsum = 0.0;
                for (const ModelInstance& m : treeInsts)
                    tsum += (double)m.position.x * 7919.0 + (double)m.position.z * 104729.0
                          + (double)m.scale * 31.0 + (double)m.yaw * 7.0 + (double)m.shape;
                SDL_Log("[tree] 树校验和 %.4f（%d 棵）", tsum, (int)(treeInsts.size() / 2));
            }
            // 顺手报三颗最近的（"石头到底在哪儿"这种问题，光看张截图查不出来）
            if (!rockInsts.empty())
            {
                int best[3] = { -1, -1, -1 };
                float bestD[3] = { 1e9f, 1e9f, 1e9f };
                for (int i = 0; i < (int)rockInsts.size(); ++i)
                {
                    const float dx = rockInsts[i].position.x - EnGine::g_camPos.x;
                    const float dz = rockInsts[i].position.z - EnGine::g_camPos.z;
                    const float d2 = dx * dx + dz * dz;
                    for (int k = 0; k < 3; ++k)
                        if (d2 < bestD[k])
                        {
                            for (int j = 2; j > k; --j) { bestD[j] = bestD[j - 1]; best[j] = best[j - 1]; }
                            bestD[k] = d2; best[k] = i;
                            break;
                        }
                }
                for (int k = 0; k < 3 && best[k] >= 0; ++k)
                {
                    const ModelInstance& m = rockInsts[best[k]];
                    SDL_Log("[rock]   最近%d: shape %d (%.1f, %.1f) 高 %.2f 米 色 %.2f/%.2f/%.2f",
                            k + 1, m.shape, m.position.x, m.position.z, m.scale,
                            m.tint.x, m.tint.y, m.tint.z);
                }
            }
        };
    RefreshPropInstances();

    // 每帧的绘制表：静态实例表 + 石头 + 树（都插在天空穹顶之前，天空仍然最后画、补满空像素）。
    // 放在循环外声明，容量一直在，逐帧只做拷贝不做分配。
    std::vector<ModelInstance> drawList;

    // 八重神子的"出生点"：方向键走起来时在她原位置上叠加位移/朝向（沿用末影人那套输入）
    const DirectX::XMFLOAT3 kYaeHomePos{ 0.55f, -0.7f, 0.45f };
    const float kYaeHomeYaw = 0.0f;

    // CuteKali（纸片人 shape==30）的出生点：必须和上面实例表里那几行的坐标一致。
    // 相机前后/左右走动时，她按相机的水平位移整体跟过去（见下面每帧的"CuteKali 跟随"段）。
    const DirectX::XMFLOAT3 kDollHomePos{ -0.70f, -0.7f, 0.30f };

    // ---------- 6b. 硬件信息：GPU 资源已建好，这时报的显存/内存才是程序真实占用 ----------
    for (const std::string& line : sysinfo.QueryReportLines())
        SDL_Log("%s", line.c_str());



    // 每局给草风摆一个随机种子（0..9973 的整数）：
    // 顶点着色器把它掺进哈希，所以每次启动"哪一丛什么时候抖、抖多大"的序列都不一样
    EnGine::g_windSeed = (float)(SDL_GetPerformanceCounter() % 9973u);

    // 硬件信息刷新：每 1 秒重算一次并写进窗口标题（PDH/DXGI 查询有毫秒级开销，别每帧做）
    float statTimer = 0.0f;
    int   statFrames = 0;


    // 主菜单按钮：布局/鼠标状态（声明放标签之前，goto 不能跳过带初始化的声明）
    int   menuWinW = 0, menuWinH = 0, menuPxW = 0, menuPxH = 0;
    float menuScaleX = 1.0f, menuScaleY = 1.0f;
    // 菜单帧在窗口里的实际显示矩形（aspect-fit + 居中黑边，公式与 PresentMenuFrameCPU 一致）。
    // 按钮布局 / 合成 / 鼠标命中全部以这块内容矩形为基准，非 16:9 窗口才不会「看得见点不准」。
    int   menuCntX = 0, menuCntY = 0, menuCntW = 0, menuCntH = 0;
    float menuFitS = 1.0f;    // 内容区像素 / 帧像素（16:9 时 = pxH/720）
    int   menuCntLastW = -1, menuCntLastH = -1;   // 只在内容区尺寸变化时打一行日志
    int   menuHotButton = -1;
    Uint64 menuTitleTick = 0;   // 主菜单标题栏的刷新节拍（显存 / 内存占用）
    std::string menuHudLine;    // 主菜单右下角那行占用字（每秒跟着标题一起更新）

main_menu:

    ResumeMenuPlayer(M_GPUDevice_Pointer);   // 从游戏退回来：重解第 1 帧 + 起解码线程（启动时已在跑，空转）

    while (M_running)
    {
        // 主菜单也把实时占用挂到标题栏：CPU 型号 + 显存 + 内存，每秒刷一次
        // （从游戏里退回来时，顺手把游戏那串 FPS / 坐标换掉）
        if (SDL_GetTicks() - menuTitleTick >= 1000)
        {
            menuTitleTick = SDL_GetTicks();
            menuHudLine = std::string("Evil Paper Man | ") + sysinfo.QueryTitleLine();
            SDL_SetWindowTitle(M_Window_Pointer, menuHudLine.c_str());
        }

        // 先按当前窗口尺寸排按钮、算鼠标位置（鼠标事件坐标要乘这个缩放换算到画面像素）
        SDL_GetWindowSize(M_Window_Pointer, &menuWinW, &menuWinH);
        SDL_GetWindowSizeInPixels(M_Window_Pointer, &menuPxW, &menuPxH);
        menuScaleX = (menuWinW > 0) ? (float)menuPxW / (float)menuWinW : 1.0f;
        menuScaleY = (menuWinH > 0) ? (float)menuPxH / (float)menuWinH : 1.0f;
        GetMenuContentRect(menuPxW, menuPxH, menuCntX, menuCntY, menuCntW, menuCntH, menuFitS);
        // 只在尺寸变化时打一行，方便核对黑边后按钮到底落在哪
        if (menuCntW != menuCntLastW || menuCntH != menuCntLastH)
        {
            menuCntLastW = menuCntW;
            menuCntLastH = menuCntH;
            SDL_Log("[menu] 内容区 %dx%d @ (%d,%d)，fit=%.3f（窗口 %dx%d）",
                menuCntW, menuCntH, menuCntX, menuCntY, menuFitS, menuPxW, menuPxH);
        }
        // 按钮排布 / 合成都放进内容矩形里，和上屏的 aspect-fit 对齐（非 16:9 也不再错位）
        SDL5::LayoutMenuButtons(M_menuButtons, menuCntW, menuCntH);

        // 隐藏界面：只清这一帧的 rect，比例不动，下一帧重新排布时自动回到原位
        if (g_menuUiHidden)
            for (int i = 0; i < (int)M_menuButtons.size(); ++i)
                if (i != kMenuEyeIndex)
                    M_menuButtons[i].rect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f };
        // 按下反馈的衰减：按真实时间走（0 → 1 用了 kPressSeconds 秒），和 40ms 的合成节拍解耦，
        // 这样即使某一帧卡了，缩放也能正常回弹。
        {
            static Uint64 s_pressTick = 0;
            const Uint64 nowTick = SDL_GetTicks();
            const float dt = (s_pressTick == 0) ? 0.0f : (float)(nowTick - s_pressTick) / 1000.0f;
            s_pressTick = nowTick;
            const float step = (SDL5::kPressSeconds > 0.0f) ? dt / SDL5::kPressSeconds : 1.0f;
            for (auto& b : M_menuButtons)
                if (b.pressAnim > 0.0f)
                    b.pressAnim = std::max(0.0f, b.pressAnim - step);
        }

        // 撤销按钮（undo-alt）主菜单里不摆在桌面上：矩形清零 → 不画也不可点，
        // 撤销按钮（undo-alt）主菜单里不摆在桌面上：矩形清零 → 不画也不可点，
        // 只有点了手柄开始游戏之后，才在游戏画面右下角出现

        {
            float gx = 0.0f, gy = 0.0f;
            SDL_GetMouseState(&gx, &gy);
            // 物理像素再减内容矩形左上角，才落进按钮所在的「内容坐标」
            menuHotButton = SDL5::HitTestMenuButtons(M_menuButtons,
                gx * menuScaleX - (float)menuCntX, gy * menuScaleY - (float)menuCntY);
            for (int i = 0; i < (int)M_menuButtons.size(); ++i)
                M_menuButtons[i].hovered = (i != 8 && i == menuHotButton);
        }

        M_pad.SelfTestTick(SDL_GetTicks());   // 只有 CUTEKALI_PAD_SELFTEST=1 时才真的注入按钮

        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            M_pad.HandleEvent(event);   // 手柄：连接 / 断开 / 按下 / 松开
            if (event.type == SDL_EVENT_QUIT) M_running = false;
            else if (event.type == SDL_EVENT_KEY_DOWN)
            {
                // 手柄页正在等按钮：键盘只认 Esc（取消），其余不往下传
                if (M_settingsOpen && M_settingsPage == 2 && M_padEditing >= 0)
                {
                    if (event.key.key == SDLK_ESCAPE)
                    {
                        M_padEditing = -1;
                        M_settingsRev++;
                        SDL_Log("[settings] 取消手柄绑定");
                    }
                }
                // 按键页正在等按键：这一下键盘只用来完成绑定，不往下传
                else if (M_settingsOpen && M_settingsPage == 1 && M_bindEditing >= 0)
                {
                    if (event.key.key == SDLK_ESCAPE)
                    {
                        M_bindEditing = -1;
                        M_settingsRev++;
                        SDL_Log("[settings] 取消绑定");
                    }
                    else
                    {
                        // 记 scancode（物理键位），同步给引擎 + 落盘
                        M_bindScancode[M_bindEditing] = event.key.scancode;
                        ApplyBindings(*this);
                        SaveSettings(*this);
                        SDL_Log("[settings] 绑定 %s = %s", kKeysLeft[0][M_bindEditing],
                            M_keyBindings[M_bindEditing].c_str());
                        M_bindEditing = -1;
                        M_settingsRev++;
                    }
                }
                // 冗余出口：万一屏幕上连闭眼按钮都被挡住/点不到，键盘也能把界面要回来
                else if (event.key.key == SDLK_F1 ||
                         (event.key.key == SDLK_Z && (event.key.mod & SDL_KMOD_CTRL)))
                {
                    g_menuUiHidden = !g_menuUiHidden;
                    SDL_Log("[menu] 界面%s（F1 / Ctrl+Z 可再翻回来）",
                        g_menuUiHidden ? "已隐藏" : "已恢复");
                }
                else if (event.key.key == SDLK_ESCAPE)
                {
                    if (M_settingsOpen)
                    {
                        if (M_settingsPage != 0)   // 子页（键盘页 / 手柄页）：Esc 先退回根页
                        {
                            M_settingsPage = 0;
                            M_bindEditing = -1;
                            M_padEditing = -1;
                            M_settingsRev++;
                            SDL_Log("[settings] 返回设置页");
                        }
                        else
                        {
                            M_settingsOpen = false;
                            SDL_Log("[settings] 关闭设置页");
                        }
                    }
                    else M_running = false;
                }
                else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER || event.key.key == SDLK_SPACE)
                    Start_a_new_Game = true;   // 回车 / 空格 / 小键盘回车 → 进游戏
            }
            else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT)
            {
                const float mx = event.button.x * menuScaleX;   // 窗口 → 画面物理像素
                const float my = event.button.y * menuScaleY;

                // 设置页叠在合成帧上，坐标空间是帧尺寸 → 先减内容矩形左上角，再乘帧/内容 比例
                int   uiW = 0, uiH = 0, offX = 0, offY = 0;
                float uiK = 1.0f;
                GetMenuUiSpace(menuCntX, menuCntY, menuCntW, menuCntH, uiW, uiH, uiK, offX, offY);
                const float sx = (mx - (float)offX) * uiK;
                const float sy = (my - (float)offY) * uiK;

                // 设置页打开时：滑块先吃事件，吃掉了就不再去点值行/按钮
                if (!M_settingsOpen ||
                    !SettingsConsumesMouse(event, uiW, uiH, uiK, M_settingsPage,
                        M_volumeSlider, sx, sy))
                {
                    if (M_settingsOpen && SettingsClickAt(*this, uiW, uiH, sx, sy))
                    {
                        // 值行自己消化掉了（切语言 / 换页 / 弹版本 / 等按键）
                    }
                    else
                    {
                        const int hit = SDL5::HitTestMenuButtons(M_menuButtons,
                            mx - (float)menuCntX, my - (float)menuCntY);
                        if (hit >= 0 && M_menuButtons[hit].onClick)
                        {
                            M_menuButtons[hit].pressAnim = 1.0f;   // 按下反馈：缩一下再回弹
                            M_menuButtons[hit].onClick();
                        }
                        else if (M_settingsOpen)
                        {
                            // 设置页开着时点空白处 = 关掉它
                            M_settingsOpen = false;
                            SDL_Log("[settings] 关闭设置页（点空白）");
                        }
                    }
                }
            }
            else if (M_settingsOpen && event.type == SDL_EVENT_MOUSE_MOTION)
            {
                int   uiW = 0, uiH = 0, offX = 0, offY = 0;
                float uiK = 1.0f;
                GetMenuUiSpace(menuCntX, menuCntY, menuCntW, menuCntH, uiW, uiH, uiK, offX, offY);
                SettingsConsumesMouse(event, uiW, uiH, uiK, M_settingsPage, M_volumeSlider,
                    (event.motion.x * menuScaleX - (float)offX) * uiK,
                    (event.motion.y * menuScaleY - (float)offY) * uiK);
            }
            else if (M_settingsOpen && event.type == SDL_EVENT_MOUSE_BUTTON_UP)
            {
                int   uiW = 0, uiH = 0, offX = 0, offY = 0;
                float uiK = 1.0f;
                GetMenuUiSpace(menuCntX, menuCntY, menuCntW, menuCntH, uiW, uiH, uiK, offX, offY);
                SettingsConsumesMouse(event, uiW, uiH, uiK, M_settingsPage, M_volumeSlider,
                    (event.button.x * menuScaleX - (float)offX) * uiK,
                    (event.button.y * menuScaleY - (float)offY) * uiK);
                SaveSettings(*this);   // 拖完滑块把音量写进 save/keybind.ini
            }
        }
        if (!M_running) break;
        if (Start_a_new_Game)
        {
            Back_to_main_menu = false;

            // 进游戏才把"撤销"按钮放上屏幕：先把它烘成两张纹理（正常 / 悬停，256×256）
            if (!M_undoTexNormal && M_menuButtons.size() > 8)
            {
                if (SDL5::BuildMenuButtonTextures(M_GPUDevice_Pointer, M_menuButtons[8],
                    M_undoTexNormal, M_undoTexHover, 256))
                    SDL_Log("[button] 撤销按钮已烘成屏幕纹理（256px）");
                else
                    SDL_Log("[button] 撤销按钮纹理生成失败（图标没载入？）");
            }
            // 只标"烘好了"，不直接上屏：这个按钮现在跟着存档面板一起显示 / 隐藏
            // （每帧在 UI 布局段按 M_inputBox.visible || M_loadBox.visible 对齐）
            M_undoReady = (M_undoTexNormal != nullptr);
            M_undoVisible = false;
            M_inGame = true;   // 手柄按钮从这里开始推进移动
            g_menuUiHidden = false;   // 回主菜单时界面自动恢复，别让玩家带着"空屏"回来

            // 右上角的"设置"按钮：把 SET.png 按同一套烘成正常 / 悬停两张 256px 方图
            // 本仓不带美术素材（SET.png 不存在），这时退回程序化齿轮，别让按钮整枚消失
            if (!M_setTexNormal)
            {
                const std::string setCandidates[] =
                {
                    "resources/Desktop/SET.png",
                    "../../OutPut/resources/Desktop/SET.png",
                    "D:/Evil Paper Man/OutPut/resources/Desktop/SET.png",
                };
                std::string setPath;
                for (const std::string& c : setCandidates)
                    if (std::filesystem::exists(c)) { setPath = c; break; }

                ImageData setImg;
                if (!setPath.empty())
                {
                    setImg = EnGine::LoadImageRGBA(setPath.c_str());
                    if (setImg.pixels.empty())
                        SDL_Log("[button] SET.png 解码失败: %s", setPath.c_str());
                }
                if (setImg.pixels.empty())
                {
                    if (!setPath.empty()) SDL_Log("[button] SET.png 用不了，改用程序化齿轮占位");
                    else                  SDL_Log("[button] 找不到 SET.png，右上角设置按钮改用程序化齿轮占位");
                    setImg = MakeGearIcon(256);
                }

                SDL5::MenuButton setBtn;
                setBtn.name = "SET";
                setBtn.path = setPath;
                setBtn.iconPixels = std::move(setImg.pixels);
                setBtn.iconW = setImg.width;
                setBtn.iconH = setImg.height;

                // 真 PNG 保留原图颜色（可能是彩色/线稿图标）；程序化齿轮是白剪影，走统一染色
                if (SDL5::BuildMenuButtonTextures(M_GPUDevice_Pointer, setBtn,
                    M_setTexNormal, M_setTexHover, 256, !setPath.empty()))
                    SDL_Log("[button] 设置按钮已烘成屏幕纹理（256px，%dx%d 图标，%s）",
                        setBtn.iconW, setBtn.iconH, setPath.empty() ? "程序化齿轮" : setPath.c_str());
                else
                    SDL_Log("[button] 设置按钮纹理生成失败（SET.png 没载入？）");
            }
            M_setVisible = (M_setTexNormal != nullptr);

            M_inputBox.fontPath = FindSettingsFontPath();   // 存档面板文字用同一份中文字体

            UploadHudTexture(M_GPUDevice_Pointer, sysinfo.QueryTitleLine());   // 左下角那行别等一秒才出现

            PauseMenuPlayer();      // 进游戏：停解码线程、清空环形槽
            goto main_game;
        }

        // 每帧试取一张：环形缓冲里的下一帧 + 图标按钮合成 → 唯一那张纹理覆盖上传 → blit 满屏
        PullMenuFrame(M_menuButtons, menuCntW, menuCntH);   // 没解出来就保持上一张

        // 一张帧都没有（新工程没美术素材）：用渐变占位顶上，保证有底图、按钮能合成
        if (!g_menu.HasComposite())
        {
            static ImageData s_placeholder;
            if (s_placeholder.pixels.empty()) s_placeholder = MakeMenuPlaceholder();
            if (!s_placeholder.pixels.empty())
                CompositeMenuFrame(s_placeholder, M_menuButtons, menuCntW, menuCntH);
        }

        if (g_menu.HasComposite())
        {
            ImageData& frame = g_menu.composite;

            // 字体署名：右上角，右对齐贴边（16k / 14k 和左上角占用小字同一套留白）。
            // 设置页打开时它会压在半透明面板上，索性先不画。
            if (!M_settingsOpen)
            {
                int cW = 0, cH = 0, cOX = 0, cOY = 0;
                float cK = 1.0f;
                GetMenuUiSpace(menuCntX, menuCntY, menuCntW, menuCntH, cW, cH, cK, cOX, cOY);
                if (SDL_Surface* credit = BuildMenuCreditSurface(cK))
                {
                    const int margin = (int)(16.0f * cK + 0.5f);
                    const int top    = (int)(14.0f * cK + 0.5f);
                    BlendSurfaceAt(frame, credit, frame.width - margin - credit->w, top);
                }
            }

            if (M_settingsOpen)
            {
                if (M_tipUntil && SDL_GetTicks() >= M_tipUntil) M_tipUntil = 0;

                // 叠层 UI 的坐标空间 = 当前合成帧（720p），字号也按它缩
                int   uiW = 0, uiH = 0, offX = 0, offY = 0;
                float uiK = 1.0f;
                GetMenuUiSpace(menuCntX, menuCntY, menuCntW, menuCntH, uiW, uiH, uiK, offX, offY);

                // 鼠标在哪条值上（正在等按键 / 等手柄按钮时不亮）
                SDL_Rect hotRect{ 0, 0, 0, 0 };
                bool hasHot = false;

                SettingsView view;
                view.binds = M_keyBindings;
                view.editing = M_bindEditing;
                view.padBinds = M_padBindings;
                view.padEditing = M_padEditing;

                std::string padStatus;   // 手柄页第 6 行：连接状态
                if (M_settingsPage == 2)
                {
                    padStatus = M_pad.Connected()
                        ? (std::string(M_language ? "Connected: " : "已连接：") + M_pad.Name())
                        : (M_language ? "No gamepad detected - plug one in to auto-connect"
                            : "未检测到手柄（插上会自动识别）");
                    view.padStatus = padStatus.c_str();
                }

                // 没有手柄的手柄页不亮下划线：那一行点了也绑不了
                if (M_bindEditing < 0 && M_padEditing < 0 &&
                    !(M_settingsPage == 2 && !M_pad.Connected()))
                {
                    float mx = 0.0f, my = 0.0f;
                    SDL_GetMouseState(&mx, &my);
                    mx = (mx * menuScaleX - (float)offX) * uiK;
                    my = (my * menuScaleY - (float)offY) * uiK;
                    const int hotRow = SettingsValueRowAt(uiW, uiH, M_settingsPage, M_language,
                        view, mx, my);
                    hasHot = (hotRow >= 0) &&
                        SettingsValueRect(uiW, uiH, M_settingsPage, M_language, hotRow,
                            view, hotRect);
                }

                BuildSettingsSurface(uiW, uiH, M_settingsRev, M_language, M_settingsPage, view, uiK);
                if (M_settingsPage == 0) LayoutSettingsSlider(M_volumeSlider, uiW, uiH, uiK);
                else M_volumeSlider.rect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f };   // 按键页不摆滑块
                OverlaySettings(frame, M_volumeSlider, hasHot ? &hotRect : nullptr, M_tipUntil, uiK);
            }

            // 画面里也放一份：左上角（右下角是动画自带字幕，左下角是一排图标，都躲开）
            // 字号和留白都按合成帧缩放 k，屏幕上才是 26px 设计值，而不是被 1.5× 放大成 39px
            if (!menuHudLine.empty())
            {
                int hudW = 0, hudH = 0, hudOX = 0, hudOY = 0;
                float hudK = 1.0f;
                GetMenuUiSpace(menuCntX, menuCntY, menuCntW, menuCntH, hudW, hudH, hudK, hudOX, hudOY);
                if (SDL_Surface* hud = BuildMenuHudSurface(menuHudLine, hudK))
                {
                    const int ox = (int)(16.0f * hudK + 0.5f);
                    const int oy = (int)(14.0f * hudK + 0.5f);
                    BlendSurfaceAt(frame, hud, ox, oy);
                }
            }

            PresentMenuFrameCPU(M_GPUDevice_Pointer, M_Window_Pointer, frame);
        }

        SDL_Delay(40);   // 60 FPS 节流：82 帧 ≈ 1.4 秒一轮；想慢就调大（33 ≈ 30 FPS）
    }

main_game:

    M_playTime = 0.0;      // 每次进游戏重新计本局时长

    // 按编号加载一档存档：恢复相机 / 区块 / 时长，读完退回存档信息面板
    auto doLoadArchive = [&](int idx) -> bool
    {
        const SaveSlotInfo sv = ReadArchive(idx);
        if (!sv.exists)
        {
            M_loadBox.notice = "没有找到这个存档";
            M_loadBox.noticeBad = true;
            SDL_Log("[load] 编号 %d 没有对应目录（%s）", idx, ArchiveDir(idx).c_str());
            return false;
        }

        EnGine::g_camPos = { sv.x, sv.y, sv.z };
        EnGine::g_yaw = sv.yaw;
        EnGine::g_pitch = sv.pitch;
        M_playTime = sv.playTime;

        // 世界时间与生命值：老存档（没有 day/phase、也没 world= / hp=）就保持当前值，不把玩家清零
        if (sv.worldTime >= 0.0) EnGine::g_worldTime = sv.worldTime;
        if (sv.hp >= 0.0f) g_cuteKaliHp = std::min(g_cuteKaliHpMax, sv.hp);

        M_currentArchiveIndex = idx;
        M_inputBox.text = sv.name;

        const std::vector<EnGine::WorldChunk> chunks = world.ReadFileAbs(sv.dir + "/world.world");
        if (!chunks.empty())
        {
            world.RestoreAll(chunks, sv.x, sv.z);   // 区块整批装回内存
            UploadWorldMesh();                      // 重拼网格重传 GPU
            RefreshPropInstances();                 // 读档后石头/树按同一套规则原地长回来（无需求存它们本身）
        }

        const int    clockH = (int)EnGine::WorldHour();
        const int    clockM = (int)((EnGine::WorldHour() - (float)clockH) * 60.0f);
        const char*  tsrc   = (sv.day >= 1 && sv.phase >= 0.0) ? "day/phase" : "world（旧绝对秒）";
        SDL_Log("[load] 已加载 %s「%s」→ (%.1f, %.1f, %.1f)，区块 %zu 个，世界第%d天 %02d:%02d（相位 %.3f，来源 %s），HP %.0f",
                sv.dir.c_str(), sv.name.c_str(), sv.x, sv.y, sv.z, chunks.size(),
                EnGine::WorldDay(), clockH, clockM, (double)EnGine::WorldDayPhase(), tsrc, g_cuteKaliHp);

        M_loadBox.Close();          // 读到了就回存档信息面板
        M_inputBox.Open();
        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
        M_inputRefreshTick = SDL_GetTicks();
        SDL_StartTextInput(M_Window_Pointer);
        return true;
    };

    // 按编号把一档存档挪进回收站（整个 World archive N 目录搬走，不真删），完事回存档信息面板
    auto doDeleteArchive = [&](int idx) -> bool
    {
        const SaveSlotInfo sv = ReadArchive(idx);
        if (!sv.exists)
        {
            M_loadBox.notice = "没有找到这个存档";
            M_loadBox.noticeBad = true;
            SDL_Log("[delete] 编号 %d 没有对应目录（%s）", idx, ArchiveDir(idx).c_str());
            return false;
        }

        // 不真删：整档丢进 Windows 系统回收站，玩家可以在资源管理器里「还原」
        std::string err;
        if (!SendDirToSystemRecycleBin(sv.dir, err))
        {
            M_loadBox.notice = std::string("移进回收站失败（") + err + "）";
            M_loadBox.noticeBad = true;
            SDL_Log("[delete] 移进回收站失败 %s（%s）", sv.dir.c_str(), err.c_str());
            return false;
        }
        SDL_Log("[delete] 已移进 Windows 回收站 %s（编号 %s）", sv.dir.c_str(), sv.id.c_str());

        if (M_currentArchiveIndex == idx) M_currentArchiveIndex = 0;   // 删的正是当前档 → 回退到最新

        M_loadBox.Close();
        M_inputBox.Open();
        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
        M_inputRefreshTick = SDL_GetTicks();
        SDL_StartTextInput(M_Window_Pointer);
        return true;
    };

    // ---------- 游戏内每帧的顺序（改顺序前先看清楚谁依赖谁） ----------
    //   1. 手柄自测注入（只有 CUTEKALI_PAD_SELFTEST=1 时才有效果）
    //   2. 事件泵：先给"加载存档面板"，再给"存档面板"，都没吃掉才轮到 M_pad / 引擎输入
    //      （面板吃事件必须 return/continue 掉，否则点一下既关面板又转视角）
    //   3. dt 推进：UpdateModelMove / UpdateCuteKaliFrame / windTime / UpdateCameraMove / UpdateProbePitch
    //   4. 角色跟随：八重神子绑 W/S 位移、CuteKali 跟着相机水平走
    //   5. 世界流式：world.Update 返回 true 才重拼网格 + 重算石头（20 格才触发一次）
    //   6. 云层：相机跨过 28 米一格就重拼
    //   7. 每秒一次：窗口标题 + 左下角 HUD 小字（PDH/DXGI 查询有毫秒开销，别每帧做）
    //   8. UI 布局：天空穹顶跟相机、撤销/设置按钮的矩形与悬停、两个面板的重烘
    //   9. 拼 drawList（石头插在天空之前）→ RenderFrame
    //  10. 撤销键 / 撤销按钮 → goto main_menu（先复位所有"仅在游戏里"的状态）
    while (M_running)
    {
        M_pad.SelfTestTick(SDL_GetTicks());   // 自测模式下游戏里也注入按钮，用来验证手柄移动

        // 事件：退出 + 鼠标拖拽更新 yaw/pitch + 窗口尺寸 + 方向键移动模型 + WASD 平移相机
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT) M_running = false;

            // ---------- 撤销按钮抢在面板前面判 ----------
            // 它现在只在存档面板开着时出现，而下面两段面板逻辑会把"点面板外"的点击吃掉（拿去关面板），
            // 放在它们后面就永远点不到。所以这里先用上一帧算出的矩形判一次：命中就直接回主菜单。
            if (M_undoVisible && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                event.button.button == SDL_BUTTON_LEFT)
            {
                int ww0 = 0, wh0 = 0, pw0 = 0, ph0 = 0;
                SDL_GetWindowSize(M_Window_Pointer, &ww0, &wh0);
                SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw0, &ph0);
                const float scx0 = (ww0 > 0) ? (float)pw0 / (float)ww0 : 1.0f;
                const float scy0 = (wh0 > 0) ? (float)ph0 / (float)wh0 : 1.0f;
                const float mx0 = event.button.x * scx0, my0 = event.button.y * scy0;
                const SDL_FRect& r0 = M_undoRect;
                if (r0.w > 0.0f && mx0 >= r0.x && mx0 < r0.x + r0.w &&
                    my0 >= r0.y && my0 < r0.y + r0.h)
                {
                    SDL_Log("[button] 撤销 → 返回主菜单");
                    Back_to_main_menu = true;
                    continue;
                }
            }

            // ---------- 加载存档面板（点「读取存档」切过来）：一样先吃键鼠，不落到场景里 ----------
            if (M_loadBox.visible)
            {
                bool consumed = false;

                if (event.type == SDL_EVENT_TEXT_INPUT)
                {
                    M_loadBox.Append(event.text.text);
                    M_loadBox.notice.clear();
                    consumed = true;
                }
                else if (event.type == SDL_EVENT_KEY_DOWN)
                {
                    if (event.key.key == SDLK_BACKSPACE)
                    {
                        M_loadBox.Backspace();
                        M_loadBox.notice.clear();
                        consumed = true;
                    }
                    else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER)
                    {
                        const int idx = ParseArchiveIndex(M_loadBox.text);
                        if (idx <= 0)
                        {
                            M_loadBox.notice = "编号不对，格式 0000-0000-0001";
                            M_loadBox.noticeBad = true;
                        }
                        else
                        {
                            if (M_loadBox.purpose == 1) { doDeleteArchive(idx); }
                            else                        { doLoadArchive(idx); }
                        }
                        consumed = true;
                    }
                    else if (event.key.scancode == M_bindScancode[4])
                    {
                        SDL_Log("[loadbox] 撤销键 → 存档信息面板");
                        M_loadBox.Close();
                        M_inputBox.Open();
                        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
                        M_inputRefreshTick = SDL_GetTicks();
                        consumed = true;
                    }
                }
                else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT)
                {
                    int ww2 = 0, wh2 = 0, pw2 = 0, ph2 = 0;
                    SDL_GetWindowSize(M_Window_Pointer, &ww2, &wh2);
                    SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw2, &ph2);
                    const float scx2 = (ww2 > 0) ? (float)pw2 / (float)ww2 : 1.0f;
                    const float scy2 = (wh2 > 0) ? (float)ph2 / (float)wh2 : 1.0f;
                    const float mx2 = event.button.x * scx2, my2 = event.button.y * scy2;

                    M_loadBox.Layout((float)pw2, (float)ph2);   // 窗口尺寸可能刚变过，先重算矩形

                    if (M_loadBox.HitTest(M_loadBox.btnConfirm, mx2, my2))
                    {
                        const int idx = ParseArchiveIndex(M_loadBox.text);
                        if (idx <= 0)
                        {
                            M_loadBox.notice = "编号不对，格式 0000-0000-0001";
                            M_loadBox.noticeBad = true;
                        }
                        else
                        {
                            if (M_loadBox.purpose == 1) { doDeleteArchive(idx); }
                            else                        { doLoadArchive(idx); }
                        }
                    }
                    else if (M_loadBox.HitTest(M_loadBox.btnBack, mx2, my2))
                    {
                        SDL_Log("[loadbox] 返回 → 存档信息面板");
                        M_loadBox.Close();
                        M_inputBox.Open();
                        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
                        M_inputRefreshTick = SDL_GetTicks();
                    }
                    else if (M_loadBox.HitTest(M_loadBox.field, mx2, my2))
                    {
                        M_loadBox.blinkT0 = SDL_GetTicks();
                    }
                    else if (!M_loadBox.HitTest(M_loadBox.panel, mx2, my2))
                    {
                        SDL_Log("[loadbox] 点面板外 → 收起");
                        M_loadBox.Close();
                        M_inputBox.Close();
                        SDL_StopTextInput(M_Window_Pointer);
                    }

                    consumed = true;
                }
                else if (event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_WHEEL)
                {
                    consumed = true;
                }

                if (consumed) continue;
            }

            // ---------- 存档面板（点右上角齿轮打开）：它开着就先吃键鼠，不让引擎接着用 ----------
            if (M_inputBox.visible)
            {
                bool consumed = false;

                if (event.type == SDL_EVENT_TEXT_INPUT)
                {
                    M_inputBox.Append(event.text.text);            // IME 上屏的中文也走这里
                    consumed = true;
                }
                else if (event.type == SDL_EVENT_KEY_DOWN)
                {
                    const SDL_Keycode keyCode = event.key.key;
                    if (keyCode == SDLK_BACKSPACE)
                    {
                        M_inputBox.Backspace();
                        consumed = true;
                    }
                    else if (keyCode == SDLK_RETURN || keyCode == SDLK_KP_ENTER)
                    {
                        SDL_Log("[inputbox] 存档名称 = %s", M_inputBox.text.c_str());
                        M_inputBox.Close();
                        SDL_StopTextInput(M_Window_Pointer);
                        consumed = true;
                    }
                    else if (event.key.scancode == M_bindScancode[4])   // 撤销键（默认 Esc）先关面板，不回主菜单
                    {
                        SDL_Log("[inputbox] 撤销键 → 关闭存档面板");
                        M_inputBox.Close();
                        SDL_StopTextInput(M_Window_Pointer);
                        consumed = true;
                    }
                }
                else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT)
                {
                    int ww2 = 0, wh2 = 0, pw2 = 0, ph2 = 0;
                    SDL_GetWindowSize(M_Window_Pointer, &ww2, &wh2);
                    SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw2, &ph2);
                    const float scx2 = (ww2 > 0) ? (float)pw2 / (float)ww2 : 1.0f;
                    const float scy2 = (wh2 > 0) ? (float)ph2 / (float)wh2 : 1.0f;
                    const float mx2 = event.button.x * scx2, my2 = event.button.y * scy2;

                    if (M_inputBox.HitTest(M_inputBox.closeHit, mx2, my2))
                    {
                        SDL_Log("[inputbox] 关闭叉 → 收起存档面板");
                        M_inputBox.Close();
                        SDL_StopTextInput(M_Window_Pointer);
                    }
                    else if (M_inputBox.HitTest(M_inputBox.clearHit, mx2, my2))
                    {
                        M_inputBox.Clear();
                        SDL_Log("[inputbox] 已清空存档名称");
                    }
                    else if (M_inputBox.HitTest(M_inputBox.field, mx2, my2))
                    {
                        M_inputBox.blinkT0 = SDL_GetTicks();
                        SDL_Log("[inputbox] 输入框已激活（光标重新闪）");
                    }
                    else if (M_inputBox.HitTest(M_inputBox.btnLoad, mx2, my2))
                    {
                        SDL_Log("[button] 读取存档 → 加载存档面板（输入编号）");
                        M_loadBox.Open();
                        M_loadBox.Layout((float)pw2, (float)ph2);
                        M_inputBox.Close();
                        SDL_StartTextInput(M_Window_Pointer);   // 键盘输入不能断，不然敲不进编号
                    }
                    else if (M_inputBox.HitTest(M_inputBox.btnDelete, mx2, my2))
                    {
                        SDL_Log("[button] 删除存档 → 删除存档面板（输入编号）");
                        M_loadBox.Open(1);                                  // 1 = 删除模式
                        M_loadBox.Layout((float)pw2, (float)ph2);
                        M_inputBox.Close();
                        SDL_StartTextInput(M_Window_Pointer);
                    }
                    else if (M_inputBox.HitTest(M_inputBox.btnSave, mx2, my2))
                    {
                        const std::string nm = M_inputBox.text.empty()
                                                   ? std::string("未命名存档") : M_inputBox.text;
                        int idx = 0;
                        if (WriteArchive(world, nm, M_playTime, idx))
                        {
                            M_currentArchiveIndex = idx;
                            M_inputBox.text = nm;
                            RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
                            M_inputRefreshTick = SDL_GetTicks();
                            SDL_Log("[save] 新建 Save World/World archive %d「%s」：X %d Z %d，时长 %s，区块 %zu 个",
                                    idx, nm.c_str(), (int)EnGine::g_camPos.x,
                                    (int)EnGine::g_camPos.z, PlayTimeText(M_playTime).c_str(),
                                    world.loaded.size());
                        }
                    }
                    else if (!M_inputBox.HitTest(M_inputBox.panel, mx2, my2))
                    {
                        SDL_Log("[inputbox] 点面板外 → 收起");
                        M_inputBox.Close();
                        SDL_StopTextInput(M_Window_Pointer);
                    }

                    consumed = true;   // 面板开着时鼠标一律不落到场景里（不然会转视角）
                }
                else if (event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_WHEEL)
                {
                    consumed = true;   // 面板开着时拖鼠标不转视角、滚轮不推镜头
                }

                if (consumed) continue;
            }

            M_pad.HandleEvent(event);
            EnGine::HandleWindowEvent(event);
            EnGine::HandleMouseEvent(event);
            EnGine::HandleKeyEvent(event);

            // 撤销键（设置页可改，默认 Esc）：按一下也回主菜单
            if (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == M_bindScancode[4])
            {
                SDL_Log("[button] 撤销键 → 返回主菜单");
                Back_to_main_menu = true;
            }

            // 游戏内撤销按钮的点击判定已经提到事件循环最前面（面板会吃点击，放这里点不到）

            // 游戏内右上角的"设置"（齿轮）按钮：开着面板时再点一下 = 收起
            if (M_setVisible && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                event.button.button == SDL_BUTTON_LEFT)
            {
                int ww = 0, wh = 0, pw = 0, ph = 0;
                SDL_GetWindowSize(M_Window_Pointer, &ww, &wh);
                SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
                const float scx = (ww > 0) ? (float)pw / (float)ww : 1.0f;
                const float scy = (wh > 0) ? (float)ph / (float)wh : 1.0f;
                const float mx = event.button.x * scx, my = event.button.y * scy;
                const SDL_FRect& sr = M_setRect;
                if (sr.w > 0.0f && mx >= sr.x && mx < sr.x + sr.w && my >= sr.y && my < sr.y + sr.h)
                {
                    if (M_inputBox.visible || M_loadBox.visible)
                    {
                        SDL_Log("[button] 齿轮 → 收起存档面板");
                        M_inputBox.Close();
                        M_loadBox.Close();
                        SDL_StopTextInput(M_Window_Pointer);
                    }
                    else
                    {
                        SDL_Log("[button] 齿轮 → 打开存档面板（输入框）");
                        M_currentArchiveIndex = MaxArchiveIndex();        // 面板先认最新那一档
                        M_inputBox.Open();
                        RefreshInputBox(M_inputBox, M_playTime, true, M_currentArchiveIndex);
                        M_inputRefreshTick = SDL_GetTicks();
                        M_inputBox.Layout((float)pw, (float)ph);   // 先把矩形算出来，第一帧就能点
                        SDL_StartTextInput(M_Window_Pointer);      // 开键盘输入（中文走 IME 上屏事件）
                    }
                }
            }
        }

        // 手柄撤销键：回调只举手，这里统一跳转（和键盘 Esc 走同一条路）
        if (M_padUndoRequested)
        {
            M_padUndoRequested = false;
            SDL_Log("[pad] 手柄撤销键 → 返回主菜单");
            Back_to_main_menu = true;
        }

        // 帧间隔（秒）：方向键 / WASD 都用"按住 + 时间"推进，帧率变化时速度保持一致
        const Uint64 nowCounter = SDL_GetPerformanceCounter();
        const float dtReal = (float)((double)(nowCounter - lastCounter) / (double)SDL_GetPerformanceFrequency());
        lastCounter = nowCounter;

        // 世界时间（唯一的一只钟）。游戏内齿轮面板（存档 / 读档）开着 → 不推进，这里拿到的 dt 直接是 0，
        // 于是下面这一串——走路脚步、纸片人帧、草随风摆、相机平移、控制点慢扫、史莱姆呼吸、
        // 怪物扣血、CuteKali 回血——一起定格，但渲染照常出帧。这就是"时间暂停"。
        // 面板状态每帧对齐一次，不在每个系统里各写一遍 if(暂停)。
        EnGine::g_worldPaused = (M_inputBox.visible || M_loadBox.visible);
        const float dt = EnGine::AdvanceWorldTime(dtReal);   // 暂停时返回 0

        M_playTime += dt;           // 存档"游戏时间"就是这局的累计秒数（暂停的这段不算）
        EnGine::UpdateModelMove(dt);
        EnGine::UpdateCuteKaliFrame(dt);   // 按住 Q / E 时按 60ms 一张推进帧号（松开即停）
        EnGine::UpdateCameraMove(dt);
        EnGine::UpdateProbePitch(dt);   // 控制点探针的仰角 φ：按住 [ / ] 手调，松手后自动慢扫

        // ----- 八重神子绑 W/S：按住 W 往镜头走、S 往后退，松开站定（＋/－ 也能转身） -----
        for (ModelInstance& inst : instances)
            if (inst.shape == 28)
            {
                inst.position.x = kYaeHomePos.x + EnGine::g_modelOffsetX;
                inst.position.y = kYaeHomePos.y;
                inst.position.z = kYaeHomePos.z + EnGine::g_modelOffsetZ;
                inst.yaw = kYaeHomeYaw + EnGine::g_modelYaw;
                break;
            }

        // ----- CuteKali（纸片人 shape==30）跟着相机走 -----
        // WASD / 滚轮让相机前后左右平移时，她按同样的水平位移跟过去 —— 屏幕上位置基本不动，
        // 看着就是"她在往前走、相机跟着"。相机旋转（拖鼠标改 yaw/pitch）不产生水平位移，
        // 所以她只转视角、位置不变。移动动画还没做，先整体平移。
        {
            EnGine::EnsureCameraPos();
            const float camDX = EnGine::g_camPos.x - EnGine::g_camSpawnPos.x;
            const float camDZ = EnGine::g_camPos.z - EnGine::g_camSpawnPos.z;
            for (ModelInstance& inst : instances)
                if (inst.shape == 30)
                {
                    inst.position.x = kDollHomePos.x + camDX;
                    inst.position.z = kDollHomePos.z + camDZ;
                }
        }

        // ---------- 史莱姆：呼吸动画 + 接触扣血 ----------
        // ① 呼吸：g_windTime 驱动 sin，身体整体一胀一缩（±4.5%），再叠 1.2cm 的上下浮动，
        //    读起来是"胶体在自重下轻轻起伏"，不是整块平移。眼白/瞳孔按同一比例抬高，才不会穿出表面。
        // ② 扣血：玩家 = CuteKali 那一条 shape 30 实例（她跟着相机平移）。她与史莱姆的水平距离进到
        //    1.10 米就算撞上，每 1 秒扣 10 点。只改 Common.h 的 g_cuteKaliHp 一个变量 ——
        //    血条的粉条长度和「生命值 XX」提示都读它，会自动跟着变（那边每帧比一次比例，变了才重烘位图）。
        {
            static const DirectX::XMFLOAT3 kSlimeHome{ 1.15f, -0.7f, -1.10f };   // 史莱姆站位（脚底）
            static const float kSlimeBaseScale = 0.62f;                          // 身体基准缩放（1 米高 → 0.62 米）
            static const float kSlimeEyeY      = -0.378f;                        // 眼白/瞳孔基准高度
            static const float kSlimeTouchR    = 1.10f;                          // 接触半径（身体半宽 + 一点余量）
            static const float kSlimeHitDamage = 10.0f;                          // 每次接触扣多少血
            static const double kSlimeHitInterval = 1.0;                         // 扣血间隔（世界秒）
            static const float kCuteKaliRegenPerSec = 1.0f;                          // 脱战每秒回多少血
            const float kEyeLift = kSlimeEyeY - kSlimeHome.y;                     // 眼睛相对脚底的高度（0.322）

            const float phase   = (float)EnGine::g_worldTime * 2.4f;
            const float breathe = 1.0f + 0.045f * std::sin(phase);                       // 一胀一缩
            const float bob     = 0.012f * (0.5f + 0.5f * std::sin(phase + 1.5708f));    // 上下浮动 ≤1.2cm

            for (ModelInstance& inst : instances)
            {
                if (inst.shape == 24 && inst.material == 18)          // 身体
                {
                    inst.scale = kSlimeBaseScale * breathe;
                    inst.position.y = kSlimeHome.y + bob;
                }
                else if (inst.shape == 25)                            // 眼白 + 瞳孔：跟着身体抬
                {
                    inst.position.y = kSlimeHome.y + kEyeLift * breathe + bob;
                }
            }

            // 玩家位置：直接读 CuteKali 这一帧的实例坐标（她 = kDollHomePos + 相机的水平位移）
            DirectX::XMFLOAT3 doll{ kDollHomePos.x, kDollHomePos.y, kDollHomePos.z };
            for (const ModelInstance& inst : instances)
                if (inst.shape == 30) { doll = inst.position; break; }

            const float ddx = doll.x - kSlimeHome.x;
            const float ddz = doll.z - kSlimeHome.z;
            const bool  touching = (ddx * ddx + ddz * ddz) < (kSlimeTouchR * kSlimeTouchR);

            // 扣血的冷却也用世界时间：时间停住 → 冷却永远凑不满 → 怪物自然不再攻击
            static double s_lastSlimeHitWorld = -1000.0;
            // 读档可能把世界时间往回拨：锚点跟着拉回来，别让"未来"的锚点把扣血永久锁死
            if (s_lastSlimeHitWorld > EnGine::g_worldTime) s_lastSlimeHitWorld = EnGine::g_worldTime;
            if (touching && EnGine::g_worldTime - s_lastSlimeHitWorld >= kSlimeHitInterval)
            {
                s_lastSlimeHitWorld = EnGine::g_worldTime;
                g_cuteKaliHp = std::max(0.0f, g_cuteKaliHp - kSlimeHitDamage);
                SDL_Log("[slime] 撞上史莱姆 → CuteKali -%d HP（%.0f / %.0f）",
                        (int)kSlimeHitDamage, g_cuteKaliHp, g_cuteKaliHpMax);
            }

            // 回血：没挨着史莱姆时按世界时间每秒回 kCuteKaliRegenPerSec 点。这里用的 dt 是"这一帧世界
            // 走了多少秒"，时间暂停时它是 0，所以回血也停 —— 不需要额外写 if(暂停)。
            // 被打的时候进度清零，避免"一边被咬一边回血"互相抵消。
            static float s_regenAcc = 0.0f;
            if (touching) s_regenAcc = 0.0f;
            else
            {
                s_regenAcc += dt;
                while (s_regenAcc >= 1.0f)
                {
                    s_regenAcc -= 1.0f;
                    if (g_cuteKaliHp < g_cuteKaliHpMax)
                        g_cuteKaliHp = std::min(g_cuteKaliHpMax, g_cuteKaliHp + kCuteKaliRegenPerSec);
                }
            }
        }

        // ---------- 区块流式加载：相机水平走满 20 格 → 前方生成新区块 / 远处换出 / 近处读回 ----------
        {
            DirectX::XMFLOAT3 fwd;
            DirectX::XMStoreFloat3(&fwd, EnGine::CameraForward());
            if (world.Update(EnGine::g_camPos.x, EnGine::g_camPos.z, fwd.x, fwd.z))
            {
                UploadWorldMesh();   // 内存里的方块变了 → 重拼网格重传 GPU
                RefreshPropInstances();   // 区块集合变了 → 石头/树跟着重算（纯函数，结果只跟区块坐标有关）
            }
        }

        // ---------- 云层：相机跨过一格（28 米）就重拼一次，保证走到哪儿头顶都有云 ----------
        {
            const int curCX = (int)std::floor(EnGine::g_camPos.x / CLOUD_CELL);
            const int curCZ = (int)std::floor(EnGine::g_camPos.z / CLOUD_CELL);
            if (curCX != cloudCellX || curCZ != cloudCellZ)
                BuildCloudMesh();
        }

        // ---------- 每秒刷新窗口标题：CPU 型号 + 显存占用 + 内存占用 + 区块 + 世界时间 + FPS ----------
        // 这里用 dtReal 而不是世界的 dt：标题是本机的性能读数，暂停时也该继续刷（世界的 dt 这时是 0）
        statTimer += dtReal;
        ++statFrames;
        if (statTimer >= 1.0f)
        {
            const int fps = (int)((float)statFrames / statTimer + 0.5f);

            // 世界时钟：第几天 + 24 小时制钟点（世界时间停住时标题后面挂个"暂停"）
            const int   wday = EnGine::WorldDay();
            const float whour = EnGine::WorldHour();
            const int   whH = (int)whour;
            const int   whM = (int)((whour - (float)whH) * 60.0f);
            char wtxt[48];
            std::snprintf(wtxt, sizeof(wtxt), "第%d天 %02d:%02d%s",
                          wday, whH, whM, EnGine::g_worldPaused ? "（暂停）" : "");

            const std::string title = sysinfo.QueryTitleLine()
                + " | 区块 " + std::to_string(world.loaded.size())
                + " 块 " + std::to_string(world.CountBlocks())
                + " | X " + std::to_string((int)EnGine::g_camPos.x)
                + " Z " + std::to_string((int)EnGine::g_camPos.z)
                + " | " + wtxt
                + " | FPS " + std::to_string(fps);
            SDL_SetWindowTitle(M_Window_Pointer, title.c_str());
            UploadHudTexture(M_GPUDevice_Pointer, sysinfo.QueryTitleLine());   // 左下角同一串（不含 FPS）
            statTimer = 0.0f;
            statFrames = 0;
        }

        // 天空穹顶跟着相机走：球壳半径只有 150，走远了不跟着就会走到球壳外面（天空变成清屏色）        EnGine::EnsureCameraPos();
        if (skyIdx >= 0)
            instances[skyIdx].position = { EnGine::g_camPos.x, EnGine::g_camPos.y, EnGine::g_camPos.z };

        // ---------- 游戏内"撤销"（返回主菜单）按钮：右下角，随窗口尺寸走 ----------
        // 显示条件不再是"进游戏就有"，而是和存档信息面板同一只开关：齿轮点开 → 面板 + 撤销一起出现，
        // 再点一次齿轮 → 连撤销一起收起。所以进游戏时它是隐藏的，先点右上角齿轮才会冒出来。
        M_undoVisible = M_undoReady && (M_inputBox.visible || M_loadBox.visible);
        M_undoHovered = false;
        if (M_undoVisible)
        {
            int pw = 0, ph = 0, ww = 0, wh = 0;
            SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
            SDL_GetWindowSize(M_Window_Pointer, &ww, &wh);

            const float side = std::min(pw / 10.0f, ph / 6.0f) * 0.74f;   // 和主菜单同一号大小
            M_undoRect = SDL_FRect{ (float)pw - side - 24.0f, (float)ph - side - 24.0f, side, side };

            float gx = 0.0f, gy = 0.0f;
            SDL_GetMouseState(&gx, &gy);
            const float scx = (ww > 0) ? (float)pw / (float)ww : 1.0f;
            const float scy = (wh > 0) ? (float)ph / (float)wh : 1.0f;
            const float mx = gx * scx, my = gy * scy;
            M_undoHovered = (mx >= M_undoRect.x && mx < M_undoRect.x + M_undoRect.w &&
                             my >= M_undoRect.y && my < M_undoRect.y + M_undoRect.h);
        }

        // ---------- 游戏内"设置"（齿轮）按钮：右上角，和撤销同一号大小 ----------
        M_setHovered = false;
        if (M_setVisible)
        {
            int pw = 0, ph = 0, ww = 0, wh = 0;
            SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
            SDL_GetWindowSize(M_Window_Pointer, &ww, &wh);

            const float side = std::min(pw / 10.0f, ph / 6.0f) * 0.74f;
            M_setRect = SDL_FRect{ (float)pw - side - 24.0f, 24.0f, side, side };

            float gx = 0.0f, gy = 0.0f;
            SDL_GetMouseState(&gx, &gy);
            const float scx = (ww > 0) ? (float)pw / (float)ww : 1.0f;
            const float scy = (wh > 0) ? (float)ph / (float)wh : 1.0f;
            const float mx = gx * scx, my = gy * scy;
            M_setHovered = (mx >= M_setRect.x && mx < M_setRect.x + M_setRect.w &&
                            my >= M_setRect.y && my < M_setRect.y + M_setRect.h);
        }

        // ---------- 世界时钟（齿轮左边那块「第 N 天 HH:MM」，暂停时挂「（暂停）」） ----------
        // 一个世界日 = 1200 世界秒（WORLD_DAY_SECONDS），所以 1 真实秒 = 1.2 游戏分钟。
        // 每帧只拼一次字符串，只有跨过一分钟或暂停状态变了才重烘位图 + 重传纹理。
        {
            const int   wday  = EnGine::WorldDay();
            const float whour = EnGine::WorldHour();
            const int   whH   = (int)whour;
            const int   whM   = (int)((whour - (float)whH) * 60.0f);
            char cbuf[48];
            std::snprintf(cbuf, sizeof(cbuf), "第%d天  %02d:%02d%s",
                          wday, whH, whM, EnGine::g_worldPaused ? "（暂停）" : "");
            if (g_clockText != cbuf) UploadClockTexture(M_GPUDevice_Pointer, cbuf);

            // 齿轮没画（退回主菜单 / 还没进游戏）时钟也不画，两者是同一块面板上的东西
            g_clockShow = (g_clockTexture != nullptr && g_clockW > 0 && g_clockH > 0 && M_setRect.w > 0.0f);
            if (g_clockShow)
            {
                int pw = 0, ph = 0;
                SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
                const float scale = (float)ph / 1080.0f;                  // 位图按 1080p 烘，和悬浮提示同口径
                const float cw = (float)g_clockW * scale;
                const float ch = (float)g_clockH * scale;
                const float gap = 14.0f * scale;                          // 和齿轮之间留一点空
                g_clockLeftPx = M_setRect.x - gap - cw;
                g_clockTopPx = M_setRect.y + (M_setRect.h - ch) * 0.5f;   // 与齿轮垂直居中
                if (g_clockLeftPx < 8.0f) g_clockLeftPx = 8.0f;           // 窗口很窄时别跑出画面
            }
        }

        // 血条跟生命值联动：比例变了才重烘位图（g_cuteKaliHp / g_cuteKaliHpMax 在 Common.h）
        {
            const float maxHp = (g_cuteKaliHpMax > 0.0f) ? g_cuteKaliHpMax : 100.0f;
            UploadTopBars(M_GPUDevice_Pointer, g_cuteKaliHp / maxHp);
        }

        // ---------- 头像 / 最上面那条血条的悬浮提示（游戏内 HUD） ----------
        // 压在头像上 → 头像下方显示「角色 CuteKali 职业 小丑 等级 1」；
        // 压在最上面那条（粉）上 → 同一条位置显示「生命值 75」；鼠标一离开就立刻不画。
        // 几何和 Common.h 画头像 / 三条条那两段完全一致，改那边记得回来同步。
        {
            g_tipShow = false;
            int pw = 0, ph = 0, ww = 0, wh = 0;
            SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
            SDL_GetWindowSize(M_Window_Pointer, &ww, &wh);

            if (!M_loadBox.visible && !M_inputBox.visible && pw > 0 && ph > 0 &&
                g_desktopTexture[0] && g_desktopW[0] > 0 && g_desktopH[0] > 0)
            {
                float gx = 0.0f, gy = 0.0f;
                SDL_GetMouseState(&gx, &gy);
                const float mx = gx * ((ww > 0) ? (float)pw / (float)ww : 1.0f);   // 窗口坐标 → 物理像素
                const float my = gy * ((wh > 0) ? (float)ph / (float)wh : 1.0f);

                const float headH = (float)ph * 0.10f;                              // 头像高＝屏高 10%
                const float headW = headH * ((float)g_desktopW[0] / (float)g_desktopH[0]);
                const float headL = (float)pw * 0.02f;                              // 头像左/上各留 2%
                const float headT = (float)ph * 0.02f;

                const bool overHead = (mx >= headL && mx < headL + headW &&
                                       my >= headT && my < headT + headH);

                // 最上面那条：460×15（1080p 设计值），整组起点跟头像右边缘 + 屏宽 1.2%
                const float barScale = (float)ph / 1080.0f;
                const float barsL = headL + headW + (float)pw * 0.012f;
                const float barsT = headT + headH * 0.10f;                          // 同 kBarTopInset
                const bool overTopBar = (g_topBarsTexture && g_topBarsW > 0 &&
                                         mx >= barsL && mx < barsL + 460.0f * barScale &&
                                         my >= barsT && my < barsT + 15.0f * barScale);

                std::string tip;
                if (overHead) tip = "角色 CuteKali 职业 小丑 等级 1";
                else if (overTopBar)
                    tip = "生命值 " + std::to_string((int)(g_cuteKaliHp + 0.5f));   // 和血条同一份数据

                if (!tip.empty())
                {
                    if (g_hoverTipText != tip) UploadHoverTipTexture(M_GPUDevice_Pointer, tip);
                    g_tipShow = (g_tipTexture != nullptr && g_tipW > 0 && g_tipH > 0);
                    if (g_tipShow)
                    {
                        g_tipLeftPx = headL;                                   // 左边缘对齐头像
                        g_tipTopPx  = headT + headH + (float)ph * 0.006f;      // 头像下沿再留 0.6% 屏高
                    }
                }
            }
        }

        // ---------- 加载存档面板：摆位 + 烘图 + 上传 ----------
        if (M_loadBox.visible)
        {
            int pw = 0, ph = 0;
            SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
            M_loadBox.Layout((float)pw, (float)ph);

            SDL_Surface* box = M_loadBox.Build();
            if (box && M_loadTexKey != M_loadBox.bakedKey)
            {
                ImageData img;
                img.width = box->w;
                img.height = box->h;
                img.channels = 4;
                img.pixels.resize((size_t)box->w * (size_t)box->h * 4u);
                const Uint8* src = (const Uint8*)box->pixels;
                for (int r = 0; r < box->h; ++r)
                    std::memcpy(img.pixels.data() + (size_t)r * (size_t)box->w * 4u,
                                src + (size_t)r * (size_t)box->pitch, (size_t)box->w * 4u);

                if (M_loadTex) { SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_loadTex); M_loadTex = nullptr; }
                if (EnGine::CreateAndUploadTexture(M_GPUDevice_Pointer, img, M_loadTex))
                {
                    M_loadW = box->w;
                    M_loadH = box->h;
                    M_loadTexKey = M_loadBox.bakedKey;
                }
            }
        }

        // ---------- 存档面板：按当前窗口尺寸摆位，内容（文字 / 光标闪 / 缩放）变了才重传 ----------
        if (M_inputBox.visible)
        {
            int pw = 0, ph = 0;
            SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
            M_inputBox.Layout((float)pw, (float)ph);

            if (SDL_GetTicks() - M_inputRefreshTick >= 1000)
            {
                M_inputRefreshTick = SDL_GetTicks();
                RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
            }

            SDL_Surface* box = M_inputBox.Build();
            if (box && M_inputTexKey != M_inputBox.bakedKey)
            {
                ImageData img;
                img.width = box->w;
                img.height = box->h;
                img.channels = 4;
                img.pixels.resize((size_t)box->w * (size_t)box->h * 4u);
                const Uint8* src = (const Uint8*)box->pixels;
                for (int r = 0; r < box->h; ++r)
                    std::memcpy(img.pixels.data() + (size_t)r * (size_t)box->w * 4u,
                                src + (size_t)r * (size_t)box->pitch, (size_t)box->w * 4u);

                if (M_inputTex) { SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_inputTex); M_inputTex = nullptr; }
                if (EnGine::CreateAndUploadTexture(M_GPUDevice_Pointer, img, M_inputTex))
                {
                    M_inputW = box->w;
                    M_inputH = box->h;
                    M_inputTexKey = M_inputBox.bakedKey;
                }
            }
        }

        // 绘制表拼装：静态/动态实例 + 世界石头 + 树。石头和树都插到天空穹顶前面，
        // 这样"天空最后画"的既有顺序不变（天空靠深度测试只补空像素）。
        {
            const int propAt = (skyIdx >= 0) ? skyIdx : (int)instances.size();
            drawList.assign(instances.begin(), instances.begin() + propAt);
            drawList.insert(drawList.end(), rockInsts.begin(), rockInsts.end());
            drawList.insert(drawList.end(), treeInsts.begin(), treeInsts.end());
            drawList.insert(drawList.end(), deadInsts.begin(), deadInsts.end());
            drawList.insert(drawList.end(), instances.begin() + propAt, instances.end());
        }

        // 每帧只走渲染函数，绑定/绘制都在它内部
        // 窗口最小化 / 被完全遮挡时没有可以呈现的交换链图像：直接跳过渲染并小睡，
        // 既避免白烧 GPU，也避免主线程在任何等待里僵住（那就是"未响应"的来源）
        if (SDL_GetWindowFlags(M_Window_Pointer) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED))
        {
            SDL_Delay(10);
        }
        else
        {
            RenderFrame(M_GPUDevice_Pointer, M_Window_Pointer, M_Pipeline_Pointer, M_shadowPipeline_Pointer, M_outlinePipeline_Pointer, M_outlineBrightPipeline_Pointer, M_spaPipeline_Pointer, M_slimePipeline_Pointer, M_swapchainFormat_enum, geom, drawList, geomCenter,
                (M_undoVisible ? (M_undoHovered ? M_undoTexHover : M_undoTexNormal) : nullptr), M_undoRect,
                (M_setVisible ? (M_setHovered ? M_setTexHover : M_setTexNormal) : nullptr), M_setRect,
                (M_loadBox.visible ? M_loadTex : (M_inputBox.visible ? M_inputTex : nullptr)),
                (M_loadBox.visible ? M_loadBox.panel : M_inputBox.panel));
        }

        if (Back_to_main_menu)
        {
            Start_a_new_Game = false;
            M_undoVisible = false;   // 回主菜单 → 撤销按钮不再显示（纹理留着，下次进游戏直接用）
            M_setVisible = false;    // 设置按钮同理
            M_inputBox.Close();      // 存档面板也一起收起
            M_loadBox.Close();       // 加载面板同理
            SDL_StopTextInput(M_Window_Pointer);
            M_inGame = false;
            M_padUndoRequested = false;
            EnGine::g_padForward = EnGine::g_padBack = EnGine::g_padLeft = EnGine::g_padRight = false;
            goto main_menu;
        }

    }
    return true;
}

bool SDL5::Window_debug::event_method()
{
    // 目前主菜单的事件轮询写在 MAIN_RUN 的 main_menu 循环里，这里没有独立逻辑
    return true;
}

// ========== 主菜单的一次性初始化（init_method 之后、主循环之前调） ==========
// 做五件事，顺序有依赖：
//   1. LoadIMAGE：所有贴图（含程序化兜底）+ 采样器，必须在任何 draw 之前
//   2. 菜单动画：同步解第 1 帧先出画面，其余交给后台线程（见 MenuPlayer）
//   3. 图标按钮：LoadMenuButtons + 逐个挂 onClick（[2]=设置页开关，[6]=退出，[7]=开始游戏）
//   4. 设置：LoadSettings → ApplyBindings（读盘覆盖默认值；键位要立刻接到引擎上）
//   5. 手柄回调 + Init，最后起音乐
// 返回值只看"第 1 帧菜单动画有没有解出来"，其余都是尽力而为。
bool SDL5::Window_debug::init_Game_main_menu()
{
    // ---------- 6. 纹理 + 采样器（全局 g_albedoTexture / g_albedoSampler） ----------
    EnGine::LoadIMAGE(M_GPUDevice_Pointer);

    // 主菜单是一段逐帧动画：1.png ~ Game_main_menu_image.png。
    // CPU 存帧、GPU 只留一张（见 MenuPlayer），播放时每帧覆盖上传。
    // 现在只同步解第 1 帧就先出画面，剩下 2..82 由后台线程补——启动不再被 82 张 PNG 解码堵住。
    int loaded = 0;
    int totalBytes = 0;

    // 帧数上限：默认 82 帧全载；环境变量 CUTEKALI_MENU_FRAMES 可以临时只载前 N 帧（调试用）
    int frameLimit = (int)Game_main_menu_image;
    if (const char* envFrames = SDL_getenv("CUTEKALI_MENU_FRAMES"))
    {
        const int v = SDL_atoi(envFrames);
        if (v > 0 && v < frameLimit) frameLimit = v;
    }

    g_menu.frameLimit = frameLimit;
    g_menu.composite.pixels.clear();          // 720p/1080p 切换时尺寸会变，让 CompositeMenuFrame 重建
    {
        std::lock_guard<std::mutex> lk(g_menu.framesMutex);
        for (int s = 0; s < MenuPlayer::kSlots; ++s)
        {
            g_menu.slot[s].pixels.clear();
            g_menu.slot[s].pixels.shrink_to_fit();
            g_menu.slotFor[s] = -1;
        }
        g_menu.produced = 0;
        g_menu.used = 0;
    }
    g_menu.loaderDone = false;
    g_menu.loaderCancel = false;

    // 只同步解第 1 帧、立刻推到交换链：窗口在 0.2 秒级就有画面，不用等 82 帧全解完
    {
        ImageData first;
        if (LoadMenuFramePNG(1, first))
        {
            totalBytes += (int)first.pixels.size();
            ++loaded;
            {
                std::lock_guard<std::mutex> lk(g_menu.framesMutex);
                g_menu.slot[0] = std::move(first);
                g_menu.slotFor[0] = 0;
                g_menu.produced = 1;
                g_menu.used = 0;
            }
            if (EnsureMenuGPU(M_GPUDevice_Pointer, g_menu.slot[0].width, g_menu.slot[0].height))
                PresentMenuFrameCPU(M_GPUDevice_Pointer, M_Window_Pointer, g_menu.slot[0]);
            SDL_Log("[menu] 首帧已显示 @ %llu ms", (unsigned long long)SDL_GetTicks());
        }
    }

    // 2.. 交给后台线程：只在环形缓冲里维持 kSlots 帧，播放到哪解到哪
    StartMenuLoader();
    SDL_Log("[menu] 环形缓冲 %d 槽（%.1f MB/槽），播放 %d 帧，解码线程已起",
            MenuPlayer::kSlots,
            (double)g_menu.slot[0].pixels.size() / (1024.0 * 1024.0),
            frameLimit);

    // ---------- 主菜单图标按钮：图标载入 + 点击绑定 ----------
    SDL5::LoadMenuButtons(M_menuButtons);
    M_menuButtons[0].onClick = [] { SDL_Log("[button] 礼物（功能待接入）"); };
    M_menuButtons[1].onClick = [] { SDL_Log("[button] 购物车（功能待接入）"); };
    M_menuButtons[2].onClick = [this]
    {
        M_settingsOpen = !M_settingsOpen;
        if (M_settingsOpen)
        {
            M_settingsPage = 0;    // 每次打开都从根页开始
            M_bindEditing = -1;
            M_settingsRev++;
        }
        SDL_Log("[settings] %s", M_settingsOpen ? "打开设置页" : "关闭设置页");
    };
    // 3 = rotate-right、4 = list：这两个按钮已在 button.cpp 里改成永久隐藏（负比例），
    // 不再挂 onClick —— 它们连 rect 都是 0，永远命中不到。
    // 闭眼：隐藏主菜单的全部按钮（只留它自己，方便再点一次恢复）
    // 注意是"每帧过滤绘制/命中"，不是去改按钮的位置比例 —— 比例是位置的唯一数据源，改了就没法还原。
    M_menuButtons[5].onClick = []
    {
        g_menuUiHidden = !g_menuUiHidden;
        SDL_Log("[button] 闭眼 → 界面%s（再点一次 / F1 / Ctrl+Z 恢复）",
            g_menuUiHidden ? "已隐藏" : "已恢复");
    };
    M_menuButtons[6].onClick = [this] { SDL_Log("[button] 登出 → 退出程序"); M_running = false; };
    M_menuButtons[7].onClick = [this] { SDL_Log("[button] 手柄 → 开始游戏"); Start_a_new_Game = true; };
    M_menuButtons[8].onClick = [this] { SDL_Log("[button] 撤销（功能待接入）");Back_to_main_menu = true; };

    // ---------- 设置（语言 / 音量 / 键位）：先读盘，再起音乐 ----------
    M_volumeSlider.SetValue(0.6f, false);   // 默认音量，文件里有 volume= 就覆盖它
    LoadSettings(*this);
    ApplyBindings(*this);

    // ---------- 手柄：先挂好回调，再开子系统（已经插着的设备立刻会被接进来） ----------
    M_pad.onConnected = [this]
    {
        M_settingsRev++;   // 手柄页的连接状态行要重画
        SDL_Log("[pad] 就绪：%s", M_pad.Name());
    };
    M_pad.onDisconnected = [this]
    {
        M_padEditing = -1;   // 正好在等按钮时拔了线，别让界面一直挂着"按下手柄按钮…"
        M_settingsRev++;
    };
    M_pad.onButtonDown = [this](int b)
    {
        SDL_Log("[pad] 按下 %s（%d）", SDL5::Gamepad::ButtonName(b), b);

        // 1) 手柄页正在等按钮：这一下只用来完成绑定，不往下传
        if (M_settingsOpen && M_settingsPage == 2 && M_padEditing >= 0)
        {
            M_padBindings[M_padEditing] = b;
            SDL_Log("[pad] 绑定 %s = %s", kKeysLeft[0][M_padEditing],
                    SDL5::Gamepad::ButtonName(b));
            M_padEditing = -1;
            M_settingsRev++;
            SaveSettings(*this);
            return;
        }

        // 2) 游戏里：这 4 个按钮推移动，撤销键举手交给游戏循环
        if (!M_inGame) return;
        if      (b == M_padBindings[0]) EnGine::g_padForward = true;
        else if (b == M_padBindings[1]) EnGine::g_padBack    = true;
        else if (b == M_padBindings[2]) EnGine::g_padLeft    = true;
        else if (b == M_padBindings[3]) EnGine::g_padRight   = true;
        else if (b == M_padBindings[4]) M_padUndoRequested   = true;
    };
    M_pad.onButtonUp = [this](int b)
    {
        if (b == M_padBindings[0]) EnGine::g_padForward = false;
        else if (b == M_padBindings[1]) EnGine::g_padBack  = false;
        else if (b == M_padBindings[2]) EnGine::g_padLeft  = false;
        else if (b == M_padBindings[3]) EnGine::g_padRight = false;
    };
    M_pad.Init();

    // ---------- 背景音乐 + 音量滑块 ----------
    // 进主菜单就开始循环播（30MB 的 wav，流式解码，不占内存高峰），gain 用读回来的音量
    M_music.Play("D:/Evil Paper Man/OutPut/resources/Music/MAIN.wav", -1, M_volumeSlider.Value());

    // 音量滑块：值 0..1 直接当 gain 用。位置先给个默认，设置页里 SetRect / Layout 再摆
    M_volumeSlider.SetRect(SDL_FRect{ 700.0f, 120.0f, 260.0f, 22.0f });
    M_volumeSlider.onValueChanged = [this](float v)
    {
        M_music.SetGain(v);
        SDL_Log("[slider] 音量 = %.2f", v);
    };

    SDL_Log("[menu] 主菜单动画：环形缓冲 %d 槽（每槽 %.1f MB，合计 %.1f MB），播放 %d 帧（原方案 82 帧全驻留 = %.1f MB）",
        MenuPlayer::kSlots, totalBytes / 1024.0f / 1024.0f,
        MenuPlayer::kSlots * totalBytes / 1024.0f / 1024.0f, frameLimit,
        frameLimit * (totalBytes / 1024.0f / 1024.0f));

    return loaded > 0;
}


// ========== 析构：必须严格逆序 ==========
// 顺序不是随手排的，下面每一条顺序颠倒都有具体崩溃方式：
//   * 音乐最先收：M_music 的 track / mixer 挂在 SDL 音频子系统上，
//     等 SDL_Quit() 关掉音频设备之后再析构它，会去锁一个悬垂 stream（0xC0000005 / 访问违例）。
//   * 缓冲 → 采样器/贴图 → 管线 → 着色器 → 设备 → 窗口 → SDL_Quit
//     GPU 资源必须比设备先释放；着色器又必须在管线之后（管线持有对它们的引用）。
//   * TTF_Quit 放在字体贴图都烘完、字体对象都关掉之后；提前调会让 TTF_CloseFont 拿到已销毁的库状态。
//   * 手柄 Shutdown 排在 SDL_Quit 之后是有意为之：虚拟手柄 detach 要走系统层，先关 SDL 反而会留下悬垂设备。
SDL5::Window_debug::~Window_debug()
{
    // ---------- 8. 释放（逆序） ----------
    // 音乐最先收：Music 的 track / mixer 都挂在 SDL 音频子系统上，等下面的 SDL_Quit()
    // 把音频设备关掉之后再析构 M_music，就会去锁一个已经悬垂的 stream（访问违例 0x2C）
    M_music.Release();
    SDL5::Music::Shutdown();

    for (int k = 0; k < (int)std::size(geom); ++k)
    {
        if (geom[k].ibuf) SDL_ReleaseGPUBuffer(M_GPUDevice_Pointer, geom[k].ibuf);
        if (geom[k].vbuf) SDL_ReleaseGPUBuffer(M_GPUDevice_Pointer, geom[k].vbuf);
    }
    if (EnGine::g_albedoSampler) SDL_ReleaseGPUSampler(M_GPUDevice_Pointer, EnGine::g_albedoSampler);
    if (EnGine::g_albedoTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_albedoTexture);
    if (EnGine::g_floorTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_floorTexture);
    if (EnGine::g_normalTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_normalTexture);
    if (EnGine::g_heightTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_heightTexture);
    if (EnGine::g_roughnessTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_roughnessTexture);
    if (EnGine::g_metallicTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_metallicTexture);
    if (EnGine::g_grassTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_grassTexture);
    if (EnGine::g_goldTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_goldTexture);
    if (EnGine::g_tallGrassTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_tallGrassTexture);
    if (EnGine::g_grassTuftTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_grassTuftTexture);
    if (EnGine::g_groundTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_groundTexture);
    if (EnGine::g_goldGroundTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_goldGroundTexture);
    if (EnGine::g_dirtGroundTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_dirtGroundTexture);
    if (EnGine::g_yaeTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_yaeTexture);
    if (EnGine::g_yaeSpaTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_yaeSpaTexture);
    if (EnGine::g_groundSampler) SDL_ReleaseGPUSampler(M_GPUDevice_Pointer, EnGine::g_groundSampler);
    if (EnGine::g_shadowTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_shadowTexture);
    if (g_uiTextTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, g_uiTextTexture);
    if (g_hudTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, g_hudTexture);
    ReleaseMenuPlayer(M_GPUDevice_Pointer);

    // 设置页的文字画布 / 字体
    if (g_settingsSurface) { SDL_DestroySurface(g_settingsSurface); g_settingsSurface = nullptr; }
    if (g_tipSurface) { SDL_DestroySurface(g_tipSurface); g_tipSurface = nullptr; }
    if (g_hudSurface) { SDL_DestroySurface(g_hudSurface); g_hudSurface = nullptr; }
    if (g_hudFont) { TTF_CloseFont(g_hudFont); g_hudFont = nullptr; }
    if (g_menuHudSurface) { SDL_DestroySurface(g_menuHudSurface); g_menuHudSurface = nullptr; }
    if (g_menuHudFont) { TTF_CloseFont(g_menuHudFont); g_menuHudFont = nullptr; }
    if (g_creditsSurface) { SDL_DestroySurface(g_creditsSurface); g_creditsSurface = nullptr; }   // 右上角字体署名那张画布
    if (g_creditsFont) { TTF_CloseFont(g_creditsFont); g_creditsFont = nullptr; }
    if (g_settingsHintFont) { TTF_CloseFont(g_settingsHintFont); g_settingsHintFont = nullptr; }
    if (g_settingsFont) { TTF_CloseFont(g_settingsFont); g_settingsFont = nullptr; }           // 主菜单那唯一一张纹理 + CPU 帧缓存
    if (M_undoTexNormal) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_undoTexNormal);
    if (M_undoTexHover)  SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_undoTexHover);
    if (M_setTexNormal)  SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_setTexNormal);
    if (M_setTexHover)   SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_setTexHover);
    if (M_inputTex)      SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_inputTex);
    if (M_loadTex)       SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_loadTex);
    M_inputBox.Release();   // 面板的 CPU 画布 + 它自己那几号字体
    M_loadBox.Release();
    for (int i = 0; i < kDesktopImageCount; ++i)
        if (g_desktopTexture[i]) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, g_desktopTexture[i]);
    if (g_topBarsTexture) { SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, g_topBarsTexture); g_topBarsTexture = EMPTYPOINTER; }
    TTF_Quit();   // 字体贴图已经烘完、上传 GPU 了，字体库到这里就可以收工
    if (EnGine::g_depthTexture)  SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_depthTexture);
    if (EnGine::g_msaaColorTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, EnGine::g_msaaColorTexture);
    if (M_outlinePipeline_Pointer) SDL_ReleaseGPUGraphicsPipeline(M_GPUDevice_Pointer, M_outlinePipeline_Pointer);
    if (M_outlineBrightPipeline_Pointer) SDL_ReleaseGPUGraphicsPipeline(M_GPUDevice_Pointer, M_outlineBrightPipeline_Pointer);
    if (M_spaPipeline_Pointer) SDL_ReleaseGPUGraphicsPipeline(M_GPUDevice_Pointer, M_spaPipeline_Pointer);
		if (M_slimePipeline_Pointer) SDL_ReleaseGPUGraphicsPipeline(M_GPUDevice_Pointer, M_slimePipeline_Pointer);
    SDL_ReleaseGPUGraphicsPipeline(M_GPUDevice_Pointer, M_shadowPipeline_Pointer);
    SDL_ReleaseGPUGraphicsPipeline(M_GPUDevice_Pointer, M_Pipeline_Pointer);
    SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_shadowPS_Pointer);
    SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_shadowVS_Pointer);
    SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_Pixel_shader_Pointer);
    SDL_ReleaseGPUShader(M_GPUDevice_Pointer, M_vertex_shader_Pointer);
    SDL_DestroyGPUDevice(M_GPUDevice_Pointer);
    SDL_DestroyWindow(M_Window_Pointer);
    SDL_Quit();



    // 手柄：关掉打开的设备（虚拟手柄顺带 detach）
    M_pad.Shutdown();

}
