"""Validate the packed colour/wear mask and UV tiles after FBX import."""

import numpy as np


def check_finish(obj, spec, name):
    mesh = obj.data
    mask = mesh.color_attributes[spec["corner_mask"]]
    assert mask.domain == "CORNER" and mask.data_type == "BYTE_COLOR", name
    rgba = np.empty((len(mesh.loops), 4), "f")
    uv = np.empty((len(mesh.loops), 2), "f")
    mask.data.foreach_get("color", rgba.ravel())
    mesh.uv_layers.active.data.foreach_get("uv", uv.ravel())
    assert np.isfinite(uv).all() and np.isin(rgba, (0, 1)).all(), name
    # Ignore the gauge, whose continuous UV controls a separate fill material.
    first = np.array([p.loop_start for p in mesh.polygons])
    keep = np.array([m.name.split(".")[0] == "M_Spare" for m in mesh.materials])
    use = keep[[p.material_index for p in mesh.polygons]]
    assert use.any()
    scaled = uv * 4
    cell = np.floor(scaled).astype(int)
    for values in (cell, rgba):
        assert np.array_equal(
            np.minimum.reduceat(values, first, axis=0)[use], np.maximum.reduceat(values, first, axis=0)[use]
        ), (name, "mixed face")
    starts = first[use]
    x, y = cell[starts].T
    pin = (x == 1) & (y == 3)
    if pin.any():
        assert spec["rivet_tile"] == 13 and not rgba[starts[pin]].any(), name
        assert name.startswith(("A0", "A11H_", "Gear_")), name
    assert (pin | ((x >= 0) & (x < 4) & (y >= 0) & (y < 2))).all(), name
    material = y * 4 + x
    r, g, b, a = rgba[starts].T
    if name.startswith(("A07H_", "A07L_", "A11H_")):
        code = 4 * r + 2 * g + b
        if name.startswith("A11H_"):
            assert np.array_equal(code == 7, material == 0) and (code == 7).any(), name
            assert (
                np.isin(code, (0, 6, 7)).all() and (code == 6).any() and (material[code == 6] == 4).all()
            ), name
        else:
            assert np.array_equal(code == 4, material == 4) and (code == 4).any(), name
            assert np.array_equal((code == 5) | (code == 3), material == 0) and (code == 5).any(), name
            assert np.isin(code, (0, 3, 4, 5)).all() and bool((code == 3).any()) == name.endswith("_Chest"), (
                name
            )
    elif name.startswith("A03_"):
        assert np.array_equal(r, g) and not r[material != 0].any(), name
        if name.endswith(("_Chest", "_Gloves")):
            assert r.any(), name
    else:
        assert np.array_equal(r, (material == 0) & name.startswith("A05_")), name
        assert np.array_equal(g, (material == 3) & name.startswith("A05_")), name
    if not name.startswith(("A07H_", "A07L_", "A11H_")):
        assert np.array_equal(b, (material == 7) & (name == "Head")), name
    assert not a[material == 5].any(), name
    if name.endswith(("_Legs", "_Boots", "_Gloves")):
        assert a.any() and not a.all(), name
