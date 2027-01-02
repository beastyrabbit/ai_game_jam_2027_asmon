"""Light sockets in Blender metres. Both preview and game use the same transformed positions."""

from math import cos, dist, radians, sin

BEACON = (-14, 33, 256)
RINGS = ((-266, -172, 173, 87), (0, 0, 211, 96), (273, 187, 247, 107))
AMBER = (1, 0.40, 0.072)
FLAME = (1, 0.325, 0.064)
FIELD = (1, 0.52, 0.157)
MINT = (0.29, 1, 0.76)
PALE = (0.63, 0.74, 0.62)
DISPLAY = (0.043, 0.39, 0.45)


def radial(r, angle, z, offset=0):
    a = radians(angle)
    return r * cos(a) - offset * sin(a), r * sin(a) + offset * cos(a), z


def wick(i):
    return 0.078 * (-1) ** i, i * 0.136 - 0.4, 0.08 + 0.117 + (i * 79 % 17) * 0.011


def stair_post(j):
    t = (j + 0.21) / 6.45
    return t, 45 * t, 6 * (1 - t)


def sockets(row, *, in_nest=False):
    """Yield source, local centre, linear RGB, candela, diameter, reach and draw distance in cm."""
    mesh = row["mesh"]
    if mesh == "SM_Horizon_Forbearance":
        yield "Stadtlicht", (-14, 39, 256), (1, 0.55, 0.15), 32000, 640, 3200, 850000
    elif mesh == "SM_Horizon_DeepKindness":
        yield "Grubenschein", (0, 2, 148), (1, 0.19, 0.032), 950000, 9000, 32000, 850000
    elif mesh == "SM_Horizon_SafeArrival":
        for i, (x, y, z, r) in enumerate(RINGS, 1):
            yield f"Anflugring{i}", (x, y + 18, z - r), MINT, 82000, 900, 6000, 850000
    elif mesh == "SM_Quartier_Kerzen":
        reach = 60 if row.get("zone") == "raum6_quartier" else 35
        for i in range(7):
            x, y, h = wick(i)
            # Centre of the luminous part, clear of the wick.
            yield "Kerze", (x, y, h + 0.041), FLAME, 1.15, 2.4, reach, 850
    elif mesh == "SM_Hoch_Treppe":
        for side in (-1, 1):
            for j in range(7):
                _, a, h = stair_post(j)
                yield "Treppenlicht", radial(14.5 + side * 2.163, a, h + 0.274), MINT, 6, 9, 94, 1600
    elif mesh == "SM_Quartier_Kran":
        yield "Kranlicht", (0.18, 0.67, 4.03), (1, 0.81, 0.57), 1850, 34, 535, 2600
    elif mesh == "SM_Cult_Schrein":
        yield "Tafellicht", (-0.403, 0, 2.625), (1, 0.63, 0.32), 14, 14, 154, 1500
    elif mesh == "SM_Lager_Feldlicht":
        high = row.get("zone") == "raum6_quartier" or row["cm"][2] == 400
        yield "Feldlicht", (0, 0, 0.28), FIELD, 235 if high else 84, 23, 475 if high else 295, 2450
    elif mesh == "SM_Hoch_Leuchte":
        yield "Standleuchte", (0, 0, 0.7), MINT, 47, 16, 185, 1900
    elif mesh == "SM_Landing_Bodenlicht":
        yield "Bodenlicht", (0, 0, 0.237), AMBER, 24, 16, 150, 2300
    elif mesh == "SM_Landing_BrustBeacon":
        yield "Brüstung", (0, 0, 0.11), AMBER, 28, 8, 155, 1850
    elif mesh == "SM_Landing_Schutzwand07":
        yield "Schutzwand", (-1.889, 0.28, 2.60), AMBER, 52, 12, 210, 2300
    elif mesh == "SM_Landing_Kapsel":
        for i in range(14):
            yield "Kabinenlicht", radial(3.47, -56.25 + 22.5 * i, 2.78), AMBER, 29, 16, 210, 1250
        for sign in (-1, 1):
            yield "Lukenlicht", (1.43 * sign, -3.4, 1.687), AMBER, 18, 11, 140, 1300
        for x in (-1, 0, 1):
            yield "Lukenlicht", (x, -4.37, 3.31), AMBER, 30, 14, 185, 1600
    elif mesh == "SM_Landing_Mast":
        # Each bank of six lenses is a single floodlight.
        for side in (-1, 1):
            yield "Flutlicht", (1.035 * side, 0.62, 15.26), FIELD, 4200, 105, 2350, 6500
    elif mesh == "SM_Landing_Rauchfass":
        for angle in range(15, 360, 30):
            yield "Rauchfass", radial(0.205, angle, 0.254), AMBER, 0.09, 2, 14, 470
    elif mesh == "SM_Quartier_Kessel":
        for a in range(0, 360, 40):
            yield "Feuerloch", radial(0.61, a, 0.23), FLAME, 2, 7, 53, 740
    elif mesh in ("SM_Quartier_Funk", "SM_Quartier_Aggregat"):
        radio = mesh == "SM_Quartier_Funk"
        for y in (-0.71, 0, 0.71) if radio else (0.227, 0.42, 0.613):
            pos = (0.31, y, 1.436) if radio else (0.719, y, 1.02)
            yield "Anzeige", pos, DISPLAY, 1.2 if radio else 0.16, 7, 53 if radio else 24, 580
    elif mesh == "SM_Lager_Karte":
        yield "Karte", (0, 0, 0.12), DISPLAY, 2, 20, 72, 850
    elif mesh == "SM_Raeumer_Rahmen":
        for s in (-1, 1):
            for z in (2.53, 2.76):
                yield "Fahrlicht", (3.09, s * 1.52, z), FIELD, 68, 13, 268, 2200
    elif mesh == "SM_Raeumer_Kabine":
        for side in (-1, 1):
            for j in range(3):
                yield "Dachscheinwerfer", (1.85, side * (0.42 + j * 0.367), 2.37), FIELD, 136, 17, 440, 2650
    elif mesh == "SM_Hoch_Bogenwand":
        for z in (3.03, 9.03):
            for side in (-1, 1):
                yield "Fensterlicht", (21.58, side * 2.166, z), MINT, 9, 18, 85, 1450
        yield "Fensterlicht", (21.71, 0, 13.85), MINT, 12, 20, 110, 1900
    elif mesh == "SM_Descent_Pfeilerblende":
        for z in (1.01, 2.064, 3.391):
            yield "Pfeilerlicht", (0, 0.208, z), PALE, 3, 10, 66, 950
    elif mesh == "SM_Descent_Schleusenrippe":
        for s in (-1, 1):
            yield "Rippenlicht", (s * 1.164, 0.21, 1.924), PALE, 6, 11, 92, 1150
            yield "Serviceanzeige", (s * 0.982, 0.15, 1.193), PALE, 0.35, 6, 35, 520
    elif mesh == "SM_Descent_Schacht":
        for r, s in ((6, 1), (12, -1)):
            yield "Schachtlicht", radial(r + s * 0.229, 0.39, 1.58), PALE, 3, 9, 70, 910
            yield "Sockellicht", radial(r + s * 0.227, 5, 0.302 - 10 / 54), PALE, 1.3, 10, 55, 780
    elif mesh in ("SM_Descent_Hallenbogen", "SM_Descent_Torbogen"):
        if mesh == "SM_Descent_Hallenbogen":
            for y in (-1.887, -0.657, 0.657, 1.887):
                yield "Laibung", (-0.269, y, 3.713), MINT, 6, 12, 77, 1170
        for x, z in ((-0.54, 4.755), (-0.52, 5.617), (-0.49, 6.643)):
            yield "Bogenlicht", (x, 0, z), MINT, 16, 20, 126, 1810
    elif mesh == "SM_Descent_Rammstuetze":
        for a in range(0, 360, 90):
            for side in (-1, 1):
                yield "Säulenlicht", radial(1.31, a, 5.94, 0.179 * side), MINT, 12, 19, 110, 1610
    elif mesh == "SM_Brut_Gewoelberippe":
        for side in (-1, 1):
            yield "Gewölbelicht", (17.73, side * 0.95, 4.82), (0.34, 0.68, 1), 42, 27, 375, 2100
    elif mesh == "SM_Brut_Eigruppe":
        yield "Gelege", (-0.15, 0.31, 1.51), AMBER, 245, 58, 510, 3900
        yield "Gelege", (0.18, -0.89, 0.62), (1, 0.225, 0.043), 65, 24, 255, 1900
    elif mesh == "SM_Brut_Ei":
        yield "Eilicht", (-0.55, 0, 0.97), AMBER, 91, 33, 330, 2300
    elif mesh == "SM_Brut_Harzfaeden" and in_nest:
        yield "Harz", (-0.38, 0, -0.33), (1, 0.31, 0.091), 186, 46, 482, 3200
    elif mesh == "SM_Brut_Ringbruch":
        for j in range(6):
            yield "Ringrest", radial(6.8, -23.36 + j * 9.33, -0.58), (0.39, 0.83, 1), 81, 23, 415, 3050
    elif mesh in ("SM_Landing_Spitze", "SM_Landing_Bruchspitze"):
        yield "Spitzenlicht", (0, -1.73 if mesh.endswith("Bruchspitze") else 1.73, 20), MINT, 19, 23, 156, 2500
    elif mesh == "SM_Landing_Schale":
        # Very short glow on each face of the scaled wall slab. Stay inside its thickness.
        thickness = row.get("scale", [1])[0]
        for s in (-1, 1):
            yield (
                "Wandfuge",
                (s * (0.506 + 0.04 / thickness), 0, 0.382),
                MINT,
                0.36,
                6,
                min(36, round(85 * thickness)),
                650,
            )


