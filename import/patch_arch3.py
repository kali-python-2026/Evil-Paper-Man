# -*- coding: utf-8 -*-
import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\World_Stream.h"
s = io.open(p, encoding="utf-8").read()

old = "        // ---------- 文件读写 ----------"
assert s.count(old) == 1
s = s.replace(old, "    public:\n        // ---------- 文件读写 ----------（对外可用的整路径版 + 内部 save/N.world 版）")

old2 = "        // 从 0.world 里取走指定区块（真的\"搬走\"：取走后文件里就删掉这一块）"
assert s.count(old2) == 1
s = s.replace(old2, "    private:\n" + old2)
io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("access fixed")
