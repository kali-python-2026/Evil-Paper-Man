import io

# ---- Window.cpp：加半透明底板 + 主菜单挪到左上角 ----
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(p, encoding="utf-8").read()

old = """        const int margin = 6;                                  // 给 1px 描边留白
        g_hudSurface = SDL_CreateSurface(tw + margin * 2, th + margin * 2, SDL_PIXELFORMAT_RGBA32);
        if (!g_hudSurface) return nullptr;
        SDL_FillSurfaceRect(g_hudSurface, nullptr, 0u);        // 全透明底
"""
new = """        const int margin = 6;                                  // 给 1px 描边留白
        g_hudSurface = SDL_CreateSurface(tw + margin * 2, th + margin * 2, SDL_PIXELFORMAT_RGBA32);
        if (!g_hudSurface) return nullptr;
        // 半透明深底：主菜单的动画画面很花，纯描边字压在彩图上不好读
        SDL_FillSurfaceRect(g_hudSurface, nullptr, SDL_MapSurfaceRGBA(g_hudSurface, 10, 12, 20, 170));
"""
assert s.count(old) == 1, "hud bg"
s = s.replace(old, new)

old = """            // 画面里也放一份：右下角（左下角是礼物 / 购物车那一排图标，压上去太脏）
            if (!menuHudLine.empty())
            {
                if (SDL_Surface* hud = BuildHudSurface(menuHudLine))
                    BlendSurfaceAt(frame, hud, frame.width - hud->w - 16,
                                   frame.height - hud->h - 14);
            }
"""
new = """            // 画面里也放一份：左上角（右下角是动画自带字幕，左下角是一排图标，都躲开）
            if (!menuHudLine.empty())
            {
                if (SDL_Surface* hud = BuildHudSurface(menuHudLine))
                    BlendSurfaceAt(frame, hud, 16, 14);
            }
"""
assert s.count(old) == 1, "menu pos"
s = s.replace(old, new)
io.open(p, "w", encoding="utf-8", newline="\n").write(s)

# ---- Common.h：1:1 贴，按 1080 高换算缩放 ----
p2 = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h"
s2 = io.open(p2, encoding="utf-8").read()

old2 = """            // 高度取屏高 2.4%（1080p 上约 26px，和 26px 字号基本 1:1），宽度按位图宽高比
            const float hudH = (float)swapH * 0.024f;
            const float hudW = hudH * ((float)g_hudW / (float)g_hudH);
"""
new2 = """            // 位图是按 1080p 的像素烘的，这里 1:1 贴（1080p 上就是原像素），换分辨率按屏高等比缩放
            const float hudScale = (float)swapH / 1080.0f;
            const float hudH = (float)g_hudH * hudScale;
            const float hudW = (float)g_hudW * hudScale;
"""
assert s2.count(old2) == 1, "hud size"
s2 = s2.replace(old2, new2)
io.open(p2, "w", encoding="utf-8", newline="\n").write(s2)
print("ok")
