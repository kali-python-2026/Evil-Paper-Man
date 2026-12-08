import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(p, encoding="utf-8").read()

# 1) 进游戏：烘 SET.png
old = """            M_undoVisible = (M_undoTexNormal != nullptr);
            M_inGame = true;   // 手柄按钮从这里开始推进移动
"""
new = """            M_undoVisible = (M_undoTexNormal != nullptr);
            M_inGame = true;   // 手柄按钮从这里开始推进移动

            // 右下角的"设置"按钮：把 SET.png 按同一套烘成正常 / 悬停两张 256px 方图
            if (!M_setTexNormal)
            {
                const std::string setCandidates[] =
                {
                    "resources/Desktop/SET.png",
                    "../../OutPut/resources/Desktop/SET.png",
                    "D:/Evil Luce/OutPut/resources/Desktop/SET.png",
                };
                std::string setPath;
                for (const std::string& c : setCandidates)
                    if (std::filesystem::exists(c)) { setPath = c; break; }

                if (setPath.empty())
                {
                    SDL_Log("[button] 找不到 SET.png，右下角设置按钮不显示");
                }
                else
                {
                    ImageData setImg = EnGine::LoadImageRGBA(setPath.c_str());
                    if (setImg.pixels.empty())
                    {
                        SDL_Log("[button] SET.png 解码失败: %s", setPath.c_str());
                    }
                    else
                    {
                        SDL5::MenuButton setBtn;
                        setBtn.name = "SET";
                        setBtn.path = setPath;
                        setBtn.iconPixels = std::move(setImg.pixels);
                        setBtn.iconW = setImg.width;
                        setBtn.iconH = setImg.height;

                        if (SDL5::BuildMenuButtonTextures(M_GPUDevice_Pointer, setBtn,
                                                          M_setTexNormal, M_setTexHover, 256))
                            SDL_Log("[button] 设置按钮已烘成屏幕纹理（256px，%dx%d 图标）",
                                    setBtn.iconW, setBtn.iconH);
                        else
                            SDL_Log("[button] 设置按钮纹理生成失败（SET.png 没载入？）");
                    }
                }
            }
            M_setVisible = (M_setTexNormal != nullptr);
"""
assert s.count(old) == 1, "enter"
s = s.replace(old, new)

# 2) 点击：在撤销按钮之后加设置按钮的命中
old = """                const SDL_FRect& r = M_undoRect;
                if (r.w > 0.0f && mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h)
                {
                    SDL_Log("[button] 撤销 → 返回主菜单");
                    Back_to_main_menu = true;
                }
            }
"""
new = """                const SDL_FRect& r = M_undoRect;
                if (r.w > 0.0f && mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h)
                {
                    SDL_Log("[button] 撤销 → 返回主菜单");
                    Back_to_main_menu = true;
                }
            }

            // 游戏内右下角的"设置"按钮：先只记日志（设置页目前只在主菜单里叠，游戏里还没搭）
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
                    SDL_Log("[button] 设置（功能待接入）");
            }
"""
assert s.count(old) == 1, "click"
s = s.replace(old, new)

# 3) 每帧布局 + 悬停（右下角）
old = """            M_undoHovered = (mx >= M_undoRect.x && mx < M_undoRect.x + M_undoRect.w &&
                             my >= M_undoRect.y && my < M_undoRect.y + M_undoRect.h);
        }
"""
new = """            M_undoHovered = (mx >= M_undoRect.x && mx < M_undoRect.x + M_undoRect.w &&
                             my >= M_undoRect.y && my < M_undoRect.y + M_undoRect.h);
        }

        // ---------- 游戏内"设置"按钮：右下角，和撤销同一号大小 ----------
        M_setHovered = false;
        if (M_setVisible)
        {
            int pw = 0, ph = 0, ww = 0, wh = 0;
            SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
            SDL_GetWindowSize(M_Window_Pointer, &ww, &wh);

            const float side = std::min(pw / 10.0f, ph / 6.0f) * 0.74f;
            M_setRect = SDL_FRect{ (float)pw - side - 24.0f, (float)ph - side - 24.0f, side, side };

            float gx = 0.0f, gy = 0.0f;
            SDL_GetMouseState(&gx, &gy);
            const float scx = (ww > 0) ? (float)pw / (float)ww : 1.0f;
            const float scy = (wh > 0) ? (float)ph / (float)wh : 1.0f;
            const float mx = gx * scx, my = gy * scy;
            M_setHovered = (mx >= M_setRect.x && mx < M_setRect.x + M_setRect.w &&
                            my >= M_setRect.y && my < M_setRect.y + M_setRect.h);
        }
"""
assert s.count(old) == 1, "layout"
s = s.replace(old, new)

# 4) RenderFrame 调用：多传一枚按钮
old = """                (M_undoVisible ? (M_undoHovered ? M_undoTexHover : M_undoTexNormal) : nullptr), M_undoRect);"""
new = """                (M_undoVisible ? (M_undoHovered ? M_undoTexHover : M_undoTexNormal) : nullptr), M_undoRect,
                (M_setVisible ? (M_setHovered ? M_setTexHover : M_setTexNormal) : nullptr), M_setRect);"""
assert s.count(old) == 1, "render call"
s = s.replace(old, new)

# 5) 回主菜单：隐藏
old = """            M_undoVisible = false;   // 回主菜单 → 撤销按钮不再显示（纹理留着，下次进游戏直接用）"""
new = """            M_undoVisible = false;   // 回主菜单 → 撤销按钮不再显示（纹理留着，下次进游戏直接用）
            M_setVisible = false;    // 设置按钮同理"""
assert s.count(old) == 1, "back menu"
s = s.replace(old, new)

# 6) 析构释放
old = """    if (M_undoTexHover)  SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_undoTexHover);"""
new = """    if (M_undoTexHover)  SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_undoTexHover);
    if (M_setTexNormal)  SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_setTexNormal);
    if (M_setTexHover)   SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_setTexHover);"""
assert s.count(old) == 1, "dtor"
s = s.replace(old, new)

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("window ok")
