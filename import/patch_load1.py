import io, sys, re

P = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
S = io.open(P, encoding="utf-8").read()

def rep(old, new, cnt=1):
    global S
    n = S.count(old)
    assert n == cnt, "命中 %d 次（期望 %d）:\n%s" % (n, cnt, old[:200])
    S = S.replace(old, new)

# ---------- A. RefreshInputBox 支持指定档号 ----------
rep(
"""    static void RefreshInputBox(SDL5::InputBox& box, double playTime, bool fillName = false)
    {
        const SaveSlotInfo sv = LatestArchive();""",
"""    static void RefreshInputBox(SDL5::InputBox& box, double playTime, bool fillName = false, int index = 0)
    {
        const SaveSlotInfo sv = (index > 0) ? ReadArchive(index) : LatestArchive();""")

# ---------- B. 编号解析 ----------
rep(
"""    static std::string PlayTimeText(double sec)""",
"""    // 面板里敲的编号 → 目录序号：支持 "0000-0000-0004"、"0004"、"4"，认最后一段数字
    static int ParseArchiveIndex(const std::string& s)
    {
        const size_t dash = s.find_last_of('-');
        const char* p = (dash == std::string::npos) ? s.c_str() : s.c_str() + dash + 1;
        while (*p == '0') ++p;
        return *p ? std::atoi(p) : 0;
    }

    static std::string PlayTimeText(double sec)""")

# ---------- C. 加载存档的公共动作 ----------
rep(
"""    M_playTime = 0.0;      // 每次进游戏重新计本局时长""",
"""    M_playTime = 0.0;      // 每次进游戏重新计本局时长

    // 按编号加载一档存档：恢复相机 / 区块 / 时长，读完退回存档信息面板
    auto doLoadArchive = [&](int idx) -> bool
    {
        const SaveSlotInfo sv = ReadArchive(idx);
        if (!sv.exists)
        {
            M_loadBox.notice = "没有找到这个存档";
            M_loadBox.noticeBad = true;
            SDL_Log("[load] 编号 %d 没有对应目录（%s）", idx, ArchiveDir(idx).c_str());
            return false;
        }

        EnGine::g_camPos = { sv.x, sv.y, sv.z };
        EnGine::g_yaw = sv.yaw;
        EnGine::g_pitch = sv.pitch;
        M_playTime = sv.playTime;
        M_currentArchiveIndex = idx;
        M_inputBox.text = sv.name;

        const std::vector<EnGine::WorldChunk> chunks = world.ReadFileAbs(sv.dir + "/world.world");
        if (!chunks.empty())
        {
            world.RestoreAll(chunks, sv.x, sv.z);   // 区块整批装回内存
            UploadWorldMesh();                      // 重拼网格重传 GPU
        }

        SDL_Log("[load] 已加载 %s「%s」→ (%.1f, %.1f, %.1f)，区块 %zu 个",
                sv.dir.c_str(), sv.name.c_str(), sv.x, sv.y, sv.z, chunks.size());

        M_loadBox.Close();          // 读到了就回存档信息面板
        M_inputBox.Open();
        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
        M_inputRefreshTick = SDL_GetTicks();
        SDL_StartTextInput(M_Window_Pointer);
        return true;
    };""")

