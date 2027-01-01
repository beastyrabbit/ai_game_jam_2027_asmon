"""Reusable wardrobe fittings. All colours use the shared surface and corner mask."""

from math import cos, sin, tau
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import finish
from spare import S, D, C, E, L, F, G


class Fittings:
    def __init__(self):
        super().__init__()
        self.rivets = {}

    def pin(self, x, y, z, r=0.65, d=1):
        # Keep the heads out of the collapse pass. Their relief is in the atlas.
        self.rivets.setdefault(self.slot, []).append((self.bone, x, y * self.side, z, r, d))

    def heads(self, slot, mat, panel):
        pins = self.rivets.get(slot, [])
        if not pins:
            return []
        vertices, faces, coords = [], [], []
        # Re-project after reduction. Never bridge two independently moving parts.
        skin = panel.data
        bones = [panel.vertex_groups[max(v.groups, key=lambda g: g.weight).group].name for v in skin.vertices]
        faces_by_bone = {}
        for f in skin.polygons:
            faces_by_bone.setdefault(bones[f.vertices[0]], []).append(tuple(f.vertices))
        trees = {}
        owners = []
        for bone, x, y, z, radius, side in pins:
            if bone not in trees:
                trees[bone] = BVHTree.FromPolygons([v.co for v in skin.vertices], faces_by_bone[bone])
            axis = Vector((side, 0, 0))
            anchor = Vector(self.adjust(slot, bone, x, y, z))
            point, normal, _, _ = trees[bone].ray_cast(anchor + axis * 1.5, -axis, 3.5)
            if point is None or normal.dot(axis) < 0.5:
                continue
            rotation = axis.rotation_difference(normal)
            start = len(vertices)
            owners.append(bone)
            for i in range(8):
                u, v = cos(tau * i / 8), sin(tau * i / 8)
                offset = rotation @ Vector((0, side * radius * u, radius * v))
                vertices.append(point + normal * 0.035 + offset)
                coords.append(((1.5 + 0.46 * u) / 4, (3.5 + 0.46 * v) / 4))
            faces.append(range(start, start + 8))
        if not owners:
            return []
        mesh = bpy.data.meshes.new("Rivets")
        mesh.from_pydata(vertices, [], faces)
        mesh.materials.append(mat)
        uv = mesh.uv_layers.new(name="UVMap")
        for loop in mesh.loops:
            uv.data[loop.index].uv = coords[loop.vertex_index]
        mask = mesh.color_attributes.new(name=finish.MASK, type="BYTE_COLOR", domain="CORNER")
        for item in mask.data:
            item.color = (0, 0, 0, 0)
        obj = bpy.data.objects.new("Rivets", mesh)
        bpy.context.scene.collection.objects.link(obj)
        for i, bone in enumerate(owners):
            group = obj.vertex_groups.get(bone) or obj.vertex_groups.new(name=bone)
            group.add(list(range(i * 8, i * 8 + 8)), 1, "REPLACE")
        return [obj]

    def pouches(self):
        # The belt rail stays put. Buckle, flap and contents move as one.
        self.joint("pelvis", "Pouches")
        self.strap(L, [(-17.25, 6, 106), (-17.25, 6, 104.15)], 7.7, 8.0, (-1, 0, 0))
        self.bar(S, (-17.5, 1.3, 105), (-17.5, 10.7, 105), 1.04, n=10, bev=0.11)
        self.bone = "pouch_l" if self.side > 0 else "pouch_r"
        self.shell(
            L,
            [
                (94.7, -19.8, 6, 2.1, 3.8),
                (96, -20, 6, 3, 4.7),
                (102, -19.8, 6, 3.2, 4.9),
                (105, -19.6, 6, 2.34, 4.48),
            ],
            12,
            0.39,
            0.44,
        )
        self.panel(
            F,
            [
                (-23.3, 1.4, 104.7),
                (-23.3, 10.6, 104.7),
                (-23.46, 10.4, 100.5),
                (-23.58, 6, 99),
                (-23.46, 1.6, 100.5),
            ],
            3,
            0.36,
            0.25,
            (-1, 0, 0),
        )
        self.strap(
            L, [(-22, 6, 105.5), (-23.99, 6, 104), (-24.13, 6, 100), (-23.57, 6, 96.8)], 2.3, 0.65, (-1, 0, 0)
        )
        self.buckle(-24.34, 6, 100.4)

    def buckle(self, x, y, z):
        self.strap(E, [(x, y, z + 1), (x, y, z - 1)], 3.3, 0.5, (-1, 0, 0))
        self.pin(x - 0.05, y, z, 0.68, -1)

    def vent(self, x, y, z, width, height, count):
        self.panel(
            S,
            [
                (x, y - width, z + height),
                (x, y + width, z + height),
                (x, y + width, z - height),
                (x, y - width, z - height),
            ],
            3,
            0.25,
            0.54,
        )
        self.panel(
            G,
            [
                (x + 0.34, y - width + 0.62, z + height - 0.68),
                (x + 0.34, y + width - 0.62, z + height - 0.68),
                (x + 0.34, y + width - 0.62, z - height + 0.68),
                (x + 0.34, y - width + 0.62, z - height + 0.68),
            ],
            1,
            0.12,
            0.28,
        )
        for i in range(count):
            h = z - height + (i + 1) * 2 * height / (count + 1)
            self.bar(E, (x + 0.51, y - width + 0.64, h), (x + 0.51, y + width - 0.64, h), 0.59, n=8, bev=0.1)

    def lamp(self, origin, y, z):
        for m, x, w, h in [
            (S, origin, 3.95, 3.06),
            (D, origin + 0.6, 3.49, 2.64),
            (C, origin + 1, 2.95, 1.76),
        ]:
            self.panel(
                m,
                [(x, y + dy, z + dz - dy * 0.22) for dy, dz in [(-w, h), (w, h), (w, -h), (-w, -h)]],
                6,
                0.22,
                0.38,
            )
        self.strap(E, [(origin + 1.4, y, z - 1.9), (origin + 1.4, y, z + 1.9)], 0.55, 0.59)
