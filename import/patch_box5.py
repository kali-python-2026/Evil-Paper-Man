# -*- coding: utf-8 -*-
import io
p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h"
s = io.open(p, encoding="utf-8").read()

# 1) 屏幕方片支持指定 z：面板要比字幕更贴脸，才能压在"Hello world"上面
old = """        auto drawScreenButton = [&](SDL_GPUTexture* tex, const SDL_FRect& rect)
        {"""
new = """        auto drawScreenButton = [&](SDL_GPUTexture* tex, const SDL_FRect& rect, float zNdc = 0.0f)
        {"""
assert s.count(old) == 1, "lambda sig"
s = s.replace(old, new)

old = """                = DirectX::XMMatrixScaling(halfX, halfY, 1.0f)
                * DirectX::XMMatrixTranslation(ndcX, ndcY, 0.0f);
            DirectX::XMStoreFloat4x4(&btnCb.model, btnModel);"""
new = """                = DirectX::XMMatrixScaling(halfX, halfY, 1.0f)
                * DirectX::XMMatrixTranslation(ndcX, ndcY, zNdc);
            DirectX::XMStoreFloat4x4(&btnCb.model, btnModel);"""
assert s.count(old) == 1, "lambda model"
s = s.replace(old, new)

# 2) 把面板挪出按钮块（在 HUD 之后画，永远是最后一层）
old = """            drawScreenButton(uiButtonTex, uiButtonRect);       // 右上角：撤销
            drawScreenButton(uiButton2Tex, uiButton2Rect);     // 右下角：设置
            drawScreenButton(uiOverlayTex, uiOverlayRect);     // 整块面板（存档信息 / 输入框）
        }"""
new = """            drawScreenButton(uiButtonTex, uiButtonRect);       // 右上角：撤销
            drawScreenButton(uiButton2Tex, uiButton2Rect);     // 右下角：设置
        }"""
assert s.count(old) == 1, "buttons"
s = s.replace(old, new)

# 3) HUD 之后、pass 收尾之前：面板最后画（z = -1 → 深度 0，压过字幕的 0.25）
old = """            SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);
        }

        SDL_EndGPURenderPass(renderPass);"""
new = """            SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);
        }

        // ===== 整块 UI 面板（存档信息 / 输入框）：最后一个画，永远压在最上面 =====
        // 字幕那块 UI 文字深度写在 0.25，面板直接推到近平面（z_ndc = -1 → 深度 0），
        // LESS 测试通过，所以面板能盖住"Hello world"那块字幕。
        if (geom[20].vbuf && geom[20].ibuf && geom[20].indexCount && EnGine::g_albedoSampler)
            drawScreenButton(uiOverlayTex, uiOverlayRect, -1.0f);

        SDL_EndGPURenderPass(renderPass);"""
assert s.count(old) == 1, "overlay last"
s = s.replace(old, new)

# 4) 字幕/桌面图/按钮的深度留在 0 会跟面板打架：字幕挪到 0.25，给面板腾出近平面
old = """            const DirectX::XMMATRIX
                uiModel
                = DirectX::XMMatrixScaling(destW / (float)swapW, destH / (float)swapH, 1.0f)
                * DirectX::XMMatrixTranslation(0.0f, -0.68f, 0.0f);"""
new = """            const DirectX::XMMATRIX
                uiModel
                = DirectX::XMMatrixScaling(destW / (float)swapW, destH / (float)swapH, 1.0f)
                * DirectX::XMMatrixTranslation(0.0f, -0.68f, -0.5f);   // z_ndc=-0.5 → 深度 0.25，把 0 让给面板"""
assert s.count(old) == 1, "subtitle depth"
s = s.replace(old, new)

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("common ok")
