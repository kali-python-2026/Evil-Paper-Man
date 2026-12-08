# -*- coding: utf-8 -*-
import io

b = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN UI\InputBox.hpp"
s = io.open(b, encoding="utf-8").read()

old = '''                // 「已同步」绿色胶囊（第四行右侧）
                {
                    const float cy0 = 300.0f * s + 96.0f * s * 3.0f + 26.0f * s;
                    c.roundRect(368.0f * s, cy0, 166.0f * s, 44.0f * s, 22.0f * s,
                                SDL_Color{ 40, 128, 64, 255 }, SDL_Color{ 28, 104, 52, 255 }, 0.95f);
                    // 勾
                    const SDL_Color tick{ 236, 246, 236, 255 };
'''
new = '''                // 状态胶囊（第四行右侧）：已同步绿、未保存灰
                {
                    const bool synced = (statusText != "未保存" && statusText != "还没有存档");
                    const SDL_Color pillTop = synced ? SDL_Color{ 40, 128, 64, 255 } : SDL_Color{ 66, 72, 84, 255 };
                    const SDL_Color pillBot = synced ? SDL_Color{ 28, 104, 52, 255 } : SDL_Color{ 46, 50, 60, 255 };
                    const SDL_Color tick = synced ? SDL_Color{ 236, 246, 236, 255 } : SDL_Color{ 198, 206, 220, 255 };
                    const float cy0 = 300.0f * s + 96.0f * s * 3.0f + 26.0f * s;
                    c.roundRect(368.0f * s, cy0, 166.0f * s, 44.0f * s, 22.0f * s, pillTop, pillBot, 0.95f);
'''
assert s.count(old) == 1, "pill"
s = s.replace(old, new)

old2 = '''            Blit(surface, fSmall, statusText, 410.0f * s, 622.0f * s, 0, SDL_Color{ 232, 246, 232, 255 });'''
new2 = '''            {
                const bool synced = (statusText != "未保存" && statusText != "还没有存档");
                Blit(surface, fSmall, statusText, 410.0f * s, 622.0f * s, 0,
                     synced ? SDL_Color{ 232, 246, 232, 255 } : SDL_Color{ 214, 220, 232, 255 });
            }'''
assert s.count(old2) == 1, "statustext"
s = s.replace(old2, new2)
io.open(b, "w", encoding="utf-8", newline="\n").write(s)

w = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
t = io.open(w, encoding="utf-8").read()
old3 = '''        std::snprintf(buf, sizeof(buf), "X %d   Z %d",
                      (int)std::floor(EnGine::g_camPos.x), (int)std::floor(EnGine::g_camPos.z));'''
new3 = '''        std::snprintf(buf, sizeof(buf), "X %d   Z %d",
                      (int)EnGine::g_camPos.x, (int)EnGine::g_camPos.z);'''
assert t.count(old3) == 1, "xz"
t = t.replace(old3, new3)
io.open(w, "w", encoding="utf-8", newline="\n").write(t)
print("polish ok")
