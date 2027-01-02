"""Generate one weapon from the same original shapes as arsenal.blend."""

import sys, json, importlib
from pathlib import Path
import bpy
import numpy as np
from mathutils import Matrix as M, Vector as V

here = Path(__file__).resolve().parent
src = here.parents[1]
sys.path[:0] = [
    str(here),
    str(here.parent),
    str(src / "lib"),
    str(src / "soldiers/helmet01"),
]
import blkit as bk, hardkit as h, arsenal, fieldkit, patina, mounts, delivery, rigkit

slug, folder, *flags = sys.argv[sys.argv.index("--") + 1 :]
config = importlib.import_module(slug)
name = config.name
out = Path(folder).resolve()
out.mkdir(parents=True, exist_ok=True)
export = out / slug
export.mkdir(exist_ok=True)
scene = bk.reset()
prop = config.model()
assert prop.num == config.number and set(prop.groups) == set(config.parts)
mats = h.materials()
for key in arsenal.FINISH:
    mats.append(bpy.data.materials.new(f"part{key}"))
wear = patina.scratches(out)
used = sorted({o["mat"] for group in prop.groups.values() for o in group})
if "story_switch" in config.extras:
    patina.tiles[arsenal.LIGHT] = patina.tiles[h.EDGE]
library = {k: patina.material(k, wear) for k in used}
if "story_switch" in config.extras:
    switch = config.extras["story_switch"]
    mat = library[arsenal.LIGHT]
    mat.name = switch["material"]
    tree = mat.node_tree
    value = tree.nodes.new("ShaderNodeValue")
    value.name = value.label = switch["parameter"]
    value.outputs[0].default_value = switch["default"]
    value.location = (500, -900)
    step = tree.nodes.new("ShaderNodeMath")
    step.operation = "GREATER_THAN"
    step.inputs[1].default_value = 7.5
    step.location = (730, -900)
    tree.links.new(value.outputs[0], step.inputs[0])
    bs = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    tree.links.new(step.outputs[0], bs.inputs["Alpha"])
pieces = []
by_bone = {}
for label, objs in prop.groups.items():
    bone = config.parts[label]
    key = {"Hull": "Body", "Feed": "Magazine", "Carriage": "Bolt"}.get(label, label)
    ob = h.finish(name + "_" + key, objs, mats)
    patina.coat(ob, library)
    by_bone[bone] = ob.name
    ob.vertex_groups.new(name=bone).add(range(len(ob.data.vertices)), 1, "REPLACE")
    pieces.append(ob)
x, u, z, d, v = prop.display
window = fieldkit.gauge(
    "Ammo_" + name,
    [
        [(u, d, z), (x, d, z), (x, d, v), (u, d, v)],
        [(u, -d, v), (x, -d, v), (x, -d, z), (u, -d, z)],
    ],
    (1, 0.065, 0.016),
)
window.vertex_groups.new(name="root").add(range(8), 1, "REPLACE")
window.data.materials[0].node_tree.nodes["Fill"].outputs[0].default_value = 1
pieces.append(window)
arm = rigkit.armature(
    {
        k: (a, (a[0] + 2, *a[1:]), (0, 0, 1), None if k == "root" else "root")
        for k, a in config.heads.items()
    }
)
frames = {k: (parent, M.Translation(p)) for k, (parent, p) in config.sockets.items()}
for key, (axis, degrees) in config.angles.items():
    parent, placement = frames[key]
    frames[key] = (parent, placement @ M.Rotation(np.deg2rad(degrees), 4, axis))
coords = np.vstack([np.array([v.co[:] for v in o.data.vertices]) for o in pieces])
coords[:, 1] *= -1
lo, hi = coords.min(0), coords.max(0)


def vec(x):
    return x.round(5).tolist()


report = dict(
    design=config.number,
    item_id=config.item,
    magazine=config.capacity,
    rounds_per_minute=config.rpm,
    grip_cm=[0, 0, 0],
    spare_reference="../spare/modules/sizes.json",
    muzzle_cm=list(config.sockets["Muzzle"][1]),
    **mounts.attach(arm, frames),
    ue_bounds_cm=dict(min=vec(lo), max=vec(hi), size=vec(hi - lo)),
    pickup_collision=dict(
        shape="box",
        bone="root",
        mode="QueryOnly",
        overlap="Pawn",
        center_cm=vec((lo + hi) / 2),
        half_extents_cm=vec((hi - lo) / 2 + 1),
    ),
    slots=dict(visier="Sight", magazin="Magazine", haken="Charm", siegel="Seal"),
    meshes_by_bone=by_bone,
    removable_bones=[k for k in by_bone if k not in ("root", "trigger", "bolt")],
    ammo=dict(
        material=window.data.materials[0].name,
        parameter="Fill",
        formula="saturate(rounds / capacity)",
        emission="UV0.x < Fill",
        capacity=config.capacity,
    ),
    animation=dict(
        fps=30,
        seconds=dict(Fire=config.fire_steps / 30, Reload=config.reload),
        events_seconds=config.events,
        insert_fraction=config.insert,
        moving_bones=[
            k
            for k in config.heads
            if any(
                any(
                    abs(x) > 1e-6
                    for row in (config.frame(t, clip)[k] - M.Identity(4))
                    for x in row
                )
                for clip, events in config.events.items()
                for t in events.values()
            )
        ],
    ),
    surface=dict(
        tiles="../spare/helmet01-stock/T_Stock_{tile}_{C,N,ORM}.png",
        linear=True,
        normal="DirectX",
        uv0="Stock",
        uv1="Scuffs",
        wear="../field/T_Service_Wear.png",
        contact=["edge", "dirt", "rub", "reserved"],
        materials={
            m.name: dict(
                tile=patina.tiles[i][0],
                tint=np.broadcast_to(patina.tiles[i][1], (3,)).tolist(),
            )
            for i, m in library.items()
        },
    ),
    **config.extras,
)
actions = {
    clip: [
        {k: np.array(v) for k, v in config.frame(i / 30, clip).items()}
        for i in range(round(30 * sec) + 1)
    ]
    for clip, sec in report["animation"]["seconds"].items()
}
delivery.export_set(str(export), name, arm, pieces, actions, (1, 0.49, 0.18), report)
scene.render.filepath = "//"
for screen in bpy.data.screens:
    for area in screen.areas:
        space = area.spaces.active
        if area.type == "FILE_BROWSER" and space.params:
            space.params.directory = b"/" * 1023
            space.params.directory = b"//"
        if area.type == "VIEW_3D":
            space.overlay.show_overlays = False
            space.region_3d.view_distance = 119
            space.region_3d.view_location = (hi + lo) / 2
            space.region_3d.view_rotation = V((-0.35, -1, -0.19)).to_track_quat(
                "-Z", "Y"
            )
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.object.select_all(action="DESELECT")
bpy.ops.wm.save_as_mainfile(
    filepath=str(out / (slug + ".blend")),
    copy=True,
    compress=True,
    relative_remap=False,
)
manifest = export / (name + ".json")
spec = json.loads(manifest.read_text())
spec["triangles"] = {k: sum(v.values()) for k, v in spec["lods"].items()}
spec["bytes_fbx"] = sum(spec["files_bytes"].values())
manifest.write_text(json.dumps(spec, indent=2) + "\n")
print("RESULT", spec["triangles"], spec["bytes_fbx"], spec["ue_bounds_cm"])
