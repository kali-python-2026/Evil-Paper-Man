import io, re

p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(p, encoding="utf-8", newline="").read()

pat = re.compile(
    r"bool SDL5::Window_debug::event_method\(\)\s*\{\s*\}\s*\r?\n\s*\r?\n"
    r"bool SDL5::Window_debug::draw_button_method\(\)\s*\{\s*\}",
    re.S,
)
print("匹配次数:", len(pat.findall(s)))

rep = (
    "bool SDL5::Window_debug::event_method()\n"
    "{\n"
    "    // 目前主菜单的事件轮询写在 MAIN_RUN 的 main_menu 循环里，这里没有独立逻辑\n"
    "    return true;\n"
    "}\n"
    "\n"
    "bool SDL5::Window_debug::draw_button_method()\n"
    "{\n"
    "    // 按钮绘制在 CompositeMenuFrame 里做（CPU 合成进当前帧），这里没有独立绘制\n"
    "    return true;\n"
    "}"
)

if len(pat.findall(s)) == 1:
    s = pat.sub(lambda m: rep.replace("\n", "\r\n"), s, count=1)
    io.open(p, "w", encoding="utf-8", newline="").write(s)
    print("PATCH OK")
else:
    raise SystemExit("命中次数不是 1，放弃写盘")
