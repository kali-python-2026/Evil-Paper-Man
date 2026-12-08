# -*- coding: utf-8 -*-
"""把主菜单的 82 帧常驻改成 4 槽环形缓冲。逐块做定点替换，每块都断言命中一次。"""
import io

P = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
src = io.open(P, encoding="utf-8", newline="").read()
had_crlf = "\r\n" in src
text = src.replace("\r\n", "\n")
lines = text.split("\n")

def find_line(pred, start=0):
    for i in range(start, len(lines)):
        if pred(lines[i]):
            return i
    raise AssertionError("marker not found")

def sub_once(old, new, tag):
    global text
    c = text.count(old)
    assert c == 1, "%s 命中 %d 次" % (tag, c)
    text = text.replace(old, new)

# ---------- 1) 整块替换 MenuPlayer .. CompositeMenuFrame ----------
a = find_line(lambda l: l.strip() == "struct MenuPlayer")
b = find_line(lambda l: l.strip() == "return g_menu.composite;", a)
assert lines[b + 1].strip() == "}", lines[b + 1]
end = b + 1

new_block = r'''    struct MenuPlayer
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
        // 代价：blit 满屏时放大 1.5×（LINEAR）。要回到 1080p 原图设 LUCE_MENU_FULL=1。
        //static const bool fullRes = [] { const char* e = std::getenv("LUCE_MENU_FULL"); return e && e[0] == '1'; }();
        const std::string dir = "Animation/";
        const std::string candidates[] =
        {
            "OutPut/resources/" + dir + name,
            "../../OutPut/resources/" + dir + name,
            "D:/Evil Luce/OutPut/resources/" + dir + name,
            "D:/Evil Luce/Luce/resources/" + dir + name,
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

        // 按钮 rect 是按「窗口像素」(layoutW×layoutH) 排的，而合成画布跟着菜单帧尺寸走
        // （720p 版是 1280×720）→ 这里按比例缩一次，否则整张 blit 放大 1.5× 会把图标
        // 一起放大、位置也顶到 1.5 倍处，随后鼠标命中区还是原坐标 → 看得见但点不准。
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
    }'''.split("\n")

lines[a:end + 1] = new_block
text = "\n".join(lines)

# ---------- 2) 加 <condition_variable> ----------
sub_once("#include <atomic>\n", "#include <atomic>\n#include <condition_variable>   // 环形缓冲：槽满时挂起解码线程\n", "头文件")

# ---------- 3) 删掉 menuFrame / menuCount 两个局部变量 ----------
sub_once("""    int   menuFrame = 0;
    int   menuCount = g_menu.FrameCount();   // 后台线程还在补帧，进循环后每帧重查
""", "", "局部变量")

# ---------- 4) 菜单循环取帧 ----------
sub_once("""        // 每帧切一张：当前动画帧 + 图标按钮合成 → 唯一那张纹理覆盖上传 → blit 满屏
        menuCount = g_menu.FrameCount();   // 后台可能刚补进来一帧
        if (menuCount > 0)
        {
            ImageData& frame = CompositeMenuFrame(menuFrame % menuCount, M_menuButtons, menuPxW, menuPxH);
""", """        // 每帧试取一张：环形缓冲里的下一帧 + 图标按钮合成 → 唯一那张纹理覆盖上传 → blit 满屏
        PullMenuFrame(M_menuButtons, menuPxW, menuPxH);   // 没解出来就保持上一张
        if (g_menu.HasComposite())
        {
            ImageData& frame = g_menu.composite;
""", "取帧")

sub_once("""            PresentMenuFrameCPU(M_GPUDevice_Pointer, M_Window_Pointer, frame);
            menuFrame = (menuFrame + 1) % menuCount;
""", """            PresentMenuFrameCPU(M_GPUDevice_Pointer, M_Window_Pointer, frame);
""", "推进")

# ---------- 5) 进游戏前释放 ----------
sub_once("""            goto main_game;
""", """            PauseMenuPlayer();      // 进游戏：停解码线程、清空环形槽
            goto main_game;
""", "进游戏")

# ---------- 6) 回主菜单时恢复 ----------
sub_once("""main_menu:

    while (M_running)
""", """main_menu:

    ResumeMenuPlayer(M_GPUDevice_Pointer);   // 从游戏退回来：重解第 1 帧 + 起解码线程（启动时已在跑，空转）

    while (M_running)
""", "回菜单")

# ---------- 7) init_Game_main_menu 改成环形 ----------
sub_once("""    g_menu.frames.clear();
    g_menu.frames.reserve((size_t)frameLimit);
    g_menu.frameLimit = frameLimit;""", """    g_menu.frameLimit = frameLimit;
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
    }""", "init 清空")

sub_once("""            g_menu.frames.push_back(std::move(first));
            if (EnsureMenuGPU(M_GPUDevice_Pointer, g_menu.frames[0].width, g_menu.frames[0].height))
                PresentMenuFrameCPU(M_GPUDevice_Pointer, M_Window_Pointer, g_menu.frames[0]);""", """            {
                std::lock_guard<std::mutex> lk(g_menu.framesMutex);
                g_menu.slot[0] = std::move(first);
                g_menu.slotFor[0] = 0;
                g_menu.produced = 1;
                g_menu.used = 0;
            }
            if (EnsureMenuGPU(M_GPUDevice_Pointer, g_menu.slot[0].width, g_menu.slot[0].height))
                PresentMenuFrameCPU(M_GPUDevice_Pointer, M_Window_Pointer, g_menu.slot[0]);""", "init 首帧")

# ---------- 8) 删掉旧的"一次解完 82 帧"线程块 ----------
i = find_line(lambda l: "2..frameLimit 交给后台线程" in l)
j = find_line(lambda l: l.strip() == "});", i)
k = j + 1
assert lines[k].strip() == "}", lines[k]
replacement = [
    "    // 2.. 交给后台线程：只在环形缓冲里维持 kSlots 帧，播放到哪解到哪",
    "    StartMenuLoader();",
    '    SDL_Log("[menu] 环形缓冲 %d 槽（%.1f MB/槽），播放 %d 帧，解码线程已起",',
    "            MenuPlayer::kSlots,",
    "            (double)g_menu.slot[0].pixels.size() / (1024.0 * 1024.0),",
    "            frameLimit);",
]
lines = text.split("\n")
i = find_line(lambda l: "2..frameLimit 交给后台线程" in l)
j = find_line(lambda l: l.strip() == "});", i)
k = j + 1
assert lines[k].strip() == "}", lines[k]
lines[i:k + 1] = replacement
text = "\n".join(lines)

io.open(P, "w", encoding="utf-8", newline="").write(text.replace("\n", "\r\n") if had_crlf else text)
print("patched ok; crlf=%s; cond_var=%s" % (had_crlf, "#include <condition_variable>" in text))
