# -*- coding: utf-8 -*-
import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h"
s = io.open(p, encoding="utf-8").read()

# 1) 字幕恢复 z=0（深度还是 0，让它照常可见）
old = """                * DirectX::XMMatrixTranslation(0.0f, -0.68f, -0.5f);   // z_ndc=-0.5 → 深度 0.25，把 0 让给面板"""
new = """                * DirectX::XMMatrixTranslation(0.0f, -0.68f, 0.0f);"""
assert s.count(old) == 1, "subtitle z"
s = s.replace(old, new)

# 2) pass 末尾那块面板调用撤掉
old = """        // ===== 整块 UI 面板（存档信息 / 输入框）：最后一个画，永远压在最上面 =====
        // 字幕那块 UI 文字深度写在 0.25，面板直接推到近平面（z_ndc = -1 → 深度 0），
        // LESS 测试通过，所以面板能盖住"Hello world"那块字幕。
        if (geom[20].vbuf && geom[20].ibuf && geom[20].indexCount && EnGine::g_albedoSampler)
            drawScreenButton(uiOverlayTex, uiOverlayRect, -1.0f);

        SDL_EndGPURenderPass(renderPass);"""
new = """        SDL_EndGPURenderPass(renderPass);"""
assert s.count(old) == 1, "tail overlay"
s = s.replace(old, new)

# 3) 把 drawScreenButton lambda 整段从按钮段剪出来
startMark = "        // ===== 游戏内的屏幕按钮（material 6）：撤销 / 设置两枚，进游戏后才出现 ====="
endMark = "        };\n\n"
i0 = s.index(startMark)
i1 = s.index(endMark, i0) + len(endMark)
block = s[i0:i1]
s = s[:i0] + s[i1:]

# 4) 插到「UI 文字」那道之前，并在这里先画面板
anchor = "        // ===== 最后一道：UI 文字（material 6）====="
assert s.count(anchor) == 1, "anchor"
insert = block + """        // ===== 整块 UI 面板（存档信息 / 输入框）：在字幕之前画 =====
        // 面板写深度 0，后面字幕的相同深度被 LESS 直接挡掉 —— 面板盖住"Hello world"，
        // 而面板和桌面图片 / 两枚按钮位置不重叠，它们照常可见。
        if (geom[20].vbuf && geom[20].ibuf && geom[20].indexCount && EnGine::g_albedoSampler)
            drawScreenButton(uiOverlayTex, uiOverlayRect);

"""
s = s.replace(anchor, insert + anchor)
io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("ok")
