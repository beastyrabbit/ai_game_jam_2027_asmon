"""One fixed camera position, two fields of view. A projected court behind our 3D runner."""

from pathlib import Path
import bpy, sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "lib"))
import blkit as bk, rigkit

args = sys.argv[sys.argv.index("--") + 1 :]
out = Path(args[0]).resolve()
out.mkdir(exist_ok=True, parents=True)
quick = "quick" in args
bpy.ops.wm.open_mainfile(filepath=str(HERE.parents[1] / "beetles/beetle_runner.blend"))
scene = bpy.context.scene
arm = bpy.data.objects["Armature"]
rigkit.play(arm, bpy.data.actions["ChargeWarn"])
scene.frame_set(10)
bk.studio(
    (960, 540) if quick else (1920, 1080),
    samples=10 if quick else 30,
    bg=(0.38, 0.42, 0.49),
    strength=0.84,
    sun=4.8,
)
scene.render.image_settings.file_format = "OPEN_EXR"
scene.render.image_settings.color_depth = "16"
photo = bpy.data.images.load(str(HERE.parents[2] / "_bmad-output/concept-art-welt/03-innenhof.webp"))
# A single camera projection on the floor and rear wall keeps the concept perspective.
floor = bpy.data.objects["floor"]
mat = floor.data.materials[0]
nodes = mat.node_tree.nodes
link = mat.node_tree.links.new
bs = nodes["Principled BSDF"]
uv = nodes.new("ShaderNodeTexCoord")
scale = nodes.new("ShaderNodeVectorMath")
scale.operation = "MULTIPLY_ADD"
link(uv.outputs["Window"], scale.inputs[0])
tex = nodes.new("ShaderNodeTexImage")
tex.image = photo
tex.extension = "EXTEND"
link(scale.outputs[0], tex.inputs[0])
link(tex.outputs[0], bs.inputs["Base Color"])
bs.inputs["Specular IOR Level"].default_value = 0.03
bs.inputs["Roughness"].default_value = 1
# Fall back to the same image where rays pass above the ground.
em = nodes.new("ShaderNodeEmission")
link(tex.outputs[0], em.inputs[0])
em.inputs[1].default_value = 1.35
mix = nodes.new("ShaderNodeMixShader")
link(bs.outputs[0], mix.inputs[1])
link(em.outputs[0], mix.inputs[2])
geo = nodes.new("ShaderNodeNewGeometry")
far = nodes.new("ShaderNodeVectorMath")
far.operation = "LENGTH"
link(geo.outputs["Position"], far.inputs[0])
ramp = nodes.new("ShaderNodeMapRange")
ramp.inputs[1].default_value = 170
ramp.inputs[2].default_value = 1100
link(far.outputs["Value"], ramp.inputs[0])
link(ramp.outputs[0], mix.inputs[0])
link(mix.outputs[0], nodes["Material Output"].inputs[0])
bpy.ops.mesh.primitive_cube_add(size=1, location=(-5000, 0, 1200))
wall = bpy.context.object
wall.scale = (2, 25000, 11000)
wall.data.materials.append(mat)
for zoom in [1, 4]:
    bk.camera((2380, 465, 156), (0, 0, 66), lens=32 * zoom)
    scale.inputs[1].default_value = (0.76 / zoom, 0.76 / zoom, 0)
    scale.inputs[2].default_value = (0.535 - 0.38 / zoom, 0.397 - 0.38 / zoom, 0)
    bk.shot(str(out / f"court-{zoom}.exr"))

    if zoom == 1:
        scene.render.image_settings.file_format = "PNG"
        scene.render.image_settings.color_depth = "8"
        bpy.data.images["Render Result"].save_render(str(out / "field.png"), scene=scene)
        scene.render.image_settings.file_format = "OPEN_EXR"
        scene.render.image_settings.color_depth = "16"