def world_cm(row, position):
    """Scale and rotate in Blender XYZ first, then reflect Y once into Unreal."""
    x, y, z = (a * b for a, b in zip(position, row.get("scale", (1, 1, 1)), strict=True))
    roll, pitch, yaw = map(radians, (row["roll"], -row["pitch"], -row["yaw"]))
    y, z = y * cos(roll) - z * sin(roll), y * sin(roll) + z * cos(roll)
    x, z = x * cos(pitch) + z * sin(pitch), -x * sin(pitch) + z * cos(pitch)
    x, y = x * cos(yaw) - y * sin(yaw), x * sin(yaw) + y * cos(yaw)
    return [round(c + 100 * v, 3) for c, v in zip(row["cm"], (x, -y, z), strict=True)]


def update(data):
    lights = data.setdefault("lights", [])
    lights[:] = [lamp for lamp in lights if lamp.get("kind") != "point" or "ownerIndex" not in lamp]
    for lamp in lights:
        # Keep older area lights local too. An omitted radius defaults to 20 m in game.
        if "rangeCm" not in lamp:
            lamp["rangeCm"] = max(125, round(1.24 * dist(lamp["cm"], lamp["aimCm"])))
    # The dry resin in the courtyard and shaft shares the mesh, but only the nest glows.
    in_nest = any(row["mesh"] == "SM_Brut_Deckenkappe" for row in data["instances"])
    for index, row in enumerate(data["instances"]):
        for name, pos, color, cd, diameter, reach, draw in sockets(row, in_nest=in_nest):
            lamp = {
                "source": name,
                "kind": "point",
                "ownerIndex": index,
                "cm": world_cm(row, pos),
                "colorLinear": list(color),
                "intensityCd": cd,
                "diameterCm": diameter,
                "rangeCm": reach,
                "maxDrawCm": draw,
            }
            for key in ("switch", "hidden"):
                if key in row:
                    lamp[key] = row[key]
            lights.append(lamp)
    return data


