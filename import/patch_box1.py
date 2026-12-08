# -*- coding: utf-8 -*-
import io

# ================= Window.hpp =================
ph = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Header\Window.hpp"
s = io.open(ph, encoding="utf-8").read()

old = '#include "../MAIN UI/Gamepad.hpp"'
new = '#include "../MAIN UI/Gamepad.hpp"\n#include "../MAIN UI/InputBox.hpp"'
assert s.count(old) == 1, "hpp include"
s = s.replace(old, new)

old = """		bool M_setVisible = false;
		bool M_setHovered = false;
		SDL_FRect M_setRect{ 0.0f, 0.0f, 0.0f, 0.0f };
"""
new = """		bool M_setVisible = false;
		bool M_setHovered = false;
		SDL_FRect M_setRect{ 0.0f, 0.0f, 0.0f, 0.0f };

		// 点右下角齿轮弹出的"存档信息"面板（输入框在里面，MAIN UI\\InputBox.hpp）
		SDL5::InputBox M_inputBox;
		SDL_GPUTexture* M_inputTex = nullptr;      // 整块面板烘成的一张纹理
		int M_inputW = 0;
		int M_inputH = 0;
		std::string M_inputTexKey;                // 上一张纹理对应哪份内容，没变就不重传
"""
assert s.count(old) == 1, "hpp members"
s = s.replace(old, new)
io.open(ph, "w", encoding="utf-8", newline="\n").write(s)

# ================= Common.h =================
pc = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h"
s = io.open(pc, encoding="utf-8").read()

old = """    // 可选：第二枚屏幕按钮（右下角的设置）
    SDL_GPUTexture* uiButton2Tex = nullptr,
    const SDL_FRect& uiButton2Rect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f })"""
new = """    // 可选：第二枚屏幕按钮（右下角的设置）
    SDL_GPUTexture* uiButton2Tex = nullptr,
    const SDL_FRect& uiButton2Rect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f },
    // 可选：整块 UI 面板（存档信息 / 输入框），带自己的 alpha
    SDL_GPUTexture* uiOverlayTex = nullptr,
    const SDL_FRect& uiOverlayRect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f })"""
assert s.count(old) == 1, "common sig"
s = s.replace(old, new)

old = """            drawScreenButton(uiButtonTex, uiButtonRect);       // 右上角：撤销
            drawScreenButton(uiButton2Tex, uiButton2Rect);     // 右下角：设置"""
new = """            drawScreenButton(uiButtonTex, uiButtonRect);       // 右上角：撤销
            drawScreenButton(uiButton2Tex, uiButton2Rect);     // 右下角：设置
            drawScreenButton(uiOverlayTex, uiOverlayRect);     // 整块面板（存档信息 / 输入框）"""
assert s.count(old) == 1, "common draw"
s = s.replace(old, new)
io.open(pc, "w", encoding="utf-8", newline="\n").write(s)
print("hpp + common ok")
