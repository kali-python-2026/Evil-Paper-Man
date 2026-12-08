# -*- coding: utf-8 -*-
import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN UI\InputBox.hpp"
s = io.open(p, encoding="utf-8").read()

# 1) 卡片拉满不透明（参考稿是实心深蓝卡片，半透明会透出场景显得脏）
old = """                c.roundRect(0.0f, 0.0f, (float)W, (float)H, 18.0f * s,
                            SDL_Color{ 16, 21, 30, 255 }, SDL_Color{ 8, 11, 18, 255 }, 0.92f);"""
new = """                c.roundRect(0.0f, 0.0f, (float)W, (float)H, 18.0f * s,
                            SDL_Color{ 22, 28, 40, 255 }, SDL_Color{ 12, 16, 24, 255 }, 1.0f);"""
assert s.count(old) == 1, "card"
s = s.replace(old, new)

# 2) 输入框底再压暗一点（别让草地透得太明显）
old = """                    c.roundRect(fx, fy, fw, fh, 12.0f * s,
                                SDL_Color{ 20, 26, 38, 255 }, SDL_Color{ 14, 18, 28, 255 }, 0.78f);"""
new = """                    c.roundRect(fx, fy, fw, fh, 12.0f * s,
                                SDL_Color{ 24, 31, 45, 255 }, SDL_Color{ 16, 21, 32, 255 }, 0.9f);"""
assert s.count(old) == 1, "field"
s = s.replace(old, new)

# 3) 面板居中（右侧会和右上撤销按钮、右下齿轮打架）
old = """            panel.x = std::max(16.0f, pxW - panel.w - 40.0f * s);"""
new = """            panel.x = std::max(16.0f, (pxW - panel.w) * 0.5f);   // 居中：不压右上撤销、不压右下齿轮"""
assert s.count(old) == 1, "panel x"
s = s.replace(old, new)

# 4) 「已同步」文字归位到胶囊里（原来落在保存按钮上）
old = """            Blit(surface, fSmall, statusText, 470.0f * s, 762.0f * s, 0, SDL_Color{ 232, 246, 232, 255 });"""
new = """            Blit(surface, fSmall, statusText, 410.0f * s, 622.0f * s, 0, SDL_Color{ 232, 246, 232, 255 });"""
assert s.count(old) == 1, "chip text"
s = s.replace(old, new)

# 5) 保存游戏文字居中（按钮里没画软盘图标，别留那道偏移）
old = """                Blit(surface, fBig, btnText[2], 280.0f * s - (float)wSave * 0.5f + 26.0f * s, 802.0f * s, 0,
                     SDL_Color{ 250, 252, 255, 255 });"""
new = """                Blit(surface, fBig, btnText[2], 280.0f * s - (float)wSave * 0.5f, 802.0f * s, 0,
                     SDL_Color{ 250, 252, 255, 255 });"""
assert s.count(old) == 1, "save text"
s = s.replace(old, new)

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("ok")
