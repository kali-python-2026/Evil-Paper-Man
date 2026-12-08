// ============================================================================
// vertex.hlsl —— 全工程唯一的着色器文件（文件名是历史遗留，里面 VS/PS 都在）
//
// 一个文件里装了 4 个着色器入口，靠 Common.h 建管线时分别指定：
//
//   vs_main    / ps_main          主 pass（所有材质都走这一对，按 cMaterial.x 分支）
//   vs_shadow  / ps_shadow        阴影深度 pass（ps 是空的，只写深度）
//   vs_outline / ps_outline       描边墨线层（8 实例外扩壳）
//              ps_outline_bright  描边亮边层（同一套壳换颜色，窄一档）
//   vs_main    / ps_spa           八重神子的 spa 高光叠加层（加法混合，与本体完全重合）
//
// ---- 材质号总表（cMaterial.x，与 Common.h 的 ModelInstance.material 一一对应）----
//   1  玻璃          菲涅尔 + 程序化环境反射，最后一批画（要透背景）
//   2  自发光        跳过全部光照 / 阴影 / 雾，直接输出基础色 × 强度
//   4  植被          alpha 裁剪，超阈值直接 discard
//   5  天空穹顶      不看光照，只按视线方向查一条竖直渐变
//   6  UI 方片       模型/视图/投影全是单位阵，顶点坐标即 NDC，直接输出贴图
//   7  卡通角色      赛璐璐（贴图色 + 硬色阶）
//   8  卡通草/植被   赛璐璐色阶 + alpha 抠形
//   9  角色 NPR      贴图原色 + 两阶硬光 + 冷色轮廓光 + 硬高光（八重神子）
//   10 纸片人        没有贴图，几十个 2D SDF 现拼剪影，CPU 每帧给方向扇区
//   11 控制点探针    纯色块 + 真透视投影（已从正式画面移除，分支保留）
//   12 色块角色      一张距离场图集拼出整个角色
//   13 补面层        正片背后 8cm 的第二块竖直板（给仰视时露出的内衬）
//   14 帧图          把 PNG 帧图集里 pdRect 指定的那一格原样贴出来
//   15 石头          硬边低模 + 两阶赛璐璐，不吃贴图 / 法线 / 视差 / 连续高光
//   0  普通          其余一切走 PBR 主路径（Cook-Torrance + 阴影 + 雾）
//
// ---- 三个不能违反的约定 ----
//   * 常量缓冲分 space：VS 在 space1、PS 纹理在 space2、PS 常量在 space3。
//     这是 SDL3 D3D12 后端的映射规则，写错不会报得很清楚，只会 PSO 创建失败。
//   * 矩阵一律 row_major，且用 mul(行向量, 矩阵) —— 和 C++ 侧 XMMatrix 的乘法顺序一致。
//   * 任何"每实例"的标志位都必须走 space1（VS）或 PsConstants（PS），
//     绝不能让 VS 去读 space3：跨 space 互读会让 PSO 直接建不出来（有真实踩坑记录，见 pdAux 的注释）。
// ============================================================================

// ========== 第1步：cbuffer 矩阵声明（只写一次，放最前面） ==========
// SDL3 D3D12 约定：VS 常量缓冲位于 space1
cbuffer ConstantBuffer : register(b0, space1)
{
    row_major float4x4 model;
    row_major float4x4 view;
    row_major float4x4 proj;
    row_major float4x4 modelInvTrans;
    // 描边 pass 用：xy = 每像素对应的 NDC 偏移（2*线宽/屏宽, 2*线宽/屏高）；主 pass 填 0
    float4 xExtra;
    // 风摆：x = 累计时间(秒), y = 尖端最大摆幅(世界单位, 0 表示不摆), z = 角速度, w = 风向角
    float4 xWind;
    // 分件（CUTEKALI_PD）：枢轴（cell 归一化，v 向上）+ CPU 预算好的 cos/sin
    float4 pdPiv;
    // 分件：x = 1 表示这一块随角度旋转。标志位必须走 space1：VS 读片元的 space3 会让 PSO 创建失败
    float4 pdAux;
};

struct VSInput
{
    float3 pos : TEXCOORD0;    // 对应 C++ attribute location 0
    float3 normal : TEXCOORD1;  // 对应 location 1
    float2 uv : TEXCOORD2;      // 对应 location 2
    float3 tangent : TEXCOORD3; // 对应 location 3
};

// 顶点/结构体、cbuffer 保持前面不变，只在全局声明资源
// SDL3 D3D12 约定：PS 纹理/采样器位于 space2
Texture2D albedoTex : register(t0, space2);
SamplerState albedoSamp : register(s0, space2);
Texture2D normalTex : register(t1, space2);
SamplerState normalSamp : register(s1, space2);
Texture2D heightTex : register(t2, space2);
SamplerState heightSamp : register(s2, space2);
Texture2D shadowTex : register(t3, space2);
SamplerState shadowSamp : register(s3, space2);
Texture2D roughnessTex : register(t4, space2);
SamplerState roughnessSamp : register(s4, space2);
Texture2D metallicTex : register(t5, space2);
SamplerState metallicSamp : register(s5, space2);
// ramp 图集（material 9 的 NPR 用）：横轴 = 阴影坐标 s(0..1)，纵轴 = 分区行（0~3 复刻 / 4~7 分区色相）
// 只有 cNpr2.x>0 时才采，其余材质不碰 t6；绑定见 Common.h 的 bindAuxSamplers（slot 6）
Texture2D rampTex : register(t6, space2);
SamplerState rampSamp : register(s6, space2);
// 土面（material 8 的"地面顶面"用）：草格 / 泥格 / 金格共用一套顶面网格，交界按世界等值线逐像素切，
// 落在泥那一侧的像素从这里取色。必须 REPEAT（世界坐标 UV 会超出 0..1），绑定见 bindAuxSamplers（slot 7）
Texture2D mixTex : register(t7, space2);
SamplerState mixSamp : register(s7, space2);   // REPEAT：世界坐标 UV 要平铺
// 金面（同上）：场函数越过金阈值的那一侧从这里取色，也是世界坐标 UV + REPEAT（slot 8）
Texture2D goldMixTex : register(t8, space2);
SamplerState goldMixSamp : register(s8, space2);

// SDL3 D3D12 约定：PS 常量缓冲位于 space3
cbuffer PsConstants : register(b0, space3)
{
    float4 cLightPos;    // xyz：点光源世界位置
    float4 cLightColor;  // rgb：光源颜色
    float4 cEyePos;      // xyz：相机世界位置
    float4 cParams;      // x=exposure 曝光, y=ambient 环境光, z=specular 高光强度, w=shininess 光泽度
    float4 cSpotPos;     // xyz：聚光灯世界位置
    float4 cSpotDir;     // xyz：聚光灯朝向（灯→场景，已归一）
    float4 cSpotCone;    // x=innerCos 内锥余弦, y=outerCos 外锥余弦, z=强度, w 留空
    float4 cParallax;   // x=视差缩放, 其余留空
    row_major float4x4 cLightVP; // 聚光灯视角 view*proj（世界→光源裁剪空间）
    float4 cMaterial;   // x=材质标志(0普通/1玻璃/2自发光/3哑光无高光), y=菲涅尔F0, z=玻璃底色强度, w=自发光强度
    float4 cPbr;        // x=粗糙度标量(乘贴图), y=金属度标量(乘贴图), z/w 留空
    float4 cFillLight;  // xyz：补光方向(片元→灯,归一), w=强度

    // ---- 控制点探针（material==11）：CPU 只发「平面上的基准控制点 + 相机仰角」，投影在片元里算 ----
    // 坐标是平面坐标 p ∈ [-0.5, 0.5]^2（和探针方片 1:1，不缩放）
    float4 cShape0;     // 脸方片：左上.xy / 右上.xy
    float4 cShape1;     // 脸方片：右下.xy / 左下.xy
    float4 cShape2;     // 眼三角顶点：左眼.xy / 右眼.xy
    float4 cShape3;     // 左眼底边：A.xy / B.xy
    float4 cShape4;     // 右眼底边：A.xy / B.xy
    float4 cProbe;      // x=虚拟相机到平面的距离 D, y=sinφ, z=cosφ, w 留空（φ>0 = 相机在下方往上看 = 仰视）

    // ---- 体积雾（CUTEKALI_VOLFOG=1）：x=启用(0/1), y=密度(每单位), z=灯光散射强度, w=高度衰减(每单位 y) ----
    // cFog.x < 0.5 时片元完全走原来的「一次距离 lerp」，输出逐像素和加这个功能之前一致。
    float4 cFog;
    // ---- 雾的环境散射色：rgb=场景环境色(线性, 半球辐照度), w=散射强度 ----
    // 不再死取 SKY_HORIZON，改由 CPU 的 EnvAmbientColor() 按天空渐变 + 草地反弹算好传进来。
    float4 cFogAmb;
    // ---- 灯色相掺入：x=掺入比例(0..1, 0=纯环境色/1=纯灯色相), y=灯色度放大倍数, z/w 留空 ----
    // 场景的灯是近白的 (1,0.96,0.88)，直接混进去等于没混，所以 y 先把它的色度拉开再掺。
    float4 cFogLit;
    // ---- 三渲二 NPR 混合（material 9）：x=启用(0/1), y=环境下限, z=台阶过渡宽度, w=高光层次(0=乘 ramp/1=加法层) ----
    // 只对导入角色（八重神子）生效；环境仍是 PBR，角色走软 toon —— 混合发生在材质级，不是全屏滤镜。
    float4 cNpr;
    // ---- ramp 图集档位：x=0 关（走解析式）, 1=行0~3（逐像素复刻解析式，验通路）, 2=行4~7（分区色相）, yzw 留空 ----
    float4 cNpr2;
    // ---- 分件：本部件在图集里的 UV 矩形 (u0, v0, du, dv)，v 向下；由 json 的 rect 归一化得到 ----
    float4 pdRect;
};

struct VSOutput
{
    float4 pos : SV_POSITION;  // 裁剪空间坐标，必须要SV_POSITION语义
    float3 wNormal : NORMAL;   // 变换之后的世界法线
    float3 wTangent : TEXCOORD4; // 世界切线（TBN 用）
    float3 wPos : TEXCOORD3;   // 世界空间位置（点光源算方向/衰减用）
    float2 uv : TEXCOORD0;
};

// 顶点着色器的伪随机：把世界坐标量化成"丛编号"后做哈希，同一丛的所有顶点得到同一组随机值。
// 世界生成的高草是几千丛合并成一个大网格，没法逐丛传常量，所以随机在这里算。
float Hash21(float2 p)
{
    float3 p3 = frac(float3(p.x, p.y, p.x) * 0.1031f);
    p3 += dot(p3, p3.yzx + 33.33f);
    return frac((p3.x + p3.y) * p3.z);
}

