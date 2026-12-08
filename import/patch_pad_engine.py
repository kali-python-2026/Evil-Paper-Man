import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h"
s = io.open(p, encoding="utf-8").read()

old1 = """    inline bool g_keyE = false;
"""
new1 = """    inline bool g_keyE = false;

    // 手柄按钮状态（SDL5::Gamepad 的回调写这里）：和键盘是"或"关系，谁按住都算走
    inline bool g_padForward = false;
    inline bool g_padBack    = false;
    inline bool g_padLeft    = false;
    inline bool g_padRight   = false;
"""
assert s.count(old1) == 1, s.count(old1)
s = s.replace(old1, new1)

pairs = [
 ("        if (g_keyW) dz -= 1.0f;   // 向前（朝镜头）\n",
  "        if (g_keyW || g_padForward) dz -= 1.0f;   // 向前（朝镜头）\n"),
 ("        if (g_keyS) dz += 1.0f;   // 向后\n",
  "        if (g_keyS || g_padBack) dz += 1.0f;   // 向后\n"),
 ("        if (g_keyD) dx += 1.0f;   // 向右\n",
  "        if (g_keyD || g_padRight) dx += 1.0f;   // 向右\n"),
 ("        if (g_keyA) dx -= 1.0f;   // 向左\n",
  "        if (g_keyA || g_padLeft) dx -= 1.0f;   // 向左\n"),
]
for o,n in pairs:
    assert o in s, o
    s = s.replace(o, n, 1)

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("ok")
