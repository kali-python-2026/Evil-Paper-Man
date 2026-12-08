import io

W = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
L = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN UI\LoadBox.hpp"

def patch(path, pairs):
    S = io.open(path, encoding="utf-8", newline=None).read()
    for old, new, cnt in pairs:
        n = S.count(old)
        assert n == cnt, "%s 命中 %d 次（期望 %d）:\n%s" % (path, n, cnt, old[:200])
        S = S.replace(old, new)
    io.open(path, "w", encoding="utf-8", newline="\n").write(S)
    print("OK", path)

patch(W, [
# 1) 头文件
(
"""#include "../MAIN Header/Window.hpp"
#include <fstream>
#include <cstdlib>
#include <ctime>
#include <filesystem>""",
"""#include "../MAIN Header/Window.hpp"
#include <windows.h>     // SHFileOperationW 走 Windows 回收站
#include <shellapi.h>
#include <algorithm>
#include <fstream>
#include <cstdlib>
#include <ctime>
#include <filesystem>""", 1),
# 2) 常量 → 回收站函数
(
"""    inline constexpr const char* kRecycleRoot = "Save World/Recycle bin";   // 删掉的存档挪这儿，随时能搬回来""",
"""    // 把一个目录整个送进 Windows 系统回收站（资源管理器里右键「还原」就能拿回来）。
    // FOF_ALLOWUNDO：走回收站而不是真删；FOF_NOCONFIRMATION / FOF_NOERRORUI / FOF_SILENT：
    // 不再弹系统确认框、错误框和进度条，提示交给游戏面板自己显示。
    static bool SendDirToSystemRecycleBin(const std::string& dir, std::string& err)
    {
        std::error_code ec;
        if (!std::filesystem::exists(dir, ec))
        {
            err = "目录不存在";
            return false;
        }

        std::string abs = std::filesystem::absolute(dir, ec).string();
        std::replace(abs.begin(), abs.end(), '/', '\\\\');

        std::wstring w;
        w.reserve(abs.size() + 1);
        for (char ch : abs) w.push_back((wchar_t)ch);
        w.push_back(L'\\0');            // pFrom 必须有一个额外的 \\0 结尾

        SHFILEOPSTRUCTW op{};
        op.wFunc  = FO_DELETE;
        op.pFrom  = w.c_str();
        op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;

        const int rc = SHFileOperationW(&op);
        if (rc != 0 || op.fAnyOperationsAborted)
        {
            char buf[96];
            std::snprintf(buf, sizeof(buf), "SHFileOperation 返回 0x%08X", rc);
            err = buf;
            return false;
        }
        return true;
    }""", 1),
# 3) 删除 = 进系统回收站
(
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
        SDL_Log("[delete] 已移进回收站 %s → %s（编号 %s）", sv.dir.c_str(), dest.c_str(), sv.id.c_str());""",
"""        // 不真删：整档丢进 Windows 系统回收站，玩家可以在资源管理器里「还原」
        std::string err;
        if (!SendDirToSystemRecycleBin(sv.dir, err))
        {
            M_loadBox.notice = std::string("移进回收站失败（") + err + "）";
            M_loadBox.noticeBad = true;
            SDL_Log("[delete] 移进回收站失败 %s（%s）", sv.dir.c_str(), err.c_str());
            return false;
        }
        SDL_Log("[delete] 已移进 Windows 回收站 %s（编号 %s）", sv.dir.c_str(), sv.id.c_str());""", 1),
])

patch(L, [
(
"""            // 输入框下面那行提示（读档成功/失败）
            if (!notice.empty())
                Blit(surface, fSmall, notice, 50.0f * s, 200.0f * s, 0,
                     noticeBad ? SDL_Color{ 250, 128, 120, 255 } : SDL_Color{ 150, 220, 170, 255 });""",
"""            // 输入框下面那行提示：删除模式平时挂一句"会进回收站"，出错时换成红字
            {
                const std::string tip = !notice.empty() ? notice
                                      : (purpose == 1 ? std::string("删除后会移进 Windows 回收站")
                                                      : std::string());
                if (!tip.empty())
                {
                    SDL_Color col = SDL_Color{ 150, 220, 170, 255 };
                    if (noticeBad)                col = SDL_Color{ 250, 128, 120, 255 };
                    else if (notice.empty())      col = SDL_Color{ 150, 160, 180, 255 };
                    Blit(surface, fSmall, tip, 50.0f * s, 200.0f * s, 0, col);
                }
            }""", 1),
])
