# -*- coding: utf-8 -*-
import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(p, encoding="utf-8").read()
old = """                    consumed = true;   // 面板开着时鼠标一律不落到场景里（不然会转视角）
                }"""
new = """                    consumed = true;   // 面板开着时鼠标一律不落到场景里（不然会转视角）
                }
                else if (event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_WHEEL)
                {
                    consumed = true;   // 面板开着时拖鼠标不转视角、滚轮不推镜头
                }"""
assert s.count(old) == 1
s = s.replace(old, new)
io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("ok")