# ---------- D. 加载面板吃掉自己的键鼠 ----------
rep(
"""            // ---------- 存档面板（点右下角齿轮打开）：它开着就先吃键鼠，不让引擎接着用 ----------
            if (M_inputBox.visible)""",
"""            // ---------- 加载存档面板（点「读取存档」切过来）：一样先吃键鼠，不落到场景里 ----------
            if (M_loadBox.visible)
            {
                bool consumed = false;

                if (event.type == SDL_EVENT_TEXT_INPUT)
                {
                    M_loadBox.Append(event.text.text);
                    M_loadBox.notice.clear();
                    consumed = true;
                }
                else if (event.type == SDL_EVENT_KEY_DOWN)
                {
                    if (event.key.key == SDLK_BACKSPACE)
                    {
                        M_loadBox.Backspace();
                        M_loadBox.notice.clear();
                        consumed = true;
                    }
                    else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER)
                    {
                        const int idx = ParseArchiveIndex(M_loadBox.text);
                        if (idx <= 0)
                        {
                            M_loadBox.notice = "编号不对，格式 0000-0000-0001";
                            M_loadBox.noticeBad = true;
                        }
                        else
                        {
                            doLoadArchive(idx);
                        }
                        consumed = true;
                    }
                    else if (event.key.scancode == M_bindScancode[4])
                    {
                        SDL_Log("[loadbox] 撤销键 → 存档信息面板");
                        M_loadBox.Close();
                        M_inputBox.Open();
                        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
                        M_inputRefreshTick = SDL_GetTicks();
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

                    M_loadBox.Layout((float)pw2, (float)ph2);   // 窗口尺寸可能刚变过，先重算矩形

                    if (M_loadBox.HitTest(M_loadBox.btnConfirm, mx2, my2))
                    {
                        const int idx = ParseArchiveIndex(M_loadBox.text);
                        if (idx <= 0)
                        {
                            M_loadBox.notice = "编号不对，格式 0000-0000-0001";
                            M_loadBox.noticeBad = true;
                        }
                        else
                        {
                            doLoadArchive(idx);
                        }
                    }
                    else if (M_loadBox.HitTest(M_loadBox.btnBack, mx2, my2))
                    {
                        SDL_Log("[loadbox] 返回 → 存档信息面板");
                        M_loadBox.Close();
                        M_inputBox.Open();
                        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
                        M_inputRefreshTick = SDL_GetTicks();
                    }
                    else if (M_loadBox.HitTest(M_loadBox.field, mx2, my2))
                    {
                        M_loadBox.blinkT0 = SDL_GetTicks();
                    }
                    else if (!M_loadBox.HitTest(M_loadBox.panel, mx2, my2))
                    {
                        SDL_Log("[loadbox] 点面板外 → 收起");
                        M_loadBox.Close();
                        M_inputBox.Close();
                        SDL_StopTextInput(M_Window_Pointer);
                    }

                    consumed = true;
                }
                else if (event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_WHEEL)
                {
                    consumed = true;
                }

                if (consumed) continue;
            }

            // ---------- 存档面板（点右下角齿轮打开）：它开着就先吃键鼠，不让引擎接着用 ----------
            if (M_inputBox.visible)""")

# ---------- E. 「读取存档」改成切到加载面板 ----------
old_load = S[S.index("                    else if (M_inputBox.HitTest(M_inputBox.btnLoad, mx2, my2))"):
             S.index("                    else if (M_inputBox.HitTest(M_inputBox.btnDelete, mx2, my2))")]
new_load = """                    else if (M_inputBox.HitTest(M_inputBox.btnLoad, mx2, my2))
                    {
                        SDL_Log("[button] 读取存档 → 加载存档面板（输入编号）");
                        M_loadBox.Open();
                        M_loadBox.Layout((float)pw2, (float)ph2);
                        M_inputBox.Close();
                        SDL_StartTextInput(M_Window_Pointer);   // 键盘输入不能断，不然敲不进编号
                    }
"""
rep(old_load, new_load)

# ---------- F. 删除 / 保存后按当前档号刷新 ----------
rep(
"""                        RefreshInputBox(M_inputBox, M_playTime);
                        M_inputRefreshTick = SDL_GetTicks();
                    }
                    else if (M_inputBox.HitTest(M_inputBox.btnSave, mx2, my2))""",
"""                        M_currentArchiveIndex = MaxArchiveIndex();
                        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
                        M_inputRefreshTick = SDL_GetTicks();
                    }
                    else if (M_inputBox.HitTest(M_inputBox.btnSave, mx2, my2))""")

rep(
"""                        if (WriteArchive(world, nm, M_playTime, idx))
                        {
                            M_inputBox.text = nm;
                            RefreshInputBox(M_inputBox, M_playTime);""",
"""                        if (WriteArchive(world, nm, M_playTime, idx))
                        {
                            M_currentArchiveIndex = idx;
                            M_inputBox.text = nm;
                            RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);""")

