# -*- coding: utf-8 -*-
import io

pw = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(pw, encoding="utf-8").read()

# ---- 1) 进游戏时给面板指定字体（和设置页同一份）----
old = """            M_setVisible = (M_setTexNormal != nullptr);

            UploadHudTexture(M_GPUDevice_Pointer, sysinfo.QueryTitleLine());"""
new = """            M_setVisible = (M_setTexNormal != nullptr);

            M_inputBox.fontPath = FindSettingsFontPath();   // 存档面板文字用同一份中文字体

            UploadHudTexture(M_GPUDevice_Pointer, sysinfo.QueryTitleLine());"""
assert s.count(old) == 1, "font path"
s = s.replace(old, new)

# ---- 2) 事件循环开头：面板打开时先吃键鼠 ----
old = """            if (event.type == SDL_EVENT_QUIT) M_running = false;
            M_pad.HandleEvent(event);"""
new = """            if (event.type == SDL_EVENT_QUIT) M_running = false;

            // ---------- 存档面板（点右下角齿轮打开）：它开着就先吃键鼠，不让引擎接着用 ----------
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
                        SDL_Log("[inputbox] 读取存档（功能待接入）");
                    else if (M_inputBox.HitTest(M_inputBox.btnDelete, mx2, my2))
                        SDL_Log("[inputbox] 删除存档（功能待接入）");
                    else if (M_inputBox.HitTest(M_inputBox.btnSave, mx2, my2))
                        SDL_Log("[inputbox] 保存游戏（功能待接入）：%s", M_inputBox.text.c_str());
                    else if (!M_inputBox.HitTest(M_inputBox.panel, mx2, my2))
                    {
                        SDL_Log("[inputbox] 点面板外 → 收起");
                        M_inputBox.Close();
                        SDL_StopTextInput(M_Window_Pointer);
                    }

                    consumed = true;   // 面板开着时鼠标一律不落到场景里（不然会转视角）
                }

                if (consumed) continue;
            }

            M_pad.HandleEvent(event);"""
assert s.count(old) == 1, "event block"
s = s.replace(old, new)

# ---- 3) 齿轮点击 → 开关面板 ----
old = """                if (sr.w > 0.0f && mx >= sr.x && mx < sr.x + sr.w && my >= sr.y && my < sr.y + sr.h)
                    SDL_Log("[button] 设置（功能待接入）");"""
new = """                if (sr.w > 0.0f && mx >= sr.x && mx < sr.x + sr.w && my >= sr.y && my < sr.y + sr.h)
                {
                    if (M_inputBox.visible)
                    {
                        SDL_Log("[button] 齿轮 → 收起存档面板");
                        M_inputBox.Close();
                        SDL_StopTextInput(M_Window_Pointer);
                    }
                    else
                    {
                        SDL_Log("[button] 齿轮 → 打开存档面板（输入框）");
                        M_inputBox.Open();
                        M_inputBox.Layout((float)pw, (float)ph);   // 先把矩形算出来，第一帧就能点
                        SDL_StartTextInput(M_Window_Pointer);      // 开键盘输入（中文走 IME 上屏事件）
                    }
                }"""
assert s.count(old) == 1, "gear click"
s = s.replace(old, new)

# ---- 4) 每帧布局 + 内容变了才重传纹理 ----
old = """        // 每帧只走渲染函数，绑定/绘制都在它内部
        // 窗口最小化 / 被完全遮挡时没有可以呈现的交换链图像：直接跳过渲染并小睡，"""
new = """        // ---------- 存档面板：按当前窗口尺寸摆位，内容（文字 / 光标闪 / 缩放）变了才重传 ----------
        if (M_inputBox.visible)
        {
            int pw = 0, ph = 0;
            SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
            M_inputBox.Layout((float)pw, (float)ph);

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

        // 每帧只走渲染函数，绑定/绘制都在它内部
        // 窗口最小化 / 被完全遮挡时没有可以呈现的交换链图像：直接跳过渲染并小睡，"""
assert s.count(old) == 1, "frame layout"
s = s.replace(old, new)

# ---- 5) RenderFrame 传面板 ----
old = """                (M_setVisible ? (M_setHovered ? M_setTexHover : M_setTexNormal) : nullptr), M_setRect);"""
new = """                (M_setVisible ? (M_setHovered ? M_setTexHover : M_setTexNormal) : nullptr), M_setRect,
                (M_inputBox.visible ? M_inputTex : nullptr), M_inputBox.panel);"""
assert s.count(old) == 1, "renderframe"
s = s.replace(old, new)

# ---- 6) 回主菜单：收起面板 + 关键盘 ----
old = """            M_undoVisible = false;   // 回主菜单 → 撤销按钮不再显示（纹理留着，下次进游戏直接用）
            M_setVisible = false;    // 设置按钮同理"""
new = """            M_undoVisible = false;   // 回主菜单 → 撤销按钮不再显示（纹理留着，下次进游戏直接用）
            M_setVisible = false;    // 设置按钮同理
            M_inputBox.Close();      // 存档面板也一起收起
            SDL_StopTextInput(M_Window_Pointer);"""
assert s.count(old) == 1, "back to menu"
s = s.replace(old, new)

# ---- 7) 析构释放 ----
old = """    if (M_setTexNormal)  SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_setTexNormal);
    if (M_setTexHover)   SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_setTexHover);"""
new = """    if (M_setTexNormal)  SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_setTexNormal);
    if (M_setTexHover)   SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_setTexHover);
    if (M_inputTex)      SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_inputTex);
    M_inputBox.Release();   // 面板的 CPU 画布 + 它自己那几号字体"""
assert s.count(old) == 1, "dtor"
s = s.replace(old, new)

io.open(pw, "w", encoding="utf-8", newline="\n").write(s)
print("window.cpp ok")