VSOutput vs_main(VSInput input)
{
    VSOutput o;
    // 顶点位置：点 w=1
    float4 localPos = float4(input.pos, 1.0f);
    float4 worldPos = mul(localPos, model);

    // ===== 纸片人（material==10）：把方片转成「永远正对相机」的公告板 =====
    // xExtra.w = 1 是 CPU 给纸片实例打的标记（描边 pass 只用 x/y/z，w 一直空着，不会串参）。
    // view 矩阵的行就是相机基：第 0 行 = 右轴、第 1 行 = 上轴（世界空间，已正交化）。
    // 于是「方片中心 + 右轴*局部x*缩放 + 上轴*局部y*缩放」就得到一张永远贴着屏幕的竖片；
    // 正面 / 侧面 / 背面不需要另做几何 —— 换的是片元里那张画（见 ps_main 的 material==10 分支）。
    // ===== 竖直立板（material==12）：板子在世界里永远立着，只跟相机的偏航转 =====
    // xExtra.w = 2 是色块角色专用标记。和上面"完全贴屏"的公告板只差一个上轴：
    //   贴屏板：right = 相机右轴、up = 相机上轴 → 无论相机怎么俯仰，板面永远垂直于视线
    //   竖直板：right = 相机右轴的水平分量、up = 世界 Y 轴 → 板面垂直于"水平视线"，相机的俯仰
    //           变成板子相对视线的真实倾角，上下两端由 view/proj 自然近大远小，片元里不再反解
    // 代价只有一个：仰视时整块板被斜着看，屏幕高度按 cos(φ) 缩短（这就是一张纸片的真相）。
    float3 dbgAxis = float3(0.0f, 0.0f, 1.0f);   // 自检用：记录板子的 right 轴
    if (xExtra.w > 1.5f)
    {
        // 注意：这份 view 在 HLSL 里读出来的行/列和 C++ 侧相反（平移项落在 view[3] 之外的排列上），
        // 直接取 view[0][0]/view[0][2] 得到的是 (fwd.z, fwd.x) —— 正前方看着"正常"，相机一转侧面
        // 板子就侧对镜头、宽度被压成一条线（实测 AZ40 只剩 1/3）。真正的水平右轴是 (-view[0][0], view[0][2])。
        float3 right  = normalize(float3(-view[0][0], 0.0f, view[0][2]));   // 相机右轴压平到水平面
        dbgAxis = right;
        float3 up     = float3(0.0f, 1.0f, 0.0f);                          // 世界竖直
        float3 center = mul(float4(0.0f, 0.0f, 0.0f, 1.0f), model).xyz;
        float  sx = length(mul(float4(1.0f, 0.0f, 0.0f, 0.0f), model).xyz);
        float  sy = length(mul(float4(0.0f, 1.0f, 0.0f, 0.0f), model).xyz);

        // 身高补偿：cos(φ) = 相机上轴与世界 Y 的夹角余弦。置 0 就是"纯物理"（仰视时人变矮），
        // 置 1 则把板子按 1/cosφ 拉长，屏幕高度保持不变（游戏里常见的做法）。
        const float UPRIGHT_KEEP_HEIGHT = 0.0f;
        if (UPRIGHT_KEEP_HEIGHT > 0.5f)
        {
            float c = dot(normalize(float3(view[1][0], view[1][1], view[1][2])), up);
            sy = sy / max(c, 0.55f);
        }
        // xExtra.w = 3（补面层）：同一块竖直板，但沿"相机水平前向"往后退 xExtra.x 米。
        // 于是仰视时它相对正片产生真实的视差位移，从正片边缘下面/里面探出来（下巴底、裙内衬、帽檐内侧），
        // 深度也真的在后面（靠 depth test 被正片挡掉，不需要排序）。
        if (xExtra.w > 2.5f)
        {
            float3 fwdH = float3(-view[2][0], 0.0f, view[2][2]);   // 同样的行/列约定，x 要翻号
            float  fl   = length(fwdH);
            center += (fl > 1e-5f ? fwdH / fl : float3(0.0f, 0.0f, 1.0f)) * xExtra.x;   // +前向 = 往远处退
        }
        worldPos.xyz = center + right * (input.pos.x * sx) + up * (input.pos.y * sy);

        // ===== 分件（cProbe.y 的 bit2）：把「旋转」从 UV 搬到顶点位置 =====
        // 旧做法在片元里转采样坐标，几何仍是原矩形 → 轮廓不动，一摆臂就露出 1458 px 底色。
        // 这里绕每部件自带枢轴在板平面内转顶点，UV 原样跟着顶点走（= spine 的 RegionAttachment）。
        // 必须换算到「米」再转：板宽 1.133 m、高 1.70 m（sx≠sy），直接在归一化 uv 里转角会变成斜切。
        if (pdAux.x > 0.5f)
        {
            float2 o  = float2(input.uv.x - pdPiv.x, input.uv.y - pdPiv.y);   // cell 归一化偏移
            float2 om = float2(o.x * sx, o.y * sy);                           // 米
            float2 r  = float2(om.x * pdPiv.z - om.y * pdPiv.w,                // 顺时针/逆时针由 pdPiv.z/w 符号定
                               om.x * pdPiv.w + om.y * pdPiv.z);
            worldPos.xyz += right * (r.x - om.x) + up * (r.y - om.y);         // 只加增量，0° 时恒等
        }
    }
    else if (xExtra.w > 0.5f)
    {
        float3 camRight = normalize(float3(view[0][0], view[0][1], view[0][2]));
        float3 camUp    = normalize(float3(view[1][0], view[1][1], view[1][2]));
        float3 center   = mul(float4(0.0f, 0.0f, 0.0f, 1.0f), model).xyz;
        float  sx = length(mul(float4(1.0f, 0.0f, 0.0f, 0.0f), model).xyz);
        float  sy = length(mul(float4(0.0f, 1.0f, 0.0f, 0.0f), model).xyz);
        worldPos.xyz = center + camRight * (input.pos.x * sx) + camUp * (input.pos.y * sy);
    }

    // ===== 风摆（只对高草丛：xWind.y > 0）=====
    // 高草丛是两块高的交叉面片（局部 y ∈ [0, 2]，根部在 y = 0），这里按"根部不动、越靠尖摆得越多"来推：
    //   权重 k = (y/2)^2 → 根部 0、半高 1/4、尖端 1，摆起来是弯的而不是整片平移。
    // 每一"丛"（世界坐标按 0.9 格量化成一格）用哈希取一组随机数：各自的相位、幅度、节奏、风向偏差，
    // 再按随机时间窗"起一阵风"——所以世界里的高草是这一丛这一下抖、那一丛那一下抖，不是整齐划一。
    if (xWind.y > 0.0f)
    {
        float t = saturate(input.pos.y * 0.5f);
        float k = t * t;

        // 丛编号：量化到 0.9 格；+xExtra.z 是 CPU 每局给的一个随机种子，换局风向抖动序列就不同
        float2 cell = floor(worldPos.xz * 1.11111f);
        float h1 = Hash21(cell + float2(xExtra.z, 0.0f));          // 相位
        float h2 = Hash21(cell + float2(xExtra.z + 7.31f, 3.17f)); // 节奏/速度
        float h3 = Hash21(cell + float2(xExtra.z + 19.7f, 11.3f)); // 幅度
        float h4 = Hash21(cell + float2(xExtra.z + 41.1f, 27.9f)); // 触发时刻

        // 随机触发窗：每丛用自己的频率推进一个 0..1 的环，环的前段才是"正在摆动"
        // （u 在 [0,0.10] 淡入、[0.30,0.55] 淡出 → 大约三分之一的时间在抖，其余时间只是轻微余摆）
        float rate = 0.18f + 0.22f * h2;
        float u = frac(xWind.x * rate + h4);
        float trig = smoothstep(0.0f, 0.10f, u) * (1.0f - smoothstep(0.30f, 0.55f, u));
        float env = 0.15f + 0.85f * trig;

        float speed = xWind.z * (0.7f + 0.6f * h2);
        float ph = xWind.x * speed + h1 * 6.28318548f;
        // 每丛的风向略有偏差（±10°），不然所有草都朝同一个方向倒
        float ang = xWind.w + (h3 - 0.5f) * 0.35f;

        float s = sin(ph) * xWind.y * (0.55f + 0.75f * h3) * env * k;
        float2 dir = float2(cos(ang), sin(ang));
        worldPos.x += s * dir.x;
        worldPos.z += s * dir.y;
        // 摆到最大时草尖略被风压下去，幅度很小，只为了让剪影不那么像刚体
        worldPos.y -= abs(s) * 0.30f;
    }

    float4 viewPos = mul(worldPos, view);
    o.pos = mul(viewPos, proj);

    // 法线：方向向量 w=0，乘逆转置
    float4 localNormal = float4(input.normal, 0.0f);
    float4 worldNrm4 = mul(localNormal, modelInvTrans);
    o.wNormal = normalize(worldNrm4.xyz);

    // 切线：方向向量 w=0，同样乘逆转置
    float4 localTangent = float4(input.tangent, 0.0f);
    float4 worldTan4 = mul(localTangent, modelInvTrans);
    o.wTangent = normalize(worldTan4.xyz);

    o.wPos = worldPos.xyz;
    o.uv = input.uv;
    // 自检：xExtra.x < -100 时把 right 轴塞进 wPos（片元里画成颜色），uv.x 塞 sx
    if (xExtra.x < -100.0f) { o.wPos = float3(dbgAxis.x, length(mul(float4(1,0,0,0), model).xyz) * 0.25f, dbgAxis.z); }
    return o;
}

// ===== 阴影深度 pass：只把顶点变换到光源裁剪空间，写深度，不输出颜色 =====
struct ShadowVSOutput
{
    float4 pos : SV_POSITION;
};

ShadowVSOutput vs_shadow(VSInput input)
{
    ShadowVSOutput o;
    float4 localPos = float4(input.pos, 1.0f);
    float4 worldPos = mul(localPos, model);
    float4 viewPos  = mul(worldPos, view);   // view/proj 在 CPU 侧填聚光灯视角矩阵
    o.pos = mul(viewPos, proj);
    return o;
}

// 纯深度管线不需要片元输出，入口留空
void ps_shadow() { }

// ===== MMD spa 高光叠加层（入口 ps_spa）：只采一张高光贴图，靠加法混合贴到角色上 =====
// 八重神子的头发在 PMX 里是两层：基础色（髪）+ spa 高光（髪+ / 前髪+）。
// spa 面片和基础面片完全重合，所以管线用 LESS_EQUAL + 不写深度，混合因子 ONE/ONE。
float4 ps_spa(VSOutput input) : SV_TARGET
{
    float4 s = albedoTex.Sample(albedoSamp, input.uv);
    return float4(s.rgb * 0.75f, s.a);
}

// ========== 描边 pass（反向外扩 / inverted hull） ==========
// 同一套几何一次画 8 个实例，用 SV_InstanceID 决定各实例朝哪个方向偏 widthPx 个像素（每 45° 一份）。
// 8 份轮廓取并集 ≈ 一圈均匀膨胀；本体随后绘制、把内部整片盖掉，只剩外面那圈墨线。
// 这样每帧只有一次累加常量 + 一次 draw，避开"同一 pass 里多次 push 会互相踩踏"的问题。
struct OutlineVSOutput
{
    float4 pos : SV_POSITION;
};

OutlineVSOutput vs_outline(VSInput input, uint iid : SV_InstanceID)
{
    OutlineVSOutput o;
    float4 worldPos = mul(float4(input.pos, 1.0f), model);
    float4 viewPos  = mul(worldPos, view);
    float4 clip     = mul(viewPos, proj);

    float ang = (float)(iid & 7u) * 0.7853982f;      // 0/45/90/.../315°
    float2 dir = float2(cos(ang), sin(ang));
    clip.xy += dir * xExtra.xy * clip.w;             // xy = 每像素对应的 NDC 偏移

    o.pos = clip;
    return o;
}

// 墨线：一条几乎不透光的深色，不采样贴图
float4 ps_outline(OutlineVSOutput input) : SV_TARGET
{
    return float4(0.05f, 0.045f, 0.06f, 1.0f);
}

// 亮边：同一套外扩壳换成冷白，画得比墨线窄一档 → 黑体外面依次是"亮边 + 墨线"两层
float4 ps_outline_bright(OutlineVSOutput input) : SV_TARGET
{
    return float4(0.78f, 0.88f, 1.00f, 1.0f);
}

// ========== PBR（Cook-Torrance / GGX 微表面）辅助函数 ==========

// GGX / Trowbridge-Reitz 法线分布函数
float DistributionGGX(float3 N, float3 H, float rough)
{
    float a  = rough * rough;
    float a2 = a * a;
    float NdotH  = max(dot(N, H), 0.0f);
    float NdotH2 = NdotH * NdotH;
    float denom  = NdotH2 * (a2 - 1.0f) + 1.0f;
    return a2 / (3.14159265358979f * denom * denom + 1e-4f);
}

// Smith-GGX 几何遮蔽（Schlick 近似）
float GeometrySchlickGGX(float NdotV, float rough)
{
    float r = rough + 1.0f;
    float k = (r * r) / 8.0f;
    return NdotV / (NdotV * (1.0f - k) + k + 1e-4f);
}

float GeometrySmith(float3 N, float3 V, float3 L, float rough)
{
    float ggx1 = GeometrySchlickGGX(max(dot(N, V), 0.0f), rough);
    float ggx2 = GeometrySchlickGGX(max(dot(N, L), 0.0f), rough);
    return ggx1 * ggx2;
}

// Schlick 菲涅尔
float3 FresnelSchlick(float cosTheta, float3 F0)
{
    return F0 + (1.0f - F0) * pow(clamp(1.0f - cosTheta, 0.0f, 1.0f), 5.0f);
}

// 单个方向光的 Cook-Torrance BRDF（返回该光源对片元的辐射度贡献）
float3 DirectPBR(float3 N, float3 V, float3 L, float atten, float3 lightColor,
                 float3 albedo, float3 F0, float rough, float metal)
{
    float NdotL = saturate(dot(N, L));
    float NdotV = max(dot(N, V), 1e-4f);
    float3 H = normalize(V + L);

    float  D = DistributionGGX(N, H, rough);
    float  G = GeometrySmith(N, V, L, rough);
    float3 F = FresnelSchlick(max(dot(H, V), 0.0f), F0);

    float3 specular = (D * G * F) / (4.0f * NdotV * NdotL + 1e-4f);
    float3 kd = (1.0f - F) * (1.0f - metal);       // 金属没有漫反射
    float3 diffuse = kd * albedo / 3.14159265358979f;

    float3 radiance = lightColor * atten * NdotL;
    return (diffuse + specular) * radiance;
}

// 程序化环境渐变（无环境贴图时的近似反射）：上天空、下地面
float3 ProceduralEnv(float3 R)
{
    float skyT = saturate(R.y);
    float3 skyZenith  = float3(0.55f, 0.70f, 0.90f);
    float3 skyHorizon = float3(0.85f, 0.88f, 0.92f);
    float3 groundCol  = float3(0.12f, 0.12f, 0.14f);
    float3 envCol = (R.y >= 0.0f)
        ? lerp(skyHorizon, skyZenith, skyT)
        : lerp(skyHorizon, groundCol, saturate(-R.y));
    return envCol;
}

// ACES 近似色调映射（Narkowicz 拟合）：线性 HDR → [0,1]，柔和压缩高光，压住死白
float3 TonemapACES(float3 x)
{
    float3 num = x * (2.51f * x + 0.03f);
    float3 den = x * (2.43f * x + 0.59f) + 0.14f;
    return clamp(num / den, 0.0f, 1.0f);
}

// 线性 → sRGB 输出 gamma 编码（tonemap 之后、写帧缓冲之前）：低段线性，高段 gamma 2.4
float3 LinearToSRGB(float3 x)
{
    x = saturate(x);
    float3 lo = x * 12.92f;
    float3 hi = 1.055f * pow(x, 1.0f / 2.4f) - 0.055f;
    return saturate(lerp(lo, hi, step(0.0031308f, x)));
}

// ---- 天空 / 雾 的公共配色（线性空间；输出前统一走 LinearToSRGB）----
// 天顶深蓝 → 地平线接近白；地平线以下压成暗灰，让"地板之外"看起来像远处的雾中地面，而不是黑虚空
static const float3 SKY_ZENITH  = float3(0.30f, 0.50f, 0.92f);
static const float3 SKY_HORIZON = float3(0.62f, 0.76f, 0.95f);
static const float3 SKY_GROUND  = float3(0.34f, 0.40f, 0.48f);
// 线性雾：近处不雾、远处渐隐到地平线色，50×50 地块的硬边就这样化进天空
static const float  FOG_START = 30.0f;
static const float  FOG_END   = 90.0f;

