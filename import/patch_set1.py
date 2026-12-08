import io, re

# ================= A. Common.h：RenderFrame 加第二个屏幕按钮 =================
p1 = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h"
s = io.open(p1, encoding="utf-8").read()

old = """    // 可选：游戏内的屏幕按钮（material 6 的方片），传空纹理就不画
    SDL_GPUTexture* uiButtonTex = nullptr,
    const SDL_FRect& uiButtonRect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f })"""
new = """    // 可选：游戏内的屏幕按钮（material 6 的方片），传空纹理就不画
    SDL_GPUTexture* uiButtonTex = nullptr,
    const SDL_FRect& uiButtonRect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f },
    // 可选：第二枚屏幕按钮（右下角的设置）
    SDL_GPUTexture* uiButton2Tex = nullptr,
    const SDL_FRect& uiButton2Rect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f })"""
assert s.count(old) == 1, "signature"
s = s.replace(old, new)

# 把原来的单按钮绘制段换成 lambda + 两次调用
start = s.index("        // ===== 游戏内的屏幕按钮（material 6）")
end = s.index("        // ===== 占用小字（左下角）")
assert start < end
block = """        // ===== 游戏内的屏幕按钮（material 6）：撤销 / 设置两枚，进游戏后才出现 =====
        // 和 UI 文字 / 桌面图片同一条屏幕空间路径：纹理已经烘好（底板 + 剪影 + alpha），
        // 这里只是把一张方片摆到 uiButtonRect（像素坐标，左上原点）上。
        auto drawScreenButton = [&](SDL_GPUTexture* tex, const SDL_FRect& rect)
        {
            if (!tex || rect.w <= 0.0f || rect.h <= 0.0f) return;

            SDL_GPUTextureSamplerBinding btnBinding{};
            btnBinding.texture = tex;
            btnBinding.sampler = EnGine::g_albedoSampler;
            SDL_BindGPUFragmentSamplers(renderPass, 0, &btnBinding, 1);

            SDL_GPUBufferBinding btnVb{ geom[20].vbuf, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &btnVb, 1);
            SDL_GPUBufferBinding btnIb{ geom[20].ibuf, 0 };
            SDL_BindGPUIndexBuffer(renderPass, &btnIb, SDL_GPU_INDEXELEMENTSIZE_32BIT);

            // 像素矩形（左上原点）→ NDC（中心原点，y 轴朝上）
            const float cx = rect.x + rect.w * 0.5f;
            const float cy = rect.y + rect.h * 0.5f;
            const float ndcX = (cx / (float)swapW) * 2.0f - 1.0f;
            const float ndcY = 1.0f - (cy / (float)swapH) * 2.0f;
            const float halfX = rect.w / (float)swapW;
            const float halfY = rect.h / (float)swapH;

            ConstantBuffer btnCb{};
            const DirectX::XMMATRIX
                btnModel
                = DirectX::XMMatrixScaling(halfX, halfY, 1.0f)
                * DirectX::XMMatrixTranslation(ndcX, ndcY, 0.0f);
            DirectX::XMStoreFloat4x4(&btnCb.model, btnModel);
            DirectX::XMStoreFloat4x4(&btnCb.view, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&btnCb.proj, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&btnCb.modelInvTrans, DirectX::XMMatrixIdentity());
            SDL_PushGPUVertexUniformData(cmd, 0, &btnCb, (Uint32)sizeof(btnCb));

            ModelInstance btnInst{ { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 1.0f, 20, 6 };
            EnGine::PushFragmentConstants(cmd, 0, btnInst);

            SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);
        };

        if (geom[20].vbuf && geom[20].ibuf && geom[20].indexCount && EnGine::g_albedoSampler)
        {
            drawScreenButton(uiButtonTex, uiButtonRect);       // 右上角：撤销
            drawScreenButton(uiButton2Tex, uiButton2Rect);     // 右下角：设置
        }

"""
s = s[:start] + block + s[end:]
io.open(p1, "w", encoding="utf-8", newline="\n").write(s)
print("common ok")
