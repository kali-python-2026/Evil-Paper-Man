import pathlib
p = pathlib.Path(r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h")
s = p.read_text(encoding="utf-8", errors="surrogateescape")
if "uiButtonTex" in s:
    print("SKIP 已存在 uiButtonTex")
else:
    old_sig = """    const GeometrySet* geom,
    const std::vector<ModelInstance>& instances,
    const DirectX::XMFLOAT3* geomCenter)"""
    new_sig = """    const GeometrySet* geom,
    const std::vector<ModelInstance>& instances,
    const DirectX::XMFLOAT3* geomCenter,
    // 可选：游戏内的屏幕按钮（material 6 的方片），传空纹理就不画
    SDL_GPUTexture* uiButtonTex = nullptr,
    const SDL_FRect& uiButtonRect = SDL_FRect{ 0.0f, 0.0f, 0.0f, 0.0f })"""
    assert s.count(old_sig) == 1, "RenderFrame 签名未命中"
    s = s.replace(old_sig, new_sig, 1)

    anchor = """                cursorX = centerX + halfX + 0.02f;          // 下一张的左边缘
            }
        }

        SDL_EndGPURenderPass(renderPass);"""
    assert s.count(anchor) == 1, "桌面图片段结尾未命中"

    block = """                cursorX = centerX + halfX + 0.02f;          // 下一张的左边缘
            }
        }

        // ===== 游戏内的屏幕按钮（material 6）：撤销按钮，进游戏后才出现 =====
        // 和 UI 文字 / 桌面图片同一条屏幕空间路径：纹理已经烘好（底板 + 剪影 + alpha），
        // 这里只是把一张方片摆到 uiButtonRect（像素坐标，左上原点）上。
        if (uiButtonTex && uiButtonRect.w > 0.0f && uiButtonRect.h > 0.0f &&
            geom[20].vbuf && geom[20].ibuf && geom[20].indexCount && EnGine::g_albedoSampler)
        {
            SDL_GPUTextureSamplerBinding btnBinding{};
            btnBinding.texture = uiButtonTex;
            btnBinding.sampler = EnGine::g_albedoSampler;
            SDL_BindGPUFragmentSamplers(renderPass, 0, &btnBinding, 1);

            SDL_GPUBufferBinding btnVb{ geom[20].vbuf, 0 };
            SDL_BindGPUVertexBuffers(renderPass, 0, &btnVb, 1);
            SDL_GPUBufferBinding btnIb{ geom[20].ibuf, 0 };
            SDL_BindGPUIndexBuffer(renderPass, &btnIb, SDL_GPU_INDEXELEMENTSIZE_32BIT);

            // 像素矩形（左上原点）→ NDC（中心原点，y 轴朝上）
            const float cx = uiButtonRect.x + uiButtonRect.w * 0.5f;
            const float cy = uiButtonRect.y + uiButtonRect.h * 0.5f;
            const float ndcX = (cx / (float)swapW) * 2.0f - 1.0f;
            const float ndcY = 1.0f - (cy / (float)swapH) * 2.0f;
            const float halfX = uiButtonRect.w / (float)swapW;
            const float halfY = uiButtonRect.h / (float)swapH;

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
        }

        SDL_EndGPURenderPass(renderPass);"""

    s = s.replace(anchor, block, 1)
    p.write_text(s, encoding="utf-8", errors="surrogateescape", newline="")
    print("OK Common.h RenderFrame 加屏幕按钮绘制")
