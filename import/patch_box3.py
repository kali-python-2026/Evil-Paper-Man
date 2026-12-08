# -*- coding: utf-8 -*-
import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN UI\InputBox.hpp"
s = io.open(p, encoding="utf-8").read()
old = "            if (!SDL_LockSurface(surface))\n            {\n                InputPx c{"
new = "            if (SDL_LockSurface(surface))          // SDL3：返回 true 才是拿到了写锁\n            {\n                InputPx c{"
assert s.count(old) == 1
s = s.replace(old, new)
io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("ok")
