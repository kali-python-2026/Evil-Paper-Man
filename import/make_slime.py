"""生成史莱姆（第一只怪物）→ assets/slime_body.glb + assets/slime_eye.glb

做法（史莱姆要"果冻"而不是"石头"，所以和 make_rock.py 的口径正好相反）：
  1) icosphere(subdivisions=3) = 642 顶点 / 1280 三角形
  2) 三轴造型：竖直压扁 → 下半部外扩（坐着的水滴）→ 顶部轻微鼓起 → 一圈低频噪声
  3) 底部切平：z 低于阈值的地方压成接近一片的底面，史莱姆才是"瘫在地上"
  4) **不拆边**、shade_smooth → 平滑法线（果冻表面要连续，硬边会让赛璐璐台阶碎成一片片）
  5) 球面 UV（身体不吃贴图，但 Vertex 结构要有 uv，切线反算才不退化）
  6) 眼球单独一个 GLB：icosphere(subdivisions=2)，同样的平滑口径

运行：
  & "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" -b -P make_slime.py
"""
import bpy, bmesh, math, random, os
from mathutils import Vector, noise

OUT_DIR = r"D:\Evil Luce\x64\Release\assets"
SEED = 20261207


def clear_scene():
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    for me in list(bpy.data.meshes):
        bpy.data.meshes.remove(me, do_unlink=True)


def spherical_uv(bm, uv_layer):
    for f in bm.faces:
        for loop in f.loops:
            p = loop.vert.co.copy()
            u = 0.5 + math.atan2(p.y, p.x) / math.tau
            vv = 0.5 + math.asin(max(-1.0, min(1.0, p.z / max(p.length, 1e-6)))) / math.pi
            loop[uv_layer].uv = (u, vv)


def normalize_to_unit(bm):
    """X/Y 居中、底面贴 z=0、最高点归一到 z=1（大小交给实例 scale）"""
    mnx = min(v.co.x for v in bm.verts); mxx = max(v.co.x for v in bm.verts)
    mny = min(v.co.y for v in bm.verts); mxy = max(v.co.y for v in bm.verts)
    mnz = min(v.co.z for v in bm.verts); mxz = max(v.co.z for v in bm.verts)
    cx, cy = (mnx + mxx) * 0.5, (mny + mxy) * 0.5
    h = max(mxz - mnz, 1e-6)
    for v in bm.verts:
        v.co.x = (v.co.x - cx) / h
        v.co.y = (v.co.y - cy) / h
        v.co.z = (v.co.z - mnz) / h


def export_glb(path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.export_scene.gltf(
        filepath=path,
        export_format='GLB',
        use_selection=True,
        export_apply=True,
        export_normals=True,
        export_texcoords=True,
        export_yup=True,
        export_materials='NONE',
    )


clear_scene()

# ================================================================ 1. 身体
bm = bmesh.new()
bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1.0)
bm.verts.ensure_lookup_table()

for v in bm.verts:
    p = v.co.copy()
    z0 = p.z                                   # -1..1

    # 下半部外扩：越靠底越宽，坐在地上不显尖
    f = 1.0 + 0.20 * (1.0 - z0) * 0.5
    p.x *= f
    p.y *= f

    # 竖直压扁：整体高度降到 0.82，墩墩的
    p.z = z0 * 0.82

    # 顶部轻微鼓起：中心一小块往上凸，读起来是"果冻被自重压出的圆顶"
    if z0 > 0.0:
        rad2 = p.x * p.x + p.y * p.y
        p.z += 0.10 * math.exp(-rad2 * 2.6) * z0

    # 一圈低频噪声：轮廓有点起伏但不是一颗碎土豆
    rad = math.sqrt(p.x * p.x + p.y * p.y)
    if rad > 1e-6:
        d = noise.noise(Vector((p.x * 1.7, p.y * 1.7, p.z * 1.7))) * 0.045
        p.x += p.x / rad * d
        p.y += p.y / rad * d
        p.z += d * 0.6

    # 平底：低于阈值的一段快速向平面收（不是压成一片死平，留一点点弧）
    if p.z < -0.55:
        p.z = -0.55 + (p.z + 0.55) * 0.18

    v.co = p

bm.normal_update()
normalize_to_unit(bm)

# 平滑法线：整个身体共享顶点、不拆边
for f in bm.faces:
    f.smooth = True

uv_layer = bm.loops.layers.uv.new("UVMap")
spherical_uv(bm, uv_layer)

me = bpy.data.meshes.new("SlimeBodyMesh")
bm.to_mesh(me)
bm.free()
for poly in me.polygons:
    poly.use_smooth = True            # 果冻：平滑着色

ob = bpy.data.objects.new("SlimeBody", me)
bpy.context.collection.objects.link(ob)
bpy.select_all_select = None
for o in bpy.data.objects:
    o.select_set(o is ob)
bpy.context.view_layer.objects.active = ob

tris = sum(len(p.vertices) - 2 for p in me.polygons)
export_glb(os.path.join(OUT_DIR, "slime_body.glb"))
print("[slime] body verts=%d tris=%d" % (len(me.vertices), tris))

# ================================================================ 2. 眼球
bm2 = bmesh.new()
bmesh.ops.create_icosphere(bm2, subdivisions=2, radius=1.0)
bm2.normal_update()
normalize_to_unit(bm2)
for f in bm2.faces:
    f.smooth = True
uv_layer2 = bm2.loops.layers.uv.new("UVMap")
spherical_uv(bm2, uv_layer2)

me2 = bpy.data.meshes.new("SlimeEyeMesh")
bm2.to_mesh(me2)
bm2.free()
for poly in me2.polygons:
    poly.use_smooth = True

ob2 = bpy.data.objects.new("SlimeEye", me2)
bpy.context.collection.objects.link(ob2)
for o in bpy.data.objects:
    o.select_set(o is ob2)
bpy.context.view_layer.objects.active = ob2

export_glb(os.path.join(OUT_DIR, "slime_eye.glb"))
print("[slime] eye verts=%d tris=%d" % (len(me2.vertices), sum(len(p.vertices) - 2 for p in me2.polygons)))
print("[slime] -> %s" % OUT_DIR)
