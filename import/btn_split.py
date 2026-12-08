import io, re, sys, pathlib

BASE = pathlib.Path(r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three")
BTN_HPP = BASE / r"MAIN UI\Button.hpp"
BTN_CPP = BASE / r"MAIN UI\button.cpp"
WIN_HPP = BASE / r"MAIN Header\Window.hpp"
WIN_CPP = BASE / r"MAIN Library\Window.cpp"

decl = pathlib.Path(r"D:\Evil Luce\import\btn_decl.txt").read_text(encoding="utf-8")
impl = pathlib.Path(r"D:\Evil Luce\import\btn_impl.txt").read_text(encoding="utf-8")

def read(p):
    return p.read_text(encoding="utf-8", errors="surrogateescape")

def write(p, s):
    p.write_text(s, encoding="utf-8", errors="surrogateescape", newline="")

# ---------- 1. Button.hpp：追加声明 ----------
h = read(BTN_HPP)
if "namespace SDL5" in h:
    print("SKIP  Button.hpp 已经含 SDL5 声明"); 
else:
    body = decl.replace("\r\n", "\n").replace("\n", "\r\n")
    write(BTN_HPP, h.rstrip("\r\n") + "\r\n" + body)
    print("OK    Button.hpp 追加声明")

# ---------- 2. button.cpp：补 include + 追加实现 ----------
c = read(BTN_CPP)
if "SDL5 主菜单图标按钮：实现" in c:
    print("SKIP  button.cpp 已含实现")
else:
    assert c.count('#include "Button.hpp"') == 1, "button.cpp 首行 include 异常"
    c = c.replace('#include "Button.hpp"',
                  '#include "Button.hpp"\r\n#include <filesystem>\r\n#include "../Common.h"', 1)
    body = impl.replace("\r\n", "\n").replace("\n", "\r\n")
    write(BTN_CPP, c.rstrip("\r\n") + "\r\n" + body)
    print("OK    button.cpp 追加实现")

# ---------- 3. Window.hpp：加成员 ----------
w = read(WIN_HPP)
if "M_menuButtons" in w:
    print("SKIP  Window.hpp 已有 M_menuButtons")
else:
    assert w.count("\t\tImageData M_Image;") == 1, "Window.hpp 未找到 ImageData M_Image"
    w = w.replace("\t\tImageData M_Image;",
                  "\t\tImageData M_Image;\r\n\r\n"
                  "\t\t// 主菜单 9 个图标按钮（声明在 MAIN UI\\Button.hpp，实现在 MAIN UI\\button.cpp）\r\n"
                  "\t\tstd::vector<MenuButton> M_menuButtons;", 1)
    write(WIN_HPP, w)
    print("OK    Window.hpp 加 M_menuButtons")

# ---------- 4. Window.cpp：删匿名 namespace 里的按钮块 ----------
src = read(WIN_CPP)
START = "    // ---------- 主菜单图标按钮：CPU 侧 alpha 合成进当前帧，不额外建 UI 管线 ----------"
END = "    // 一帧菜单 = 当前动画帧（拷进 composite）+ 9 个图标按钮"

if START not in src:
    print("SKIP  Window.cpp 按钮块已删")
else:
    i = src.index(START)
    j = src.index(END)
    assert j > i, "END 在 START 之前，中止"
    src = src[:i] + src[j:]
    print("OK    Window.cpp 删除按钮块 %d 字符" % (j - i))

# ---------- 5. CompositeMenuFrame 参数化 ----------
old_sig = "    const ImageData& CompositeMenuFrame(int frameIndex)"
new_sig = "    const ImageData& CompositeMenuFrame(int frameIndex, const std::vector<SDL5::MenuButton>& buttons)"
assert src.count(old_sig) == 1, "CompositeMenuFrame 签名异常"
src = src.replace(old_sig, new_sig, 1)

old_loop = """        for (const MenuButton& b : g_buttons)
            if (!b.icon.pixels.empty())
                BlendIconIntoTarget(g_menu.composite.pixels.data(), g_menu.composite.width,
                                    g_menu.composite.height, b.rect, b.icon, b.hovered);"""
new_loop = """        for (const SDL5::MenuButton& b : buttons)
            if (!b.iconPixels.empty())
                SDL5::BlendMenuButton(g_menu.composite.pixels.data(), g_menu.composite.width,
                                      g_menu.composite.height, b);"""
if old_loop not in src:
    old_loop = old_loop.replace("\n", "\r\n"); new_loop = new_loop.replace("\n", "\r\n")
assert src.count(old_loop) == 1, "CompositeMenuFrame 循环异常"
src = src.replace(old_loop, new_loop, 1)
print("OK    CompositeMenuFrame 改为吃 vector<MenuButton>")

# ---------- 6. 主循环调用点 ----------
def sub(old, new, cnt=1):
    global src
    o, n = old, new
    if o not in src:
        o, n = o.replace("\n", "\r\n"), n.replace("\n", "\r\n")
    assert src.count(o) == cnt, "替换失败：%s" % old.strip()[:60]
    src = src.replace(o, n, cnt)

sub("        LayoutMenuButtons(menuPxW, menuPxH);",
    "        SDL5::LayoutMenuButtons(M_menuButtons, menuPxW, menuPxH);")
sub("            menuHotButton = HitTestMenuButton(gx * menuScaleX, gy * menuScaleY);\n"
    "            for (int i = 0; i < 9; ++i) g_buttons[i].hovered = (i == menuHotButton);",
    "            menuHotButton = SDL5::HitTestMenuButtons(M_menuButtons, gx * menuScaleX, gy * menuScaleY);\n"
    "            for (int i = 0; i < (int)M_menuButtons.size(); ++i) M_menuButtons[i].hovered = (i == menuHotButton);")
sub("                const int hit = HitTestMenuButton(event.button.x * menuScaleX, event.button.y * menuScaleY);\n"
    "                if (hit >= 0 && g_buttons[hit].onClick) g_buttons[hit].onClick();",
    "                const int hit = SDL5::HitTestMenuButtons(M_menuButtons, event.button.x * menuScaleX, event.button.y * menuScaleY);\n"
    "                if (hit >= 0 && M_menuButtons[hit].onClick) M_menuButtons[hit].onClick();")
sub("                CompositeMenuFrame(menuFrame % menuCount));",
    "                CompositeMenuFrame(menuFrame % menuCount, M_menuButtons));")
sub("    LoadMenuButtonIcons();",
    "    SDL5::LoadMenuButtons(M_menuButtons);")
for k, label in [(0,"礼物"),(1,"购物车"),(2,"设置"),(3,"旋转"),(4,"列表"),(5,"闭眼"),(8,"撤销")]:
    sub('    g_buttons[%d].onClick = ' % k, '    M_menuButtons[%d].onClick = ' % k)
sub('    g_buttons[6].onClick = ', '    M_menuButtons[6].onClick = ')
sub('    g_buttons[7].onClick = ', '    M_menuButtons[7].onClick = ')

assert "g_buttons" not in src, "还有残留 g_buttons"
assert "HitTestMenuButton(" not in src, "还有残留 HitTestMenuButton("
assert "BlendIconIntoTarget" not in src, "还有残留 BlendIconIntoTarget"

write(WIN_CPP, src)
print("OK    Window.cpp 全部改完")