// ================= 体积雾（CUTEKALI_VOLFOG=1）=================
// 和上面那条「一次 lerp」并行的一条路：从片元沿视线走向相机，固定 8 步累积消光 + 单次散射。
// 每步把采样点投到聚光灯 shadow map 里判断是否被遮挡 —— 遮挡处只有环境散射、出遮挡才有光柱，
// 这就是 light shaft 的来源。没有 froxel、没有 3D 纹理、不需要 compute：全部在一个前向 pass 里做完。
// 代价：每像素 8 次 shadow 采样 + 8 次 exp，只作用于真正画到像素的材质。
float3 VolFogApply(float3 col, float3 wPos)
{
    const int NSTEPS = 8;

    float3 V    = cEyePos.xyz - wPos;
    float  dist = max(length(V), 1e-4f);
    V /= dist;

    // 前向散射近似：视线越接近「背对光、朝光看」，雾越亮（真实 HG 的廉价替代，无 g 的极值问题）
    float3 Ldir  = normalize(cLightPos.xyz - wPos);
    float  phase = 0.55f + 1.45f * pow(saturate(-dot(V, Ldir)), 6.0f);
    float3 ambC  = LinearToSRGB(cFogAmb.rgb) * cFogAmb.w;                 // 环境散射：继承场景环境色
    // 受光增益：只拿灯光的"亮度"当照度，色相仍然取环境色 —— 以前 sunC 直接输出灯色（1,0.96,0.88），
    // 亮度是环境色的 4 倍以上，所以雾在受光处永远被洗成一片白，环境色根本透不出来。
    // 现在受光 = 同一个环境色 × 2~4 倍的照度，雾被照亮但不改色相；z 只控制"照度有多强"。
    float  sunLum = dot(LinearToSRGB(cLightColor.rgb), float3(0.2126f, 0.7152f, 0.0722f));
    // 灯色相：光源 (1,0.96,0.88) 几乎是白的，原样掺进去看不出任何色偏，
    // 所以先按 cFogLit.y 把色度从灰度方向拉开，再归一到亮度 1 —— 只借它的"暖"，不借它的亮度。
    float3 lightLin = LinearToSRGB(cLightColor.rgb);
    float3 luma3    = float3(sunLum, sunLum, sunLum);
    float3 lightHue = max(luma3 + (lightLin - luma3) * cFogLit.y, 0.0f) / max(sunLum, 1e-4f);
    // 受光色 = 环境色 × （白 ↔ 灯色相 按 cFogLit.x 掺）× 照度。
    // 亮度完全由后面那一项决定，掺色只改色相 —— 所以调 cFog.z 不会顺手把雾染色，调 x 也不会顺手改浓淡。
    float3 litTint = lerp(float3(1.0f, 1.0f, 1.0f), lightHue, saturate(cFogLit.x));
    float3 litC    = ambC * litTint * (1.0f + cFog.z * sunLum * phase);

    // 每像素抖动起点：把 8 步的硬台阶换成噪点。哈希用世界坐标，所以静止不闪、不随时间爬行。
    float jit = frac(sin(dot(wPos, float3(12.9898f, 78.233f, 37.719f))) * 43758.5453f);

    // 近处不吃雾：6 单位内彻底干净、34 单位外满密度。
    // 和原来「FOG_START=30 才开始起雾」的美术意图对齐 —— 不加这道，脚边的地面 5 单位就被提亮 19 级。
    float nearK = smoothstep(6.0f, 34.0f, dist);

    float  stepLen = dist / (float)NSTEPS;
    float  T   = 1.0f;
    float3 acc = float3(0.0f, 0.0f, 0.0f);

    for (int i = 0; i < NSTEPS; ++i)
    {
        float3 p = wPos + V * (((float)i + jit) * stepLen);

        // 高度衰减：贴地浓、离地迅速变薄 —— 这是「雾层」而不是「整屏洗白」的关键
        float h = exp(-max(p.y, 0.0f) * cFog.w);
        float a = min(cFog.y * h * nearK * stepLen, 0.85f);   // 单步不透明度，封顶防爆

        // 该步是否在聚光灯阴影里
        float litS = 1.0f;
        float4 lc = mul(float4(p, 1.0f), cLightVP);
        float3 lndc = lc.xyz / max(lc.w, 1e-4f);
        float2 suv = lndc.xy * 0.5f + 0.5f;
        if (suv.x >= 0.0f && suv.x <= 1.0f && suv.y >= 0.0f && suv.y <= 1.0f)
            if (lndc.z > shadowTex.SampleLevel(shadowSamp, suv, 0).r + 0.0025f) litS = 0.0f;

        acc += T * lerp(ambC, litC, litS) * a;
        T   *= (1.0f - a);
    }

    // 先衰减表面色再叠散射（线性插值顺序不能反，否则近处会被雾提亮）
    return col * T + acc;
}

// 统一入口：关 → 用调用点算好的 legacyT 复刻老公式；开 → 走体积雾。
// legacyT 由每个材质按原来的 dCam 公式传进来，保证默认（cFog.x=0）逐像素和旧版本一致。
float3 FogMix(float3 col, float3 wPos, float legacyT)
{
    if (cFog.x < 0.5f) return lerp(col, LinearToSRGB(SKY_HORIZON), legacyT);
    return VolFogApply(col, wPos);
}

// ========== 纸片人（material==10）的 2D 距离场工具 ==========
// 全部在「身高单位」里算：p.y = 0 脚底、p.y = 1 头顶，p.x 横向（方片宽高比 0.5 → ±0.25）。
float sdP_Seg(float2 p, float2 a, float2 b)
{
    float2 pa = p - a, ba = b - a;
    float h = saturate(dot(pa, ba) / max(dot(ba, ba), 1e-6f));
    return length(pa - ba * h);
}
float sdP_Capsule(float2 p, float2 a, float2 b, float r) { return sdP_Seg(p, a, b) - r; }
float sdP_Box(float2 p, float2 c, float2 h, float r)
{
    float2 d = abs(p - c) - h + r;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - r;
}
float sdP_Ellipse(float2 p, float2 c, float2 r)
{
    float2 d = (p - c) / r;
    return (length(d) - 1.0f) * min(r.x, r.y);
}

// ========== 控制点探针（material==11）用的凸多边形距离场 + 透视投影 ==========
// 和纸片人的 sdP_* 同一套"平面距离"单位，只是这里的多边形顶点是每帧投影出来的，不是写死的。
float crossP2(float2 a, float2 b) { return a.x * b.y - a.y * b.x; }

// 三角形：三条边取最近距离，再用三个叉积同号判内外（顶点顺时针逆时针都给对）
float sdP_Tri(float2 p, float2 a, float2 b, float2 c)
{
    float d = min(min(sdP_Seg(p, a, b), sdP_Seg(p, b, c)), sdP_Seg(p, c, a));
    float s0 = crossP2(b - a, p - a);
    float s1 = crossP2(c - b, p - b);
    float s2 = crossP2(a - c, p - c);
    bool inside = (s0 > 0.0f && s1 > 0.0f && s2 > 0.0f) || (s0 < 0.0f && s1 < 0.0f && s2 < 0.0f);
    return inside ? -d : d;
}

// 四边形（要求仍是凸的；±24° 的透视不会把方片投成凹的）
float sdP_Quad(float2 p, float2 a, float2 b, float2 c, float2 d)
{
    float m = min(min(sdP_Seg(p, a, b), sdP_Seg(p, b, c)), min(sdP_Seg(p, c, d), sdP_Seg(p, d, a)));
    float s0 = crossP2(b - a, p - a);
    float s1 = crossP2(c - b, p - b);
    float s2 = crossP2(d - c, p - c);
    float s3 = crossP2(a - d, p - d);
    bool in1 = (s0 > 0.0f && s1 > 0.0f && s2 > 0.0f && s3 > 0.0f);
    bool in2 = (s0 < 0.0f && s1 < 0.0f && s2 < 0.0f && s3 < 0.0f);
    return (in1 || in2) ? -m : m;
}

// 平面上的点 q（z=0）→ 画面坐标。相机在正前方 D 处、绕 X 轴仰角 φ：
//   z_p = D + y·sinφ      X = x / z_p      Y = y·cosφ / z_p
// 平面上方的点 y 越大、φ>0 时 z_p 越大 → 投影后变短；这就是"近大远小"本身，不是手调比例。
float2 ProbeProj(float2 q, float D, float sinP, float cosP)
{
    float z = max(D + q.y * sinP, 0.05f);
    return float2(q.x / z, q.y * cosP / z);
}

// ========== 地形场函数（草 / 泥交界用，必须和 CPU 的 World_Stream.h 逐位一致）==========
// CPU 每格只采格中心一次就定了整格类型，边界因此永远吸附在格线上 → 画出来是一格一段的直角。
// 这里把同一个场函数搬到片元，逐像素采样，边界就变成 n=阈值的真实等值线（曲线）。
// 三个数（374761393 / 668265263 / 2246822519 和两次异或乘）和 World_Stream.h 的 HashU32 一模一样，
// 动一处必须两边一起动，否则 GPU 的土坑会和 CPU 判定（草块侧面贴图、草花撒点）错位。
uint TerrainHashU32(uint x, uint z, uint seed)
{
    uint h = x * 374761393u + z * 668265263u + seed * 2246822519u;
    h ^= h >> 13; h *= 1274126177u; h ^= h >> 16;
    return h;
}

float TerrainHashUnit(int xi, int zi, uint seed)
{
    return (float)(TerrainHashU32((uint)xi, (uint)zi, seed) & 0x00FFFFFFu) / 16777215.0f;
}

// 双线性 + smoothstep 的 value noise（和 CPU 版同一个插值曲线，才能逐点对齐）
float TerrainValueNoise(float x, float z, uint seed)
{
    float fx = floor(x), fz = floor(z);
    int   xi = (int)fx, zi = (int)fz;
    float tx = x - fx, tz = z - fz;
    float sx = tx * tx * (3.0f - 2.0f * tx);
    float sz = tz * tz * (3.0f - 2.0f * tz);

    float a = TerrainHashUnit(xi,     zi,     seed);
    float b = TerrainHashUnit(xi + 1, zi,     seed);
    float c = TerrainHashUnit(xi,     zi + 1, seed);
    float d = TerrainHashUnit(xi + 1, zi + 1, seed);

    float top = a + (b - a) * sx;
    float bot = c + (d - c) * sx;
    return top + (bot - top) * sz;
}

// 地表噪声：9 格波长定"哪一片是土"，3.3 格把边缘打碎。
// lodFade 只在高频那层上生效：远处把 3.3 格那层朝它的均值 0.5 收，
// 均值不变（阈值判定不变、重心不漂），但高频没了 → 远处不会逐像素闪。
float TerrainNoise(float2 xz, float lodFade)
{
    float n9  = TerrainValueNoise(xz.x * 0.1111f, xz.y * 0.1111f, 1337u);
    float n33 = TerrainValueNoise(xz.x * 0.3030f, xz.y * 0.3030f, 7919u);
    n33 = lerp(n33, 0.5f, saturate(lodFade));
    return 0.68f * n9 + 0.32f * n33;
}

