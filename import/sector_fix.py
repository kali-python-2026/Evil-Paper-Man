P = r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h'
src = open(P, 'r', encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in src else '\n'
assert nl in src

# ---------- 1. 先删掉 drawOutlineShell 里那段内联扇区计算，换成调用 ----------
s = src.index('                EnGine::g_paperSector = 0.0f;')
em = '                    EnGine::g_paperSector = (float)secP;' + nl + '                }' + nl
e = src.index(em, s) + len(em)
src = src[:s] + '                updatePaperSector(inst);' + nl + src[e:]
assert 'secP' not in src

# ---------- 2. 抽出 updatePaperSector lambda，插在 drawOutlineShell 之前 ----------
a1 = '        auto drawOutlineShell = [&](const ModelInstance& inst, SDL_GPUGraphicsPipeline* pipe, float widthPx)'
assert src.count(a1) == 1
lam = nl.join([
'        // 纸片人方向扇区：角色朝向 vs 相机方位 -> 0 正 / 1 侧 / 2 背 / 3 侧镜像。',
'        // 只换片元里那张画，不动几何（公告板永远正对相机，见 vs_main 的 xExtra.w 分支）。',
'        // 每帧每个实例都要算一次（画本体之前），算完 PushFragmentConstants 会把它塞进 pbr.z。',
'        // 注意：yaw = 0 时模型正面朝 +Z（和八重神子一致），所以正面 f = (sin(yaw), cos(yaw))。',
'        auto updatePaperSector = [&](const ModelInstance& inst)',
'            {',
'                EnGine::g_paperSector = 0.0f;',
'                if (inst.material != 10) return;',
'',
'                const float fx = std::sin(inst.yaw), fz = std::cos(inst.yaw);   // 角色正面朝向',
'                float vx = EnGine::g_camPos.x - inst.position.x;',
'                float vz = EnGine::g_camPos.z - inst.position.z;',
'                const float len = std::sqrt(vx * vx + vz * vz);',
'                if (len > 1e-4f) { vx /= len; vz /= len; }',
'                const float front = fx * vx + fz * vz;          // 1 = 相机正对门面，-1 = 正对后脑',
'                const float sideD = fx * vz - fz * vx;          // 叉积 Y 分量：分左右',
'                const int   q = (int)std::lround(std::atan2(sideD, front) / 1.5707963f);   // -2..2，90 度一档',
'',
'                int sec = 0;',
'                if (q >= 2 || q <= -2) sec = 2;    // 背面',
'                else if (q == 1)       sec = 1;    // 侧面',
'                else if (q == -1)      sec = 3;    // 侧面镜像',
'',
'                if (EnGine::g_paperSectorOverride >= 0.0f) sec = (int)EnGine::g_paperSectorOverride;',
'                EnGine::g_paperSector = (float)sec;',
'            };',
'',
''])
src = src.replace(a1, lam + a1, 1)

# ---------- 3. drawInstance 补一次（纸片人不描边，不走 drawOutlineShell） ----------
a3 = '                EnGine::PushFragmentConstants(cmd, 0, inst);' + nl + nl + '                int vOff'
assert src.count(a3) == 1
src = src.replace(a3, '                updatePaperSector(inst);   // 先定扇区，再下发片元常量（pbr.z）' + nl +
                        '                EnGine::PushFragmentConstants(cmd, 0, inst);' + nl + nl + '                int vOff', 1)

# ---------- 4. 调试覆盖值 ----------
a4 = '    inline float g_paperSector = 0.0f;'
assert src.count(a4) == 1
i = src.index(a4)
line = src[i:src.index(nl, i)]
src = src.replace(line + nl, line + nl + '    inline float g_paperSectorOverride = -1.0f;      // 调试：>=0 时强制固定扇区；-1 = 跟随相机自动算' + nl, 1)

# ---------- 5. R 键轮换 ----------
a5 = '        case SDLK_MINUS:'
assert src.count(a5) == 1
add = nl.join([
'        case SDLK_R:   // 调试：每按一次切换纸片人扇区 0 -> 1 -> 2 -> 3 -> 回到自动',
'            g_paperSectorOverride = (g_paperSectorOverride < -0.5f) ? 0.0f : g_paperSectorOverride + 1.0f;',
'            if (g_paperSectorOverride > 3.5f) g_paperSectorOverride = -1.0f;',
'            SDL_Log("[paper] sector override = %.0f", g_paperSectorOverride);',
'            break;',
''])
src = src.replace(a5, add + a5, 1)

open(P, 'w', encoding='utf-8', newline='').write(src)
print('OK lines:', src.count(nl))
