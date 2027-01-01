sc.view_layers[0].use_pass_mist = True
mist = sc.world.mist_settings
mist.start = 5350 if over else 360
mist.depth = 19500 if over else 8400
if "field" in sys.argv:
    mist.start = 1150
    mist.depth = 192000
mist.falloff = "LINEAR"
nt = bpy.data.node_groups.new("Amber haze", "CompositorNodeTree")
sc.compositing_node_group = nt
nt.interface.new_socket(name="Image", in_out="OUTPUT", socket_type="NodeSocketColor")
layers = nt.nodes.new("CompositorNodeRLayers")
blend = nt.nodes.new("ShaderNodeMix")
blend.data_type = "RGBA"
blend.inputs[7].default_value = (0.62, 0.28, 0.165, 1)
fade = nt.nodes.new("ShaderNodeMath")
fade.operation = "LESS_THAN"
fade.inputs[1].default_value = 0.865 if "field" in sys.argv else 0.55
nt.links.new(layers.outputs["Mist"], fade.inputs[0])
weight = nt.nodes.new("ShaderNodeMath")
weight.operation = "MULTIPLY"
nt.links.new(layers.outputs["Mist"], weight.inputs[0])
nt.links.new(fade.outputs[0], weight.inputs[1])
nt.links.new(weight.outputs[0], blend.inputs[0])
nt.links.new(layers.outputs["Image"], blend.inputs[6])
nt.links.new(blend.outputs[2], nt.nodes.new("NodeGroupOutput").inputs[0])
sc.render.filepath = str(
    cache
    / (
        (
            ("dach" if roof else "wald")
            if "field" in sys.argv
            else ("over" if over else "eye")
        )
        + ("-draft" if draft else "")
        + ".png"
    )
)
if "trail" in sys.argv:
    sc.render.filepath = str(
        cache / ("Weg-" + sys.argv[sys.argv.index("trail") + 1] + ".png")
    )
if "fahrt" in sys.argv:
    exec((src / "hain/drive.py").read_text())
else:
    bpy.ops.render.render(write_still=True)
