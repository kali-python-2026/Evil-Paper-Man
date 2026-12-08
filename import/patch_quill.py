# -*- coding: utf-8 -*-
import io, shutil
b = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN UI\InputBox.hpp"
shutil.copyfile(b, b + ".before_noquill")
s = io.open(b, encoding="utf-8").read()

def rep(old, new, tag):
    global s
    assert s.count(old) == 1, tag + " count=" + str(s.count(old))
    s = s.replace(old, new)

# 1) 删掉羽毛（茎 + 六根羽枝）
rep('''                    // 羽毛（茎 + 六根羽枝，纯几何画的不吃资源）
                    const SDL_Color feather{ 196, 202, 214, 255 };
                    const float bx = fx + 62.0f * s, by = fy + 156.0f * s;   // 茎底端
                    const float tx = fx + 30.0f * s, ty = fy + 92.0f * s;    // 茎顶端
                    c.line(bx, by, tx, ty, 1.8f * s, feather, 0.55f);
                    for (int i = 1; i <= 6; ++i)
                    {
                        const float t = (float)i / 7.0f;
                        const float px = bx + (tx - bx) * t;
                        const float py = by + (ty - by) * t;
                        const float len = 15.0f * s * (1.0f - t * 0.45f);
                        c.line(px, py, px - len * 0.82f, py - len * 0.16f, 1.2f * s, feather, 0.5f);
                        c.line(px, py, px - len * 0.2f, py + len * 0.55f, 1.2f * s, feather, 0.42f);
                    }

''', '', "feather")

rep("                // ---- 输入框：底板 + 细边 + 左侧羽毛 + 右侧「清除」 ----",
    "                // ---- 输入框：底板 + 细边 + 右侧「清除」（左侧不再画羽毛，名字直接贴左边） ----", "comment")

# 2) 名字和光标从 104 挪到 50（和上面 label 对齐）
rep("                Blit(surface, fBody, shown, 104.0f * s, 176.0f * s, 0, col);",
    "                Blit(surface, fBody, shown, 50.0f * s, 176.0f * s, 0, col);", "text")

rep("                        const float cxp = 104.0f * s + (float)tw + 4.0f * s;",
    "                        const float cxp = 50.0f * s + (float)tw + 4.0f * s;", "caret")

# 3) 顶部注释也同步
rep("// 下面是「存档名称」输入框（羽毛 + 光标 + 清除 + 关闭叉），",
    "// 下面是「存档名称」输入框（光标 + 清除 + 关闭叉），", "head")

io.open(b, "w", encoding="utf-8", newline="\n").write(s)
print("quill removed")
