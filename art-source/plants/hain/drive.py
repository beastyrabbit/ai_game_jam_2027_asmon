"""Straight section of the post-wave route. Render at 12 fps in Blender."""

route = approach["route"]
idx = route["ownerIndex"]
body = moving[idx]
wheels = route["vehicle"]["wheels"]
sc.render.use_persistent_data = True
sc.render.resolution_x, sc.render.resolution_y = 800, 450
sc.cycles.samples = 4
folder = cache / "fahrt"
folder.mkdir(exist_ok=True)
for frame in range(48):
    y = 128 + frame * 0.52
    path = route["samples"][int(y) - 102]
    assert path["yaw"] == -90 and path["gear"] == 1
    row = dict(
        approach["instances"][idx],
        cm=[-4000, -y * 100, terrain.height(-40, y) * 100 + 4.5],
    )
    body.matrix_world = matrix(row)
    distance = (y - 128) * 100 * hypot(1, SLOPE)
    for i, w in enumerate(wheels):
        turn = -distance / w["radiusCm"] * w["spinSign"]
        moving[idx + 1 + i].matrix_world = (
            body.matrix_world
            @ Matrix.Translation(local(w["cm"]))
            @ Matrix.Rotation(-radians(w["yaw"]), 4, "Z")
            @ Matrix.Rotation(turn, 4, "Y")
        )
    sc.render.filepath = str(folder / f"{frame:03}.png")
    bpy.ops.render.render(write_still=True)
