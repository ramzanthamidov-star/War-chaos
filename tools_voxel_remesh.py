"""Blender headless voxel remesh: fuses leaky photogrammetry scan shells into
solid watertight meshes so the decimation pipeline can simplify them.
Usage: blender -b -P tools_voxel_remesh.py -- src.glb dst.glb voxel_size"""
import bpy, sys

argv = sys.argv[sys.argv.index('--') + 1:]
src, dst, voxel = argv[0], argv[1], float(argv[2])

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)

objs = [o for o in bpy.context.scene.objects if o.type == 'MESH']
for o in list(objs):
    n = o.name.lower()
    if any(k in n for k in ('plane', 'floor', 'ground', 'mine', 'crew')):
        bpy.data.objects.remove(o, do_unlink=True)
        objs.remove(o)

bpy.ops.object.select_all(action='DESELECT')
for o in objs:
    o.select_set(True)
bpy.context.view_layer.objects.active = objs[0]
bpy.ops.object.join()
obj = bpy.context.view_layer.objects.active

obj.data.remesh_voxel_size = voxel
obj.data.remesh_voxel_adaptivity = 0.0
bpy.ops.object.voxel_remesh()

bpy.ops.export_scene.gltf(filepath=dst, export_format='GLB', export_yup=True)
print("VOXEL-REMESH-DONE")
