"""North ramp deck, east service road, lighting and phase switches. Metres, north positive."""

from math import tan, atan, degrees, atan2, hypot


@lru_cache(None)
def fittings(lit):
    m = shader("Mastlicht" if lit else "Wegstahl", rough=0.36 if lit else 0.63)
    c = node("VertexColor")
    c.layer_name = "Earth"
    setin(bs, 0, c.outputs[0])
    if not lit:
        worn = node("MixRGB", 1, c.outputs[0], tint(coat("T_Organe"), (2.45,) * 3))
        worn.blend_type = "MULTIPLY"
        setin(bs, 0, worn.outputs[0])
        setin(bs, "Metallic", 0.42)
    if lit:
        setin(bs, "Emission Color", c.outputs[0])
        setin(bs, "Emission Strength", 14)
    return m


@lru_cache(None)
def concrete():
    m = shader("Fahrbahn")
    c = node("VertexColor")
    c.layer_name = "Earth"
    grain = node("MixRGB", 1, c.outputs[0], tint(coat("T_Fahrbahn"), (1.72,) * 3))
    grain.blend_type = "MULTIPLY"
    setin(bs, 0, grain.outputs[0])
    return m


class Works:
    def __init__(self):
        self.plates = {}
        self.vertices, self.faces, self.color, self.slots = [], [], [], []

    def poly(self, points, color, slot=1):
        k = len(self.vertices)
        self.vertices.extend(points)
        self.faces.append(tuple(range(k, k + len(points))))
        self.color.extend([(*color, 1)] * len(points))
        self.slots.append(slot)

    def box(self, x, y, z, w, l, h, col, slot=1, cut=0, shift=0):
        a, b = w / 2, l / 2
        corners = [(-a, -b), (a, -b), (a, b), (-a, b)]
        if cut:
            c = min(cut, a * 0.8, b * 0.8)
            corners = [
                (-a + c, -b),
                (a - c, -b),
                (a, -b + c),
                (a, b - c),
                (a - c, b),
                (-a + c, b),
                (-a, b - c),
                (-a, -b + c),
            ]
        rings = [
            [(x + u + shift * t, y + v, z + t * h) for u, v in corners] for t in (0, 1)
        ]
        self.poly(rings[1], col, slot)
        self.poly(rings[0][::-1], col, slot)
        for i in range(len(corners)):
            self.poly(
                [rings[0][i - 1], rings[0][i], rings[1][i], rings[1][i - 1]],
                tuple(k * 0.78 for k in col),
                slot,
            )

    def finish(self, key, warp=lambda x, y, z: (x, y, z)):
        vs = [tuple(v * 100 for v in warp(*p)) for p in self.vertices]
        mesh = surface_mesh(
            key, vs, self.faces, concrete() if self.plates else flagstone()
        )
        mesh.polygons.foreach_set("use_smooth", np.zeros(len(self.faces), bool))
        organic = key in ("SM_Weg_Laub", "SM_Weg_Ranke")
        mesh.materials.append(fallen() if organic else fittings(False))
        if 2 in self.slots:
            mesh.materials.append(fittings(True))
        mesh.polygons.foreach_set("material_index", np.array(self.slots, "i"))
        mesh.color_attributes.new(
            name="Earth", type="BYTE_COLOR", domain="POINT"
        ).data.foreach_set("color", np.asarray(self.color, "f").ravel())
        layer = mesh.uv_layers.new()
        for f in mesh.polygons:
            axis = max(range(3), key=lambda i: abs(f.normal[i]))
            for i in f.loop_indices:
                index = mesh.loops[i].vertex_index
                p = self.vertices[index]
                if index in self.plates:
                    x, y, side, tile_id = self.plates[index]
                    u = 0.5 - side * (p[0] - x) / 3.966
                    v = 0.5 - side * (p[1] - y) / 2.973
                    layer.data[i].uv = (
                        (640 * (tile_id % 2) + 8.5 + 623 * u) / 1280,
                        (640 * (1 - tile_id // 2) + 8.5 + 623 * v) / 1280,
                    )
                    continue
                layer.data[i].uv = [v / 1.53 for j, v in enumerate(p) if j != axis]
            if f.material_index == 1:
                indices = list(f.loop_indices)
                values = np.asarray([layer.data[i].uv[:] for i in indices])
                coords = (values - values.min(0)) / np.maximum(
                    np.ptp(values, axis=0), 0.001
                )
                for i, uv in zip(
                    indices, organ_uv("Streulaub" if organic else "Wegstahl", coords)
                ):
                    layer.data[i].uv = uv
        return mesh


steel = (0.056, 0.072, 0.069)
edge_metal = (0.23, 0.248, 0.21)
safety = (0.81, 0.38, 0.04)
paint = (0.76, 0.78, 0.62)


def pavement(seed):
    p = Works()
    r = Random(170 + seed)
    # The original road and drains carry all wheel loads.
    p.box(0, 0, -0.096, 8, 6, 0.117, steel)
    for side in (-1, 1):
        for j in range(2):
            x = side * 1.995
            y = 3 * j - 1.5
            v = r.uniform(0.35, 0.46)
            first = len(p.vertices)
            p.box(x, y, -0.08, 3.966, 2.973, 0.111, (v, v * 0.965, v * 0.84), 0, 0.042)
            variant = r.choice([0, 0, 1, 2])
            if seed in (2, 4, 9) and j == int(side > 0):
                variant = 3
            for index in range(first, len(p.vertices)):
                p.plates[index] = (x, y, side, variant)
            for across in (-1, 1):
                for along in (-1, 1):
                    u = x + across * 1.69
                    b = y + along * 1.22
                    p.box(u, b, 0.031, 0.155, 0.088, 0.002, steel, cut=0.028)
                    p.box(u, b, 0.033, 0.081, 0.035, 0.002, edge_metal, cut=0.012)
            # Recessed service panel on one shoulder, clear of the wheel line.
            if j == (seed % 2) and side == (-1 if seed % 3 else 1):
                u = side * 3.48
                p.box(u, y, 0.031, 0.58, 1.08, 0.005, steel, cut=0.063)
                p.box(u, y, 0.036, 0.51, 1.01, 0.003, edge_metal, cut=0.043)
                for q in range(11):
                    p.box(
                        u,
                        y + 0.073 * (q - 5),
                        0.039,
                        0.34,
                        0.044,
                        0.002,
                        (0.017, 0.02, 0.018),
                        cut=0.014,
                    )
                for a in (-1, 1):
                    for b in (-1, 1):
                        p.box(
                            u + 0.19 * a,
                            y + 0.43 * b,
                            0.039,
                            0.037,
                            0.037,
                            0.003,
                            steel,
                            cut=0.01,
                        )
        # Expansion joint with paired fishplates and amber reflectors. No raised obstacle.
        if seed in (1, 3, 6, 10, 14):
            p.box(side * 1.99, 0, 0.032, 3.94, 0.215, 0.004, steel)
            for k in (-1, 1):
                p.box(side * 1.99, k * 0.071, 0.036, 3.91, 0.039, 0.003, edge_metal)
            for j in range(12):
                u = side * (0.29 + j * 0.31)
                p.box(u, 0, 0.036, 0.14, 0.091, 0.005, edge_metal, cut=0.021)
                for k in (-1, 1):
                    p.box(
                        u + k * 0.045, 0, 0.041, 0.019, 0.024, 0.002, steel, cut=0.006
                    )
        for j in range(3):
            y = j * 2 - 2
            p.box(side * 0.19, y, 0.032, 0.119, 0.182, 0.014, steel, cut=0.03)
            p.box(
                side * 0.19, y, 0.046, 0.078, 0.115, 0.008, (1, 0.55, 0.055), cut=0.014
            )
        for j in range(6):
            p.box(
                side * 3.935,
                j - 2.5,
                0.028,
                0.125,
                0.987,
                0.058,
                safety if j % 3 == 0 else steel,
                cut=0.021,
            )
    return p


def mast(lit):
    p = Works()
    for z, w, h, c in [
        (-0.19, 0.85, 0.56, (0.32, 0.29, 0.237)),
        (0.37, 0.68, 0.074, steel),
        (0.444, 0.46, 0.87, edge_metal),
        (1.314, 0.27, 4.78, steel),
        (5.87, 0.34, 0.18, edge_metal),
    ]:
        p.box(0, 0, z, w, w, h, c, 0 if z < 0 else 1, 0.07)
    for i in range(3):
        p.box(
            0,
            0,
            0.5 + i * 0.247,
            0.47,
            0.47,
            0.126,
            safety if i % 2 == 0 else steel,
            cut=0.063,
        )
    for s in (-1, 1):
        for t in (-1, 1):
            p.box(
                s * 0.266, t * 0.266, 0.444, 0.076, 0.076, 0.053, edge_metal, cut=0.022
            )
        p.box(0, s * 0.14, 1.22, 0.065, 0.035, 4.62, edge_metal)
        p.box(0, s * 0.08, 4.85, 0.136, 0.076, 1.2, edge_metal, shift=1.28)
    p.box(1.33, 0, 6.04, 3.05, 0.247, 0.185, steel)
    p.box(2.55, 0, 5.84, 1.84, 0.78, 0.203, edge_metal, cut=0.128)
    p.box(2.55, 0, 5.77, 1.7, 0.74, 0.084, steel, cut=0.099)
    for i in range(4):
        p.box(
            1.975 + i * 0.384,
            0,
            5.71,
            0.344,
            0.58,
            0.072,
            (1, 0.6, 0.204) if lit else (0.15, 0.16, 0.13),
            2 if lit else 1,
            0.047,
        )
    return p


def creepers():
    p = Works()
    rng = Random(194)
    for j in range(34):
        x = rng.uniform(-1.6, 1.6)
        y = rng.uniform(-4, 4)
        top = rng.uniform(1, 3.75)
        for i in range(16):
            z = top * i / 16
            u = x + 0.22 * sin(i * 0.62 + j)
            p.box(
                u,
                y,
                z,
                0.053,
                0.048,
                top / 16,
                (0.087, 0.117, 0.022),
                shift=0.22 * sin((i + 1) * 0.62 + j) - u + x,
            )
            s = (-1) ** i
            p.poly(
                [
                    (u, y, z),
                    (u + s * 0.19, y - 0.14, z + 0.21),
                    (u + s * 0.38, y, z + 0.13),
                    (u + s * 0.13, y + 0.15, z + 0.058),
                ],
                (0.104, 0.223, 0.042),
            )
    return p


def litter_strip():
    p = Works()
    rng = Random(316)
    for _ in range(86):
        x, y = rng.uniform(-0.74, 0.74), rng.uniform(-1.8, 1.8)
        d = rng.random() * pi * 2
        v = V((cos(d), sin(d), 0)) * rng.uniform(0.06, 0.23)
        b = V((-v.y, v.x, 0)) * 0.37
        a = V((x, y, 0.039))
        p.poly(
            [a - v, a - b + V((0, 0, 0.024)), a + v, a + b],
            rng.choice(
                [(0.31, 0.118, 0.04), (0.134, 0.163, 0.039), (0.22, 0.198, 0.055)]
            ),
        )
    return p


SLOPE = 8 / 102
GRADE = degrees(atan(SLOPE))


def route_samples(vehicle):
    # Integrate the rear bogie, then recover the chassis pivot. Gear changes at rest.
    samples = []
    axles = sorted(set(w["cm"][0] for w in vehicle["wheels"]))
    bogie = -sum(axles[:2]) / 200
    front = axles[-1] / 100
    radius = (bogie + front) / tan(radians(vehicle["maxSteerDeg"]))
    radius = ceil(radius * 10 + 1) / 10

    def add(x, y, t, gear, hold=0):
        # Sample both axle groups across the ramp-to-deck grade break.
        def height_at(offset):
            u, v = x + sin(t) * offset, y + cos(t) * offset
            return terrain.height(u, v) + 0.014 + 0.031 * min(1, max(0, (190 - v) / 2))

        rear, lead = height_at(-bogie), height_at(front)
        z = rear + (lead - rear) * bogie / (front + bogie)
        samples.append(
            dict(
                cm=[round(x * 100, 2), round(-y * 100, 2), round(z * 100, 2)],
                yaw=round(degrees(t) - 90, 4),
                pitch=degrees(atan2(lead - rear, front + bogie)),
                gear=gear,
                holdS=hold,
            )
        )

    for j in range(89):
        add(-40, 102 + j, 0, 1, 3 if j == 0 else 0)
    x, y = -40, 197.5
    for j in range(191, 200):
        add(x, j, 0, 1)
    add(x, y + bogie, 0, 1, 2)
    for i in range(5):
        a = pi * i / 5
        gear = (-1) ** i
        for k in range(1, 21):
            t = a + pi * k / 100
            u = x + gear * radius * (cos(a) - cos(t))
            v = y + gear * radius * (sin(t) - sin(a))
            add(u + bogie * sin(t), v + bogie * cos(t), t, gear, 1.5 if k == 20 else 0)
        x, y = u, v
    for j in range(195, 190, -1):
        add(-40, j, pi, 1)
    for j in range(89):
        add(-40, 190 - j, pi, 1, 3 if j == 88 else 0)
    return samples, radius, degrees(atan((front + bogie) / radius))


def military(world_root):
    meshes = {}
    rows = []
    lights = []

    def add(name, x, y, z, yaw=0, roll=0, pitch=0, scale=(1, 1, 1), switch=None):
        row = dict(
            mesh=name,
            cm=[round(x * 100, 3), round(-y * 100, 3), round(z * 100, 3)],
            yaw=yaw,
            pitch=pitch,
            roll=roll,
            scale=list(scale),
            zone="zufahrt",
            useUCX=False,
        )
        if switch:
            row.update(switch=switch, hidden=switch == "convoy")
        rows.append(row)
        return row

    def point(row, offset, power, diameter, reach):
        p = matrix(row) @ V(offset)
        lights.append(
            dict(
                ownerIndex=len(rows) - 1,
                cm=[round(p.x, 2), round(-p.y, 2), round(p.z, 2)],
                source=row["mesh"],
                kind="point",
                colorLinear=[1, 0.54, 0.213],
                intensityCd=power,
                diameterCm=diameter,
                rangeCm=reach,
                maxDrawCm=9500,
                hidden=row["hidden"],
                switch=row["switch"],
            )
        )

    for i in range(5):

        def taper(x, y, z):
            t = (y + 3) / 6 if i == 3 else (3 - y) / 6 if i == 4 else 1
            return x, y, z * min(1, t * 3) if z > 0 else z

        key = "SM_Weg_Beton_" + str(i)
        meshes[key] = pavement(i).finish(key, taper)
    for j in range(17):
        y = 91 + 6 * j
        i = 3 if not j else 4 if j == 16 else j % 3
        add(
            "SM_Weg_Beton_" + str(i),
            -38,
            y,
            terrain.height(-38, y),
            roll=GRADE,
            scale=(1, hypot(1, SLOPE), 1),
        )
    # A narrower service road on the cambered hill. Project all vertices onto terrain.
    length, line = route_frame(read(dest / "Wege.json")[4][0])
    step = (length - 17.4) / 12
    for j in range(12):
        p, d = line(17.4 + (j + 0.5) * step)
        h = terrain.height(*p[:2])

        def hill(x, y, z):
            q = p + V((d.y, -d.x, 0)) * x * 0.815 + d * y * (step / 6)
            return q.x - p.x, q.y - p.y, z + terrain.height(q.x, q.y) - h

        key = "SM_Weg_Dienst_" + str(j)
        meshes[key] = pavement(j + 5).finish(key, hill)
        add(key, p.x, p.y, h)
    for k, obj in (
        ("Mast", mast(True)),
        ("Aus", mast(False)),
        ("Laub", litter_strip()),
        ("Ranke", creepers()),
    ):
        meshes["SM_Weg_" + k] = obj.finish("SM_Weg_" + k)

    def lamp(j, x, y, yaw):
        z = terrain.height(x, y)
        add(
            "SM_Weg_Aus",
            x,
            y,
            z,
            yaw,
            roll=12 if j in (2, 7) else 0,
            switch="strasse_alt",
        )
        row = add("SM_Weg_Mast", x, y, z, yaw, switch="convoy")
        point(row, (255, 0, 558), 1680, 94, 1530)

    for j in range(8):
        side = (-1) ** j
        y = 97 + j * 12
        lamp(j, -38 + side * 5.46, y, 180 if side == 1 else 0)
        for s in (-1, 1):
            add(
                "SM_Weg_Laub",
                -38 + 3.18 * s,
                y,
                terrain.height(-38, y),
                roll=GRADE,
                switch="strasse_alt",
            )
    for j in range(4):
        p, d = line(24 + 18 * j)
        sign = (-1) ** j
        lamp(
            8 + j,
            p.x - d.y * 3.77 * sign,
            p.y + d.x * 3.77 * sign,
            degrees(atan2(d.x, d.y)) + (180 if sign < 0 else 0),
        )
    vehicle = read(world_root / "outlook/szene.json")["vehicle"]
    key = vehicle["body"]

    def attach(row):
        owner = len(rows) - 1
        for wheel in vehicle["wheels"]:
            x, y, z = wheel["cm"]
            m = (
                matrix(row)
                @ Matrix.Translation((x, -y, z))
                @ Matrix.Rotation(-radians(wheel["yaw"]), 4, "Z")
            )
            a, b, c = m.to_euler()
            u, v, w = m.translation
            child = add(
                vehicle["wheel"],
                u / 100,
                v / 100,
                w / 100,
                -degrees(c),
                degrees(a),
                -degrees(b),
                switch=row["switch"],
            )
            child["parentIndex"] = owner
            assert np.allclose(np.array(matrix(child)), np.array(m), atol=0.003)
        return owner

    # Park the disabled chassis beyond the grate, never across the convoy lane.
    add(
        key,
        -30.12,
        145,
        terrain.height(-30.12, 145) - 0.25,
        90,
        roll=9,
        pitch=-GRADE,
        switch="strasse_alt",
    )
    rows[-1]["unlitWreck"] = True
    attach(rows[-1])
    add(
        "SM_Weg_Ranke",
        -30.12,
        145,
        terrain.height(-30.12, 145),
        roll=GRADE,
        switch="strasse_alt",
    )
    route, radius, steer = route_samples(vehicle)
    probe = next(s for s in route if s["cm"][1] == -13700 and s["yaw"] == -90)
    truck = add(key, -40, 137, probe["cm"][2] / 100, -90, pitch=GRADE, switch="convoy")
    for socket in vehicle["lights"]:
        if socket["role"] != "head":
            continue
        x, y, z = socket["cm"]
        point(
            truck,
            (x, -y, z),
            socket["intensityCd"],
            socket["diameterCm"],
            socket["rangeCm"],
        )
        lights[-1].update(
            colorLinear=socket["colorLinear"], maxDrawCm=socket["maxDrawCm"]
        )
    truck_index = attach(truck)
    return meshes, dict(
        instances=rows,
        lights=lights,
        phases={
            "start": dict(show=["strasse_alt"], hide=["convoy"]),
            "fertig": dict(hide=["strasse_alt"], show=["convoy"]),
        },
        route=dict(
            ownerIndex=truck_index,
            vehicle=vehicle,
            widthCm=400,
            truckCm=[905, 304, 361],
            switch="convoy",
            turn=dict(
                cm=[-3800, -19750, 800], radiusCm=round(100 * radius), steeringDeg=steer
            ),
            samples=route,
            stops=[
                dict(index=j, seconds=r["holdS"])
                for j, r in enumerate(route)
                if r["holdS"]
            ],
            spawnIntervalS=240,
            direction="gate-deck-gate",
            previewOnlyIndices=list(range(truck_index, truck_index + 7)),
        ),
    )
