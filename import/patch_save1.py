# -*- coding: utf-8 -*-
import io, shutil

base = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three"
shutil.copyfile(base + r"\MAIN Library\Window.cpp", base + r"\MAIN Library\Window.cpp.before_save")
shutil.copyfile(base + r"\MAIN UI\InputBox.hpp", base + r"\MAIN UI\InputBox.hpp.before_save")

# ---------- 1) Window.hpp：加游戏时长 + 面板刷新计时 ----------
ph = base + r"\MAIN Header\Window.hpp"
s = io.open(ph, encoding="utf-8").read()
old = """		int M_inputW = 0;
		int M_inputH = 0;
		std::string M_inputTexKey;                // 上一张纹理对应哪份内容，没变就不重传
"""
new = """		int M_inputW = 0;
		int M_inputH = 0;
		std::string M_inputTexKey;                // 上一张纹理对应哪份内容，没变就不重传
		double M_playTime = 0.0;                  // 本局游戏时长（秒），存档里"游戏时间"用
		Uint64 M_inputRefreshTick = 0;            // 面板里那几行信息每秒刷一次
"""
assert s.count(old) == 1, "hpp"
s = s.replace(old, new)
io.open(ph, "w", encoding="utf-8", newline="\n").write(s)

# ---------- 2) InputBox：内容指纹带上行值和状态 ----------
pb = base + r"\MAIN UI\InputBox.hpp"
s = io.open(pb, encoding="utf-8").read()
old = """            const std::string key = std::to_string((int)std::lround(s * 1000.0f)) + "|" +
                                    (BlinkOn() ? "1" : "0") + "|" + text + "|" + title + "|" + label;
"""
new = """            const std::string key = std::to_string((int)std::lround(s * 1000.0f)) + "|" +
                                    (BlinkOn() ? "1" : "0") + "|" + text + "|" + title + "|" + label +
                                    "|" + statusText + "|" + rowValues[0] + "|" + rowValues[1] +
                                    "|" + rowValues[2] + "|" + rowValues[3];
"""
assert s.count(old) == 1, "inputbox key"
s = s.replace(old, new)
io.open(pb, "w", encoding="utf-8", newline="\n").write(s)
print("hpp + inputbox ok")
