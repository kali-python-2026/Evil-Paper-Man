"""给 rock.glb 出一张 512 预览图，确认剪影/切面像石头（EEVEE，平光）"""
import bpy, math, os
from mathutils import Vector

GLB = r"D:\Evil Luce\x64\Release\assets\rock.glb"
OUT = r"D:\Evil Luce\import\rock_preview.png"

for ob in list(bpy.data.objects):
    bpy.data.objects.remove(ob, do_unlink=True)

bpy.ops.import_scene.gltf(filepath=GLB)
ob = [o for o in bpy.data.objects if o.type == 'MESH'][0]

# 相机：3/4 侧上视角
cam_data = bpy.data.cameras.new("Cam")
cam = bpy.data.objects.new("Cam", cam_data)
bpy.context.collection.objects.link(cam)
d = 6.4
cam.location = (d * 0.62, -d * 0.72, d * 0.34)
dirv = Vector((0, 0, 0.30)) - cam.location
cam.rotation_euler = dirv.to_track_quat('-Z', 'Y').to_euler()
cam_data.lens = 52
bpy.context.scene.camera = cam

# 灯：一盏方向性主光 + 环境
light_data = bpy.data.lights.new("Sun", type='SUN')
light_data.energy = 3.2
light = bpy.data.objects.new("Sun", light_data)
bpy.context.collection.objects.link(light)
light.rotation_euler = (math.radians(52), 0, math.radians(38))

world = bpy.data.worlds.new("W")
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.28, 0.33, 0.40, 1)
world.node_tree.nodes["Background"].inputs[1].default_value = 0.75
bpy.context.scene.world = world

# 地面
bpy.ops.mesh.primitive_plane_add(size=6, location=(0, 0, 0))
gp = bpy.context.object
mat = bpy.data.materials.new("G")
mat.use_nodes = True
mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.22, 0.26, 0.20, 1)
gp.data.materials.append(mat)

sc = bpy.context.scene
for eng in ('BLENDER_EEVEE_NEXT', 'BLENDER_EEVEE', 'BLENDER_WORKBENCH'):
    try:
        sc.render.engine = eng
        break
    except Exception:
        continue
sc.render.resolution_x = 512
sc.render.resolution_y = 512
sc.render.film_transparent = False
sc.render.filepath = OUT
bpy.ops.render.render(write_still=True)
print("[rock] preview ->", OUT)
