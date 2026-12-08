# -*- coding: utf-8 -*-
import io

w = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(w, encoding="utf-8").read()

def rep(old, new, tag):
    global s
    assert s.count(old) == 1, tag + " count=" + str(s.count(old))
    s = s.replace(old, new)

# 1) include
rep("#include <fstream>\n#include <cstdlib>\n",
    "#include <fstream>\n#include <cstdlib>\n#include <ctime>\n#include <filesystem>\n", "include")

# 2) 存档读写的函数（放在设置落盘前面，共用同一个 save 目录的习惯）
anchor = "    // ---------------- 设置落盘：save/keybind.ini ----------------"
savefunc = r'''    // ---------------- 存档落盘：save/savegame.ini ----------------
    // 只有一个手动存档位；纯文本 key=value，和 keybind.ini 同目录（x64\Release\save）
    struct SaveSlotInfo
    {
        bool        exists = false;
        std::string name = "未命名存档";
        float       x = 0.0f, y = 0.0f, z = 0.0f;
        float       yaw = 0.0f, pitch = 0.0f;
        double      playTime = 0.0;
        std::string savedAt;
    };

    static std::string PlayTimeText(double sec)
    {
        if (sec < 0.0 || sec > 359999.0) sec = 0.0;   // 99:59:59 封顶，别写出怪数
        const int total = (int)sec;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", total / 3600, (total / 60) % 60, total % 60);
        return std::string(buf);
    }

    static std::string NowStamp()
    {
        const std::time_t now = std::time(nullptr);
        std::tm tmv{};
        if (const std::tm* lt = std::localtime(&now)) tmv = *lt;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
                      tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min);
        return std::string(buf);
    }

    static SaveSlotInfo ReadSaveSlot()
    {
        SaveSlotInfo info;
        std::ifstream f("save/savegame.ini");
        if (!f.is_open()) return info;

        std::string line;
        while (std::getline(f, line))
        {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            const std::string key = line.substr(0, eq);
            const std::string val = line.substr(eq + 1);
            if (key == "name")       info.name = val;
            else if (key == "x")     info.x = (float)std::atof(val.c_str());
            else if (key == "y")     info.y = (float)std::atof(val.c_str());
            else if (key == "z")     info.z = (float)std::atof(val.c_str());
            else if (key == "yaw")   info.yaw = (float)std::atof(val.c_str());
            else if (key == "pitch") info.pitch = (float)std::atof(val.c_str());
            else if (key == "time")  info.playTime = std::atof(val.c_str());
            else if (key == "saved") info.savedAt = val;
        }
        info.exists = true;
        return info;
    }

    static bool WriteSaveSlot(const std::string& name, double playTime)
    {
        std::error_code ec;
        std::filesystem::create_directories("save", ec);   // 目录没了就补一个

        std::ofstream f("save/savegame.ini", std::ios::trunc);
        if (!f.is_open())
        {
            SDL_Log("[save] 写不进 save/savegame.ini（%s）", ec.message().c_str());
            return false;
        }

        f << "# Evil Luce 存档（游戏内面板写入，可直接改）\n";
        f << "name=" << name << "\n";
        f << "x=" << EnGine::g_camPos.x << "\n";
        f << "y=" << EnGine::g_camPos.y << "\n";
        f << "z=" << EnGine::g_camPos.z << "\n";
        f << "yaw=" << EnGine::g_yaw << "\n";
        f << "pitch=" << EnGine::g_pitch << "\n";
        f << "time=" << playTime << "\n";
        f << "saved=" << NowStamp() << "\n";
        return true;
    }

    // 把存档文件的真实内容铺到面板四行：世界坐标 / 本局时长 / 存档时间 / 状态胶囊
    static void RefreshInputBox(SDL5::InputBox& box, double playTime)
    {
        const SaveSlotInfo sv = ReadSaveSlot();
        char buf[96];
        std::snprintf(buf, sizeof(buf), "X %d   Z %d",
                      (int)std::floor(EnGine::g_camPos.x), (int)std::floor(EnGine::g_camPos.z));
        box.rowValues[0] = buf;
        box.rowValues[1] = PlayTimeText(playTime);
        box.rowValues[2] = sv.exists ? sv.savedAt : std::string("还没有存档");
        box.statusText = sv.exists ? "已同步" : "未保存";
        if (sv.exists && box.text.empty()) box.text = sv.name;   // 打开时先把上次的名字填回来
    }

'''
rep(anchor, savefunc + anchor, "savefunc")

