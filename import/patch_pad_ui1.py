import io

p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(p, encoding="utf-8").read()


def rep(start_mark, end_mark, new, keep_end=True):
    global s
    i = s.index(start_mark)
    j = s.index(end_mark, i)
    if keep_end:
        s = s[:i] + new + s[j:]
    else:
        s = s[:i] + new + s[j + len(end_mark):]


# ---------- 1. 文案：手柄页的"等按钮"提示 ----------
old = '''    static const char* kEditing[2] = { "按下新键…", "Press a key..." };
'''
new = '''    static const char* kEditing[2] = { "按下新键…", "Press a key..." };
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
'''
assert s.count(old) == 1
s = s.replace(old, new)

# ---------- 2. BuildSettingsSurface ----------
body = '''    static bool BuildSettingsSurface(int W, int H, int rev, int lang, int page, const SettingsView& v)
    {
        if (W <= 0 || H <= 0) return false;
        if (!EnsureSettingsFont()) return false;

        // 语言 / 子页 / 绑定的键名 / 是否在等输入 / 手柄连接状态，任何一项变了都要重建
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

        SDL_Log("[settings] 设置页文字层已重建（%dx%d, lang=%d, page=%d）", W, H, lang, page);
        return true;
    }

'''
rep('    static bool BuildSettingsSurface(int W, int H, int rev, int lang, int page,',
    '    // 右列值的实际矩形', body)

# ---------- 3. SettingsValueRect ----------
body = '''    static bool SettingsValueRect(int W, int H, int page, int lang, int row,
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
        out = SDL_Rect{ xr - 12, y - 10, tw + 24, th + 20 };
        return true;
    }

'''
rep('    static bool SettingsValueRect(int W, int H, int page, int lang, int row,',
    '    // ---------------- 设置落盘', body)

# ---------- 4. SaveSettings / LoadSettings 加 pad ----------
old = '''        for (int i = 0; i < 5; ++i)
            f << "slot" << i << "=" << (int)win.M_bindScancode[i] << "\\n";
'''
new = '''        for (int i = 0; i < 5; ++i)
            f << "slot" << i << "=" << (int)win.M_bindScancode[i] << "\\n";
        for (int i = 0; i < 5; ++i)
            f << "pad" << i << "=" << win.M_padBindings[i] << "\\n";
'''
assert s.count(old) == 1
s = s.replace(old, new)

old = '''            else if (key.rfind("slot", 0) == 0)
            {
                const int idx = (int)std::strtol(key.c_str() + 4, nullptr, 10);
                if (idx >= 0 && idx < 5)
                    win.M_bindScancode[idx] = (SDL_Scancode)std::strtol(val.c_str(), nullptr, 10);
            }
'''
new = '''            else if (key.rfind("slot", 0) == 0)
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
'''
assert s.count(old) == 1
s = s.replace(old, new)

# ---------- 5. SettingsValueRowAt + SettingsClickAt ----------
body = '''    static int SettingsValueRowAt(int W, int H, int page, int lang, const SettingsView& v,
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

'''
rep('    static int SettingsValueRowAt(int W, int H, int page, int lang, const std::string* binds,',
    '    // 滑块就摆在"音量"这一行的右列', body)

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("part1 ok")
