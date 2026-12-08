import io

W = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
S = io.open(W, encoding="utf-8", newline=None).read()

def rep(old, new, cnt=1):
    global S
    n = S.count(old)
    assert n == cnt, "命中 %d 次（期望 %d）:\n%s" % (n, cnt, old[:200])
    S = S.replace(old, new)

rep(
"""    inline constexpr const char* kArchivePrefix = "World archive ";""",
"""    inline constexpr const char* kArchivePrefix = "World archive ";
    inline constexpr const char* kRecycleRoot = "Save World/Recycle bin";   // 删掉的存档挪这儿，随时能搬回来""")

rep(
"""    // 按编号删掉一档存档（整个 World archive N 目录一起删），删完回存档信息面板""",
"""    // 按编号把一档存档挪进回收站（整个 World archive N 目录搬走，不真删），完事回存档信息面板""")

rep(
"""        std::error_code ec;
        std::filesystem::remove_all(sv.dir, ec);
        SDL_Log("[delete] 已删除 %s（编号 %s）", sv.dir.c_str(), sv.id.c_str());""",
"""        // 不真删：整档搬进 Save World/Recycle bin，目录名还是 World archive N，
        // 只有回收站里已经有同名档时才补一个时间戳，避免盖掉之前删的那些
        std::error_code ec;
        std::filesystem::create_directories(kRecycleRoot, ec);

        std::string dest = std::string(kRecycleRoot) + "/" + kArchivePrefix + std::to_string(idx);
        if (std::filesystem::exists(dest, ec))
        {
            std::string stamp = NowStamp();
            for (char& ch : stamp) { if (ch == ' ' || ch == ':') ch = '-'; }
            dest += " " + stamp;
            const std::string base = dest;
            int n = 2;
            while (std::filesystem::exists(dest, ec)) dest = base + "-" + std::to_string(n++);
        }

        std::filesystem::rename(sv.dir, dest, ec);
        if (ec)
        {
            M_loadBox.notice = std::string("移动失败（") + ec.message() + "）";
            M_loadBox.noticeBad = true;
            SDL_Log("[delete] 移进回收站失败 %s（%s）", sv.dir.c_str(), ec.message().c_str());
            return false;
        }
        SDL_Log("[delete] 已移进回收站 %s → %s（编号 %s）", sv.dir.c_str(), dest.c_str(), sv.id.c_str());""")

io.open(W, "w", encoding="utf-8", newline="\n").write(S)
print("OK")
