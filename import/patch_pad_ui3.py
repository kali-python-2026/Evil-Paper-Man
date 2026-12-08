import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(p, encoding="utf-8").read()

# 1) Init 移到回调之后
old = """    // ---------- 手柄：先开子系统（已经插着的自动接），再挂按下 / 松开回调 ----------
    M_pad.Init();
    M_pad.onConnected = [this]
"""
new = """    // ---------- 手柄：先挂好回调，再开子系统（已经插着的设备立刻会被接进来） ----------
    M_pad.onConnected = [this]
"""
assert s.count(old) == 1
s = s.replace(old, new)

old = """        else if (b == M_padBindings[3]) EnGine::g_padRight = false;
    };
"""
new = """        else if (b == M_padBindings[3]) EnGine::g_padRight = false;
    };
    M_pad.Init();
"""
assert s.count(old) == 1
s = s.replace(old, new)

# 2) 析构：关手柄
i = s.index("SDL5::Window_debug::~Window_debug()")
j = s.index("\n}", i)   # 析构函数结束
block = """
    // 手柄：关掉打开的设备（虚拟手柄顺带 detach）
    M_pad.Shutdown();
"""
s = s[:j] + block + s[j:]

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("ok")
