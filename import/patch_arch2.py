# -*- coding: utf-8 -*-
import io

w = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(w, encoding="utf-8").read()

start = "    // ---------------- 存档落盘：save/savegame.ini ----------------"
end = "    // ---------------- 设置落盘：save/keybind.ini ----------------"
i0 = s.index(start); i1 = s.index(end)

newblock = r'''    // ---------------- 多存档位：Save World/World archive N ----------------
    // 每保存一次就新建一个目录，里面两样东西：
    //   savegame.ini  —— 名字 / 相机位置朝向 / 本局时长 / 时间戳 / 区块数
    //   world.world   —— 当时的区块快照（WRLD v1，和 save/N.world 同一套格式）
    struct SaveSlotInfo
    {
        bool        exists = false;
        int         index = 0;
        std::string dir;
        std::string name = "未命名存档";
        float       x = 0.0f, y = 0.0f, z = 0.0f;
        float       yaw = 0.0f, pitch = 0.0f;
        double      playTime = 0.0;
        std::string savedAt;
        size_t      chunks = 0;
        size_t      blocks = 0;
    };

    inline constexpr const char* kSaveWorldRoot = "Save World";
    inline constexpr const char* kArchivePrefix = "World archive ";

    static std::string ArchiveDir(int index)
    {
        return std::string(kSaveWorldRoot) + "/" + kArchivePrefix + std::to_string(index);
    }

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

    // Save World 下已存在的最大编号（没有就 0）
    static int MaxArchiveIndex()
    {
        std::error_code ec;
        if (!std::filesystem::exists(kSaveWorldRoot, ec)) return 0;

        int maxIdx = 0;
        for (const std::filesystem::directory_entry& e : std::filesystem::directory_iterator(kSaveWorldRoot, ec))
        {
            if (!e.is_directory(ec)) continue;
            const std::string nm = e.path().filename().string();
            const size_t pre = std::string(kArchivePrefix).size();
            if (nm.size() <= pre || nm.compare(0, pre, kArchivePrefix) != 0) continue;
            const int idx = std::atoi(nm.c_str() + pre);
            if (idx > maxIdx) maxIdx = idx;
        }
        return maxIdx;
    }

    static SaveSlotInfo ReadArchive(int index)
    {
        SaveSlotInfo info;
        if (index <= 0) return info;

        info.dir = ArchiveDir(index);
        std::ifstream f(info.dir + "/savegame.ini");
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
            if (key == "name")        info.name = val;
            else if (key == "x")      info.x = (float)std::atof(val.c_str());
            else if (key == "y")      info.y = (float)std::atof(val.c_str());
            else if (key == "z")      info.z = (float)std::atof(val.c_str());
            else if (key == "yaw")    info.yaw = (float)std::atof(val.c_str());
            else if (key == "pitch")  info.pitch = (float)std::atof(val.c_str());
            else if (key == "time")   info.playTime = std::atof(val.c_str());
            else if (key == "saved")  info.savedAt = val;
            else if (key == "chunks") info.chunks = (size_t)std::atoi(val.c_str());
            else if (key == "blocks") info.blocks = (size_t)std::atoi(val.c_str());
        }
        info.index = index;
        info.exists = true;
        return info;
    }

    static SaveSlotInfo LatestArchive()
    {
        const int n = MaxArchiveIndex();
        return (n > 0) ? ReadArchive(n) : SaveSlotInfo{};
    }

    // 新开一个存档位：World archive (Max+1)，写 savegame.ini + world.world
    static bool WriteArchive(EnGine::WorldStream& world, const std::string& name, double playTime, int& outIndex)
    {
        std::error_code ec;
        std::filesystem::create_directories(kSaveWorldRoot, ec);

        outIndex = MaxArchiveIndex() + 1;
        const std::string dir = ArchiveDir(outIndex);
        std::filesystem::create_directories(dir, ec);
        if (ec)
        {
            SDL_Log("[save] 建目录失败 %s（%s）", dir.c_str(), ec.message().c_str());
            return false;
        }

        size_t nb = 0;
        for (const EnGine::WorldChunk& c : world.loaded) nb += c.blocks.size();

        std::ofstream f(dir + "/savegame.ini", std::ios::trunc);
        if (!f.is_open())
        {
            SDL_Log("[save] 写不进 %s/savegame.ini", dir.c_str());
            return false;
        }
        f << "# Evil Luce 存档 " << outIndex << "（游戏内面板写入，可直接改）\n";
        f << "slot=" << outIndex << "\n";
        f << "name=" << (name.empty() ? "未命名存档" : name) << "\n";
        f << "x=" << EnGine::g_camPos.x << "\n";
        f << "y=" << EnGine::g_camPos.y << "\n";
        f << "z=" << EnGine::g_camPos.z << "\n";
        f << "yaw=" << EnGine::g_yaw << "\n";
        f << "pitch=" << EnGine::g_pitch << "\n";
        f << "time=" << playTime << "\n";
        f << "saved=" << NowStamp() << "\n";
        f << "chunks=" << world.loaded.size() << "\n";
        f << "blocks=" << nb << "\n";
        f.close();

        // 世界数据：当前已加载区块的二进制快照
        if (!world.WriteFileAbs(dir + "/world.world", world.loaded))
            SDL_Log("[save] 世界快照写失败 %s/world.world", dir.c_str());

        return true;
    }

    // 面板四行填真实值：世界坐标 / 本局时长 / 最新存档（编号 + 时间）/ 状态胶囊
    static void RefreshInputBox(SDL5::InputBox& box, double playTime)
    {
        const SaveSlotInfo sv = LatestArchive();
        char buf[96];
        std::snprintf(buf, sizeof(buf), "X %d   Z %d",
                      (int)EnGine::g_camPos.x, (int)EnGine::g_camPos.z);
        box.rowValues[0] = buf;
        box.rowValues[1] = PlayTimeText(playTime);
        if (sv.exists)
        {
            // "YYYY-MM-DD HH:MM" 只留 MM-DD HH:MM，面板一行放得下
            const std::string stamp = (sv.savedAt.size() >= 16) ? sv.savedAt.substr(5) : sv.savedAt;
            box.rowValues[2] = "存档 " + std::to_string(sv.index) + " · " + stamp;
            box.statusText = "已同步";
            if (box.text.empty()) box.text = sv.name;   // 打开时先把上次的名字填回来
        }
        else
        {
            box.rowValues[2] = "还没有存档";
            box.statusText = "未保存";
        }
    }

'''
s = s[:i0] + newblock + s[i1:]

