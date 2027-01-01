"""Shared helpers for all world scripts. Units: metres, Z up, +Y is north.

Unreal receives centimetres, Z up, with Y mirrored: (x, y, z) m -> (100x, -100y, 100z).
"""
import json
import math
import os

import bpy
from mathutils import Matrix, Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
EXPORT = os.path.join(ROOT, "art-source", "export", "world")
NOTES = os.path.join(ROOT, "_bmad-output", "welt-modelle")


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    return scene


def material(name, color, roughness=0.7, metallic=0.0, emission=0.0):
    mat = bpy.data.materials.get(name)
    if mat:
        return mat
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    mat.use_nodes = True
    bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = (*color, 1)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    if emission:
        bsdf.inputs["Emission Color"].default_value = (*color, 1)
        bsdf.inputs["Emission Strength"].default_value = emission
    return mat


def mesh_object(name, verts, faces, materials=(), face_materials=None):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([tuple(v) for v in verts], [], faces)
    for mat in materials:
        mesh.materials.append(mat)
    if face_materials:
        mesh.polygons.foreach_set("material_index", face_materials)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def triangles(obj):
    return sum(len(p.vertices) - 2 for p in obj.data.polygons)


def export_fbx(path, name, lods, hulls):
    """Write one static mesh. lods: objects from fine to coarse. hulls: (verts, faces) in metres.

    Everything is written in centimetres with identity transforms, so Unreal needs no import scale.
    """
    scene = bpy.context.scene
    old_scale = scene.unit_settings.scale_length
    scene.unit_settings.scale_length = 0.01
    to_cm = Matrix.Scale(100, 4)
    made = []

    def add(obj_name, data, parent=None):
        old = bpy.data.objects.get(obj_name)
        if old:
            old.name = obj_name + "_src"
        obj = bpy.data.objects.new(obj_name, data)
        scene.collection.objects.link(obj)
        obj.parent = parent
        made.append(obj)
        return obj

    group = None
    if len(lods) > 1:
        group = add(name, None)
        group["fbx_type"] = "LodGroup"
    for i, lod in enumerate(lods):
        data = lod.data.copy()
        data.transform(to_cm @ lod.matrix_world)
        add(f"{name}_LOD{i}" if group else name, data, group)
    base = f"{name}_LOD0" if group else name
    for i, (verts, faces) in enumerate(hulls):
        data = bpy.data.meshes.new("hull")
        data.from_pydata([tuple(Vector(v) * 100) for v in verts], [], faces)
        add(f"UCX_{base}_{i:03d}", data)
    bpy.ops.object.select_all(action="DESELECT")
    for obj in made:
        obj.select_set(True)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"MESH", "EMPTY"},
        axis_forward="Y", axis_up="Z", apply_scale_options="FBX_SCALE_NONE",
        use_mesh_modifiers=False, mesh_smooth_type="FACE", use_tspace=False,
        bake_anim=False, use_custom_props=False, path_mode="STRIP", use_metadata=False,
    )
    for obj in made:
        data = obj.data
        bpy.data.objects.remove(obj)
        if data:
            bpy.data.meshes.remove(data)
    for obj in bpy.data.objects:
        if obj.name.endswith("_src"):
            obj.name = obj.name[:-4]
    scene.unit_settings.scale_length = old_scale
    return os.path.getsize(path)


def write_json(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, indent=1)
        f.write("\n")


def camera(scene, location, target, lens=24, ortho=None):
    cam = bpy.data.cameras.new("cam")
    obj = bpy.data.objects.new("cam", cam)
    scene.collection.objects.link(obj)
    obj.location = location
    obj.rotation_euler = (Vector(target) - Vector(location)).to_track_quat("-Z", "Y").to_euler()
    cam.lens = lens
    cam.clip_end = 2000
    if ortho:
        cam.type = "ORTHO"
        cam.ortho_scale = ortho
    scene.camera = obj
    return obj
