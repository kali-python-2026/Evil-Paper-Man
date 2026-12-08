# -*- coding: utf-8 -*-
import pathlib

HPP = pathlib.Path(r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Header\Window.hpp')
CPP = pathlib.Path(r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp')

hpp = HPP.read_bytes().decode('utf-8')
cpp = CPP.read_bytes().decode('utf-8')


def rep(s, old, new, cnt=1):
    assert s.count(old) == cnt, (s.count(old), old[:70])
    return s.replace(old, new)


def rep_block(s, start, end, new):
    i = s.index(start)
    j = s.index(end, i)
    assert i < j
    return s[:i] + new + s[j:]


# =====================================================================
# 1) Window.hpp : 设置页状态成员
# =====================================================================
hpp = rep(hpp,
"""		// 设置页开关：点齿轮图标打开，Esc / 再点一次关闭
		bool M_settingsOpen = false;
""",
"""		// 设置页开关：点齿轮图标打开，Esc / 再点一次关闭
		bool M_settingsOpen = false;

		// 设置页里的可点行：语言 / 子页 / 按键绑定（点右列的值就切换）
		int M_language = 0;                                  // 0 = 中文，1 = English
		int M_settingsPage = 0;                              // 0 = 根页，1 = 按键绑定页
		int M_bindEditing = -1;                              // >= 0：正在等按键的绑定行
		int M_settingsRev = 0;                               // 状态版本号：变了才重建文字画布
		std::string M_keyBindings[5] = { "W", "S", "A", "D", "Esc" };
		Uint64 M_tipUntil = 0;                               // 版本提示条显示到哪个 tick
""")

# =====================================================================
# 2) Window.cpp : 字体 / 画布的状态变量
# =====================================================================
cpp = rep(cpp,
"""    TTF_Font* g_settingsFont = nullptr;
    SDL_Surface* g_settingsSurface = nullptr;
    int g_settingsW = 0;
    int g_settingsH = 0;
""",
"""    TTF_Font* g_settingsFont = nullptr;
    TTF_Font* g_settingsHintFont = nullptr;        // 底部提示用的小号字（30px）
    SDL_Surface* g_settingsSurface = nullptr;
    SDL_Surface* g_tipSurface = nullptr;           // 点"查看"后弹的版本提示条
    int g_settingsW = 0;
    int g_settingsH = 0;
    int g_settingsRev = -1;                        // 和 Window_debug::M_settingsRev 对比
""")

cpp = rep(cpp,
"""        g_settingsFont = TTF_OpenFont(path.c_str(), 46.0f);
""",
"""        g_settingsFont = TTF_OpenFont(path.c_str(), 46.0f);
        g_settingsHintFont = TTF_OpenFont(path.c_str(), 30.0f);   // 提示小字（可选，失败不影响主文字）
""")

# =====================================================================
# 3) Window.cpp : 描边函数改造成"可指定字体/颜色/描边宽度" + 小字入口
# =====================================================================
cpp = rep_block(cpp,
"""    // 描边文字：先黑后白""",
"""    // 设置页的行布局""",
"""    // 描边文字：先黑后白，白字压在 8 个偏移的黑字上，亮画面上也读得清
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

""")

# =====================================================================
# 4) Window.cpp : BuildSettingsSurface 支持 语言 / 子页 / 绑定名 / 等待按键
# =====================================================================
cpp = rep_block(cpp,
"""    static bool BuildSettingsSurface(int W, int H)""",
"""    // 滑块就摆在"音量"这一行的右列""",
"""    // ---------------- 两套文案：0 = 中文，1 = English ----------------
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

    static bool BuildSettingsSurface(int W, int H, int rev, int lang, int page,
                                     const std::string* binds, int editing)
    {
        if (W <= 0 || H <= 0) return false;
        if (!EnsureSettingsFont()) return false;

        // 语言 / 子页 / 绑定的键名 / 是否在等按键，任何一项变了都要重建
        if (g_settingsSurface && g_settingsW == W && g_settingsH == H && g_settingsRev == rev)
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
                if (kRootRight[L][i][0] != '\\0')
                    DrawTextOutlined(g_settingsSurface, kRootRight[L][i], xr, y, 0);
            }
            SettingsRowPos(W, H, 5, xl, xr, y);
            DrawHintText(g_settingsSurface,
                L ? "Drag the slider to set volume   |   Esc to close"
                  : "拖动滑块调音量   |   Esc 关闭", xl, y, 0);
        }
        else
        {
            for (int i = 0; i < 5; ++i)
            {
                SettingsRowPos(W, H, i, xl, xr, y);
                DrawTextOutlined(g_settingsSurface, kKeysLeft[L][i], xl, y, 0);
                const char* val = (editing == i) ? kEditing[L] : binds[i].c_str();
                DrawTextOutlined(g_settingsSurface, val, xr, y, 0);
            }
            SettingsRowPos(W, H, 5, xl, xr, y);
            DrawHintText(g_settingsSurface,
                L ? "Click a key name to rebind   |   Esc to go back"
                  : "点右侧键名可重新绑定   |   Esc 返回", xl, y, 0);
        }

        SDL_Log("[settings] 设置页文字层已重建（%dx%d, lang=%d, page=%d）", W, H, lang, page);
        return true;
    }

""")

# =====================================================================
# 5) Window.cpp : 右列命中框 / hover 判定 / 点击处理（插在 Build 之后）
# =====================================================================
cpp = rep(cpp,
"""    // 滑块就摆在"音量"这一行的右列
""",
"""    // 右列值的实际矩形（外扩 12px 当命中范围），拿不到就返回 false
    static bool SettingsValueRect(int W, int H, int page, int lang, int row,
                                  const std::string* binds, int editing, SDL_Rect& out)
    {
        if (!g_settingsFont) return false;
        const int L = (lang == 1) ? 1 : 0;

        const char* txt = nullptr;
        if (page == 0) { txt = kRootRight[L][row]; if (!txt[0]) return false; }
        else           { txt = (editing == row) ? kEditing[L] : binds[row].c_str(); }
        if (!txt || !txt[0]) return false;

        int tw = 0, th = 0;
        if (!TTF_SizeUTF8(g_settingsFont, txt, &tw, &th)) return false;

        int xl = 0, xr = 0, y = 0;
        SettingsRowPos(W, H, row, xl, xr, y);
        out = SDL_Rect{ xr - 12, y - 10, tw + 24, th + 20 };
        return true;
    }

    static int SettingsValueRowAt(int W, int H, int page, int lang, const std::string* binds,
                                  int editing, float mx, float my)
    {
        for (int i = 0; i < 5; ++i)
        {
            SDL_Rect r{};
            if (!SettingsValueRect(W, H, page, lang, i, binds, editing, r)) continue;
            if (mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h) return i;
        }
        return -1;
    }

    // 点一下右列的值：根页切语言 / 进按键页 / 弹版本；按键页进"等按键"状态
    static bool SettingsClickAt(SDL5::Window_debug& win, int W, int H, float mx, float my)
    {
        const int row = SettingsValueRowAt(W, H, win.M_settingsPage, win.M_language,
                                           win.M_keyBindings, win.M_bindEditing, mx, my);
        if (row < 0) return false;

        if (win.M_settingsPage == 0)
        {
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
                break;
            case 3:
                SDL_Log("[settings] 手柄绑定（功能待接入）");
                break;
            case 4:
                win.M_tipUntil = SDL_GetTicks() + 4000;
                SDL_Log("[settings] 版本 → 弹出提示条");
                break;
            default:
                return false;
            }
        }
        else
        {
            win.M_bindEditing = row;
            win.M_settingsRev++;
            SDL_Log("[settings] 等待新按键（第 %d 行）", row);
        }
        return true;
    }

    // 滑块就摆在"音量"这一行的右列
""")

# =====================================================================
# 6) Window.cpp : Overlay 改成通用混合 + 悬停下划线 + 版本条
# =====================================================================
cpp = rep_block(cpp,
"""    static void OverlaySettings(ImageData& frame, SDL5::Slider& slider)""",
"""    // 设置页打开时，鼠标只让滑块先吃""",
"""    // 任意一张 RGBA 表面按 alpha 混合到帧上（左上角落在 ox, oy）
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

    // 可点值行悬停：文字下面压一条 3px 暖白线（鼠标到手，知道能点）
    static void DrawHotUnderline(ImageData& frame, const SDL_Rect& r)
    {
        const int y0 = r.y + r.h - 15;
        for (int t = 0; t < 3; ++t)
        {
            const int y = y0 + t;
            if (y < 0 || y >= frame.height) continue;
            uint8_t* row = frame.pixels.data() + (size_t)y * (size_t)frame.width * 4u;
            for (int x = r.x + 12; x < r.x + r.w - 12; ++x)
            {
                if (x < 0 || x >= frame.width) continue;
                uint8_t* d = row + (size_t)x * 4u;
                d[0] = 255; d[1] = 236; d[2] = 168; d[3] = 255;
            }
        }
    }

    // 版本提示条：一行字 + 半透明深底，建成一张小表面缓存起来
    static void EnsureTipSurface()
    {
        if (g_tipSurface) return;
        if (!EnsureSettingsFont() || !g_settingsHintFont) return;

        std::string text = std::string("Evil Luce   v1.0.0   |   ")
                         + (DEBUG ? "Debug" : "Release") + " x64   |   built " + __DATE__;

        int tw = 0, th = 0;
        if (!TTF_SizeUTF8(g_settingsHintFont, text.c_str(), &tw, &th)) return;

        const int padX = 30, padY = 16;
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
                                const SDL_Rect* hotRect, Uint64 tipUntil)
    {
        BlendSurfaceAt(frame, g_settingsSurface, 0, 0);
        slider.Blend(frame.pixels.data(), frame.width, frame.height, frame.width * 4);
        if (hotRect && hotRect->w > 0) DrawHotUnderline(frame, *hotRect);

        if (tipUntil)
        {
            EnsureTipSurface();
            if (g_tipSurface)
            {
                const int ox = (frame.width - g_tipSurface->w) / 2;
                const int oy = (int)(frame.height * 0.78f);
                BlendSurfaceAt(frame, g_tipSurface, ox, oy);
            }
        }
    }

""")

# =====================================================================
# 7) Window.cpp : SettingsConsumesMouse 带上子页（按键页不摆滑块）
# =====================================================================
cpp = rep_block(cpp,
"""    // 设置页打开时，鼠标只让滑块先吃""",
"""    // 一张纹理 + 一条复用上传缓冲""",
"""    // 设置页打开时，鼠标只让滑块先吃；没被吃掉才继续走值行 / 按钮 / 空白区
    static bool SettingsConsumesMouse(const SDL_Event& e, int pxW, int pxH, int page,
                                      SDL5::Slider& slider, float mouseX, float mouseY)
    {
        if (page == 0) LayoutSettingsSlider(slider, pxW, pxH);          // 音量行右侧有滑块
        else           slider.rect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f };  // 按键页不摆

        return slider.HandleEvent(e, mouseX, mouseY);
    }

""")

# =====================================================================
# 8) 主循环：键盘（等按键 / Esc 回上一级）+ 鼠标（值行）
# =====================================================================
cpp = rep_block(cpp,
"""            if (event.type == SDL_EVENT_QUIT) M_running = false;
            else if (event.type == SDL_EVENT_KEY_DOWN)""",
"""            else if (M_settingsOpen && event.type == SDL_EVENT_MOUSE_MOTION)""",
"""            if (event.type == SDL_EVENT_QUIT) M_running = false;
            else if (event.type == SDL_EVENT_KEY_DOWN)
            {
                // 按键页正在等按键：这一下键盘只用来完成绑定，不往下传
                if (M_settingsOpen && M_settingsPage == 1 && M_bindEditing >= 0)
                {
                    if (event.key.key == SDLK_ESCAPE)
                    {
                        M_bindEditing = -1;
                        M_settingsRev++;
                        SDL_Log("[settings] 取消绑定");
                    }
                    else
                    {
                        M_keyBindings[M_bindEditing] = SDL_GetKeyName(event.key.key);
                        SDL_Log("[settings] 绑定 %s = %s", kKeysLeft[0][M_bindEditing],
                                M_keyBindings[M_bindEditing].c_str());
                        M_bindEditing = -1;
                        M_settingsRev++;
                    }
                }
                else if (event.key.key == SDLK_ESCAPE)
                {
                    if (M_settingsOpen)
                    {
                        if (M_settingsPage == 1)   // 按键页：Esc 先退回根页
                        {
                            M_settingsPage = 0;
                            M_bindEditing = -1;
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
                const float mx = event.button.x * menuScaleX;
                const float my = event.button.y * menuScaleY;

                // 设置页打开时：滑块先吃事件，吃掉了就不再去点值行/按钮
                if (!M_settingsOpen ||
                    !SettingsConsumesMouse(event, menuPxW, menuPxH, M_settingsPage,
                                           M_volumeSlider, mx, my))
                {
                    if (M_settingsOpen && SettingsClickAt(*this, menuPxW, menuPxH, mx, my))
                    {
                        // 值行自己消化掉了（切语言 / 换页 / 弹版本 / 等按键）
                    }
                    else
                    {
                        const int hit = SDL5::HitTestMenuButtons(M_menuButtons, mx, my);
                        if (hit >= 0 && M_menuButtons[hit].onClick)
                        {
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
""")

# 三处 SettingsConsumesMouse 调用补 page 参数（MOTION / UP）
cpp = rep(cpp,
"""                SettingsConsumesMouse(event, menuPxW, menuPxH, M_volumeSlider,
                                      event.motion.x * menuScaleX, event.motion.y * menuScaleY);""",
"""                SettingsConsumesMouse(event, menuPxW, menuPxH, M_settingsPage, M_volumeSlider,
                                      event.motion.x * menuScaleX, event.motion.y * menuScaleY);""")

cpp = rep(cpp,
"""                SettingsConsumesMouse(event, menuPxW, menuPxH, M_volumeSlider,
                                      event.button.x * menuScaleX, event.button.y * menuScaleY);""",
"""                SettingsConsumesMouse(event, menuPxW, menuPxH, M_settingsPage, M_volumeSlider,
                                      event.button.x * menuScaleX, event.button.y * menuScaleY);""")

# =====================================================================
# 9) 合成：构建画布 / 摆滑块 / 算 hover / overlay
# =====================================================================
cpp = rep_block(cpp,
"""            if (M_settingsOpen)
            {
                BuildSettingsSurface(menuPxW, menuPxH);""",
"""            PresentMenuFrameCPU(""",
"""            if (M_settingsOpen)
            {
                if (M_tipUntil && SDL_GetTicks() >= M_tipUntil) M_tipUntil = 0;

                // 鼠标在哪条值上（正在等按键时不亮）
                SDL_Rect hotRect{ 0, 0, 0, 0 };
                bool hasHot = false;
                if (M_bindEditing < 0)
                {
                    float mx = 0.0f, my = 0.0f;
                    SDL_GetMouseState(&mx, &my);
                    mx *= menuScaleX;
                    my *= menuScaleY;
                    const int hotRow = SettingsValueRowAt(menuPxW, menuPxH, M_settingsPage, M_language,
                                                          M_keyBindings, M_bindEditing, mx, my);
                    hasHot = (hotRow >= 0) &&
                             SettingsValueRect(menuPxW, menuPxH, M_settingsPage, M_language, hotRow,
                                               M_keyBindings, M_bindEditing, hotRect);
                }

                BuildSettingsSurface(menuPxW, menuPxH, M_settingsRev, M_language, M_settingsPage,
                                     M_keyBindings, M_bindEditing);
                LayoutSettingsSlider(M_volumeSlider, menuPxW, menuPxH);
                OverlaySettings(frame, M_volumeSlider, hasHot ? &hotRect : nullptr, M_tipUntil);
            }

""")

# =====================================================================
# 10) 齿轮按钮：打开时回到根页
# =====================================================================
cpp = rep_block(cpp,
"""    M_menuButtons[2].onClick = [this]""",
"""    M_menuButtons[3].onClick = []""",
"""    M_menuButtons[2].onClick = [this]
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
""")

# =====================================================================
# 11) 析构：小字体 + 版本条
# =====================================================================
_anchor = "    if (g_settingsFont) { TTF_CloseFont(g_settingsFont)"
assert cpp.count(_anchor) == 1
_i = cpp.index(_anchor)
cpp = cpp[:_i] + (
    "    if (g_tipSurface) { SDL_DestroySurface(g_tipSurface); g_tipSurface = nullptr; }\n"
    "    if (g_settingsHintFont) { TTF_CloseFont(g_settingsHintFont); g_settingsHintFont = nullptr; }\n"
) + cpp[_i:]

HPP.write_bytes(hpp.encode('utf-8'))
CPP.write_bytes(cpp.encode('utf-8'))
print('patch ok')