# ---------- 按钮：改为多存档位 ----------
old_btn_start = '''                    else if (M_inputBox.HitTest(M_inputBox.btnLoad, mx2, my2))
                    {
                        const SaveSlotInfo sv = ReadSaveSlot();'''
i2 = s.index(old_btn_start)
i3 = s.index('''                    else if (!M_inputBox.HitTest(M_inputBox.panel, mx2, my2))''', i2)

newbtn = '''                    else if (M_inputBox.HitTest(M_inputBox.btnLoad, mx2, my2))
                    {
                        const SaveSlotInfo sv = LatestArchive();
                        if (!sv.exists)
                        {
                            SDL_Log("[save] 读取失败：Save World 里还没有存档");
                            M_inputBox.rowValues[2] = "还没有存档";
                        }
                        else
                        {
                            EnGine::g_camPos = { sv.x, sv.y, sv.z };
                            EnGine::g_yaw = sv.yaw;
                            EnGine::g_pitch = sv.pitch;
                            M_playTime = sv.playTime;
                            M_inputBox.text = sv.name;

                            const std::vector<EnGine::WorldChunk> chunks =
                                world.ReadFileAbs(sv.dir + "/world.world");
                            if (!chunks.empty())
                            {
                                world.RestoreAll(chunks, sv.x, sv.z);   // 区块整批装回内存
                                UploadWorldMesh();                      // 重拼网格重传 GPU
                            }
                            RefreshInputBox(M_inputBox, M_playTime);
                            M_inputRefreshTick = SDL_GetTicks();
                            SDL_Log("[save] 已读取 %s「%s」→ (%.1f, %.1f, %.1f)，区块 %zu 个",
                                    sv.dir.c_str(), sv.name.c_str(), sv.x, sv.y, sv.z, chunks.size());
                        }
                    }
                    else if (M_inputBox.HitTest(M_inputBox.btnDelete, mx2, my2))
                    {
                        const SaveSlotInfo sv = LatestArchive();
                        std::error_code ec;
                        if (sv.exists)
                        {
                            std::filesystem::remove_all(sv.dir, ec);
                            SDL_Log("[save] 已删除 %s", sv.dir.c_str());
                        }
                        else
                        {
                            SDL_Log("[save] 删除存档：Save World 里本来就没有存档");
                        }
                        RefreshInputBox(M_inputBox, M_playTime);
                        M_inputRefreshTick = SDL_GetTicks();
                    }
                    else if (M_inputBox.HitTest(M_inputBox.btnSave, mx2, my2))
                    {
                        const std::string nm = M_inputBox.text.empty()
                                                   ? std::string("未命名存档") : M_inputBox.text;
                        int idx = 0;
                        if (WriteArchive(world, nm, M_playTime, idx))
                        {
                            M_inputBox.text = nm;
                            RefreshInputBox(M_inputBox, M_playTime);
                            M_inputRefreshTick = SDL_GetTicks();
                            SDL_Log("[save] 新建 Save World/World archive %d「%s」：X %d Z %d，时长 %s，区块 %zu 个",
                                    idx, nm.c_str(), (int)EnGine::g_camPos.x,
                                    (int)EnGine::g_camPos.z, PlayTimeText(M_playTime).c_str(),
                                    world.loaded.size());
                        }
                    }
'''
s = s[:i2] + newbtn + s[i3:]

io.open(w, "w", encoding="utf-8", newline="\n").write(s)
print("window archives ok")