# ---------- G. 齿轮：开关两块面板 ----------
rep(
"""                    if (M_inputBox.visible)
                    {
                        SDL_Log("[button] 齿轮 → 收起存档面板");
                        M_inputBox.Close();
                        SDL_StopTextInput(M_Window_Pointer);
                    }
                    else
                    {
                        SDL_Log("[button] 齿轮 → 打开存档面板（输入框）");
                        M_inputBox.Open();
                        RefreshInputBox(M_inputBox, M_playTime, true);   // 四行填真实值，并把上次的名字填回来""",
"""                    if (M_inputBox.visible || M_loadBox.visible)
                    {
                        SDL_Log("[button] 齿轮 → 收起存档面板");
                        M_inputBox.Close();
                        M_loadBox.Close();
                        SDL_StopTextInput(M_Window_Pointer);
                    }
                    else
                    {
                        SDL_Log("[button] 齿轮 → 打开存档面板（输入框）");
                        M_currentArchiveIndex = MaxArchiveIndex();        // 面板先认最新那一档
                        M_inputBox.Open();
                        RefreshInputBox(M_inputBox, M_playTime, true, M_currentArchiveIndex);""")

# ---------- H. 渲染：两块面板各自摆位 + 上传 ----------
rep(
"""        // ---------- 存档面板：按当前窗口尺寸摆位，内容（文字 / 光标闪 / 缩放）变了才重传 ----------
        if (M_inputBox.visible)""",
"""        // ---------- 加载存档面板：摆位 + 烘图 + 上传 ----------
        if (M_loadBox.visible)
        {
            int pw = 0, ph = 0;
            SDL_GetWindowSizeInPixels(M_Window_Pointer, &pw, &ph);
            M_loadBox.Layout((float)pw, (float)ph);

            SDL_Surface* box = M_loadBox.Build();
            if (box && M_loadTexKey != M_loadBox.bakedKey)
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

                if (M_loadTex) { SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_loadTex); M_loadTex = nullptr; }
                if (EnGine::CreateAndUploadTexture(M_GPUDevice_Pointer, img, M_loadTex))
                {
                    M_loadW = box->w;
                    M_loadH = box->h;
                    M_loadTexKey = M_loadBox.bakedKey;
                }
            }
        }

        // ---------- 存档面板：按当前窗口尺寸摆位，内容（文字 / 光标闪 / 缩放）变了才重传 ----------
        if (M_inputBox.visible)""")

rep(
"""                RefreshInputBox(M_inputBox, M_playTime);
            }

            SDL_Surface* box = M_inputBox.Build();""",
"""                RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
            }

            SDL_Surface* box = M_inputBox.Build();""")

rep(
"""                (M_inputBox.visible ? M_inputTex : nullptr), M_inputBox.panel);""",
"""                (M_loadBox.visible ? M_loadTex : (M_inputBox.visible ? M_inputTex : nullptr)),
                (M_loadBox.visible ? M_loadBox.panel : M_inputBox.panel));""")

# ---------- I. 回主菜单 / 析构 ----------
rep(
"""            M_inputBox.Close();      // 存档面板也一起收起""",
"""            M_inputBox.Close();      // 存档面板也一起收起
            M_loadBox.Close();       // 加载面板同理""")

rep(
"""    if (M_inputTex)      SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_inputTex);
    M_inputBox.Release();   // 面板的 CPU 画布 + 它自己那几号字体""",
"""    if (M_inputTex)      SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_inputTex);
    if (M_loadTex)       SDL_ReleaseGPUTexture(M_GPUDevice_Pointer, M_loadTex);
    M_inputBox.Release();   // 面板的 CPU 画布 + 它自己那几号字体
    M_loadBox.Release();""")

io.open(P, "w", encoding="utf-8", newline="\n").write(S)
print("Window.cpp OK", len(S))
