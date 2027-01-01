"""Read our triangular centimetre FBX exports without changing axes or scales."""

from io_scene_fbx import parse_fbx
from pathlib import Path
import numpy as np
import bpy
from mathutils import Vector as V, Euler, Matrix
from math import radians
import json, sys

src = Path(__file__).resolve().parent
if src.name == "hain":
    src = src.parent
base = src.parent / "export/plants"
dest = base / "hain"
dest.mkdir(exist_ok=True)
cache = Path(sys.argv[-1]).resolve()


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def file_for(key):
    directory = next(
        (
            d
            for prefix, d in (
                ("SM_Auf_", "living"),
                ("SM_Dach_", "living"),
                ("SM_Wald_", "benchmark"),
                ("SM_P_", "parts"),
                ("SM_Nah_", "detail"),
            )
            if key.startswith(prefix)
        ),
        "hain" if key.endswith("_B") else "waldholz",
    )
    return base / directory / (key + ".fbx")


def models(key):
    return models_from(file_for(key))


def models_from(path):
    root, _ = parse_fbx.parse(str(path))
    objects = next(e for e in root.elems if e.id == b"Objects").elems
    parents = {
        e.props[1]: e.props[2]
        for e in next(e for e in root.elems if e.id == b"Connections").elems
        if e.props[0] == b"OO"
    }
    names = {
        o.props[0]: o.props[1].split(b"\0")[0].decode()
        for o in objects
        if o.id == b"Model"
    }
    return {names[parents[o.props[0]]]: o for o in objects if o.id == b"Geometry"}


def val(obj, name):
    return next(e for e in obj.elems if e.id == name).props[0]


def coords(obj):
    return np.array(val(obj, b"Vertices"), dtype="f").reshape(-1, 3)


def geometry(obj, name, shift=None):
    verts = coords(obj)
    faces = np.array(val(obj, b"PolygonVertexIndex"), dtype="i").reshape(-1, 3)
    assert (faces[:, 2] < 0).all()
    faces[:, 2] = ~faces[:, 2]
    m = bpy.data.meshes.new(name)
    if shift:
        for p in verts:
            p += shift(*p)
    m.from_pydata(verts.tolist(), [], faces.tolist())
    if name.startswith("UCX_"):
        return m
    m.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    for e in obj.elems:
        if e.id == b"LayerElementUV":
            uv = m.uv_layers.new(name=val(e, b"Name").decode())
            uv.data.foreach_set(
                "uv",
                np.array(val(e, b"UV"), "f").reshape(-1, 2)[val(e, b"UVIndex")].ravel(),
            )
        elif e.id == b"LayerElementColor":
            values = np.array(val(e, b"Colors"), "f").reshape(-1, 4)[
                val(e, b"ColorIndex")
            ]
            attr = m.color_attributes.new(
                name="Wind", type="BYTE_COLOR", domain="CORNER"
            )
            attr.data.foreach_set("color", values.ravel())
            alpha = np.zeros(len(verts), "f")
            alpha[faces.ravel()] = values[:, 3]
            m.attributes.new("BarkBlend", "FLOAT", "POINT").data.foreach_set(
                "value", alpha
            )
        elif e.id == b"LayerElementNormal":
            ns = np.array(val(e, b"Normals"), "f").reshape(-1, 3)[
                val(e, b"NormalsIndex")
            ]
            if len(ns) != len(verts):
                normals = np.zeros_like(verts)
                normals[faces.ravel()] = ns
            else:
                normals = ns
            if shift:
                for p, n in zip(coords(obj), normals):
                    J = Matrix.Identity(3)
                    for i in range(3):
                        v = p.copy()
                        v[i] += 0.1
                        J.col[i] += (V(shift(*v)) - V(shift(*p))) * 10
                    n[:] = (J.inverted_safe().transposed() @ V(n)).normalized()
            m.normals_split_custom_set_from_vertices(normals.tolist())
        elif e.id == b"LayerElementMaterial":
            slots = np.array(val(e, b"Materials"), "i")
            if len(slots) > 1:
                m.polygons.foreach_set("material_index", slots)
    return m


def matrix(row):
    x, y, z = row["cm"]
    rotation = Euler(
        tuple(
            radians(row[k]) * s for k, s in zip(("roll", "pitch", "yaw"), (1, -1, -1))
        )
    )
    return Matrix.LocRotScale(V((x, -y, z)), rotation, V(row["scale"]))
