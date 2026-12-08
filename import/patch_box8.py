# -*- coding: utf-8 -*-
import io

# ---------- Common.h：删掉 Hello world 绘制块 ----------
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h"
s = io.open(p, encoding="utf-8").read()

start = "        // ===== 最后一道：UI 文字（material 6）====="
end = "        // ===== 桌面图片：1/2/3.png 三张并排贴屏幕左下角（material 6，和文字同一条屏幕空间路径）====="
i0 = s.index(start)
i1 = s.index(end)
s = s[:i0] + s[i1:]
io.open(p, "w", encoding="utf-8", newline="\n").write(s)

# ---------- Window.cpp：删掉 Hello world 的烘图块 ----------
w = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
t = io.open(w, encoding="utf-8").read()

start = '    // ---------- 6a. 字体：SDL3_ttf 把 SmileySans-Oblique.ttf 里的 "Hello world" 烘成一张带 alpha 的贴图 ----------'
end = "    Uint64 lastCounter = SDL_GetPerformanceCounter();"
i0 = t.index(start)
i1 = t.index(end)
t = t[:i0] + "    // （原来的 \"Hello world\" 标题文字已经去掉了：UI 只用面板 / HUD 这些真需要的字）\n\n" + t[i1:]
io.open(w, "w", encoding="utf-8", newline="\n").write(t)
print("hello world removed")
