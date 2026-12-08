import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(p, encoding="utf-8").read()

# ---- 1. 声明 ----
old = """    SDL_Surface* g_tipSurface = nullptr;           // 点"查看"后弹的版本提示条
"""
new = """    SDL_Surface* g_tipSurface = nullptr;           // 点"查看"后弹的版本提示条
    SDL_Surface* g_hudSurface = nullptr;           // 画面内的占用小字（游戏左下角 / 主菜单右下角）
    std::string  g_hudText;                        // 这张画布对应的那行字，没变就不重建
    TTF_Font*    g_hudFont = nullptr;
"""
assert s.count(old) == 1, "decl"
s = s.replace(old, new)

# ---- 2. 三个小函数（放在行布局函数之前）----
old = """    // 设置页的行布局（像素坐标，和滑块共用同一套）
"""
new = """    // ---------------- 画面内的占用小字（HUD） ----------------
    // 一行「CPU 型号 | 显存 | 内存」，26px 白字 + 1px 暗描边，亮背景上也读得清。
    // 主菜单把它混进 CPU 帧的右下角（左下角被图标占着）；游戏里把它传成一张小纹理贴左下角。
    static bool EnsureHudFont()
    {
        if (g_hudFont) return true;
        if (!EnsureSettingsFont()) return false;              // 字体库 / 字体路径都复用设置页那套

        const std::string path = FindSettingsFontPath();
        if (path.empty()) return false;

        g_hudFont = TTF_OpenFont(path.c_str(), 26.0f);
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
        SDL_FillSurfaceRect(g_hudSurface, nullptr, 0u);        // 全透明底

        DrawTextOutlinedWith(g_hudSurface, g_hudFont, text.c_str(), margin, margin, 0,
                             SDL_Color{ 226, 236, 255, 255 }, 1);
        g_hudText = text;
        return g_hudSurface;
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

    // 设置页的行布局（像素坐标，和滑块共用同一套）
"""
assert s.count(old) == 1, "funcs"
s = s.replace(old, new)

# ---- 3. 主菜单：变量 + 每秒块 ----
old = """    Uint64 menuTitleTick = 0;   // 主菜单标题栏的刷新节拍（显存 / 内存占用）
"""
new = """    Uint64 menuTitleTick = 0;   // 主菜单标题栏的刷新节拍（显存 / 内存占用）
    std::string menuHudLine;    // 主菜单右下角那行占用字（每秒跟着标题一起更新）
"""
assert s.count(old) == 1, "menu var"
s = s.replace(old, new)

old = """            menuTitleTick = SDL_GetTicks();
            const std::string menuTitle = std::string("Evil Luce | ") + sysinfo.QueryTitleLine();
            SDL_SetWindowTitle(M_Window_Pointer, menuTitle.c_str());
"""
new = """            menuTitleTick = SDL_GetTicks();
            menuHudLine = std::string("Evil Luce | ") + sysinfo.QueryTitleLine();
            SDL_SetWindowTitle(M_Window_Pointer, menuHudLine.c_str());
"""
assert s.count(old) == 1, "menu tick"
s = s.replace(old, new)

old = """            PresentMenuFrameCPU(M_GPUDevice_Pointer, M_Window_Pointer, frame);
            menuFrame = (menuFrame + 1) % menuCount;
"""
new = """            // 画面里也放一份：右下角（左下角是礼物 / 购物车那一排图标，压上去太脏）
            if (!menuHudLine.empty())
            {
                if (SDL_Surface* hud = BuildHudSurface(menuHudLine))
                    BlendSurfaceAt(frame, hud, frame.width - hud->w - 16,
                                   frame.height - hud->h - 14);
            }

            PresentMenuFrameCPU(M_GPUDevice_Pointer, M_Window_Pointer, frame);
            menuFrame = (menuFrame + 1) % menuCount;
"""
assert s.count(old) == 1, "menu blend"
s = s.replace(old, new)

# ---- 4. 进游戏立刻造一次 ----
old = """            M_undoVisible = (M_undoTexNormal != nullptr);
            M_inGame = true;   // 手柄按钮从这里开始推进移动
"""
new = """            M_undoVisible = (M_undoTexNormal != nullptr);
            M_inGame = true;   // 手柄按钮从这里开始推进移动

            UploadHudTexture(M_GPUDevice_Pointer, sysinfo.QueryTitleLine());   // 左下角那行别等一秒才出现
"""
assert s.count(old) == 1, "enter game"
s = s.replace(old, new)

# ---- 5. 游戏内每秒刷新 ----
old = """            SDL_SetWindowTitle(M_Window_Pointer, title.c_str());
            statTimer = 0.0f;
"""
new = """            SDL_SetWindowTitle(M_Window_Pointer, title.c_str());
            UploadHudTexture(M_GPUDevice_Pointer, sysinfo.QueryTitleLine());   // 左下角同一串（不含 FPS）
            statTimer = 0.0f;
"""
assert s.count(old) == 1, "game tick"
s = s.replace(old, new)

# ---- 6. 析构 ----
old = """    if (g_uiTextTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, g_uiTextTexture);
"""
new = """    if (g_uiTextTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, g_uiTextTexture);
    if (g_hudTexture) SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, g_hudTexture);
"""
assert s.count(old) == 1, "dtor tex"
s = s.replace(old, new)

old = """    if (g_tipSurface) { SDL_DestroySurface(g_tipSurface); g_tipSurface = nullptr; }
"""
new = """    if (g_tipSurface) { SDL_DestroySurface(g_tipSurface); g_tipSurface = nullptr; }
    if (g_hudSurface) { SDL_DestroySurface(g_hudSurface); g_hudSurface = nullptr; }
"""
assert s.count(old) == 1, "dtor surf"
s = s.replace(old, new)

old = """    if (g_settingsHintFont) { TTF_CloseFont(g_settingsHintFont); g_settingsHintFont = nullptr; }
"""
new = """    if (g_hudFont) { TTF_CloseFont(g_hudFont); g_hudFont = nullptr; }
    if (g_settingsHintFont) { TTF_CloseFont(g_settingsHintFont); g_settingsHintFont = nullptr; }
"""
assert s.count(old) == 1, "dtor font"
s = s.replace(old, new)

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("window ok")
