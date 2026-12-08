import io

P = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Header\Window.hpp"
S = io.open(P, encoding="utf-8", newline=None).read()   # universal newlines -> \n
nl = "\r\n" if b"\r\n" in io.open(P, "rb").read() else "\n"

def rep(old, new, cnt=1):
    global S
    n = S.count(old)
    assert n == cnt, "命中 %d 次:\n%s" % (n, old[:160])
    S = S.replace(old, new)

rep('#include "../MAIN UI/InputBox.hpp"\n',
    '#include "../MAIN UI/InputBox.hpp"\n#include "../MAIN UI/LoadBox.hpp"\n')

rep("\t\tUint64 M_inputRefreshTick = 0;            // 面板里那几行信息每秒刷一次\n",
"""\t\tUint64 M_inputRefreshTick = 0;            // 面板里那几行信息每秒刷一次
\t\tint M_currentArchiveIndex = 0;            // 面板当前显示的是哪一档（0 = 还没存档）

\t\t// 点「读取存档」切出来的「加载存档」面板（MAIN UI/LoadBox.hpp）：输入编号 → 确认加载
\t\tSDL5::LoadBox M_loadBox;
\t\tSDL_GPUTexture* M_loadTex = nullptr;
\t\tint M_loadW = 0;
\t\tint M_loadH = 0;
\t\tstd::string M_loadTexKey;
""")

io.open(P, "w", encoding="utf-8", newline=nl).write(S)
print("Window.hpp OK, newline=%r" % nl)