# 3) 三个按钮接真逻辑
old_btn = '''                    else if (M_inputBox.HitTest(M_inputBox.btnLoad, mx2, my2))
                        SDL_Log("[inputbox] 读取存档（功能待接入）");
                    else if (M_inputBox.HitTest(M_inputBox.btnDelete, mx2, my2))
                        SDL_Log("[inputbox] 删除存档（功能待接入）");
                    else if (M_inputBox.HitTest(M_inputBox.btnSave, mx2, my2))
                        SDL_Log("[inputbox] 保存游戏（功能待接入）：%s", M_inputBox.text.c_str());
'''
new_btn = '''                    else if (M_inputBox.HitTest(M_inputBox.btnLoad, mx2, my2))
                    {
                        const SaveSlotInfo sv = ReadSaveSlot();
                        if (!sv.exists)
                        {
                            SDL_Log("[save] 读取失败：save/savegame.ini 不存在");
                            M_inputBox.rowValues[2] = "还没有存档";
                        }
                        else
                        {
                            EnGine::g_camPos = { sv.x, sv.y, sv.z };
                            EnGine::g_yaw = sv.yaw;
                            EnGine::g_pitch = sv.pitch;
                            M_playTime = sv.playTime;
                            M_inputBox.text = sv.name;
                            RefreshInputBox(M_inputBox, M_playTime);
                            M_inputRefreshTick = SDL_GetTicks();
                            SDL_Log("[save] 已读取存档「%s」→ (%.1f, %.1f, %.1f) yaw=%.2f pitch=%.2f",
                                    sv.name.c_str(), sv.x, sv.y, sv.z, sv.yaw, sv.pitch);
                        }
                    }
                    else if (M_inputBox.HitTest(M_inputBox.btnDelete, mx2, my2))
                    {
                        std::error_code ec;
                        const bool had = std::filesystem::exists("save/savegame.ini", ec);
                        std::filesystem::remove("save/savegame.ini", ec);
                        RefreshInputBox(M_inputBox, M_playTime);
                        M_inputRefreshTick = SDL_GetTicks();
                        SDL_Log("[save] 删除存档：%s", had ? "已删除 save/savegame.ini" : "本来就没有存档");
                    }
                    else if (M_inputBox.HitTest(M_inputBox.btnSave, mx2, my2))
                    {
                        const std::string nm = M_inputBox.text.empty()
                                                   ? std::string("未命名存档") : M_inputBox.text;
                        if (WriteSaveSlot(nm, M_playTime))
                        {
                            M_inputBox.text = nm;
                            RefreshInputBox(M_inputBox, M_playTime);
                            M_inputRefreshTick = SDL_GetTicks();
                            SDL_Log("[save] 已保存 save/savegame.ini「%s」：X %d Z %d，时长 %s",
                                    nm.c_str(), (int)std::floor(EnGine::g_camPos.x),
                                    (int)std::floor(EnGine::g_camPos.z), PlayTimeText(M_playTime).c_str());
                        }
                    }
'''
rep(old_btn, new_btn, "buttons")

# 4) 齿轮打开面板时先铺一次真实信息
old_open = '''                        M_inputBox.Open();
                        M_inputBox.Layout((float)pw, (float)ph);   // 先把矩形算出来，第一帧就能点
                        SDL_StartTextInput(M_Window_Pointer);      // 开键盘输入（中文走 IME 上屏事件）
'''
new_open = '''                        M_inputBox.Open();
                        RefreshInputBox(M_inputBox, M_playTime);   // 四行填真实值（没存档就显示"还没有存档"）
                        M_inputRefreshTick = SDL_GetTicks();
                        M_inputBox.Layout((float)pw, (float)ph);   // 先把矩形算出来，第一帧就能点
                        SDL_StartTextInput(M_Window_Pointer);      // 开键盘输入（中文走 IME 上屏事件）
'''
rep(old_open, new_open, "open")

# 5) 进游戏一次：时长归零
rep("main_game:\n\n    while (M_running)\n",
    "main_game:\n\n    M_playTime = 0.0;      // 每次进游戏重新计本局时长\n\n    while (M_running)\n", "gamestart")

# 6) 每帧累计时长
rep("""        lastCounter = nowCounter;
        EnGine::UpdateModelMove(dt);
""",
    """        lastCounter = nowCounter;
        M_playTime += dt;           // 存档"游戏时间"就是这局的累计秒数
        EnGine::UpdateModelMove(dt);
""", "dt")

# 7) 面板每秒刷新一次信息（位置走动 / 时长跳秒 / 存档状态都会跟着变）
rep("""            M_inputBox.Layout((float)pw, (float)ph);

            SDL_Surface* box = M_inputBox.Build();
""",
    """            M_inputBox.Layout((float)pw, (float)ph);

            if (SDL_GetTicks() - M_inputRefreshTick >= 1000)
            {
                M_inputRefreshTick = SDL_GetTicks();
                RefreshInputBox(M_inputBox, M_playTime);
            }

            SDL_Surface* box = M_inputBox.Build();
""", "refresh")

io.open(w, "w", encoding="utf-8", newline="\n").write(s)
print("window.cpp wired")
