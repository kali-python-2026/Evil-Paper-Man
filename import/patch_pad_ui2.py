import io

p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(p, encoding="utf-8").read()


def rep_once(old, new, label):
    global s
    assert s.count(old) == 1, (label, s.count(old))
    s = s.replace(old, new)


# ---------- 1. 主菜单循环：每帧自测节拍 + 事件喂给手柄 ----------
mm = s.index("main_menu:\n")
old = """        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT) M_running = false;
"""
idx = s.index(old, mm)
new = """        M_pad.SelfTestTick(SDL_GetTicks());   // 只有 LUCE_PAD_SELFTEST=1 时才真的注入按钮

        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            M_pad.HandleEvent(event);   // 手柄：连接 / 断开 / 按下 / 松开
            if (event.type == SDL_EVENT_QUIT) M_running = false;
"""
s = s[:idx] + new + s[idx + len(old):]

# ---------- 2. 主菜单 KEY_DOWN：手柄页等按钮时只认 Esc ----------
old = """                // 按键页正在等按键：这一下键盘只用来完成绑定，不往下传
                if (M_settingsOpen && M_settingsPage == 1 && M_bindEditing >= 0)
"""
new = """                // 手柄页正在等按钮：键盘只认 Esc（取消），其余不往下传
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
"""
rep_once(old, new, "keydown")

# ---------- 3. Esc：子页（键盘页 / 手柄页）都先退回根页 ----------
old = """                        if (M_settingsPage == 1)   // 按键页：Esc 先退回根页
                        {
                            M_settingsPage = 0;
                            M_bindEditing = -1;
                            M_settingsRev++;
                            SDL_Log("[settings] 返回设置页");
                        }
"""
new = """                        if (M_settingsPage != 0)   // 子页（键盘页 / 手柄页）：Esc 先退回根页
                        {
                            M_settingsPage = 0;
                            M_bindEditing = -1;
                            M_padEditing = -1;
                            M_settingsRev++;
                            SDL_Log("[settings] 返回设置页");
                        }
"""
rep_once(old, new, "esc")

# ---------- 4. 合成段：新的 SettingsView 调用方式 + 手柄状态行 ----------
old = """                // 鼠标在哪条值上（正在等按键时不亮）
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
"""
new = """                // 鼠标在哪条值上（正在等按键 / 等手柄按钮时不亮）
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

                if (M_bindEditing < 0 && M_padEditing < 0)
                {
                    float mx = 0.0f, my = 0.0f;
                    SDL_GetMouseState(&mx, &my);
                    mx *= menuScaleX;
                    my *= menuScaleY;
                    const int hotRow = SettingsValueRowAt(menuPxW, menuPxH, M_settingsPage, M_language,
                                                          view, mx, my);
                    hasHot = (hotRow >= 0) &&
                             SettingsValueRect(menuPxW, menuPxH, M_settingsPage, M_language, hotRow,
                                               view, hotRect);
                }

                BuildSettingsSurface(menuPxW, menuPxH, M_settingsRev, M_language, M_settingsPage, view);
"""
rep_once(old, new, "compose")

# ---------- 5. 进游戏：标记进入游戏态 ----------
old = """            M_undoVisible = (M_undoTexNormal != nullptr);

            goto main_game;
"""
new = """            M_undoVisible = (M_undoTexNormal != nullptr);
            M_inGame = true;   // 手柄按钮从这里开始推进移动

            goto main_game;
"""
assert s.count(old) == 1
s = s.replace(old, new)

# ---------- 6. 游戏循环：事件喂给手柄 + 手柄撤销请求 ----------
mg = s.index("main_game:\n")
old = """        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT) M_running = false;
            EnGine::HandleWindowEvent(event);
"""
idx = s.index(old, mg)
new = """        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT) M_running = false;
            M_pad.HandleEvent(event);
            EnGine::HandleWindowEvent(event);
"""
s = s[:idx] + new + s[idx + len(old):]

old = """        // 帧间隔（秒）：WASD / 方向键都用"按住 + 时间"推进，帧率变化时速度保持一致
"""
new = """        // 手柄撤销键：回调只举手，这里统一跳转（和键盘 Esc 走同一条路）
        if (M_padUndoRequested)
        {
            M_padUndoRequested = false;
            SDL_Log("[pad] 手柄撤销键 → 返回主菜单");
            Back_to_main_menu = true;
        }

        // 帧间隔（秒）：WASD / 方向键都用"按住 + 时间"推进，帧率变化时速度保持一致
"""
rep_once(old, new, "undo-request")

# ---------- 7. 回主菜单：退出游戏态 + 松开手柄移动 ----------
old = """        if (Back_to_main_menu)
        {
            Start_a_new_Game = false;
            M_undoVisible = false;   // 回主菜单 → 撤销按钮不再显示（纹理留着，下次进游戏直接用）
            goto main_menu;
"""
new = """        if (Back_to_main_menu)
        {
            Start_a_new_Game = false;
            M_undoVisible = false;   // 回主菜单 → 撤销按钮不再显示（纹理留着，下次进游戏直接用）
            M_inGame = false;
            M_padUndoRequested = false;
            EnGine::g_padForward = EnGine::g_padBack = EnGine::g_padLeft = EnGine::g_padRight = false;
            goto main_menu;
"""
rep_once(old, new, "back")

# ---------- 8. init：起手柄子系统 + 挂回调 ----------
old = """    M_volumeSlider.SetValue(0.6f, false);   // 默认音量，文件里有 volume= 就覆盖它
    LoadSettings(*this);
    ApplyBindings(*this);
"""
new = """    M_volumeSlider.SetValue(0.6f, false);   // 默认音量，文件里有 volume= 就覆盖它
    LoadSettings(*this);
    ApplyBindings(*this);

    // ---------- 手柄：先开子系统（已经插着的自动接），再挂按下 / 松开回调 ----------
    M_pad.Init();
    M_pad.onConnected = [this]
    {
        M_settingsRev++;   // 手柄页的连接状态行要重画
        SDL_Log("[pad] 就绪：%s", M_pad.Name());
    };
    M_pad.onDisconnected = [this] { M_settingsRev++; };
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
"""
rep_once(old, new, "init-pad")

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("part2 ok")
