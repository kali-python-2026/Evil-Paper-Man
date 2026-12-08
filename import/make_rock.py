"""生成一颗低模硬边石头 → x64/Release/assets/rock.glb

做法（都是为了让 NPR 石头"有面可读"）：
  1) icosphere(subdivisions=2) = 42 顶点 / 80 三角形：面数正好落在 20~60 三角的上限附近
  2) 三轴非等比缩放 + 顶点沿法线做 3 个八度的噪声位移 → 去掉球感
  3) 三次随机平面剪切（bisect_plane）→ 切出几块大的锐利斜面，这是动漫石头的"画出来的面"
  4) 压平底面：z 低于阈值的地方向 -0.55 收，石头才是"坐"在地上
  5) 全部拆边（split_edges）+ shade_flat → 每个三角形自带面法线，导进引擎不会被平滑成塑料球
  6) 球面投影铺一份 UV（石头不吃贴图，但 Vertex 结构要有 uv，切线反算才不退化）

运行：
  & "C:\\Program Files\\Blender Foundation\\Blender 5.2\\blender.exe" -b -P make_rock.py
"""
import bpy, bmesh, math, random, os
from mathutils import Vector, noise

OUT_DIR = r"D:\Evil Luce\x64\Release\assets"
OUT_GLB = os.path.join(OUT_DIR, "rock.glb")
SEED = 20261207

# ---------------------------------------------------------------- 清场
for ob in list(bpy.data.objects):
    bpy.data.objects.remove(ob, do_unlink=True)
for me in list(bpy.data.meshes):
    bpy.data.meshes.remove(me, do_unlink=True)

rng = random.Random(SEED)

# ---------------------------------------------------------------- 1. 基础球
bm = bmesh.new()
bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)

# ---------------------------------------------------------------- 2. 造型：非等比 + 噪声
# 三轴缩放把球压成"宽扁的墩子"，后续切面才有地方落
sx, sy, sz = 1.10, 0.90, 1.00
for v in bm.verts:
    v.co.x *= sx
    v.co.y *= sy
    v.co.z *= sz

# 沿法线做多八度位移：低频定大形，高频给一点点爆边
bm.normal_update()
for v in bm.verts:
    n = v.normal.copy()
    p = v.co.copy()
    d = (noise.noise(Vector(p * 1.15)) * 0.30 +      # 大形
         noise.noise(Vector(p * 2.40)) * 0.13 +      # 中
         noise.noise(Vector(p * 4.80)) * 0.05)       # 小
    v.co += n * d

# ---------------------------------------------------------------- 3. 切面
# 随机平面切 3 刀：只切不补，切掉的半边直接删（bisect_plane + clear_outer）
for i in range(3):
    ang = rng.uniform(0, math.tau)
    tilt = rng.uniform(-0.5, 0.5)
    nrm = Vector((math.cos(ang), math.sin(ang), tilt)).normalized()
    # 平面中心落在壳上，切下去就是一块大斜面
    extremes = [v.co.dot(nrm) for v in bm.verts]
    rst = max(bm.verts, key=lambda vv: vv.co.dot(nrm)).co.copy()
    co = rst * 0.72 + Vector((rng.uniform(-0.15, 0.15),
                              rng.uniform(-0.15, 0.15),
                              rng.uniform(-0.15, 0.15)))
    geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
    bmesh.ops.bisect_plane(bm, geom=geom, plane_co=co, plane_no=nrm,
                           clear_inner=False, clear_outer=True)
    bm.verts.ensure_lookup_table()
    if len(bm.verts) < 8:      # 切太狠就退回上一刀之前，保证还有实体
        break

# ---------------------------------------------------------------- 3b. 补洞
# bisect 会留下开口（开口的那侧就是"看穿"的黑洞，不是石头该有的样子）。
# 用一圈平面把边界缝上：缝出来的正是一块大平面，正好当"切出来的斜面"用。
boundary = [e for e in bm.edges if len(e.link_faces) == 1]
if boundary:
    bmesh.ops.holes_fill(bm, edges=boundary, sides=0)

# ---------------------------------------------------------------- 4. 压平底面
zmin = min(v.co.z for v in bm.verts)
floor = zmin + (max(v.co.z for v in bm.verts) - zmin) * 0.10   # 底面留 10% 高度做墩
for v in bm.verts:
    if v.co.z < floor:
        t = (floor - v.co.z) / max(floor - zmin, 1e-6)
        v.co.z = floor - t * 0.08          # 往下压扁，不是压成一片死平

# 统一归位：X/Y 居中、底面贴 z=0（glTF 导出时 Z 会转成 Y）
mnx = min(v.co.x for v in bm.verts); mxx = max(v.co.x for v in bm.verts)
mny = min(v.co.y for v in bm.verts); mxy = max(v.co.y for v in bm.verts)
mnz = min(v.co.z for v in bm.verts)
cx, cy = (mnx + mxx) * 0.5, (mny + mxy) * 0.5
for v in bm.verts:
    v.co.x -= cx
    v.co.y -= cy
    v.co.z -= mnz

# ---------------------------------------------------------------- 5. 拆边 + flat
bmesh.ops.split_edges(bm, edges=bm.edges[:])
bm.normal_update()

# ---------------------------------------------------------------- 6. 球面 UV
uv_layer = bm.loops.layers.uv.new("UVMap")
for f in bm.faces:
    fn = f.normal.copy()
    for loop in f.loops:
        p = loop.vert.co.copy()
        u = 0.5 + math.atan2(p.y, p.x) / math.tau
        vv = 0.5 + math.asin(max(-1.0, min(1.0, p.z / max(p.length, 1e-6)))) / math.pi
        loop[uv_layer].uv = (u, vv)

me = bpy.data.meshes.new("RockMesh")
bm.to_mesh(me)
bm.free()

for poly in me.polygons:
    poly.use_smooth = False        # 硬边：flat shading

ob = bpy.data.objects.new("Rock", me)
bpy.context.collection.objects.link(ob)
bpy.context.view_layer.objects.active = ob
ob.select_set(True)

# ---------------------------------------------------------------- 导出
os.makedirs(OUT_DIR, exist_ok=True)
bpy.ops.export_scene.gltf(
    filepath=OUT_GLB,
    export_format='GLB',
    use_selection=True,
    export_apply=True,
    export_normals=True,
    export_texcoords=True,
    export_yup=True,
    export_materials='NONE',
)

tris = sum(len(p.vertices) - 2 for p in me.polygons)
print("[rock] verts=%d tris=%d -> %s" % (len(me.vertices), tris, OUT_GLB))
