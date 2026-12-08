import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
s = io.open(p, encoding="utf-8").read()

old = """    int   menuHotButton = -1;

main_menu:

    while (M_running)
    {
        // 先按当前窗口尺寸排按钮、算鼠标位置（鼠标事件坐标要乘这个缩放换算到画面像素）
"""
new = """    int   menuHotButton = -1;
    Uint64 menuTitleTick = 0;   // 主菜单标题栏的刷新节拍（显存 / 内存占用）

main_menu:

    while (M_running)
    {
        // 主菜单也把实时占用挂到标题栏：CPU 型号 + 显存 + 内存，每秒刷一次
        // （从游戏里退回来时，顺手把游戏那串 FPS / 坐标换掉）
        if (SDL_GetTicks() - menuTitleTick >= 1000)
        {
            menuTitleTick = SDL_GetTicks();
            const std::string menuTitle = std::string("Evil Luce | ") + sysinfo.QueryTitleLine();
            SDL_SetWindowTitle(M_Window_Pointer, menuTitle.c_str());
        }

        // 先按当前窗口尺寸排按钮、算鼠标位置（鼠标事件坐标要乘这个缩放换算到画面像素）
"""
assert s.count(old) == 1
s = s.replace(old, new)

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("ok")
