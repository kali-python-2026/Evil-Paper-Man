# -*- coding: utf-8 -*-
import io
w = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(w, encoding="utf-8").read()

old = '''    static void RefreshInputBox(SDL5::InputBox& box, double playTime)'''
new = '''    static void RefreshInputBox(SDL5::InputBox& box, double playTime, bool fillName = false)'''
assert s.count(old) == 1, "sig"
s = s.replace(old, new)

old2 = '''            if (box.text.empty()) box.text = sv.name;   // 打开时先把上次的名字填回来'''
new2 = '''            if (fillName && box.text.empty()) box.text = sv.name;   // 只在打开面板时回填名字'''
assert s.count(old2) == 1, "fill"
s = s.replace(old2, new2)

old3 = '''                        RefreshInputBox(M_inputBox, M_playTime);   // 四行填真实值（没存档就显示"还没有存档"）'''
new3 = '''                        RefreshInputBox(M_inputBox, M_playTime, true);   // 四行填真实值，并把上次的名字填回来'''
assert s.count(old3) == 1, "open"
s = s.replace(old3, new3)

io.open(w, "w", encoding="utf-8", newline="\n").write(s)
print("fill name fixed")
