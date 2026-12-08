# -*- coding: utf-8 -*-
import io

b = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN UI\InputBox.hpp"
s = io.open(b, encoding="utf-8").read()

def rep(old, new, tag):
    global s
    assert s.count(old) == 1, tag + " count=" + str(s.count(old))
    s = s.replace(old, new)

rep('std::string rowNames[4] = { "世界区域", "游戏时间", "最后保存", "存档状态" };',
    'std::string rowNames[4] = { "世界区域", "游戏时间", "最后保存", "存档编号" };', "names")

rep('        std::string statusText = "已同步";',
    '        std::string statusText = "0000-0000-0000";   // 第四行右侧显示的存档编号\n        bool hasSave = false;                         // 有存档 → 编号胶囊绿，没存档 → 灰', "status")

rep('''                                    "|" + statusText + "|" + rowValues[0] + "|" + rowValues[1] +
                                    "|" + rowValues[2] + "|" + rowValues[3];''',
    '''                                    "|" + statusText + "|" + (hasSave ? "1" : "0") + "|" + rowValues[0] +
                                    "|" + rowValues[1] + "|" + rowValues[2] + "|" + rowValues[3];''', "key")

rep('''                // 状态胶囊（第四行右侧）：已同步绿、未保存灰
                {
                    const bool synced = (statusText != "未保存" && statusText != "还没有存档");
                    const SDL_Color pillTop = synced ? SDL_Color{ 40, 128, 64, 255 } : SDL_Color{ 66, 72, 84, 255 };
                    const SDL_Color pillBot = synced ? SDL_Color{ 28, 104, 52, 255 } : SDL_Color{ 46, 50, 60, 255 };
                    const SDL_Color tick = synced ? SDL_Color{ 236, 246, 236, 255 } : SDL_Color{ 198, 206, 220, 255 };
                    const float cy0 = 300.0f * s + 96.0f * s * 3.0f + 26.0f * s;
                    c.roundRect(368.0f * s, cy0, 166.0f * s, 44.0f * s, 22.0f * s, pillTop, pillBot, 0.95f);
                    const float tx0 = 386.0f * s, ty0 = cy0 + 24.0f * s;
                    c.line(tx0, ty0, tx0 + 5.0f * s, ty0 + 6.0f * s, 2.2f * s, tick, 0.95f);
                    c.line(tx0 + 5.0f * s, ty0 + 6.0f * s, tx0 + 14.0f * s, ty0 - 7.0f * s, 2.2f * s, tick, 0.95f);
                }''',
    '''                // 存档编号胶囊（第四行右侧）：有存档绿、没存档灰（不再画勾，位置留给编号）
                {
                    const SDL_Color pillTop = hasSave ? SDL_Color{ 40, 128, 64, 255 } : SDL_Color{ 66, 72, 84, 255 };
                    const SDL_Color pillBot = hasSave ? SDL_Color{ 28, 104, 52, 255 } : SDL_Color{ 46, 50, 60, 255 };
                    const float cy0 = 300.0f * s + 96.0f * s * 3.0f + 18.0f * s;
                    c.roundRect(330.0f * s, cy0, 204.0f * s, 44.0f * s, 22.0f * s, pillTop, pillBot, 0.95f);
                }''', "pill")

rep('''            {
                const bool synced = (statusText != "未保存" && statusText != "还没有存档");
                Blit(surface, fSmall, statusText, 410.0f * s, 622.0f * s, 0,
                     synced ? SDL_Color{ 232, 246, 232, 255 } : SDL_Color{ 214, 220, 232, 255 });
            }''',
    '''            {
                // 编号在胶囊里居中：胶囊 330..534，中心 432
                const int wId = TextWidth(fSmall, statusText);
                Blit(surface, fSmall, statusText, 432.0f * s - (float)wId * 0.5f, 631.0f * s, 0,
                     hasSave ? SDL_Color{ 232, 246, 232, 255 } : SDL_Color{ 214, 220, 232, 255 });
            }''', "idtext")

io.open(b, "w", encoding="utf-8", newline="\n").write(s)
print("inputbox id ok")
