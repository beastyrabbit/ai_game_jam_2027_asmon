"""Rigid rotation check on the study triangles, not a substitute for in-engine QA."""

from math import radians

import forms_drone as geo
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree


def check_rotors():
    verts = []
    faces = []
    rotors = {}
    for owner, _, vs, fs in geo.pieces:
        if "_spin_" in owner:
            points, polys = rotors.setdefault(owner, ([], []))
        else:
            points, polys = verts, faces
        polys.extend([[len(points) + j for j in f] for f in fs])
        points.extend(vs)
    fixed = BVHTree.FromPolygons(verts, faces)
    for name, (points, polys) in rotors.items():
        pivot = Vector(geo.hinges[name][0])
        relative = [Vector(v) - pivot for v in points]
        for deg in range(0, 360, 5):
            mat = Matrix.Rotation(
                radians(deg), 3, "X" if name.startswith("R10") else "Z"
            )
            swept = BVHTree.FromPolygons([mat @ v + pivot for v in relative], polys)
            pairs = swept.overlap(fixed)
            if pairs:
                raise ValueError(
                    (name, deg, len(pairs), [verts[i] for i in faces[pairs[0][1]]])
                )
    return len(rotors)
