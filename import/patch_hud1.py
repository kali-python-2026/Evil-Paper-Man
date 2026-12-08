import io

# ============ 1. Common.h：全局 + 绘制 ============
p1 = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h"
s = io.open(p1, encoding="utf-8").read()

decl_old = """inline int g_uiTextW = 0;
inline int g_uiTextH = 0;
"""
decl_new = """inline int g_uiTextW = 0;
inline int g_uiTextH = 0;

// 左下角的占用小字（CPU 型号 / 显存 / 内存）：Window 每秒用 SDL3_ttf 重画一张小位图再传上来，
// 走的还是 material 6 的屏幕空间方片，只是摆到屏幕左下角
inline SDL_GPUTexture* g_hudTexture = nullptr;
inline int g_hudW = 0;
inline int g_hudH = 0;
"""
assert s.count(decl_old) == 1, "common decl"
s = s.replace(decl_old, decl_new)

draw_old = """                EnGine::PushFragmentConstants(cmd, 0, btnInst);

                SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);
            }
        }

        SDL_EndGPURenderPass(renderPass);"""
draw_old2 = """            EnGine::PushFragmentConstants(cmd, 0, btnInst);

            SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);
        }

        SDL_EndGPURenderPass(renderPass);"""
assert s.count(draw_old2) == 1, "common draw anchor"
draw_new = """            EnGine::PushFragmentConstants(cmd, 0, btnInst);

            SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);
        }

        // ===== 占用小字（左下角）：CPU 型号 + 显存 + 内存 =====
        // 和上面几条同一条屏幕空间路径（material 6）；位图由 Window 每秒重烘一次，宽高按位图原样贴
        if (g_hudTexture && g_hudW > 0 && g_hudH > 0 &&
            geom[20].vbuf && geom[20].ibuf && geom[20].indexCount && EnGine::g_albedoSampler)
        {
            SDL_GPUTextureSamplerBinding hudBinding{};
            hudBinding.texture = g_hudTexture;
            hudBinding.sampler = EnGine::g_albedoSampler;
            SDL_BindGPUFragmentSamplers(renderPass, 0, &hudBinding, 1);

            SDL_GPUBufferBinding hudVb{ geom[20].vbuf, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &hudVb, 1);
            SDL_GPUBufferBinding hudIb{ geom[20].ibuf, 0 };
            SDL_BindGPUIndexBuffer(renderPass, &hudIb, SDL_GPU_INDEXELEMENTSIZE_32BIT);

            // 高度取屏高 2.4%（1080p 上约 26px，和 26px 字号基本 1:1），宽度按位图宽高比
            const float hudH = (float)swapH * 0.024f;
            const float hudW = hudH * ((float)g_hudW / (float)g_hudH);
            const float left = (float)swapW * 0.012f;                  // 左边缘：屏宽 1.2%
            const float bottom = (float)swapH * 0.014f;                // 底边：离下沿 1.4%
            const float cx = left + hudW * 0.5f;
            const float cy = (float)swapH - bottom - hudH * 0.5f;
            const float ndcX = (cx / (float)swapW) * 2.0f - 1.0f;
            const float ndcY = 1.0f - (cy / (float)swapH) * 2.0f;
            const float halfX = hudW / (float)swapW;
            const float halfY = hudH / (float)swapH;

            ConstantBuffer hudCb{};
            const DirectX::XMMATRIX
                hudModel
                = DirectX::XMMatrixScaling(halfX, halfY, 1.0f)
                * DirectX::XMMatrixTranslation(ndcX, ndcY, 0.0f);
            DirectX::XMStoreFloat4x4(&hudCb.model, hudModel);
            DirectX::XMStoreFloat4x4(&hudCb.view, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&hudCb.proj, DirectX::XMMatrixIdentity());
            DirectX::XMStoreFloat4x4(&hudCb.modelInvTrans, DirectX::XMMatrixIdentity());
            SDL_PushGPUVertexUniformData(cmd, 0, &hudCb, (Uint32)sizeof(hudCb));

            ModelInstance hudInst{ { 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 1.0f, 20, 6 };
            EnGine::PushFragmentConstants(cmd, 0, hudInst);

            SDL_DrawGPUIndexedPrimitives(renderPass, geom[20].indexCount, 1, 0, 0, 0);
        }

        SDL_EndGPURenderPass(renderPass);"""
s = s.replace(draw_old2, draw_new)
io.open(p1, "w", encoding="utf-8", newline="\n").write(s)
print("common ok")
