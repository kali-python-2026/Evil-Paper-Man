# -*- coding: utf-8 -*-
import pathlib

HPP = pathlib.Path(r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Header\Window.hpp')
CPP = pathlib.Path(r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp')
COMMON = pathlib.Path(r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h')

hpp = HPP.read_bytes().decode('utf-8')
cpp = CPP.read_bytes().decode('utf-8')
common = COMMON.read_bytes().decode('utf-8')


def rep(s, old, new, cnt=1):
    assert s.count(old) == cnt, (s.count(old), old[:70])
    return s.replace(old, new)


# =====================================================================
# A) Common.h : 可改键表 + HandleKeyEvent 按表判定
# =====================================================================
common = rep(common,
"""    // 键盘事件：+ / = 提高曝光，- 降低曝光；WASD 记录按住/松开状态
""",
"""    // ===== 可改键：设置页（Window.cpp）会改写这几项，HandleKeyEvent 立刻按新键判定 =====
    // 用 scancode（物理键位）而不是 keycode，输入法 / 键盘布局换了也还是同一个位置
    inline SDL_Scancode g_bindForward = SDL_SCANCODE_W;   // 前进 → g_keyW
    inline SDL_Scancode g_bindBack    = SDL_SCANCODE_S;   // 后退 → g_keyS
    inline SDL_Scancode g_bindLeft    = SDL_SCANCODE_A;   // 左移 → g_keyA
    inline SDL_Scancode g_bindRight   = SDL_SCANCODE_D;   // 右移 → g_keyD

    // 键盘事件：+ / = 提高曝光，- 降低曝光；WASD 记录按住/松开状态
""")

common = rep(common,
"""            switch (e.key.scancode)
            {
            case SDL_SCANCODE_W: g_keyW = isDown; break;
            case SDL_SCANCODE_A: g_keyA = isDown; break;
            case SDL_SCANCODE_S: g_keyS = isDown; break;
            case SDL_SCANCODE_D: g_keyD = isDown; break;
            case SDL_SCANCODE_Q: g_keyQ = isDown; break;
            case SDL_SCANCODE_E: g_keyE = isDown; break;
            default: break;
            }
""",
"""            // 移动四键走"可改键"表（设置页改完 g_bind*，下一次按键就用新键）
            if      (e.key.scancode == g_bindForward) g_keyW = isDown;
            else if (e.key.scancode == g_bindBack)    g_keyS = isDown;
            else if (e.key.scancode == g_bindLeft)    g_keyA = isDown;
            else if (e.key.scancode == g_bindRight)   g_keyD = isDown;
            else switch (e.key.scancode)
            {
            case SDL_SCANCODE_Q: g_keyQ = isDown; break;
            case SDL_SCANCODE_E: g_keyE = isDown; break;
            default: break;
            }
""")

# =====================================================================
# B) Window.hpp : 绑定的 scancode 表
# =====================================================================
hpp = rep(hpp,
"""		std::string M_keyBindings[5] = { "W", "S", "A", "D", "Esc" };
""",
"""		std::string M_keyBindings[5] = { "W", "S", "A", "D", "Esc" };
		SDL_Scancode M_bindScancode[5] = { SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A,
		                                  SDL_SCANCODE_D, SDL_SCANCODE_ESCAPE };
""")

# =====================================================================
# C) Window.cpp : 需要的头
# =====================================================================
cpp = rep(cpp,
"""#include "../MAIN Header/Window.hpp"
""",
"""#include "../MAIN Header/Window.hpp"
#include <fstream>
#include <cstdlib>
""")

# =====================================================================
# D) Window.cpp : 保存 / 读取 / 应用到引擎
# =====================================================================
cpp = rep(cpp,
"""    static int SettingsValueRowAt(int W, int H, int page, int lang, const std::string* binds,
""",
"""    // ---------------- 设置落盘：save/keybind.ini ----------------
    // 纯文本 8 行，放在运行目录（x64\\Release）的 save 文件夹里；文件不在就按默认值跑
    static void ApplyBindings(SDL5::Window_debug& win)
    {
        // 前 4 项直接接到引擎的移动键上，改完下一次按键就生效
        EnGine::g_bindForward = win.M_bindScancode[0];
        EnGine::g_bindBack    = win.M_bindScancode[1];
        EnGine::g_bindLeft    = win.M_bindScancode[2];
        EnGine::g_bindRight   = win.M_bindScancode[3];

        // 显示名跟着扫描码走（物理键位，不受输入法影响）
        for (int i = 0; i < 5; ++i)
        {
            const SDL_Keycode kc = SDL_GetKeyFromScancode(win.M_bindScancode[i], SDL_KMOD_NONE, false);
            win.M_keyBindings[i] = SDL_GetKeyName(kc);
        }
    }

    static void SaveSettings(const SDL5::Window_debug& win)
    {
        std::ofstream f("save/keybind.ini", std::ios::trunc);
        if (!f.is_open())
        {
            SDL_Log("[settings] 写不进 save/keybind.ini（save 目录存在吗？）");
            return;
        }

        f << "# Evil Luce 设置（设置页自动写入，可直接改）\\n";
        f << "language=" << win.M_language << "\\n";
        f << "volume=" << win.M_volumeSlider.Value() << "\\n";
        for (int i = 0; i < 5; ++i)
            f << "slot" << i << "=" << (int)win.M_bindScancode[i] << "\\n";

        SDL_Log("[settings] 已保存 save/keybind.ini（lang=%d, volume=%.2f, 前进=%s）",
                win.M_language, win.M_volumeSlider.Value(), win.M_keyBindings[0].c_str());
    }

    static void LoadSettings(SDL5::Window_debug& win)
    {
        std::ifstream f("save/keybind.ini");
        if (!f.is_open())
        {
            SDL_Log("[settings] 没有 save/keybind.ini，使用默认设置");
            return;
        }

        std::string line;
        while (std::getline(f, line))
        {
            if (line.empty() || line[0] == '#') continue;
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;

            const std::string key = line.substr(0, eq);
            const std::string val = line.substr(eq + 1);

            if (key == "language")
            {
                win.M_language = (std::strtol(val.c_str(), nullptr, 10) != 0) ? 1 : 0;
            }
            else if (key == "volume")
            {
                win.M_volumeSlider.SetValue((float)std::atof(val.c_str()), false);
            }
            else if (key.rfind("slot", 0) == 0)
            {
                const int idx = (int)std::strtol(key.c_str() + 4, nullptr, 10);
                if (idx >= 0 && idx < 5)
                    win.M_bindScancode[idx] = (SDL_Scancode)std::strtol(val.c_str(), nullptr, 10);
            }
        }
        SDL_Log("[settings] 已读入 save/keybind.ini（lang=%d, volume=%.2f）",
                win.M_language, win.M_volumeSlider.Value());
    }

    static int SettingsValueRowAt(int W, int H, int page, int lang, const std::string* binds,
""")

# 语言切换后立刻落盘
cpp = rep(cpp,
"""            case 2:
                win.M_language = win.M_language ? 0 : 1;
                win.M_settingsRev++;
                SDL_Log("[settings] 语言 → %s", win.M_language ? "English" : "Chinese");
                break;""",
"""            case 2:
                win.M_language = win.M_language ? 0 : 1;
                win.M_settingsRev++;
                SDL_Log("[settings] 语言 → %s", win.M_language ? "English" : "Chinese");
                SaveSettings(win);
                break;""")

# =====================================================================
# E) 按键捕获改存 scancode，并写引擎 + 落盘
# =====================================================================
cpp = rep(cpp,
"""                    else
                    {
                        M_keyBindings[M_bindEditing] = SDL_GetKeyName(event.key.key);
                        SDL_Log("[settings] 绑定 %s = %s", kKeysLeft[0][M_bindEditing],
                                M_keyBindings[M_bindEditing].c_str());
                        M_bindEditing = -1;
                        M_settingsRev++;
                    }""",
"""                    else
                    {
                        // 记 scancode（物理键位），同步给引擎 + 落盘
                        M_bindScancode[M_bindEditing] = event.key.scancode;
                        ApplyBindings(*this);
                        SaveSettings(*this);
                        SDL_Log("[settings] 绑定 %s = %s", kKeysLeft[0][M_bindEditing],
                                M_keyBindings[M_bindEditing].c_str());
                        M_bindEditing = -1;
                        M_settingsRev++;
                    }""")

# 拖完滑块（鼠标松开）保存音量
cpp = rep(cpp,
"""                SettingsConsumesMouse(event, menuPxW, menuPxH, M_settingsPage, M_volumeSlider,
                                      event.button.x * menuScaleX, event.button.y * menuScaleY);
            }
        }
""",
"""                SettingsConsumesMouse(event, menuPxW, menuPxH, M_settingsPage, M_volumeSlider,
                                      event.button.x * menuScaleX, event.button.y * menuScaleY);
                SaveSettings(*this);   // 拖完滑块把音量写进 save/keybind.ini
            }
        }
""")

# =====================================================================
# F) init：先读盘，再按读回来的音量起音乐
# =====================================================================
cpp = rep(cpp,
"""    // ---------- 背景音乐 + 音量滑块 ----------
    // 进主菜单就开始循环播（30MB 的 wav，流式解码，不占内存高峰）
    M_music.Play("D:/Evil Luce/OutPut/resources/Music/MAIN.wav", -1, 0.6f);
""",
"""    // ---------- 设置（语言 / 音量 / 键位）：先读盘，再起音乐 ----------
    M_volumeSlider.SetValue(0.6f, false);   // 默认音量，文件里有 volume= 就覆盖它
    LoadSettings(*this);
    ApplyBindings(*this);

    // ---------- 背景音乐 + 音量滑块 ----------
    // 进主菜单就开始循环播（30MB 的 wav，流式解码，不占内存高峰），gain 用读回来的音量
    M_music.Play("D:/Evil Luce/OutPut/resources/Music/MAIN.wav", -1, M_volumeSlider.Value());
""")

cpp = rep(cpp,
"""    M_volumeSlider.SetValue(0.6f, false);
    M_volumeSlider.onValueChanged""",
"""    M_volumeSlider.onValueChanged""")

# =====================================================================
# G) 游戏内：撤销键（默认 Esc，可改）也回主菜单
# =====================================================================
cpp = rep(cpp,
"""            // 游戏内撤销按钮：点一下 → 回主菜单（鼠标坐标是窗口坐标，要乘缩放换算成画面像素）
""",
"""            // 撤销键（设置页可改，默认 Esc）：按一下也回主菜单
            if (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == M_bindScancode[4])
            {
                SDL_Log("[button] 撤销键 → 返回主菜单");
                Back_to_main_menu = true;
            }

            // 游戏内撤销按钮：点一下 → 回主菜单（鼠标坐标是窗口坐标，要乘缩放换算成画面像素）
""")

HPP.write_bytes(hpp.encode('utf-8'))
CPP.write_bytes(cpp.encode('utf-8'))
COMMON.write_bytes(common.encode('utf-8'))
print('patch2 ok')
