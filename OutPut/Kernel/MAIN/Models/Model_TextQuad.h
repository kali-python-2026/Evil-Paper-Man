#pragma once
// ========== UI 文字用的四边形（屏幕空间） ==========
// 这块几何不参与世界，坐标直接当"裁剪空间坐标"用：
//   顶点 (x, y) ∈ [-1, 1]，z = 0 → 配上"模型/视图/投影都是单位阵"就是整屏 NDC。
// 想让它贴在屏幕左下 / 右下 / 中间，全在 CPU 端用 model 矩阵做缩放 + 平移，模型本身永远是单位方片。
// 画的时候 material 走 6（片元着色器里直接输出字体贴图的颜色 + alpha，不吃光照/雾/阴影）。
//
// UV：v=0 在顶部。SDL3_ttf 渲出来的 surface 是"第 0 行在上"，
// 所以顶点的 y=+1 必须配 v=0，否则文字是上下颠倒的。

inline void GenerateTextQuad(std::vector<Vertex>& outV, std::vector<uint32_t>& outI)
{
    outV.clear();
    outI.clear();

    auto Push = [&](float x, float y, float u, float v)
    {
        Vertex vtx{};
        vtx.pos[0] = x;  vtx.pos[1] = y;  vtx.pos[2] = 0.0f;
        vtx.normal[0] = 0.0f; vtx.normal[1] = 0.0f; vtx.normal[2] = -1.0f;  // 朝 -Z，正交视角
        vtx.tangent[0] = 1.0f; vtx.tangent[1] = 0.0f; vtx.tangent[2] = 0.0f;
        vtx.uv[0] = u;  vtx.uv[1] = v;
        outV.push_back(vtx);
    };

    // 逆时针（cull_mode 是 NONE，顺序只是为了整齐）
    Push(-1.0f,  1.0f, 0.0f, 0.0f);   // 左上
    Push( 1.0f,  1.0f, 1.0f, 0.0f);   // 右上
    Push( 1.0f, -1.0f, 1.0f, 1.0f);   // 右下
    Push(-1.0f, -1.0f, 0.0f, 1.0f);   // 左下

    outI = { 0, 1, 2, 0, 2, 3 };
}
