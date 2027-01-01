"""Reopen the portable gallery and inspect one attachment per tree family."""

from pathlib import Path
import bpy, sys, json
from mathutils import Vector as V

src = Path(__file__).resolve().parents[1]
folder = src.parent / "export/plants/living"
cache = Path(sys.argv[-1])
sites = json.loads((folder / "Aufsitzer.json").read_text())
bpy.ops.wm.open_mainfile(filepath=str(src / "Baumgarten.blend"), load_ui=False)
sc = bpy.context.scene
hosts = [o for o in sc.objects if o.type == "EMPTY"]
assert len(hosts) == 80
assert not bpy.data.libraries
for im in bpy.data.images:
    if im.type == "IMAGE":
        assert im.packed_file and im.filepath.startswith("//"), im.name
for host in hosts:
    additions = [ob for ob in host.children if ob.name.startswith("SM_Auf_")]
    assert len(additions) == len(sites[host.name])
    assert not any(ob.name.startswith("SM_P_Pilz") for ob in host.children)
    assert all(ob.material_slots[0].material.name == "M_Aufsitzer" for ob in additions)
    assert any(
        ob.material_slots[0].material.name.startswith("Borke_") for ob in host.children
    )
print("Host count", len(hosts), len(sc.objects), flush=True)
camera = bpy.data.objects.new("Probe", bpy.data.cameras.new("Probe"))
sc.collection.objects.link(camera)
sc.camera = camera
camera.data.lens = 52
camera.data.clip_end = 16000
sc.render.resolution_x = 560
sc.render.resolution_y = 480
sc.render.resolution_percentage = 100
sc.cycles.samples = 10
sc.cycles.use_denoising = True
sc.cycles.max_bounces = 4
sc.view_settings.exposure = -2.55
sc.view_layers[0].update()
for i in range(1, 11):
    options = [
        o
        for tree in hosts
        if abs(tree.location.y - (i - 1) * 3000) < 1
        for o in tree.children
        if o.name.startswith("SM_Auf_")
    ]
    deps = bpy.context.evaluated_depsgraph_get()
    best = None
    for ob in options:
        pos = ob.matrix_world @ (sum((V(p) for p in ob.bound_box), V()) / 8)
        for side in (-0.39, 0.42):
            axis = (ob.matrix_world.to_3x3() @ V((1, side, 0.29))).normalized()
            eye = pos + axis * 236
            score = axis.x * 0.29 - axis.y * 0.42 + ob.scale.x
            preferred = (
                "Sonnenkieme",
                "Flutkelch",
                "Sporenlicht",
                "Sichelfarn",
                "Trichterstern",
                "Perlenbart",
            )
            if preferred[(i - 1) % len(preferred)] in ob.name:
                score += 9
            for dx, dz in [(0, 0), (0.1, 0), (-0.1, 0), (0, 0.1), (0, -0.1)]:
                delta = V((dx, 0, dz))
                hit, pt, _, _, found, _ = sc.ray_cast(
                    deps, eye, (-axis + delta).normalized(), distance=305
                )
                if hit:
                    score += (
                        2 if found == ob else -4 if (pt - eye).length < 168 else 0.1
                    )
            if best is None or score > best[0]:
                best = score, eye, pos, ob
    _, eye, pos, ob = best
    print(i, ob.parent.name, ob.name, flush=True)
    for tree in hosts:
        for obj in tree.children:
            obj.hide_render = tree != ob.parent
    camera.location = eye
    camera.rotation_euler = (pos - eye).to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = str(cache / f"Host{i}.png")
    bpy.ops.render.render(write_still=True)
