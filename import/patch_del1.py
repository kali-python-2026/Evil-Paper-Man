import io

W = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
L = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN UI\LoadBox.hpp"

def patch(path, pairs):
    S = io.open(path, encoding="utf-8", newline=None).read()
    for old, new, cnt in pairs:
        n = S.count(old)
        assert n == cnt, "%s 命中 %d 次（期望 %d）:\n%s" % (path, n, cnt, old[:180])
        S = S.replace(old, new)
    io.open(path, "w", encoding="utf-8", newline="\n").write(S)
    print("OK", path)

# ---------------- LoadBox：加载 / 删除 双模式 ----------------
patch(L, [
(
"""        bool visible = false;
""",
"""        bool visible = false;
        int purpose = 0;                        // 0 = 加载存档，1 = 删除存档（标题和确认按钮跟着变）
""", 1),
(
"""        inline void Open()
        {
            visible = true;""",
"""        inline void Open(int p = 0)
        {
            purpose = p;
            visible = true;""", 1),
(
"""(BlinkOn() ? "1" : "0") + "|" + text + "|" +""",
"""std::to_string(purpose) + "|" + (BlinkOn() ? "1" : "0") + "|" + text + "|" +""", 1),
(
"""                // 确认加载：蓝色渐变小按钮 + 金边
                c.roundRect(26.0f * s, 250.0f * s, 258.0f * s, 76.0f * s, 12.0f * s,
                            SDL_Color{ 30, 104, 228, 255 }, SDL_Color{ 52, 152, 255, 255 }, 0.97f);""",
"""                // 确认按钮：加载 → 蓝色渐变；删除 → 红底（和存档信息面板的删除按钮同色）
                if (purpose == 1)
                    c.roundRect(26.0f * s, 250.0f * s, 258.0f * s, 76.0f * s, 12.0f * s,
                                SDL_Color{ 180, 40, 36, 255 }, SDL_Color{ 132, 22, 20, 255 }, 0.97f);
                else
                    c.roundRect(26.0f * s, 250.0f * s, 258.0f * s, 76.0f * s, 12.0f * s,
                                SDL_Color{ 30, 104, 228, 255 }, SDL_Color{ 52, 152, 255, 255 }, 0.97f);""", 1),
(
"""            const SDL_Color ink{ 240, 245, 255, 255 };
            Blit(surface, fTitle, title, 26.0f * s, 16.0f * s, 0, ink);""",
"""            const SDL_Color ink{ 240, 245, 255, 255 };
            const std::string head = (purpose == 1) ? std::string("删除存档") : title;
            Blit(surface, fTitle, head, 26.0f * s, 16.0f * s, 0, ink);""", 1),
(
"""                const int wC = TextWidth(fBody, btnText[0]);
                Blit(surface, fBody, btnText[0], (26.0f + 258.0f * 0.5f) * s - (float)wC * 0.5f,""",
"""                const std::string ok = (purpose == 1) ? std::string("确认删除") : btnText[0];
                const int wC = TextWidth(fBody, ok);
                Blit(surface, fBody, ok, (26.0f + 258.0f * 0.5f) * s - (float)wC * 0.5f,""", 1),
(
"""            if (text.size() >= 24u) break;""",
"""            if (text.size() >= 24u) break;""", 1),
(
"""        std::string notice;                     // 输入框下面那行提示（读档失败等）""",
"""        std::string notice;                     // 输入框下面那行提示（读档 / 删档结果）""", 1),
])

# ---------------- Window.cpp ----------------
patch(W, [
# 1) 删档动作
(
"""        M_loadBox.Close();          // 读到了就回存档信息面板""",
"""        M_loadBox.Close();          // 读到了就回存档信息面板""", 1),
(
"""        M_loadBox.Close();          // 读到了就回存档信息面板
        M_inputBox.Open();
        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
        M_inputRefreshTick = SDL_GetTicks();
        SDL_StartTextInput(M_Window_Pointer);
        return true;
    };""",
"""        M_loadBox.Close();          // 读到了就回存档信息面板
        M_inputBox.Open();
        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
        M_inputRefreshTick = SDL_GetTicks();
        SDL_StartTextInput(M_Window_Pointer);
        return true;
    };

    // 按编号删掉一档存档（整个 World archive N 目录一起删），删完回存档信息面板
    auto doDeleteArchive = [&](int idx) -> bool
    {
        const SaveSlotInfo sv = ReadArchive(idx);
        if (!sv.exists)
        {
            M_loadBox.notice = "没有找到这个存档";
            M_loadBox.noticeBad = true;
            SDL_Log("[delete] 编号 %d 没有对应目录（%s）", idx, ArchiveDir(idx).c_str());
            return false;
        }

        std::error_code ec;
        std::filesystem::remove_all(sv.dir, ec);
        SDL_Log("[delete] 已删除 %s（编号 %s）", sv.dir.c_str(), sv.id.c_str());

        if (M_currentArchiveIndex == idx) M_currentArchiveIndex = 0;   // 删的正是当前档 → 回退到最新

        M_loadBox.Close();
        M_inputBox.Open();
        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
        M_inputRefreshTick = SDL_GetTicks();
        SDL_StartTextInput(M_Window_Pointer);
        return true;
    };""", 1),
# 2) 面板确认时按模式分派（回车 + 按钮两处）
(
"""                        else
                        {
                            doLoadArchive(idx);
                        }""",
"""                        else
                        {
                            if (M_loadBox.purpose == 1) { doDeleteArchive(idx); }
                            else                        { doLoadArchive(idx); }
                        }""", 2),
# 3) 「删除存档」按钮 → 打开删除面板
(
"""                    else if (M_inputBox.HitTest(M_inputBox.btnDelete, mx2, my2))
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
                        M_currentArchiveIndex = MaxArchiveIndex();
                        RefreshInputBox(M_inputBox, M_playTime, false, M_currentArchiveIndex);
                        M_inputRefreshTick = SDL_GetTicks();
                    }""",
"""                    else if (M_inputBox.HitTest(M_inputBox.btnDelete, mx2, my2))
                    {
                        SDL_Log("[button] 删除存档 → 删除存档面板（输入编号）");
                        M_loadBox.Open(1);                                  // 1 = 删除模式
                        M_loadBox.Layout((float)pw2, (float)ph2);
                        M_inputBox.Close();
                        SDL_StartTextInput(M_Window_Pointer);
                    }""", 1),
])