def preview(data):
    import bpy

    # A flame or illuminated diffuser must not eclipse its own bulb in Cycles.
    for mat in bpy.data.materials:
        if mat.name.split(".")[0] not in ("M_Funke", "M_Glut", "M_Licht", "Ref_Sodium", "Ref_Ice") or mat.get(
            "diffuser"
        ):
            continue
        tree = mat.node_tree
        output = next(node for node in tree.nodes if node.type == "OUTPUT_MATERIAL")
        mix = tree.nodes.new("ShaderNodeMixShader")
        tree.links.new(output.inputs[0].links[0].from_socket, mix.inputs[1])
        tree.links.new(tree.nodes.new("ShaderNodeBsdfTransparent").outputs[0], mix.inputs[2])
        tree.links.new(tree.nodes.new("ShaderNodeLightPath").outputs["Is Shadow Ray"], mix.inputs[0])
        tree.links.new(mix.outputs[0], output.inputs[0])
        mat["diffuser"] = True

    made = []
    for lamp in data["lights"]:
        if lamp.get("kind") != "point":
            continue
        bulb = bpy.data.lights.new(lamp["source"], "POINT")
        bulb.color = lamp["colorLinear"]
        bulb.energy = lamp["intensityCd"] * 0.64
        bulb.shadow_soft_size = lamp["diameterCm"] / 200
        bulb.use_custom_distance = True
        bulb.cutoff_distance = lamp["rangeCm"] / 100
        # Cycles ignores the raster cutoff. Fade direct rays smoothly to zero as well.
        bulb.use_nodes = True
        tree = bulb.node_tree
        fade = tree.nodes.new("ShaderNodeMapRange")
        fade.interpolation_type = "SMOOTHSTEP"
        fade.inputs["From Min"].default_value = 0.62 * bulb.cutoff_distance
        fade.inputs["From Max"].default_value = bulb.cutoff_distance
        fade.inputs["To Min"].default_value = 1
        fade.inputs["To Max"].default_value = 0
        emission = next(node for node in tree.nodes if node.type == "EMISSION")
        tree.links.new(tree.nodes.new("ShaderNodeLightPath").outputs["Ray Length"], fade.inputs["Value"])
        tree.links.new(fade.outputs["Result"], emission.inputs["Strength"])
        obj = bpy.data.objects.new(lamp["source"], bulb)
        bpy.context.scene.collection.objects.link(obj)
        x, y, z = lamp["cm"]
        obj.location = x / 100, -y / 100, z / 100
        obj.hide_render = obj.hide_viewport = lamp.get("hidden", False)
        made.append((obj, data["instances"][lamp["ownerIndex"]]))
    return made
