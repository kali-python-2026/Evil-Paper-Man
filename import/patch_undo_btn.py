import pathlib

WIN_HPP = pathlib.Path(r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Header\Window.hpp")
WIN_CPP = pathlib.Path(r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp")

def read(p): return p.read_text(encoding="utf-8", errors="surrogateescape")
def write(p, s): p.write_text(s, encoding="utf-8", errors="surrogateescape", newline="")

# ---------- 1. Window.hpp：加游戏内撤销按钮成员 ----------
h = read(WIN_HPP)
if "M_undoTexNormal" in h:
    print("SKIP  Window.hpp 已有 M_undoTexNormal")
else:
    anchor = "\t\tstd::vector<MenuButton> M_menuButtons;"
    assert h.count(anchor) == 1, "Window.hpp 未找到 M_menuButtons"
    add = anchor + """

\t\t// 游戏内"撤销"屏幕按钮：两张预烘的纹理（正常 / 悬停），进游戏后才贴到屏幕上
\t\tSDL_GPUTexture* M_undoTexNormal = nullptr;
\t\tSDL_GPUTexture* M_undoTexHover = nullptr;
\t\tbool M_undoVisible = false;
\t\tbool M_undoHovered = false;
\t\tSDL_FRect M_undoRect{ 0.0f, 0.0f, 0.0f, 0.0f };"""
    h = h.replace(anchor, add, 1)
    write(WIN_HPP, h)
    print("OK    Window.hpp 加撤销按钮成员")

# ---------- 2. Window.cpp ----------
s = read(WIN_CPP)

def sub(old, new, cnt=1, tag=""):
    global s
    assert s.count(old) == cnt, "替换失败[%s] 命中 %d 次" % (tag, s.count(old))
    s = s.replace(old, new, cnt)

# 2a. 主菜单里撤销按钮不显示（布局后清掉它的矩形）
sub("""        SDL5::LayoutMenuButtons(M_menuButtons, menuPxW, menuPxH);
        {
            float gx = 0.0f, gy = 0.0f;
            SDL_GetMouseState(&gx, &gy);
            menuHotButton = SDL5::HitTestMenuButtons(M_menuButtons, gx * menuScaleX, gy * menuScaleY);
            for (int i = 0; i < (int)M_menuButtons.size(); ++i) M_menuButtons[i].hovered = (i == menuHotButton);
        }""",
"""        SDL5::LayoutMenuButtons(M_menuButtons, menuPxW, menuPxH);

        // 撤销按钮（undo-alt）主菜单里不摆在桌面上：矩形清零 → 不画也不可点，
        // 只有点了手柄开始游戏之后，才在游戏画面右上角出现
        if (M_menuButtons.size() > 8) M_menuButtons[8].rect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f };

        {
            float gx = 0.0f, gy = 0.0f;
            SDL_GetMouseState(&gx, &gy);
            menuHotButton = SDL5::HitTestMenuButtons(M_menuButtons, gx * menuScaleX, gy * menuScaleY);
            for (int i = 0; i < (int)M_menuButtons.size(); ++i)
                M_menuButtons[i].hovered = (i != 8 && i == menuHotButton);
        }""", 1, "hide undo in menu")

# 2b. 进游戏：烘纹理 + 设为可见
sub("""        if (Start_a_new_Game)
        {
            Back_to_main_menu = false;
            goto main_game;
        }""",
"""        if (Start_a_new_Game)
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
            M_undoVisible = (M_undoTexNormal != nullptr);

            goto main_game;
        }""", 1, "enter game build texture")

# 2c. 游戏循环事件：点撤销按钮回主菜单
sub("""            if (event.type == SDL_EVENT_QUIT) M_running = false;
            EnGine::HandleWindowEvent(event);
            EnGine::HandleMouseEvent(event);
            EnGine::HandleKeyEvent(event);""",
"""            if (event.type == SDL_EVENT_QUIT) M_running = false;
            EnGine::HandleWindowEvent(event);
            EnGine::HandleMouseEvent(event);
            EnGine::HandleKeyEvent(event);

            // 游戏内撤销按钮：点一下 → 回主菜单（鼠标坐标是窗口坐标，要乘缩放换算成画面像素）
            if (M_undoVisible && event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                event.button.button == SDL_BUTTON_LEFT)
            {
                int ww = 0, wh = 0, pw = 0, ph = 0;
                SDL_GetWindowSize(M_Window_Pointer, &ww, &wh);
                SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
                const float scx = (ww > 0) ? (float)pw / (float)ww : 1.0f;
                const float scy = (wh > 0) ? (float)ph / (float)wh : 1.0f;
                const float mx = event.button.x * scx, my = event.button.y * scy;
                const SDL_FRect& r = M_undoRect;
                if (r.w > 0.0f && mx >= r.x && mx < r.x + r.w && my >= r.y && my < r.y + r.h)
                {
                    SDL_Log("[button] 撤销 → 返回主菜单");
                    Back_to_main_menu = true;
                }
            }""", 1, "game click undo")

# 2d. 每帧更新撤销按钮的位置与悬停态
sub("""        // 每帧只走渲染函数，绑定/绘制都在它内部""",
"""        // ---------- 游戏内"撤销"按钮：右上角，随窗口尺寸走（进游戏后才出现） ----------
        M_undoHovered = false;
        if (M_undoVisible)
        {
            int pw = 0, ph = 0, ww = 0, wh = 0;
            SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
            SDL_GetWindowSize(M_Window_Pointer, &ww, &wh);

            const float side = std::min(pw / 10.0f, ph / 6.0f) * 0.74f;   // 和主菜单同一号大小
            M_undoRect = SDL_FRect{ (float)pw - side - 24.0f, 24.0f, side, side };

            float gx = 0.0f, gy = 0.0f;
            SDL_GetMouseState(&gx, &gy);
            const float scx = (ww > 0) ? (float)pw / (float)ww : 1.0f;
            const float scy = (wh > 0) ? (float)ph / (float)wh : 1.0f;
            const float mx = gx * scx, my = gy * scy;
            M_undoHovered = (mx >= M_undoRect.x && mx < M_undoRect.x + M_undoRect.w &&
                             my >= M_undoRect.y && my < M_undoRect.y + M_undoRect.h);
        }

        // 每帧只走渲染函数，绑定/绘制都在它内部""", 1, "game undo layout")

# 2e. RenderFrame 调用带屏幕按钮
sub("RenderFrame(M_GPUDevice_Pointer, M_Window_Pointer, M_Pipeline_Pointer, M_shadowPipeline_Pointer, M_outlinePipeline_Pointer, M_outlineBrightPipeline_Pointer, M_spaPipeline_Pointer, M_swapchainFormat_enum, geom, instances, geomCenter);",
"""RenderFrame(M_GPUDevice_Pointer, M_Window_Pointer, M_Pipeline_Pointer, M_shadowPipeline_Pointer, M_outlinePipeline_Pointer, M_outlineBrightPipeline_Pointer, M_spaPipeline_Pointer, M_swapchainFormat_enum, geom, instances, geomCenter,
                (M_undoVisible ? (M_undoHovered ? M_undoTexHover : M_undoTexNormal) : nullptr), M_undoRect);"""
    , 1, "render call")

# 2f. 回主菜单时收回撤销按钮
sub("""        if (Back_to_main_menu)
        {
            Start_a_new_Game = false;
            goto main_menu;
        }""",
"""        if (Back_to_main_menu)
        {
            Start_a_new_Game = false;
            M_undoVisible = false;   // 回主菜单 → 撤销按钮不再显示（纹理留着，下次进游戏直接用）
            goto main_menu;
        }""", 1, "back to menu hide undo")

write(WIN_CPP, s)
print("OK    Window.cpp 改完（菜单隐藏 / 进游戏显示 / 点击回菜单 / 右上角布局 / 渲染传参）")
