import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(p, encoding="utf-8").read()

old = """                if (M_bindEditing < 0 && M_padEditing < 0)
"""
new = """                // 没有手柄的手柄页不亮下划线：那一行点了也绑不了
                if (M_bindEditing < 0 && M_padEditing < 0 &&
                    !(M_settingsPage == 2 && !M_pad.Connected()))
"""
assert s.count(old) == 1
s = s.replace(old, new)

old = """    M_pad.onDisconnected = [this] { M_settingsRev++; };
"""
new = """    M_pad.onDisconnected = [this]
    {
        M_padEditing = -1;   // 正好在等按钮时拔了线，别让界面一直挂着"按下手柄按钮…"
        M_settingsRev++;
    };
"""
assert s.count(old) == 1
s = s.replace(old, new)

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("ok")