// 片元入口只有这一个，前 200 行是特殊材质的一次性分流（每个分支都提前 return），
// 真正"通用路径"从 material 0 / 7 / 8 / 9 / 15 / 1 那几段开始。
// 分流顺序是按"越特殊越靠前"排的：天空 → UI → 纸片人 → 探针 → 色块角色 → 补面层 → 帧图
//                                → 卡通 → 角色 NPR → 卡通植被 → 石头 → 植被 alpha → 自发光 → 玻璃 → 普通 PBR
// 改动顺序唯一要注意的：玻璃（material 1）必须在最后，它要用前面算好的背景做透射。
float4 ps_main(VSOutput input) : SV_TARGET
{
    // ===== 天空穹顶（material==5）：不走光照，只按"视线方向"查一条竖直渐变 =====
    // 球壳半径 150 远大于相机距离，仰角几乎等于视线仰角，所以渐变随抬头平滑变化；
    // 输出前同样做 LinearToSRGB，和地面雾色（同一个 SKY_HORIZON）严丝合缝地对上
    if (cMaterial.x > 4.5f && cMaterial.x < 5.5f)
    {
        float3 dir = normalize(input.wPos - cEyePos.xyz);
        float3 sky;
        if (dir.y >= 0.0f)
            sky = lerp(SKY_HORIZON, SKY_ZENITH, pow(saturate(dir.y), 0.65f));
        else
            sky = lerp(SKY_HORIZON, SKY_GROUND, saturate(-dir.y * 1.5f));
        return float4(LinearToSRGB(sky), 1.0f);
    }

    // ===== UI 文字（material==6）：屏幕空间方片，直接把字体贴图的颜色 + alpha 原样输出 =====
    // CPU 端给这块方片传的是"模型/视图/投影全是单位阵"，所以顶点坐标就是裁剪空间坐标（NDC）。
    // 不吃光照 / 雾 / 阴影，alpha 交给管线的 alpha 混合，字形边缘那一圈半透明就是抗锯齿。
    if (cMaterial.x > 5.5f && cMaterial.x < 6.5f)
    {
        float4 uiTex = albedoTex.Sample(albedoSamp, input.uv);
        return float4(uiTex.rgb, uiTex.a);
    }

    // ===== 纸片人（material==10）：SDF 现画的三向纸片（正面 / 侧面 / 背面）=====
    // 没有贴图、没有骨骼：剪影由几十个 2D 距离场现拼，墨线就是「距离场接近 0」的那一圈。
    // 方向扇区在 cPbr.z：0 正面 / 1 侧面 / 2 背面 / 3 侧面镜像（CPU 每帧按「角色朝向 vs 相机」算）。
    // 三套画法分开写：正面讲对称、侧面靠「鼻尖 + 后脑发团」偏一侧、背面整片直发 + 发带。
    if (cMaterial.x > 9.5f && cMaterial.x < 10.5f)
    {
        float2 p = float2((input.uv.x - 0.5f) * 0.5f, input.uv.y);   // 身高单位：y=0 脚底、y=1 头顶
        float  sec = cPbr.z;
        if (sec > 2.5f) p.x = -p.x;                        // 3 号扇区 = 1 号扇区的镜像，不另画一套
        const bool backV = (sec > 1.5f && sec < 2.5f);      // 2 = 背面
        const bool sideV = (sec > 0.5f && !backV);          // 1 / 3 = 侧面
        const int  mode  = backV ? 2 : (sideV ? 1 : 0);

        const float3 C_SKIN  = float3(0.97f, 0.77f, 0.68f);
        const float3 C_SKIN2 = float3(0.86f, 0.66f, 0.60f);   // 被挡住的另一条腿：压暗一档
        const float3 C_HAIR  = float3(0.93f, 0.55f, 0.70f);
        const float3 C_HAIR2 = float3(0.52f, 0.24f, 0.39f);   // 后发 / 内层
        const float3 C_CLOTH = float3(0.90f, 0.92f, 0.99f);
        const float3 C_TRIM  = float3(0.28f, 0.42f, 0.72f);
        const float3 C_SHOE  = float3(0.28f, 0.21f, 0.29f);
        const float3 C_SHOE2 = float3(0.17f, 0.13f, 0.19f);
        const float3 C_EYE   = float3(0.16f, 0.10f, 0.19f);
        const float3 C_SHINE = float3(0.98f, 0.98f, 1.00f);
        const float3 C_LINE  = float3(0.07f, 0.05f, 0.10f);

        float dHairB = 1e4f;   // 后发（深）
        float dHairF = 1e4f;   // 前发 / 刘海 / 鬓角（浅）
        float dCloth = 1e4f;
        float dTrim  = 1e4f;
        float dSkin  = 1e4f;
        float dSkinF = 1e4f;   // 侧身那条远腿
        float dShoe  = 1e4f;
        float dShoeF = 1e4f;
        float dFace  = 1e4f;
        float dNose  = 1e4f;
        float dEye   = 1e4f;
        float dMouth = 1e4f;
        float dBow   = 1e4f;
        float dBowK  = 1e4f;
        float dHi    = 1e4f;

        if (mode == 0)
        {
            // ---- 后发 + 双马尾（先铺底，身体再盖上去）----
            dHairB = min(dHairB, sdP_Ellipse(p, float2(0.0f, 0.805f), float2(0.142f, 0.152f)));
            dHairB = min(dHairB, sdP_Capsule(p, float2(-0.112f, 0.720f), float2(-0.150f, 0.470f), 0.050f));
            dHairB = min(dHairB, sdP_Capsule(p, float2( 0.112f, 0.720f), float2( 0.150f, 0.470f), 0.050f));

            // ---- 衣服：上身 + 束腰 + A 字裙 ----
            dCloth = min(dCloth, sdP_Box(p, float2(0.0f, 0.540f), float2(0.079f, 0.098f), 0.038f));
            dCloth = min(dCloth, sdP_Box(p, float2(0.0f, 0.418f), float2(0.086f, 0.030f), 0.012f));
            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.0f, 0.352f), float2(0.134f, 0.058f)));
            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.0f, 0.318f), float2(0.144f, 0.042f)));   // 下摆再外扩一圈
            dTrim  = min(sdP_Box(p, float2(0.0f, 0.628f), float2(0.066f, 0.012f), 0.005f),
                         sdP_Box(p, float2(0.0f, 0.408f), float2(0.092f, 0.009f), 0.005f));
            // 短灯笼袖（布）+ 袖口（配色条）：手臂才不会像两根光杆
            dCloth = min(dCloth, sdP_Capsule(p, float2(-0.082f, 0.596f), float2(-0.112f, 0.520f), 0.037f));
            dCloth = min(dCloth, sdP_Capsule(p, float2( 0.082f, 0.596f), float2( 0.112f, 0.520f), 0.037f));
            dTrim  = min(dTrim, sdP_Capsule(p, float2(-0.110f, 0.508f), float2(-0.118f, 0.492f), 0.028f));
            dTrim  = min(dTrim, sdP_Capsule(p, float2( 0.110f, 0.508f), float2( 0.118f, 0.492f), 0.028f));

            // ---- 四肢与脖子 ----
            dSkin = min(dSkin, sdP_Capsule(p, float2(-0.098f, 0.588f), float2(-0.130f, 0.442f), 0.023f));
            dSkin = min(dSkin, sdP_Capsule(p, float2( 0.098f, 0.588f), float2( 0.130f, 0.442f), 0.023f));
            dSkin = min(dSkin, sdP_Capsule(p, float2(-0.046f, 0.300f), float2(-0.050f, 0.062f), 0.029f));
            dSkin = min(dSkin, sdP_Capsule(p, float2( 0.046f, 0.300f), float2( 0.050f, 0.062f), 0.029f));
            dSkin = min(dSkin, sdP_Capsule(p, float2(0.0f, 0.615f), float2(0.0f, 0.700f), 0.026f));
            dShoe = min(dShoe, sdP_Ellipse(p, float2(-0.050f, 0.038f), float2(0.044f, 0.031f)));
            dShoe = min(dShoe, sdP_Ellipse(p, float2( 0.050f, 0.038f), float2(0.044f, 0.031f)));

            // ---- 脸 + 前发（刘海压在脸上，只露下半张）----
            dFace  = sdP_Ellipse(p, float2(0.0f, 0.788f), float2(0.114f, 0.124f));
            dHairF = min(dHairF, sdP_Ellipse(p, float2(0.0f, 0.884f), float2(0.122f, 0.058f)));
            dHairF = min(dHairF, sdP_Capsule(p, float2(-0.096f, 0.856f), float2(-0.114f, 0.706f), 0.030f));
            dHairF = min(dHairF, sdP_Capsule(p, float2( 0.096f, 0.856f), float2( 0.114f, 0.706f), 0.030f));

            // ---- 五官 ----
            dEye   = min(sdP_Ellipse(p, float2(-0.050f, 0.772f), float2(0.026f, 0.034f)),
                         sdP_Ellipse(p, float2( 0.050f, 0.772f), float2(0.026f, 0.034f)));
            dHi    = min(sdP_Ellipse(p, float2(-0.058f, 0.784f), float2(0.010f, 0.012f)),
                         sdP_Ellipse(p, float2( 0.042f, 0.784f), float2(0.010f, 0.012f)));
            dMouth = sdP_Ellipse(p, float2(0.0f, 0.712f), float2(0.013f, 0.005f));
        }
        else if (mode == 1)
        {
            // ---- 后发：整团压向 -x（后脑），长发从肩后垂下去 ----
            dHairB = min(dHairB, sdP_Ellipse(p, float2(-0.034f, 0.800f), float2(0.108f, 0.146f)));
            dHairB = min(dHairB, sdP_Capsule(p, float2(-0.030f, 0.730f), float2(-0.086f, 0.430f), 0.052f));

            // ---- 衣服：侧身只有一条窄面 ----
            dCloth = min(dCloth, sdP_Box(p, float2(0.004f, 0.540f), float2(0.044f, 0.098f), 0.032f));
            dCloth = min(dCloth, sdP_Box(p, float2(0.004f, 0.418f), float2(0.048f, 0.030f), 0.010f));
            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.004f, 0.352f), float2(0.084f, 0.056f)));
            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.004f, 0.318f), float2(0.092f, 0.040f)));
            dTrim  = min(sdP_Box(p, float2(0.006f, 0.628f), float2(0.040f, 0.012f), 0.004f),
                         sdP_Box(p, float2(0.004f, 0.408f), float2(0.054f, 0.009f), 0.004f));
            dCloth = min(dCloth, sdP_Capsule(p, float2(0.014f, 0.596f), float2(0.030f, 0.524f), 0.034f));   // 短袖
            dTrim  = min(dTrim, sdP_Capsule(p, float2(0.030f, 0.514f), float2(0.034f, 0.500f), 0.026f));   // 袖口

            // ---- 四肢：近腿亮、远腿压暗 ----
            dSkin  = min(dSkin,  sdP_Capsule(p, float2(0.022f, 0.588f), float2(0.036f, 0.442f), 0.022f));
            dSkin  = min(dSkin,  sdP_Capsule(p, float2(0.014f, 0.300f), float2(0.016f, 0.062f), 0.028f));
            dSkinF = sdP_Capsule(p, float2(-0.014f, 0.300f), float2(-0.016f, 0.062f), 0.027f);
            dSkin  = min(dSkin, sdP_Capsule(p, float2(0.008f, 0.640f), float2(0.014f, 0.700f), 0.024f));
            dShoe  = sdP_Ellipse(p, float2(0.022f, 0.038f), float2(0.048f, 0.029f));
            dShoeF = sdP_Ellipse(p, float2(-0.016f, 0.040f), float2(0.038f, 0.026f));

            // ---- 脸：鼻梁凸出来一点，侧影才认得出朝向 ----
            dFace  = sdP_Ellipse(p, float2(0.030f, 0.788f), float2(0.080f, 0.122f));
            dNose  = sdP_Capsule(p, float2(0.094f, 0.772f), float2(0.110f, 0.764f), 0.015f);
            dHairF = min(dHairF, sdP_Ellipse(p, float2(0.018f, 0.878f), float2(0.086f, 0.052f)));
            dHairF = min(dHairF, sdP_Capsule(p, float2(0.052f, 0.856f), float2(0.066f, 0.716f), 0.026f));

            dEye   = sdP_Ellipse(p, float2(0.060f, 0.776f), float2(0.022f, 0.032f));
            dHi    = sdP_Ellipse(p, float2(0.067f, 0.788f), float2(0.009f, 0.011f));
            dMouth = sdP_Ellipse(p, float2(0.084f, 0.722f), float2(0.010f, 0.005f));
        }
        else
        {
            // ---- 后发：整片直发从头顶铺到腰 ----
            dHairB = min(dHairB, sdP_Ellipse(p, float2(0.0f, 0.800f), float2(0.146f, 0.156f)));
            dHairB = min(dHairB, sdP_Capsule(p, float2(0.0f, 0.700f), float2(0.0f, 0.520f), 0.126f));
            dHairB = min(dHairB, sdP_Capsule(p, float2(-0.126f, 0.700f), float2(-0.140f, 0.420f), 0.046f));
            dHairB = min(dHairB, sdP_Capsule(p, float2( 0.126f, 0.700f), float2( 0.140f, 0.420f), 0.046f));

            // ---- 头发只盖到腰，裙摆与腿要露出来 ----
            dCloth = min(dCloth, sdP_Ellipse(p, float2(0.0f, 0.350f), float2(0.112f, 0.056f)));
            dCloth = min(dCloth, sdP_Box(p, float2(0.0f, 0.414f), float2(0.070f, 0.020f), 0.008f));
            dSkin  = min(dSkin, sdP_Capsule(p, float2(-0.044f, 0.300f), float2(-0.048f, 0.062f), 0.028f));
            dSkin  = min(dSkin, sdP_Capsule(p, float2( 0.044f, 0.300f), float2( 0.048f, 0.062f), 0.028f));
            dShoe  = min(dShoe, sdP_Ellipse(p, float2(-0.048f, 0.038f), float2(0.042f, 0.030f)));
            dShoe  = min(dShoe, sdP_Ellipse(p, float2( 0.048f, 0.038f), float2(0.042f, 0.030f)));

            // ---- 后发上的发带：两片结耳 + 结芯，给背面一点信息 ----
            dBow   = min(sdP_Ellipse(p, float2(-0.054f, 0.700f), float2(0.040f, 0.024f)),
                         sdP_Ellipse(p, float2( 0.054f, 0.700f), float2(0.040f, 0.024f)));
            dBowK  = sdP_Box(p, float2(0.0f, 0.700f), float2(0.014f, 0.016f), 0.005f);
        }

        float dAll = min(min(dHairB, dHairF), min(dCloth, min(dTrim, min(dSkin, dFace))));
        dAll = min(dAll, min(dShoe, dSkinF));
        dAll = min(dAll, min(dShoeF, min(dNose, min(dBow, dBowK))));

        // ---- 上色：从底层往上盖 ----
        float3 col = (mode == 2) ? C_HAIR : C_HAIR2;   // 背面整片是外发色，正面两侧才露内层深色
        if (dHairB < 0.0f) col = (mode == 2) ? C_HAIR : C_HAIR2;
        if (dHairF < 0.0f) col = C_HAIR;
        if (dCloth < 0.0f) col = C_CLOTH;
        if (dSkinF < 0.0f) col = C_SKIN2;
        if (dShoeF < 0.0f) col = C_SHOE2;
        if (dSkin  < 0.0f) col = C_SKIN;
        if (dShoe  < 0.0f) col = C_SHOE;
        if (dFace  < 0.0f) col = C_SKIN;
        if (dNose  < 0.0f) col = C_SKIN;
        if (dTrim  < 0.0f) col = C_TRIM;
        if (dHairF < 0.0f) col = C_HAIR;
        if (dBow   < 0.0f) col = C_TRIM;
        if (dBowK  < 0.0f) col = C_TRIM;
        if (dEye   < 0.0f) col = C_EYE;
        if (dHi    < 0.0f) col = C_SHINE;
        if (dMouth < 0.0f) col = float3(0.70f, 0.36f, 0.40f);

        // ---- 明暗：自上而下压一档（脚边最暗），边缘给一点冷色轮廓光 ----
        col *= saturate(1.02f - 0.14f * saturate(input.uv.y * 1.15f - 0.18f));
        float rimP = saturate(-dAll / 0.020f);
        col += float3(0.46f, 0.64f, 1.00f) * smoothstep(0.955f, 1.0f, rimP) * 0.10f;

        // ---- 头发补一道圆柱感明暗：越靠近两侧越暗，卡面才不像一块平贴纸 ----
        if (dHairB < 0.0f || dHairF < 0.0f)
        {
            const float kx = saturate(abs(p.x) / 0.150f);
            col *= (1.0f - 0.16f * kx * kx);
        }

        // ---- 墨线：dAll 落在 -0.012..-0.005 这一圈就是轮廓线 ----
        col = lerp(col, C_LINE, smoothstep(-0.009f, -0.004f, dAll));

        if (dAll > 0.0f) discard;                  // 剪影之外直接丢掉
        float a = saturate(-dAll / 0.0025f);       // 边缘 1~2 像素软过渡当抗锯齿

        col = saturate(col);   // 调色板本来就是按 sRGB 手调的，别再线性提亮一遍
        float dCamP = length(cEyePos.xyz - input.wPos);
        float fogP  = saturate((dCamP - FOG_START) / (FOG_END - FOG_START));
        col = FogMix(col, input.wPos, fogP);
        return float4(col, a);
    }

    // ===== 控制点探针（material==11）：纯色块 + 真透视投影，验证「仰视 = 近大远小」 =====
    // 画面只有三块纯色：脸（一个方片）+ 两只眼（两个三角）。控制点由 CPU 每帧通过 cShape0..4 传来，
    // 这里按 cProbe（相机距离 D + sinφ/cosφ）做真透视投影 —— φ 只改两个小数，形状是真变形。
    // 灰细线是 φ=0 的正视参考，蓝点是投影后的 10 个控制点，用来一眼看出"上边被压短了多少"。
    if (cMaterial.x > 10.5f && cMaterial.x < 11.5f)
    {
        const float3 C_PD_SKIN = float3(0.97f, 0.80f, 0.73f);
        const float3 C_PD_EYE  = float3(0.17f, 0.13f, 0.23f);
        const float3 C_PD_LINE = float3(0.08f, 0.06f, 0.11f);
        const float3 C_PD_REF  = float3(0.50f, 0.56f, 0.66f);
        const float3 C_PD_DOT  = float3(0.30f, 0.90f, 1.00f);

        // 探针方片用的是 UI 那块 text_quad（顶点的 y=+1 配 v=0，为了贴图正着显示），
        // 所以这里要把 v 翻回来，p.y 才是"平面上方为正"：
        const float2 p = float2(input.uv.x - 0.5f, 0.5f - input.uv.y);   // 方片 1×1 → p ∈ [-0.5, 0.5]，单位 1:1

        const float D    = cProbe.x;                     // 虚拟相机到平面的距离
        const float sinP = cProbe.y;                     // sinφ：> 0 = 相机在下面往上看（仰视）
        const float cosP = cProbe.z;                     // cosφ

        // ---- 控制点：先投影，再拼距离场 ----
        const float2 fTL = ProbeProj(cShape0.xy, D, sinP, cosP);
        const float2 fTR = ProbeProj(cShape0.zw, D, sinP, cosP);
        const float2 fBR = ProbeProj(cShape1.xy, D, sinP, cosP);
        const float2 fBL = ProbeProj(cShape1.zw, D, sinP, cosP);

        const float2 e0A = ProbeProj(cShape2.xy, D, sinP, cosP);   // 左眼顶点
        const float2 e1A = ProbeProj(cShape2.zw, D, sinP, cosP);   // 右眼顶点
        const float2 e0B = ProbeProj(cShape3.xy, D, sinP, cosP);   // 左眼底边 A
        const float2 e0C = ProbeProj(cShape3.zw, D, sinP, cosP);   // 左眼底边 B
        const float2 e1B = ProbeProj(cShape4.xy, D, sinP, cosP);   // 右眼底边 A
        const float2 e1C = ProbeProj(cShape4.zw, D, sinP, cosP);   // 右眼底边 B

        const float dFace = sdP_Quad(p, fTL, fTR, fBR, fBL);
        const float dE0   = sdP_Tri(p, e0A, e0B, e0C);
        const float dE1   = sdP_Tri(p, e1A, e1B, e1C);

        const float aa = max(fwidth(dFace), 1e-4f);      // 一个像素对应多少平面距离（抗锯齿 + 线宽都靠它）

        // ---- 正视参考轮廓（φ=0）：同一张脸不做仰视时的样子，虚线，允许画到填充外 ----
        const float2 rTL = ProbeProj(cShape0.xy, D, 0.0f, 1.0f);
        const float2 rTR = ProbeProj(cShape0.zw, D, 0.0f, 1.0f);
        const float2 rBR = ProbeProj(cShape1.xy, D, 0.0f, 1.0f);
        const float2 rBL = ProbeProj(cShape1.zw, D, 0.0f, 1.0f);
        const float dRef    = sdP_Quad(p, rTL, rTR, rBR, rBL);
        const float refLine = 1.0f - saturate(abs(dRef) / (1.2f * aa));
        const float refMask = refLine * step(0.5f, frac(p.y * 34.0f + 0.15f));   // 断续，别和实线混成一片

        // 剪影之外丢掉；只有参考虚线经过的像素也保留（否则参考根本画不出来）
        const float covFace = saturate(0.5f - dFace / aa);
        const float covEye  = max(saturate(0.5f - dE0 / aa), saturate(0.5f - dE1 / aa));
        // [临时诊断] 方片自身的边界（p 在 ±0.47..0.5 之间）：看它在屏幕上是不是正方形
        const float borderP = step(0.470f, max(abs(p.x), abs(p.y)));
        float cov     = max(max(covFace, covEye), max(refMask * 0.75f, borderP));
        if (cov <= 0.001f) discard;

        // ---- 上色：三块纯色，眼压在脸上面 ----
        float3 col = C_PD_SKIN;
        if (dE0 < 0.0f || dE1 < 0.0f) col = C_PD_EYE;
        const float lineFace = 1.0f - saturate(abs(dFace) / (2.4f * aa));
        const float lineEye  = 1.0f - saturate(abs(min(dE0, dE1)) / (1.8f * aa));
        col = lerp(col, C_PD_LINE, max(lineFace, lineEye) * 0.85f);
        col = lerp(col, C_PD_REF, refMask * 0.85f);

        // ---- 控制点圆点：脸 4 角 + 两眼各 3 点，全是投影后的真实位置 ----
        const float2 cps[10] =
        {
            fTL, fTR, fBR, fBL, e0A, e0B, e0C, e1A, e1B, e1C
        };
        float dotCov = 0.0f;
        for (int i = 0; i < 10; ++i)
            dotCov = max(dotCov, saturate(0.5f - (length(p - cps[i]) - 0.0085f) / aa));
        col = lerp(col, C_PD_DOT, dotCov);

        const float dCamP = length(cEyePos.xyz - input.wPos);
        const float fogP  = saturate((dCamP - FOG_START) / (FOG_END - FOG_START));
        col = FogMix(col, input.wPos, fogP);
        col = lerp(col, float3(0.0f, 1.0f, 0.0f), borderP);
        return float4(saturate(col), cov);
    }

    // ===== 色块角色（material==12）：一张距离场图集拼出整个角色 =====
    // 图集是"自描述"的：RGB = 这一层的纯色，A = 这一层轮廓的有符号距离（0.5=边缘，±band 截断）。
    // 一块 quad、一次 draw call：片元里按 28 层从后往前逐层采一次，alpha 与墨线都由 A 推出来。
    // 好处是没有 28 次 draw call、没有共面深度打架、层序完全由循环决定（改顺序只改 for 的下标）。
    if (cMaterial.x > 11.5f && cMaterial.x < 12.5f)
    {
        // 三视图版：图集按"视图"分区，每个视图 LPV 格（0=正面、1=绕左45°、2=绕左90°）。
        // cProbe.x 选视图、cProbe.y 是否水平镜像（左右对称靠镜像省一半美术）。
        const int   COLS = 32, ROWS = 32, LPV = 320;
        const float CW = 320.0f, CH = 480.0f, BAND = 3.0f;
        const float3 C_INK = float3(0.07f, 0.055f, 0.10f);

        int vi = (int)floor(cProbe.x + 0.5f);
        if (vi < 0) vi = 0;
        if (vi > 2) vi = 2;
        const int VIEW_BASE = vi * LPV;
        // cProbe.y 的 bit0 = 镜像、bit1 = 预烘最终图（CUTEKALI_SDFFINAL=1）
        const int viewFlags = (int)floor(cProbe.y + 0.5f);
        const bool bMirror = (viewFlags & 1) != 0;
        const bool bFinal  = (viewFlags & 2) != 0;

        // 方片 uv：v=0 在脚底（Model_PaperDoll 的约定），图集里 v=0 在画布顶端 → 翻一下
        float2 uv = float2(bMirror ? (1.0f - input.uv.x) : input.uv.x, 1.0f - input.uv.y);

        // 自检：cProbe.z < -0.5 时直接把 uv 画成颜色（红=u、绿=v），用来判断缩窄是几何还是采样坐标
        if (cProbe.z < -0.5f) return float4(input.wPos * 0.5f + 0.5f, 1.0f);   // 自检：R/B=right 轴, G=sx/4

        // ---- 仰视：真投影反解（和 material 11 同一套公式，见 ProbeProj 的反函数）----
        // 屏幕点 → 平面上的点，采样坐标跟着走；φ 由 [ / ] 控制，和探针共用 g_probePitch。
        if (cProbe.z > 0.05f)
        {
            const float D = cProbe.x, sinP = cProbe.y, cosP = cProbe.z;
            // 平面坐标：x ∈ [-0.25, 0.25]（方片宽 0.5）、y ∈ [-0.5, 0.5]（身高 1）
            const float x = (uv.x - 0.5f) * 0.5f;
            const float y = uv.y - 0.5f;

            // 平面上下两端的投影值（Ys = y·cosφ·D/(D + y·sinφ)）：只拿它定"退一步"的缩放
            const float yt = 0.5f * cosP * D / max(D + 0.5f * sinP, 1e-3f);
            const float yb = -0.5f * cosP * D / max(D - 0.5f * sinP, 1e-3f);
            const float yc = (yt + yb) * 0.5f;
            const float span = max(yt - yb, 1e-3f);          // φ=0 时 = cosφ... 归一化后正好 1

            // 屏幕(归一化) → 投影坐标 → 平面坐标（真反解，不是缩放）
            const float Ys = y * span + yc;
            const float den = max(cosP * D - Ys * sinP, 1e-3f);
            const float yy = Ys * D / den;
            const float xx = (x * span) * (D + yy * sinP) / D;

            uv = clamp(float2(xx / 0.5f + 0.5f, yy + 0.5f), 0.001f, 0.999f);
        }

        if (bFinal)
        {
            // 预烘最终图（CUTEKALI_SDFFINAL=1）：640×960、每视图一格，颜色/墨线/AA 全部离线算好，一次采样
            // 分件模式（viewFlags bit2）：图集换成 paperdoll_atlas.png，2×2 里塞 body/arm/sash 三层，
            // 层号走 cProbe.w；手臂那层先绕肩枢轴在"cell 像素"空间里旋转，再采样。
            // 采样坐标：分件模式直接用 CPU 按 json 填好的图集矩形；老路径仍按视图选 2×2 的某一格。
            // 旋转已经在顶点里做完（见 vs_main 的 bit2 分支），这里不该再碰 uv，否则几何与采样各转一次。
            float2 cellUv;
            if ((viewFlags & 4) != 0)
                cellUv = pdRect.xy + uv * pdRect.zw;
            else
                cellUv = (uv + float2((vi == 1) ? 1.0f : 0.0f, (vi == 2) ? 1.0f : 0.0f)) * 0.5f;
                        // 这里用隐式 LOD 就够了：图集是 num_levels = 1（无 mip 链），采样器 max_lod = 0，
            // 两个条件叠加后硬件把 LOD 钳在 0，等价于 SampleLevel(...,0)。详见文档 §20。
            const float4 s = albedoTex.Sample(albedoSamp, cellUv);
            if (s.a < 0.02f) discard;
            return float4(FogMix(s.rgb, input.wPos, 0.0f), s.a);   // 关雾时 legacyT=0 → 原样返回
        }

        // 一个屏幕像素跨多少「cell 像素」：直接取自采样坐标的导数，仰视拉伸时它自动变，线宽也就自动均匀
        const float g = max(max(fwidth(uv.x) * CW, fwidth(uv.y) * CH), 0.6f);
        const float2 cellSize = float2(1.0f / COLS, 1.0f / ROWS);

        float3 col = float3(0.0f, 0.0f, 0.0f);
        float  cov = 0.0f;
        // 每视图实际层数不一样（215 / 240 / 165），没画的格子是 A=0，而 A=0 在这套编码里
        // 代表「离轮廓很远、在内部」→ 会被当成不透明纯黑画上去。层数必须由 cProbe.w 传进来。
        int nL = (int)floor(cProbe.w + 0.5f);
        if (nL < 1 || nL > LPV) nL = LPV;
        for (int i = 0; i < nL; ++i)
        {
            const int idx = VIEW_BASE + i;
            const int cx = idx % COLS, cy = idx / COLS;
            const float2 cellUV = float2((float)cx, (float)cy) * cellSize;
            const float4 s = albedoTex.Sample(albedoSamp, cellUV + uv * cellSize);

            const float d   = (s.a - 0.5f) * 2.0f * BAND;   // cell 像素下的有符号距离
            const float a   = saturate(0.5f - d / g);       // 抗锯齿：边缘 1 屏幕像素过渡
            if (a <= 0.0f) continue;

            const float ink = saturate(1.0f - abs(d) / (1.2f * g));
            col = lerp(col, lerp(s.rgb, C_INK, ink * 0.55f), a);
            cov = cov + a * (1.0f - cov);
        }

        if (cov < 0.02f) discard;                            // 透明像素不写深度，别在背后戳个洞
        return float4(FogMix(col, input.wPos, 0.0f), cov);
    }

    // ===== 补面层（material==13）：正片背后 8cm 的第二块竖直板 =====
    // 第一版把"下巴底 / 裙内衬 / 帽檐内侧"三片单独烘在图集尾部，结果是一小条浮在空中的色带，
    // 跟轮廓对不上（手描的坐标不可能是精确轮廓）。改成更符合"纸板"的做法：
    //   同一块图集、同一套 202 层，原样再画一遍，但整体压成暗色 —— 它就成了这块纸板的"背面/厚度"。
    // 因为深度上真的退后了，平视时被正片严丝合缝挡住；仰视时向下错开 → 从轮廓底下露出一圈暗边，
    // 视觉上就是"从下往上看到的内侧"，而且永远贴着真实轮廓，不会飘。
    // 不画墨线：暗面再描边会糊成一团黑。
    if (cMaterial.x > 12.5f && cMaterial.x < 13.5f)
    {
        // 图集是三视图分区（32×32、每视图 320 格），"背面"必须用和正片同一个视图，
        // 否则平视时会露馅。选视图同样走 cProbe.x / cProbe.y。
        const int   COLS = 32, ROWS = 32, LPV = 320;
        const float CW = 320.0f, CH = 480.0f, BAND = 3.0f;
        const float3 C_BACK = float3(0.30f, 0.24f, 0.30f);   // 纸板背面：偏冷偏紫的暗调

        int vi = (int)floor(cProbe.x + 0.5f);
        if (vi < 0) vi = 0;
        if (vi > 2) vi = 2;
        const int VIEW_BASE = vi * LPV;
        // cProbe.y 的 bit0 = 镜像、bit1 = 预烘最终图（CUTEKALI_SDFFINAL=1）
        const int viewFlags = (int)floor(cProbe.y + 0.5f);
        const bool bMirror = (viewFlags & 1) != 0;
        const bool bFinal  = (viewFlags & 2) != 0;
        // probe.z = 可见度：平视（相机不在下方）就整片不画，否则 2cm 视差会在轮廓上留一圈暗边
        if (cProbe.z < 1e-4f) discard;

        float2 uv = float2(bMirror ? (1.0f - input.uv.x) : input.uv.x, 1.0f - input.uv.y);
        if (bFinal)
        {
            // 补面层同样读预烘最终图，只压暗（和正片同一格，保证严格重合）
            const float2 base = float2((vi == 1) ? 1.0f : 0.0f, (vi == 2) ? 1.0f : 0.0f);
            const float4 s = albedoTex.Sample(albedoSamp, (uv + base) * 0.5f);
            if (s.a < 0.02f) discard;
            return float4(FogMix(lerp(s.rgb, C_BACK, 0.70f), input.wPos, 0.0f), s.a);
        }
        const float g = max(max(fwidth(uv.x) * CW, fwidth(uv.y) * CH), 0.6f);
        const float2 cellSize = float2(1.0f / COLS, 1.0f / ROWS);

        float  cov = 0.0f;
        float3 col = float3(0.0f, 0.0f, 0.0f);
        int nL2 = (int)floor(cProbe.w + 0.5f);
        if (nL2 < 1 || nL2 > LPV) nL2 = LPV;
        for (int i = 0; i < nL2; ++i)
        {
            const int idx2 = VIEW_BASE + i;
            const int cx = idx2 % COLS, cy = idx2 / COLS;
            const float2 cellUV = float2((float)cx, (float)cy) * cellSize;
            const float4 s = albedoTex.Sample(albedoSamp, cellUV + uv * cellSize);

            const float d = (s.a - 0.5f) * 2.0f * BAND;
            const float a = saturate(0.5f - d / g);
            if (a <= 0.0f) continue;
            col = lerp(col, lerp(s.rgb, C_BACK, 0.70f), a);
            cov = cov + a * (1.0f - cov);
        }
        // 内侧带（帽檐内侧/下巴底/裙内衬）暂时停用：图集改成分视图之后原来的 202..204 格
        // 已经被 v45 的层占掉，那三格要重新烘到图集尾部的空区（720..722）才能再画。
        if (cov < 0.02f) discard;
        return float4(FogMix(col, input.wPos, 0.0f), cov);
    }

    // ===== 帧图示例（material==14）：把 PNG 帧图集里 pdRect 指定的那一格原样贴出来 =====
    // 不吃光照 / 雾 / 阴影，只做一次取样 —— 目的就是验证"图集一格 = 一张图，换格 = 换图"。
    // pdRect 由 CPU 端按当前帧号算好（x,y = 格子左下角，z,w = 格子宽高的归一化尺寸）。
    if (cMaterial.x > 13.5f && cMaterial.x < 14.5f)
    {
        float2 cellUv = pdRect.xy + input.uv * pdRect.zw;
        float4 frameCol = albedoTex.Sample(albedoSamp, cellUv);
        if (frameCol.a < 0.02f) discard;            // 透明背景：裁掉，别写深度
        // 原色直出。注：早前一度以为这里要 .bgr 抵消，实为抓图脚本把 BGRA 当 RGB 读导致的假象，勿再加回来。
        return float4(frameCol.r, frameCol.g, frameCol.b, frameCol.a);
    }

    // ===== 卡通材质（material==7）：赛璐璐着色 =====
    // 和 PBR/Phong 并行的第三条路：光照切成"亮面 / 暗面"两块硬台阶，不吃法线贴图、不吃连续高光衰减，
    // 再叠一圈轮廓光 + 一小块纯白高光。轮廓描边不在这里做，由单独的 vs_outline/ps_outline 外扩 pass 负责。
    if (cMaterial.x > 6.5f && cMaterial.x < 7.5f)
    {
        float3 Nt = normalize(input.wNormal);        // 平法线：要干净的明暗分界
        float3 Vt = normalize(cEyePos.xyz - input.wPos);
        float3 Lt = normalize(cLightPos.xyz - input.wPos);

        // 阴影也走二值：和光照台阶对齐，不然暗面上叠加软阴影会糊成第三阶
        float sh = 1.0f;
        float4 lc = mul(float4(input.wPos, 1.0f), cLightVP);
        float3 lndc = lc.xyz / max(lc.w, 1e-4f);
        float2 suv = lndc.xy * 0.5f + 0.5f;
        if (suv.x >= 0.0f && suv.x <= 1.0f && suv.y >= 0.0f && suv.y <= 1.0f)
        {
            if (lndc.z > shadowTex.Sample(shadowSamp, suv).r + 0.0025f) sh = 0.0f;
        }

        // 「黑体」：底子压到接近纯黑，只保留贴图紫斑的极弱起伏；明暗两阶都压得很深
        float3 baseToon = saturate(albedoTex.Sample(albedoSamp, input.uv).rgb * 0.55f + 0.006f);

        float nl   = saturate(dot(Nt, Lt));
        float band = smoothstep(0.42f, 0.50f, nl) * sh;    // 只留 1~2 像素的过渡，避免硬边抖锯齿

        float3 shadowCol = baseToon * float3(0.30f, 0.30f, 0.45f);  // 暗面：几乎纯黑，带一点冷紫
        float3 lightColT = baseToon * float3(1.15f, 1.10f, 1.25f);  // 亮面也很深，只比暗面提一档
        float3 col = lerp(shadowCol, lightColT, band);

        // 「亮边」：方块模型的每个面法线是常量，面内没法做渐变，所以亮边只在近乎侧对相机的
        // 那一溜窄面上出现 —— 正好当轮廓高光用；真正的细亮线由描边 pass 的亮色副本负责
        float rim = 1.0f - saturate(dot(Nt, Vt));
        col += float3(0.72f, 0.84f, 1.00f) * smoothstep(0.72f, 0.84f, rim) * 0.35f;

        // 高光只留一小块纯白（step 而不是 pow 衰减）
        float3 Ht = normalize(Lt + Vt);
        float sp = pow(saturate(dot(Nt, Ht)), 40.0f);
        col += float3(1.0f, 1.0f, 1.0f) * step(0.80f, sp) * 0.35f * sh;

        col = LinearToSRGB(saturate(col));

        float dCam = length(cEyePos.xyz - input.wPos);
        float fogT = saturate((dCam - FOG_START) / (FOG_END - FOG_START));
        col = FogMix(col, input.wPos, fogT);
        return float4(col, 1.0f);
    }

    // ===== 角色赛璐璐（material==9）：贴图原色 + 两阶硬光 + 冷色轮廓光 + 小块硬高光 =====
    // 给外部导入的二次元角色用：不吃视差/法线贴图，不吃连续高光衰减，
    // 明暗切成硬台阶（MMD 的 toon 观感），再加一圈冷色轮廓光和一小块纯白高光。
    // 描边由 vs_outline/ps_outline 外扩壳负责（墨线 + 亮边两层）。
    if (cMaterial.x > 8.5f && cMaterial.x < 9.5f)
    {
        float4 texC = albedoTex.Sample(albedoSamp, input.uv);
        if (texC.a < 0.35f) discard;                       // 睫毛/眉毛这类 alpha 边直接抠掉

        float3 baseC = saturate(texC.rgb);
        float3 Nc9 = normalize(input.wNormal);
        float3 Vc9 = normalize(cEyePos.xyz - input.wPos);
        float3 Lc9 = normalize(cLightPos.xyz - input.wPos);

        // 阴影也走二值，和光照台阶对齐，否则暗面上再叠软阴影会糊成第三阶
        float shc = 1.0f;
        float4 lcc = mul(float4(input.wPos, 1.0f), cLightVP);
        float3 lndc = lcc.xyz / max(lcc.w, 1e-4f);
        float2 suv9 = lndc.xy * 0.5f + 0.5f;
        if (suv9.x >= 0.0f && suv9.x <= 1.0f && suv9.y >= 0.0f && suv9.y <= 1.0f)
            if (lndc.z > shadowTex.Sample(shadowSamp, suv9).r + 0.0025f) shc = 0.0f;

        float nl9 = saturate(dot(Nc9, Lc9));

        // ---------- 三渲二 NPR 混合（cNpr.x=1）：和上面那套二值赛璐璐并列的一条路 ----------
        // 参照实测的 LastBreath 角色特征做的，不是拍脑袋：
        //   ① 软 toon ramp：三档但边界有 0.2 的过渡宽度 → 直方图连续，不是两峰夹一谷的硬赛璐璐
        //   ② 固定 ambient 下限：暗面永远还有 cNpr.y 的环境光，不会跌到黑
        //   ③ 暗侧几乎不改色相：只在暗面轻微冷偏，亮面回正（实测参考角色色相只漂 ~11%）
        //   ④ 高光是软带不是纯白小块：幂次降到 16、过阈后按 smoothstep 渐入
        if (cNpr.x > 0.5f)
        {
            // cNpr.z = 台阶过渡宽度：0.03 是几乎硬切的三阶，0.2 是几乎连续的软渐变
            float bw = max(cNpr.z, 0.005f);
            float b1 = smoothstep(0.30f - bw, 0.30f + bw, nl9);
            float b2 = smoothstep(0.62f - bw, 0.62f + bw, nl9);
            float ramp = 0.28f + 0.36f * b1 + 0.36f * b2;    // 0.28 / 0.64 / 1.00 三档
            ramp *= lerp(0.62f, 1.0f, shc);                  // 阴影压一档，但不归零

            float3 shadeTint = lerp(float3(0.96f, 0.96f, 1.05f), float3(1.0f, 1.0f, 1.0f),
                                    saturate(ramp * 1.4f));
            float floorC = saturate(cNpr.y);
            float3 colN;

            if (cNpr2.x > 0.5f)
            {
                // ramp 图集接管整条曲线：u = N·L（阶梯形状、floor、暗部色相全烘在图里，改美术不用改代码），
                // v = 分区行。行 0~3 逐像素复刻上面那套解析式（cNpr2.x=1，用来证明换贴图无损），
                // 行 4~7 是作者版（cNpr2.x=2）：四阶 + 分区色相。分区按图集象限判，不额外传材质 ID。
                // 阴影因子在采样后乘（旧式是乘在 ramp 上，两者只有 shc<1 时有差别，而角色不吃阴影图）。
                float rowQ = (input.uv.x > 0.5f ? 1.0f : 0.0f) + (input.uv.y > 0.5f ? 2.0f : 0.0f);
                float row = rowQ + (cNpr2.x > 1.5f ? 4.0f : 0.0f);
                float2 ruv = float2(nl9, (row + 0.5f) / 8.0f);
                colN = baseC * rampTex.Sample(rampSamp, ruv).rgb * lerp(0.62f, 1.0f, shc);
            }
            else
            {
                colN = baseC * shadeTint * (floorC + (1.0f - floorC) * saturate(ramp));
            }

            // 轮廓光：比硬赛璐璐那版弱一半，用宽过渡，避免把边缘烧成一圈白线
            // （试过按 alpha 权重单独收薄纱的 rim：只值 0.002~0.003 的饱和度，已回退，别再加这个分支）
            float rimN = 1.0f - saturate(dot(Nc9, Vc9));
            colN += float3(0.55f, 0.72f, 1.00f) * smoothstep(0.70f, 0.96f, rimN) * 0.16f;

            // 软高光带：旧版是"幂次 16 + 0.30~0.72 过阈"，实测只覆盖 1~2 像素、加法层改动几乎量不出来；
            // cNpr.w=1 时同时把带拓宽（幂次 8、0.10~0.60）并提到 0.26，才看得出"加法层"到底值不值。
            // 层次差异：旧 = 乘 ramp（暗部等于没有高光）；新 = 只按阴影图轻压，不随 ramp 衰减
            // （参照 StarRail / NonToon：ramp 是乘法层，高光是加法层，两者不互相乘）
            float3 Hn = normalize(Lc9 + Vc9);
            float spRaw = saturate(dot(Nc9, Hn));
            float spN, specAmp, specGate;
            if (cNpr.w > 0.5f)
            {
                spN = smoothstep(0.10f, 0.60f, pow(spRaw, 8.0f));
                specAmp = 0.26f;
                specGate = lerp(0.55f, 1.0f, shc);
            }
            else
            {
                spN = smoothstep(0.30f, 0.72f, pow(spRaw, 16.0f));
                specAmp = 0.18f;
                specGate = ramp;
            }
            colN += float3(1.0f, 0.99f, 0.97f) * spN * specAmp * specGate;

            float3 colNs = LinearToSRGB(saturate(colN));
            float dCamN = length(cEyePos.xyz - input.wPos);
            float fogN = saturate((dCamN - FOG_START) / (FOG_END - FOG_START));
            return float4(FogMix(colNs, input.wPos, fogN), 1.0f);
        }

        float bandC = smoothstep(0.34f, 0.44f, nl9) * shc;

        float3 shadowC = baseC * float3(0.58f, 0.56f, 0.76f);   // 暗面：压一档并向冷紫偏
        float3 lightC  = baseC * float3(1.12f, 1.06f, 1.00f);   // 亮面：略提亮、微暖
        float3 colC = lerp(shadowC, lightC, bandC);

        // 轮廓光：边缘一带冷白，二次元角色常见的描边内侧亮线
        float rimC = 1.0f - saturate(dot(Nc9, Vc9));
        colC += float3(0.55f, 0.72f, 1.00f) * smoothstep(0.62f, 0.86f, rimC) * 0.30f;

        // 硬高光：一小块纯白（step 而不是 pow 衰减）
        float3 Hc9 = normalize(Lc9 + Vc9);
        float spC = pow(saturate(dot(Nc9, Hc9)), 28.0f);
        colC += float3(1.0f, 0.98f, 0.94f) * step(0.72f, spC) * 0.30f * bandC;

        colC = LinearToSRGB(saturate(colC));

        float dCamC = length(cEyePos.xyz - input.wPos);
        float fogC = saturate((dCamC - FOG_START) / (FOG_END - FOG_START));
        colC = FogMix(colC, input.wPos, fogC);
        return float4(colC, 1.0f);
    }

    // ===== 卡通草 / 植被（material==8）：赛璐璐色阶 + alpha 抠形 =====
    // 草是画面里面积最大的东西，走"动漫绿"：色块干净、明暗切成硬台阶，暗面偏冷青、亮面偏黄绿，
    // 不吃视差 / 法线贴图 / 连续高光。交叉面片（高草丛、矮草丛）必须自己 discard 掉透明像素，
    // 否则一片片方块壳会糊在草叶上；实心草方块的墨线由 vs_outline 外扩壳单独负责。
    // 额外一条：cMaterial.y>0.5 的是"世界地面顶面"（shape 23），它同时盖住草格和泥格，
    // 草/泥交界在下面按世界等值线逐像素切（见 TerrainNoise），不再受 1 格量化限制。
    if (cMaterial.x > 7.5f && cMaterial.x < 8.5f)
    {
        float4 texG = albedoTex.Sample(albedoSamp, input.uv);
        if (texG.a < 0.5f) discard;                     // 草叶以外全透明 → 直接丢

        float3 Ng = normalize(input.wNormal);
        float3 Vg = normalize(cEyePos.xyz - input.wPos);
        float3 Lg = normalize(cLightPos.xyz - input.wPos);

        // 阴影也走二值：和明暗台阶对齐，软阴影叠上来只会糊成第三阶
        float sg = 1.0f;
        float4 lc = mul(float4(input.wPos, 1.0f), cLightVP);
        float3 lndc = lc.xyz / max(lc.w, 1e-4f);
        float2 suv = lndc.xy * 0.5f + 0.5f;
        if (suv.x >= 0.0f && suv.x <= 1.0f && suv.y >= 0.0f && suv.y <= 1.0f)
            if (lndc.z > shadowTex.Sample(shadowSamp, suv).r + 0.0025f) sg = 0.0f;

        // 提饱和：把离灰度的分量往外拉一点，贴图里的土黄噪点会被压回绿。
        // 颜色取 LOD 1.2 的 mip（细噪点先糊掉），alpha 仍用 LOD 0（叶缘要干净），
        // 这样"平涂色块 + 硬边草叶"两不耽误。
        float3 baseG = saturate(albedoTex.SampleLevel(albedoSamp, input.uv, 1.2f).rgb);
        float  gLum  = dot(baseG, float3(0.299f, 0.587f, 0.114f));
        baseG = saturate(gLum + (baseG - gLum) * 1.35f);

        // ---- 地面顶面（cMaterial.y>0.5，只有 shape 23 置位）：草 / 泥 / 金按世界等值线切 ----
        // 这一套网格同时盖住草格、泥格、金格。格类型是 CPU 按格中心采一次场函数定的，边界被量化到格线上；
        // 这里按世界 XZ 逐像素重算同一个场函数，n 越过阈值的地方才是真边界 → 出来的是一条曲线。
        // 只在"贴图归属"上切：明暗台阶 / 量化仍走下面同一套，三片地的明暗口径因此保持一致。
        // 土色 / 金色都不掺上面那个绿推子（会把土黄、金色拉成橘色），所以混的是未处理的贴图色。
        // 金阈值比泥高（0.735 > 0.580），金区是泥区的子集，所以先铺土再压金，顺序不能反。
        float goldT = 0.0f;                    // 0 = 草/泥，1 = 金；后面明暗台阶要按它换一套倍率
        if (cMaterial.y > 0.5f)
        {
            const float kDirtTopT = 0.580f;    // 和 World_Stream.h 的 DIRT_NOISE_T 是同一个数
            const float kDirtEdge = 0.008f;    // 过渡宽度（噪声单位）：≈ 屏幕上 1~3 像素，够硬但不抖
            const float kGoldTopT = 0.735f;    // 和 World_Stream.h 的 GOLD_NOISE_T 是同一个数
            const float kGoldEdge = 0.008f;

            float dTop = length(cEyePos.xyz - input.wPos);
            float lodT = saturate((dTop - 16.0f) / 24.0f);   // 16 米内全精度，40 米外把高频那层抹平
            float nT   = TerrainNoise(input.wPos.xz, lodT);

            float dirtT = smoothstep(kDirtTopT - kDirtEdge, kDirtTopT + kDirtEdge, nT);
            if (dirtT > 0.0f)
            {
                float3 dirtC = saturate(mixTex.SampleLevel(mixSamp, input.uv, 1.2f).rgb);
                baseG = lerp(baseG, dirtC, dirtT);
            }

            goldT = smoothstep(kGoldTopT - kGoldEdge, kGoldTopT + kGoldEdge, nT);
            if (goldT > 0.0f)
            {
                float3 goldC = saturate(goldMixTex.SampleLevel(goldMixSamp, input.uv, 1.2f).rgb);
                baseG = lerp(baseG, goldC, goldT);
            }
        }

        float ng    = saturate(dot(Ng, Lg));
        float bandG = smoothstep(0.44f, 0.50f, ng) * sg;    // 1~2 像素过渡，避免硬边抖锯齿

        float3 darkG  = baseG * float3(0.34f, 0.46f, 0.58f);  // 暗部：偏冷青（动漫草影是蓝绿）
        float3 midG   = baseG * float3(0.64f, 0.76f, 0.58f);  // 中间调：本来的绿
        float3 lightG = baseG * float3(0.98f, 1.00f, 0.78f);  // 亮部：偏黄绿

        float3 colG = lerp(midG, lightG, bandG);              // 受光面 / 背光面
        colG = lerp(colG, darkG, 1.0f - sg);                  // 落进阴影整块压成冷青暗部

        // 金色单独一套明暗倍率：上面那套绿推子（亮部偏黄绿、暗部偏青）会把金压成黄绿，
        // 换成中性的暖倍率，三阶台阶的观感和草/泥保持一致，但金色仍是金色。
        if (goldT > 0.0f)
        {
            float3 colAu = lerp(baseG * float3(0.78f, 0.71f, 0.56f),
                                baseG * float3(1.00f, 0.97f, 0.86f), bandG);
            colAu = lerp(colAu, baseG * float3(0.48f, 0.42f, 0.52f), 1.0f - sg);   // 阴影：偏紫褐
            colG = lerp(colG, colAu, goldT);
        }

        // 叶片内描边：贴图四周 alpha 掉下去的地方压暗 → 每根草叶自带一圈细墨线。
        // 地面图集 alpha 全是 1，五次采样都不会触发，所以实心方块不受影响。
        float2 texSize; albedoTex.GetDimensions(texSize.x, texSize.y);
        float2 opx = 1.6f / max(texSize, float2(1.0f, 1.0f));
        float aR = albedoTex.Sample(albedoSamp, input.uv + float2(opx.x, 0.0f)).a;
        float aL = albedoTex.Sample(albedoSamp, input.uv - float2(opx.x, 0.0f)).a;
        float aU = albedoTex.Sample(albedoSamp, input.uv + float2(0.0f, opx.y)).a;
        float aD = albedoTex.Sample(albedoSamp, input.uv - float2(0.0f, opx.y)).a;
        if (min(min(aR, aL), min(aU, aD)) < 0.5f)
            colG *= float3(0.30f, 0.42f, 0.26f);               // 叶缘一圈深绿墨线

        colG = LinearToSRGB(saturate(colG));
        // 色阶量化：把贴图里的细噪点压成 8 档色块 —— 观感从"真实草皮"变成"动漫平涂"。
        // 在 sRGB 之后量化，各档视觉间距才均匀；方块接缝（贴图里的 2px 暗边）依然保留
        colG = floor(colG * 8.0f + 0.5f) / 8.0f;

        float dCamG = length(cEyePos.xyz - input.wPos);
        float fogG = saturate((dCamG - FOG_START) / (FOG_END - FOG_START));
        colG = FogMix(colG, input.wPos, fogG);
        return float4(colG, 1.0f);
    }

    // ===== 实体块面道具 / 植被（material==15）：硬边低模 + 两阶赛璐璐，不吃贴图 / 法线 / 视差 / 连续高光 =====
    // 石头的"细节"全在几何里：网格是逐三角形拆开的（每面法线各自不同），
    // N·L 直接把一颗石头切成几块色 —— 所以这里不需要任何贴图噪声，
    // 只需要 2 阶 + 暗面偏蓝紫 / 亮面偏暖 + 一圈弱轮廓光。
    // 基础色走 cMaterial.yzw（CPU 按实例传），不同石头靠它拉开色差，贴图不用换。
    if (cMaterial.x > 14.5f && cMaterial.x < 15.5f)
    {
        // ---------- material 15 家族：实体块面道具（石头/木头/陶瓷/铁件）----------
        // 共同点：闭合网格、不吃贴图、硬面法线、二值台阶、外扩墨线、per-instance 基础色。
        // 差异只靠 cNpr2.z（变体号，由 Common.h 的 inst.variant 填）切参数表 —— 不再为每样道具新开材质 ID。
        //   vr=0 石头：2 阶，暗偏冷蓝、亮偏暖，哑光
        //   vr=1 木头：2 阶，暗偏暖褐、亮偏黄，几乎没有高光（木头是散的）
        //   vr=2 陶器：3 阶（亮面上再加一道更亮的高光台），高光窄而亮，轮廓光偏暖
        //   vr=3 铁件：2 阶，暗偏青灰，高光块最大、最硬，轮廓光最强（金属靠反光读质感）
        //   vr=4 树叶：2 阶 + 背光透光，暗面偏冷青、亮面偏黄绿，无高光（见 Model_Tree.h）
        int vr = (int)(cNpr2.z + 0.5f);

        float loR = 0.42f, hiR = 0.50f;                       // 2 阶台阶的边界
        float3 dkR = float3(0.38f, 0.43f, 0.64f);             // 暗面乘子（天光反弹色）
        float3 ltR = float3(1.06f, 1.02f, 0.95f);             // 亮面乘子（阳光色）
        float3 rimColR = float3(0.62f, 0.74f, 1.00f);
        float rimAmtR = 0.12f;
        float specThrR = 0.86f, specPowR = 48.0f, specAmtR = 0.08f;
        float hi3R = 0.0f;                                    // 第三阶（陶器的亮面台）强度
        if (vr == 1)       // 木头：更早起暗、暖褐、弱高光
        {
            loR = 0.30f; hiR = 0.36f;
            dkR = float3(0.46f, 0.38f, 0.34f); ltR = float3(1.08f, 1.00f, 0.86f);
            rimAmtR = 0.07f; rimColR = float3(0.90f, 0.82f, 0.70f);
            specThrR = 0.90f; specPowR = 18.0f; specAmtR = 0.04f;
        }
        else if (vr == 2)  // 陶器：三阶 + 强高光
        {
            loR = 0.44f; hiR = 0.50f;
            dkR = float3(0.50f, 0.54f, 0.66f); ltR = float3(1.10f, 1.09f, 1.04f);
            rimAmtR = 0.16f; rimColR = float3(1.00f, 0.97f, 0.90f);
            specThrR = 0.78f; specPowR = 72.0f; specAmtR = 0.24f;
            hi3R = 0.14f;
        }
        else if (vr == 3)  // 铁件：硬高光 + 强轮廓
        {
            loR = 0.36f; hiR = 0.42f;
            dkR = float3(0.32f, 0.38f, 0.52f); ltR = float3(1.12f, 1.10f, 1.06f);
            rimAmtR = 0.20f; rimColR = float3(0.78f, 0.86f, 1.00f);
            // 0.88/22 的锥太窄：130 面的低模上没有面能稳定落进去，高光块变成"看光位运气"。
            // 放宽到 0.75/12：锥能罩住 1~2 个面，任何光位都有一块实打实的反光片，边界仍然是 step 硬切。
            specThrR = 0.75f; specPowR = 12.0f; specAmtR = 0.34f;
        }
        else if (vr == 4)  // 树叶：暗冷青 / 亮黄绿，完全哑光，另加一道背光透光
        {
            // 台阶边界故意比草（material 8 的 0.44/0.50）抬高一档：
            // 叶团是球状闭合网格，法线朝上的面本来就多，边界放低整棵树会一片死亮。
            loR = 0.46f; hiR = 0.52f;
            // 暗面比草再深一档（0.26/0.36/0.50）：树冠是球状闭合网格，朝上的面本来就多，
            // 暗面不给足的话整棵树在实机上是一坨发白的浅绿（第一版 0.34/0.46/0.58 就是这个结果）
            dkR = float3(0.26f, 0.36f, 0.50f); ltR = float3(0.96f, 1.00f, 0.74f);
            rimAmtR = 0.00f;                       // 叶缘不要轮廓光：和外扩墨线会叠成白边
            specThrR = 0.99f; specPowR = 8.0f; specAmtR = 0.00f;   // 树叶不该有硬高光点
        }
        else if (vr == 5)  // 枯木：亮面暖灰白 / 暗面冷灰（B 反超），边界往亮面移
        {
            // 边界比 vr=1 木头晚（0.30/0.36 → 0.38/0.44）：枯枝细、法线四散，
            // 边界压太低会有大半根枝条掉进暗面，远看就是一根黑棍
            loR = 0.38f; hiR = 0.44f;
            // 暗面 B 反超是本档的关键：纯等值灰量化完像水泥管，
            // 让暗面偏冷、亮面偏暖，两阶之间有色温差，才读得出"死掉的木头"
            // 第二版把冷调压得更狠（0.42/0.38/0.44 → 0.36/0.36/0.50）：
            // 白骨化的 tint 本身偏暖 (0.68,0.63,0.55)，乘旧值出来是 (0.286,0.239,0.242) ——
            // B 只反超 0.003，实机上根本看不出冷灰，还是一整根暖褐木棍
            dkR = float3(0.36f, 0.36f, 0.50f); ltR = float3(1.08f, 1.02f, 0.92f);
            rimAmtR = 0.09f; rimColR = float3(0.88f, 0.90f, 0.98f);
            specThrR = 0.95f; specPowR = 10.0f; specAmtR = 0.02f;   // 枯木没有漆面，几乎不反光
        }

        float3 baseR = cMaterial.yzw;
        if (baseR.r + baseR.g + baseR.b < 0.06f) baseR = float3(0.62f, 0.63f, 0.66f);  // 没传就用中性灰
        baseR = saturate(baseR);

        float3 Nr = normalize(input.wNormal);                 // 面法线（flat 网格，每个面各不相同）
        float3 Vr = normalize(cEyePos.xyz - input.wPos);
        float3 Lr = normalize(cLightPos.xyz - input.wPos);

        // 阴影也走二值：和 2 阶台阶对齐，软阴影叠上来会糊出第三阶
        float sr = 1.0f;
        float4 lcr = mul(float4(input.wPos, 1.0f), cLightVP);
        float3 lndcr = lcr.xyz / max(lcr.w, 1e-4f);
        float2 suvr = lndcr.xy * 0.5f + 0.5f;
        if (suvr.x >= 0.0f && suvr.x <= 1.0f && suvr.y >= 0.0f && suvr.y <= 1.0f)
            if (lndcr.z > shadowTex.Sample(shadowSamp, suvr).r + 0.0025f) sr = 0.0f;

        float nlr = saturate(dot(Nr, Lr));
        // 边界都是 1~2 像素过渡：硬边但不抖锯齿，和 material 7 / 8 同一口径
        float bandR = smoothstep(loR, hiR, nlr) * sr;

        float3 colR = lerp(baseR * dkR, baseR * ltR, bandR);
        // 陶器的第三阶：只在最亮的受光面再抬一道，读起来是"釉面反白"，不是第二道阴影
        if (hi3R > 0.0f)
            colR += baseR * float3(1.00f, 0.99f, 0.95f) * smoothstep(0.80f, 0.84f, nlr) * hi3R * sr;

        // 树叶背光透光：叶团是球状闭合网格，朝相机那一面大半是背光的，
        // 不给透光的话整棵树冠会压成一块冷青，和草地上那片暖绿完全脱节。
        // 用 (-N·L) 的硬台阶抬色而不是 pow 衰减 —— 三渲二要的是块面，不是柔和的次表面渐变。
        if (vr == 4)
        {
            float backR = saturate(dot(-Nr, Lr));
            colR += baseR * float3(0.62f, 0.80f, 0.30f) * smoothstep(0.30f, 0.62f, backR) * 0.30f;
        }

        // 枯木（vr=5）的两件事：断口漂白 + 朝上的面长苔藓。
        //   断口：建模时把断口三角形的 uv.x 写成 1（这个家族本来完全不吃 uv，
        //        通道空着，正好拿来当"MASK"。不这么做就得为断口再开一个实例/材质，
        //        因为一个 ModelInstance 只有一个 tint）。
        //   苔藓：只有朝上的面长（N.y > 0.55），越靠近地面越厚，高处干枯不长。
        if (vr == 5)
        {
            float cutR = saturate(input.uv.x);
            // 断口本身也要吃台阶：亮面茬子偏米白、暗面仍是灰 —— 直接把 colR 提亮会丢形
            float3 cutColR = lerp(baseR * dkR, baseR * ltR, bandR);
            // 断口色不再写死米白：炭化的树断口也发白就成了"骨白帽"，一眼假。
            // 按 tint 的明度在"米白茬"和"自身提亮 35%"之间插值 —— 暗色的树断口跟着暗。
            const float lumR = dot(baseR, float3(0.33f, 0.33f, 0.34f));
            float3 boneR = lerp(baseR * 1.35f, float3(0.88f, 0.84f, 0.74f), saturate(lumR * 2.0f));
            cutColR = lerp(cutColR, boneR, 0.80f);
            colR = lerp(colR, cutColR, cutR * 0.92f);

            // 苔藓：按"离地高度"长，不按法线长（树干侧面的法线是水平的，纯 N.y 判定等于不长苔；
            // 第一版就是这么写的，实机一架树只有断口泛绿）。
            // 颜色不直接乘绿（乘色会把亮面弄脏），而是把同一台阶的"绿版"另算一份再混：
            // baseR 偏暖灰，× (0.46,0.98,0.42) 之后正好是苔藓那种偏黄的绿，
            // 而且保留了两级台阶 —— 苔藓区照样有明暗分界，不会糊成一片绿。
            // 衰减放宽到 2 米（0.50 的斜率）：3~3.8 米高的实例上，1.25 米就收干的话
            // 苔藓只剩脚下几十像素，远看等于没有（实机两轮才量出来）。
            float hR = saturate(1.0f - (input.wPos.y + 0.70f) * 0.50f);   // 1 = 草皮，0 = 2 米高
            float upR = 0.70f + 0.30f * saturate((Nr.y - 0.30f) * 2.5f);   // 朝上的面再多给一点
            float mossR = pow(hR, 1.2f) * upR * (1.0f - cutR) * 0.85f;
            float3 mossColR = lerp(baseR * dkR, baseR * ltR, bandR) * float3(0.46f, 0.98f, 0.42f);
            colR = lerp(colR, mossColR, mossR);
        }

        // 轮廓光：只在掠射边缘一窄条，强度按变体给
        float rimR = 1.0f - saturate(dot(Nr, Vr));
        colR += rimColR * smoothstep(0.72f, 0.88f, rimR) * rimAmtR;

        // 高光：一小块硬点（step 而不是 pow 衰减），暗面不给 —— 只有受光面才有反光点
        float3 Hr = normalize(Lr + Vr);
        colR += float3(1.0f, 0.99f, 0.96f) * step(specThrR, pow(saturate(dot(Nr, Hr)), specPowR)) * specAmtR * bandR;

        colR = LinearToSRGB(saturate(colR));
        float dCamR = length(cEyePos.xyz - input.wPos);
        float fogR = saturate((dCamR - FOG_START) / (FOG_END - FOG_START));
        return float4(FogMix(colR, input.wPos, fogR), 1.0f);
    }

    // 1. 构造世界空间 TBN 基向量
    float3 N = normalize(input.wNormal);
    float3 T = normalize(input.wTangent);
    T = normalize(T - N * dot(T, N)); // 把切线投影到切平面，与法线正交
    float3 B = normalize(cross(N, T));

    // 2. 视差映射：把世界视线变到切线空间，按高度偏移 UV（单步 Parallax Mapping）
    float3 Vworld = normalize(cEyePos.xyz - input.wPos);
    float3 Vt = float3(dot(Vworld, T), dot(Vworld, B), dot(Vworld, N));
    float height = heightTex.Sample(heightSamp, input.uv).r;
    // 抬高 Vt.z 下限，避免掠射角下除以接近 0 的视线分量把偏移放大
    float vz = max(Vt.z, 0.25f);
    float2 parallaxOffset = (Vt.xy / vz) * (height - 0.5f) * cParallax.x;
    // 哑光材质（草方块这类平面）：关掉视差，避免 UV 偏移把采样拉出图集子区域
    if (cMaterial.x > 2.5f) parallaxOffset = float2(0.0f, 0.0f);
    // 钳制偏移向量长度，兜底防 UV 飘飞
    float maxOff = cParallax.y;
    float offLen = length(parallaxOffset);
    if (offLen > maxOff) parallaxOffset *= maxOff / offLen;
    float2 uvPar = input.uv + parallaxOffset;

    // 3. 用偏移后的 UV 采样反照率 / 法线贴图，再解码到 [-1,1] 转世界空间法线
    float4 albedo = albedoTex.Sample(albedoSamp, uvPar);

    // ===== 植被材质（material==4）：Alpha 裁剪 =====
    // 高草丛这类交叉面片靠贴图 alpha 抠出草叶形状。alpha < 0.5 直接 discard：
    // 空白区既不写深度也不参与混合，正交的那另一片面片就不会被挡出一个矩形洞。
    if (cMaterial.x > 3.5f && cMaterial.x < 4.5f)
    {
        if (albedoTex.Sample(albedoSamp, input.uv).a < 0.5f) discard;
    }

    float3 nMap = normalTex.Sample(normalSamp, uvPar).rgb * 2.0f - 1.0f;
    nMap = normalize(nMap);
    float3 Nx = normalize(T * nMap.x + B * nMap.y + N * nMap.z);
    // 哑光材质（草方块）：不吃法线贴图扰动，保持平法线 → 方块面干净、不出现波浪起伏
    if (cMaterial.x > 2.5f) Nx = N;

    // ===== 自发光材质（material==2）：跳过全部光照/阴影，直接输出基础色 × 强度 =====
    // 用于末影人眼睛这类"自己会亮"的面片；不受法线、阴影、环境光影响
    // 苦力怕爆前闪白复用这条路径：z = 白化比（0=原肤色，1=纯白）、y = 不透明度（淡出用）
    if (cMaterial.x > 1.5f && cMaterial.x < 2.5f)
    {
        float3 eBase = lerp(albedo.rgb, float3(1.0f, 1.0f, 1.0f), saturate(cMaterial.z));
        float3 eCol = saturate(eBase * max(cMaterial.w, 1.0f));
        eCol = LinearToSRGB(eCol);
        return float4(eCol, saturate(cMaterial.y));
    }

    // 4. PBR 参数：粗糙度/金属度贴图 R 通道 × 实例标量；F0 由金属度在电介质 0.04 与反照率间混合
    float roughMap = roughnessTex.Sample(roughnessSamp, uvPar).r;
    float metalMap = metallicTex.Sample(metallicSamp, uvPar).r;
    float rough = clamp(roughMap * cPbr.x, 0.04f, 1.0f);
    float metal = clamp(metalMap * cPbr.y, 0.0f, 1.0f);
    float3 F0 = lerp(float3(0.04f, 0.04f, 0.04f), albedo.rgb, metal);

    // 4. Phong 光照（世界空间）：扰动后的法线 + 点光源 + 视线方向
    float3 lightPos   = cLightPos.xyz;
    float3 lightColor = cLightColor.rgb;
    float3 eyePos     = cEyePos.xyz;
    float exposure   = cParams.x;
    float ambient     = cParams.y;
    float specStrength = cParams.z;
    float shininess   = cParams.w;
    // 材质 3 = 哑光（草方块这类"别出白高光"的表面）：整体关掉高光项
    if (cMaterial.x > 2.5f) specStrength = 0.0f;

    float3 toLight = lightPos - input.wPos;
    float dist = length(toLight);
    float3 L = toLight / max(dist, 1e-4f);

    float NdotL = saturate(dot(Nx, L));

    // 衰减：1 / (k0 + k1*d + k2*d^2)，距离越远越暗
    float atten = 1.0f / (1.0f + 0.06f * dist + 0.02f * dist * dist);

    // 漫反射
    float3 diffuse = lightColor * NdotL * atten;

    // 镜面高光（Phong）：反射向量 R 与视线 V 的夹角，乘光泽度幂次
    float3 V = normalize(eyePos - input.wPos);
    float3 R = reflect(-L, Nx);
    float NdotR = saturate(dot(R, V));
    float spec = specStrength * pow(NdotR, shininess) * atten;
    float3 specular = lightColor * spec;

    // ---- 阴影贴图：世界位置→光源裁剪空间，与深度图比较（1=照亮, 0=遮挡） ----
    float4 lightClip = mul(float4(input.wPos, 1.0f), cLightVP);
    float3 lightNDC = lightClip.xyz / lightClip.w;
    float2 shadowUV = lightNDC.xy * 0.5f + 0.5f;
    float shadowFactor = 1.0f;
    if (shadowUV.x >= 0.0f && shadowUV.x <= 1.0f &&
        shadowUV.y >= 0.0f && shadowUV.y <= 1.0f)
    {
        float mapDepth = shadowTex.Sample(shadowSamp, shadowUV).r;
        float bias = 0.0025f; // 深度偏差，抑制阴影条纹（acne）
        if (lightNDC.z > mapDepth + bias) shadowFactor = 0.0f;
    }

    // ---- 聚光灯（左上，锥形）：与点光叠加 ----
    float3 spotPos  = cSpotPos.xyz;
    float3 spotDir  = cSpotDir.xyz;
    float3 toSpot   = spotPos - input.wPos;
    float spotDist  = length(toSpot);
    float3 Ls       = toSpot / max(spotDist, 1e-4f);   // 片元→灯
    float3 lightToFrag = -Ls;                          // 灯→片元
    float cone = saturate(dot(lightToFrag, spotDir));
    float spotFactor = smoothstep(cSpotCone.y, cSpotCone.x, cone); // 外锥→内锥 0→1
    float attenSpot = 1.0f / (1.0f + 0.06f * spotDist + 0.02f * spotDist * spotDist) * spotFactor;

    float NdotLs = saturate(dot(Nx, Ls));
    float3 diffuseSpot = lightColor * NdotLs * attenSpot * cSpotCone.z * shadowFactor;

    float3 Rs = reflect(-Ls, Nx);
    float NdotRs = saturate(dot(Rs, V));
    float specSpot = specStrength * pow(NdotRs, shininess) * attenSpot * cSpotCone.z * shadowFactor;
    float3 specularSpot = lightColor * specSpot;

    // ---- PBR 直接光：点光 + 聚光（聚光带阴影），Cook-Torrance GGX ----
    float3 LoPoint = DirectPBR(Nx, V, L, atten, lightColor, albedo.rgb, F0, rough, metal);
    float spotAttenPBR = attenSpot * cSpotCone.z * shadowFactor;
    float3 LoSpot  = DirectPBR(Nx, V, Ls, spotAttenPBR, lightColor, albedo.rgb, F0, rough, metal);

    // 环境项（无 IBL）：弱环境漫反射 + 程序化镜面反射；粗糙度越高反射越弱、越糊
    float3 Fenv = FresnelSchlick(max(dot(Nx, V), 0.0f), F0);
    float3 Rref = reflect(-V, Nx);
    float3 envRef = ProceduralEnv(Rref) * Fenv * (0.30f + 0.70f * (1.0f - rough));
    // 哑光材质（草方块）：压掉环境镜面反射、环境漫反射打折，避免整片被白光洗成水泥色
    if (cMaterial.x > 2.5f) { envRef = float3(0.0f, 0.0f, 0.0f); ambient *= 0.55f; }
    float3 LoAmbient = albedo.rgb * ambient * (1.0f - metal) + envRef;

    // 暗侧弱补光：方向光，无阴影、无距离衰减，只补漫反射压暗分界（冷白，金属面不补漫反射）
    float3 Lf = normalize(cFillLight.xyz);
    float NdotLf = saturate(dot(Nx, Lf));
    float3 fillCol = float3(0.85f, 0.90f, 1.0f);
    float3 LoFill = albedo.rgb * fillCol * NdotLf * cFillLight.w * (1.0f - metal);

    float3 lit = LoAmbient + LoPoint + LoSpot + LoFill;
    lit *= exposure; // 曝光调节
    lit = TonemapACES(lit); // 色调映射：高光压回动态范围，压住地板/墙面死白
    lit = LinearToSRGB(lit); // 输出 gamma：线性色值编码到 sRGB 供显示器显示

    // ---- 线性雾：远处渐隐到天空地平线色，让 50×50 地块的边化进天空（近处完全不受影响）----
    // CUTEKALI_VOLFOG=1 时这里换成 8 步体积积分（见 VolFogApply），否则逐像素和旧版一致
    {
        float dCam = length(cEyePos.xyz - input.wPos);
        float fogT = saturate((dCam - FOG_START) / (FOG_END - FOG_START));
        lit = FogMix(lit, input.wPos, fogT);
    }

    // ===== 史莱姆（material==18）：半透明果冻 =====
    // 不吃贴图 / 不吃法线贴图：颜色全部来自实例 tint（cMaterial.yzw）。
    // 形状语言仍和三渲二一致（两阶硬光 + 一小块硬高光点），额外拿两个"果冻"信号：
    //   ① 中心厚、边缘薄：不透明度随掠射角升高，边缘自然变实 —— 等于用 alpha 当墨线；
    //   ② 掠射角一圈窄亮边 = 表面张力那种反光，再往外压深一圈收住轮廓。
    // 绘制端由 Common.h 的 CreateTransparentPipeline 保证：不写深度、只画前半壳、最后一批画。
    if (cMaterial.x > 17.5f && cMaterial.x < 18.5f)
    {
        float3 Ns = normalize(N);                            // 平滑法线（果冻表面要连续）
        float3 Vs = normalize(cEyePos.xyz - input.wPos);
        float NdV = saturate(dot(Ns, Vs));                   // 1 = 正对相机（路径最长 = 最厚）

        float3 baseS = cMaterial.yzw;                        // 实例色（青绿果冻）
        float bandS = step(0.42f, NdotL);                     // 两阶硬光：暗面 / 亮面
        float3 dkS = baseS * float3(0.46f, 0.58f, 0.80f);    // 暗面偏冷蓝（天光反弹色）
        float3 ltS = baseS * float3(1.12f, 1.10f, 1.00f);    // 亮面偏暖
        float3 colS = lerp(dkS, ltS, bandS);

        // 内部厚度：正对相机的那块最"厚" → 颜色更饱和；掠射边缘偏亮偏透
        float coreS = pow(NdV, 2.0f);
        colS *= lerp(1.10f, 0.88f, coreS);

        // 透光：薄的地方多透一点冷色上来（果冻的次表面感，纯常数项，不采样）
        colS += baseS * float3(0.10f, 0.26f, 0.24f) * (1.0f - coreS) * 0.7f;

        float rimS = 1.0f - NdV;
        colS += float3(0.80f, 1.00f, 0.96f) * smoothstep(0.60f, 0.86f, rimS) * 0.34f;   // 表面张力亮边
        colS *= 1.0f - smoothstep(0.88f, 0.99f, rimS) * 0.50f;                          // 最外圈压深

        float3 Hs = normalize(L + Vs);
        colS += float3(1.0f, 1.0f, 0.98f) * step(0.88f, pow(saturate(dot(Ns, Hs)), 36.0f)) * 0.38f * bandS;

        colS = LinearToSRGB(saturate(colS * exposure * 0.80f));
        float dCamS = length(cEyePos.xyz - input.wPos);
        float fogS = saturate((dCamS - FOG_START) / (FOG_END - FOG_START));
        colS = FogMix(colS, input.wPos, fogS);

        // 不透明度：中心 0.46（看得见里面的眼白和地面）/ 边缘 0.92（掠射穿过路径长，看着"实"）
        float aS = lerp(0.92f, 0.46f, coreS);
        return float4(colS, aS);
    }

    // ===== 玻璃材质：Schlick 菲涅尔 + 程序化环境反射（仅 material==1） =====
    if (cMaterial.x > 0.5f && cMaterial.x < 1.5f)
    {
        float3 Ng = normalize(input.wNormal);
        float3 Vg = normalize(eyePos - input.wPos);
        float3 Rg = reflect(-Vg, Ng);

        // 程序化环境：反射方向朝上→天空(地平线→天顶)，朝下→地面深灰
        float skyT = saturate(Rg.y);
        float3 skyZenith  = float3(0.55f, 0.70f, 0.90f);
        float3 skyHorizon = float3(0.85f, 0.88f, 0.92f);
        float3 groundCol  = float3(0.12f, 0.12f, 0.14f);
        float3 envCol = (Rg.y >= 0.0f)
            ? lerp(skyHorizon, skyZenith, skyT)
            : lerp(skyHorizon, groundCol, saturate(-Rg.y));
        envCol *= 0.85f + 0.15f * (Rg.x * Rg.x + Rg.z * Rg.z);

        // Schlick 菲涅尔：掠射角反射占比高，正视角透射占比高
        float F0 = cMaterial.y;
        float NdV = saturate(dot(Ng, Vg));
        float F = F0 + (1.0f - F0) * pow(1.0f - NdV, 5.0f);

        // 透射底色：淡青玻璃，只保留很弱的漫反射
        float3 tint = float3(0.75f, 0.92f, 0.95f);
        float3 baseCol = tint * (ambient + diffuse * 0.25f + diffuseSpot * 0.25f);

        // 反射/透射混合，再叠加强镜面高光（玻璃亮点清晰）
        float3 glassCol = envCol * F + baseCol * (1.0f - F);
        glassCol += specular + specularSpot;
        glassCol *= exposure;
        glassCol = TonemapACES(glassCol);
        glassCol = LinearToSRGB(glassCol);
        return float4(glassCol, 0.35f);
    }

    return float4(lit, 1.0f);
}





