"""Phase-2-PBR-Werkstoffe (11-Jahre-Relikt & Helldivers-2-Gebrauch) für Patience.

11 eigenständige Werkstoffe (plus M_Ammo_Patience):
  - Asymmetrische Feldkratzer, abgeplatzte Keramikkanten bis auf dunklen Stahl,
    Fugenstaub/Schmutz über AO, schwarze Rauch-/Rußfahnen an den 3 Kühlfenstern
    und in der achteckigen Mündungsbremse, dunkle Ölschlieren an Verschluss,
    Auswurf & Gurt-Zuführschacht, tiefe dunkle Patina im Cult-Siegel,
    getrenntes Messing & Kupfer am Gurt sowie verwitterte Militär-Kastenpanzerung.
"""

from pathlib import Path
import bpy


def _load_img(path, non_color=True):
    p = Path(path)
    if not p.exists():
        return None
    img = bpy.data.images.load(str(p), check_existing=True)
    img.colorspace_settings.name = "Non-Color" if non_color else "sRGB"
    return img


def _box_tex(nt, img, scale=0.14):
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (scale, scale, scale)
    tx = nt.nodes.new("ShaderNodeTexImage")
    tx.image = img
    tx.projection = "BOX"
    tx.projection_blend = 0.28
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], tx.inputs["Vector"])
    return tx


def _mix_rgba(nt, fac, col_a, col_b):
    m = nt.nodes.new("ShaderNodeMix")
    m.data_type = "RGBA"
    m.clamp_factor = True
    if hasattr(fac, "node"):
        nt.links.new(fac, m.inputs["Factor"])
    else:
        m.inputs["Factor"].default_value = fac
    if hasattr(col_a, "node"):
        nt.links.new(col_a, m.inputs[6])
    else:
        m.inputs[6].default_value = (*col_a, 1.0)
    if hasattr(col_b, "node"):
        nt.links.new(col_b, m.inputs[7])
    else:
        m.inputs[7].default_value = (*col_b, 1.0)
    return m.outputs[2]


def _mix_float(nt, fac, val_a, val_b):
    m = nt.nodes.new("ShaderNodeMix")
    m.data_type = "FLOAT"
    m.clamp_factor = True
    if hasattr(fac, "node"):
        nt.links.new(fac, m.inputs["Factor"])
    else:
        m.inputs["Factor"].default_value = fac
    if hasattr(val_a, "node"):
        nt.links.new(val_a, m.inputs[2])
    else:
        m.inputs[2].default_value = val_a
    if hasattr(val_b, "node"):
        nt.links.new(val_b, m.inputs[3])
    else:
        m.inputs[3].default_value = val_b
    return m.outputs[0]


def _scratches_mask(nt, scale_x=0.06, scale_yz=1.35, thresh=0.79):
    """Erzeugt feine, asymmetrische, gerichtete Feldkratzer (kein flächiges Fleckenmuster!)."""
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (scale_x, scale_yz, scale_yz)
    mp.inputs["Rotation"].default_value = (0.18, -0.32, 0.25)
    n1 = nt.nodes.new("ShaderNodeTexNoise")
    n1.inputs["Scale"].default_value = 4.5
    n1.inputs["Detail"].default_value = 7.0
    n1.inputs["Roughness"].default_value = 0.62
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], n1.inputs["Vector"])

    # Zweite großflächige Maske, damit Kratzer nur stellenweise (asymmetrisch!) auftreten
    n2 = nt.nodes.new("ShaderNodeTexNoise")
    n2.inputs["Scale"].default_value = 0.09
    n2.inputs["Detail"].default_value = 4.0
    nt.links.new(tc.outputs["Object"], n2.inputs["Vector"])

    r1 = nt.nodes.new("ShaderNodeValToRGB")
    r1.color_ramp.elements[0].position = thresh
    r1.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    r1.color_ramp.elements[1].position = min(0.98, thresh + 0.07)
    r1.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    nt.links.new(n1.outputs["Fac"], r1.inputs["Fac"])

    r2 = nt.nodes.new("ShaderNodeValToRGB")
    r2.color_ramp.elements[0].position = 0.48
    r2.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    r2.color_ramp.elements[1].position = 0.72
    r2.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    nt.links.new(n2.outputs["Fac"], r2.inputs["Fac"])

    mul = nt.nodes.new("ShaderNodeMath")
    mul.operation = "MULTIPLY"
    mul.use_clamp = True
    nt.links.new(r1.outputs["Color"], mul.inputs[0])
    nt.links.new(r2.outputs["Color"], mul.inputs[1])
    return mul.outputs["Value"]


def _edge_and_cavity_masks(nt, grunge_sock, edge_radius=0.24, ao_dist=1.8, edge_low=0.22, edge_high=0.56, cav_strength=0.65):
    """Saubere Dual-Bevel-Kantenabplatzer (NUR an echten Kanten!) + kontrollierte AO-Fugenmaske."""
    b0 = nt.nodes.new("ShaderNodeBevel")
    b0.samples = 4
    b0.inputs["Radius"].default_value = 0.0
    b1 = nt.nodes.new("ShaderNodeBevel")
    b1.samples = 8
    b1.inputs["Radius"].default_value = edge_radius

    vsub = nt.nodes.new("ShaderNodeVectorMath")
    vsub.operation = "DISTANCE"
    nt.links.new(b0.outputs["Normal"], vsub.inputs[0])
    nt.links.new(b1.outputs["Normal"], vsub.inputs[1])

    ramp_e = nt.nodes.new("ShaderNodeValToRGB")
    ramp_e.color_ramp.elements[0].position = edge_low
    ramp_e.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    ramp_e.color_ramp.elements[1].position = edge_high
    ramp_e.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    nt.links.new(vsub.outputs["Value"], ramp_e.inputs["Fac"])

    # Asymmetrische Aufbruchmaske (verhindert gleichmäßig abgeriebene Spielzeug-Kanten!)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    brk = nt.nodes.new("ShaderNodeTexNoise")
    brk.inputs["Scale"].default_value = 0.22
    brk.inputs["Detail"].default_value = 6.0
    brk.inputs["Roughness"].default_value = 0.68
    nt.links.new(tc.outputs["Object"], brk.inputs["Vector"])

    br_r = nt.nodes.new("ShaderNodeValToRGB")
    br_r.color_ramp.elements[0].position = 0.36
    br_r.color_ramp.elements[0].color = (0.12, 0.12, 0.12, 1.0)
    br_r.color_ramp.elements[1].position = 0.68
    br_r.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    nt.links.new(brk.outputs["Fac"], br_r.inputs["Fac"])

    mul_e = nt.nodes.new("ShaderNodeMath")
    mul_e.operation = "MULTIPLY"
    mul_e.use_clamp = True
    nt.links.new(ramp_e.outputs["Color"], mul_e.inputs[0])
    nt.links.new(br_r.outputs["Color"], mul_e.inputs[1])

    if grunge_sock is not None:
        mul2 = nt.nodes.new("ShaderNodeMath")
        mul2.operation = "MULTIPLY"
        mul2.use_clamp = True
        nt.links.new(mul_e.outputs["Value"], mul2.inputs[0])
        gr_r = nt.nodes.new("ShaderNodeValToRGB")
        gr_r.color_ramp.elements[0].position = 0.25
        gr_r.color_ramp.elements[0].color = (0.42, 0.42, 0.42, 1.0)
        gr_r.color_ramp.elements[1].position = 0.72
        gr_r.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
        nt.links.new(grunge_sock, gr_r.inputs["Fac"])
        nt.links.new(gr_r.outputs["Color"], mul2.inputs[1])
        edge_out = mul2.outputs["Value"]
    else:
        edge_out = mul_e.outputs["Value"]

    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.samples = 10
    ao.inputs["Distance"].default_value = ao_dist
    inv_ao = nt.nodes.new("ShaderNodeMath")
    inv_ao.operation = "SUBTRACT"
    inv_ao.inputs[0].default_value = 1.0
    nt.links.new(ao.outputs["AO"], inv_ao.inputs[1])

    ramp_c = nt.nodes.new("ShaderNodeValToRGB")
    ramp_c.color_ramp.elements[0].position = 0.26
    ramp_c.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    ramp_c.color_ramp.elements[1].position = 0.76
    ramp_c.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    nt.links.new(inv_ao.outputs["Value"], ramp_c.inputs["Fac"])

    cav_mul = nt.nodes.new("ShaderNodeMath")
    cav_mul.operation = "MULTIPLY"
    cav_mul.use_clamp = True
    nt.links.new(ramp_c.outputs["Color"], cav_mul.inputs[0])
    cav_mul.inputs[1].default_value = cav_strength

    return edge_out, cav_mul.outputs["Value"]


def _pos_box_mask(nt, x0, x1, z0, z1, feather=3.5):
    """Weiche räumliche Maske in Waffen-X/Z (z. B. für Kühlfenster-Ruß oder Verschluss-Öl)."""
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])

    def band(sock, lo, hi):
        up = nt.nodes.new("ShaderNodeMapRange")
        up.inputs["From Min"].default_value = lo - feather
        up.inputs["From Max"].default_value = lo + feather * 0.4
        nt.links.new(sock, up.inputs["Value"])
        dn = nt.nodes.new("ShaderNodeMapRange")
        dn.inputs["From Min"].default_value = hi - feather * 0.4
        dn.inputs["From Max"].default_value = hi + feather
        dn.inputs["To Min"].default_value = 1.0
        dn.inputs["To Max"].default_value = 0.0
        nt.links.new(sock, dn.inputs["Value"])
        m = nt.nodes.new("ShaderNodeMath")
        m.operation = "MULTIPLY"
        m.use_clamp = True
        nt.links.new(up.outputs["Result"], m.inputs[0])
        nt.links.new(dn.outputs["Result"], m.inputs[1])
        return m.outputs["Value"]

    bx = band(sep.outputs["X"], x0, x1)
    bz = band(sep.outputs["Z"], z0, z1)
    m = nt.nodes.new("ShaderNodeMath")
    m.operation = "MULTIPLY"
    m.use_clamp = True
    nt.links.new(bx, m.inputs[0])
    nt.links.new(bz, m.inputs[1])
    return m.outputs["Value"]


def _build_weathered_mat(
    name,
    base_rgb,
    grime_var_rgb,
    edge_rgb,
    dirt_rgb,
    base_met,
    edge_met,
    base_rough_range,
    edge_rough,
    dirt_rough,
    scan_rough_img,
    grunge_img,
    scale=0.14,
    bump_strength=0.12,
    edge_radius=0.24,
    ao_dist=1.8,
    cav_strength=0.65,
    scratch_strength=0.38,
    vent_soot=False,
    muzzle_soot=False,
    oil_zone=False,
    crack_scorch=False,
):
    mat = bpy.data.materials.new(name)
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")

    tx_gr = _box_tex(nt, grunge_img, scale=0.055) if grunge_img else None
    tx_ro = _box_tex(nt, scan_rough_img, scale=scale) if scan_rough_img else None

    edge_f, cav_f = _edge_and_cavity_masks(
        nt,
        tx_gr.outputs["Color"] if tx_gr else None,
        edge_radius=edge_radius,
        ao_dist=ao_dist,
        cav_strength=cav_strength,
    )
    scr_f = _scratches_mask(nt) if scratch_strength > 0.0 else None

    # Weiche, organische 11-Jahre-Tonwertvariation (keine harten Digital-Camo-Flecken!)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mac = nt.nodes.new("ShaderNodeTexNoise")
    mac.inputs["Scale"].default_value = 0.055
    mac.inputs["Detail"].default_value = 5.0
    mac.inputs["Roughness"].default_value = 0.58
    nt.links.new(tc.outputs["Object"], mac.inputs["Vector"])
    mac_r = nt.nodes.new("ShaderNodeValToRGB")
    mac_r.color_ramp.elements[0].position = 0.25
    mac_r.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    mac_r.color_ramp.elements[1].position = 0.78
    mac_r.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    nt.links.new(mac.outputs["Fac"], mac_r.inputs["Fac"])
    base_col = _mix_rgba(nt, mac_r.outputs["Color"], grime_var_rgb, base_rgb)

    if tx_ro is not None:
        mr = nt.nodes.new("ShaderNodeMapRange")
        mr.inputs["From Min"].default_value = 0.14
        mr.inputs["From Max"].default_value = 0.86
        mr.inputs["To Min"].default_value = base_rough_range[0]
        mr.inputs["To Max"].default_value = base_rough_range[1]
        nt.links.new(tx_ro.outputs["Color"], mr.inputs["Value"])
        base_r = mr.outputs["Result"]
    else:
        base_r = 0.5 * (base_rough_range[0] + base_rough_range[1])

    # Schicht 1: Kantenabplatzer & Kratzer (kombiniert)
    wear_f = edge_f
    if scr_f is not None:
        sc_mul = nt.nodes.new("ShaderNodeMath")
        sc_mul.operation = "MULTIPLY"
        nt.links.new(scr_f, sc_mul.inputs[0])
        sc_mul.inputs[1].default_value = scratch_strength
        w_max = nt.nodes.new("ShaderNodeMath")
        w_max.operation = "MAXIMUM"
        w_max.use_clamp = True
        nt.links.new(edge_f, w_max.inputs[0])
        nt.links.new(sc_mul.outputs["Value"], w_max.inputs[1])
        wear_f = w_max.outputs["Value"]

    col_1 = _mix_rgba(nt, wear_f, base_col, edge_rgb)
    met_1 = _mix_float(nt, wear_f, base_met, edge_met)
    rou_1 = _mix_float(nt, wear_f, base_r, edge_rough)

    # Schicht 2: Dunkler Fugenstaub / Schmutz in AO-Vertiefungen
    col_2 = _mix_rgba(nt, cav_f, col_1, dirt_rgb)
    met_2 = _mix_float(nt, cav_f, met_1, 0.0)
    rou_2 = _mix_float(nt, cav_f, rou_1, dirt_rough)

    # Schicht 3a: Schwarzer Rauch- & Pulverruß gezielt um die 3 Kühlfenster (X = 37..51, Z = 8.4..12.6)!
    if vent_soot:
        vz = _pos_box_mask(nt, 37.2, 50.8, 8.6, 12.5, feather=2.4)
        vn = nt.nodes.new("ShaderNodeTexNoise")
        vn.inputs["Scale"].default_value = 0.16
        vn.inputs["Detail"].default_value = 5.0
        nt.links.new(tc.outputs["Object"], vn.inputs["Vector"])
        vm = nt.nodes.new("ShaderNodeMath")
        vm.operation = "MULTIPLY"
        vm.use_clamp = True
        nt.links.new(vz, vm.inputs[0])
        nt.links.new(vn.outputs["Fac"], vm.inputs[1])
        vscale = nt.nodes.new("ShaderNodeMath")
        vscale.operation = "MULTIPLY"
        vscale.use_clamp = True
        nt.links.new(vm.outputs["Value"], vscale.inputs[0])
        vscale.inputs[1].default_value = 0.78
        col_2 = _mix_rgba(nt, vscale.outputs["Value"], col_2, (0.022, 0.021, 0.020))
        met_2 = _mix_float(nt, vscale.outputs["Value"], met_2, 0.0)
        rou_2 = _mix_float(nt, vscale.outputs["Value"], rou_2, 0.92)

    # Schicht 3b: Schmaler dunkler Bruch-Schmutz direkt an der Kintsugi-Risskante (kein breiter Nebel!)
    if crack_scorch:
        cz = _pos_box_mask(nt, 31.8, 34.4, 4.0, 11.2, feather=0.9)
        cm = nt.nodes.new("ShaderNodeMath")
        cm.operation = "MULTIPLY"
        cm.use_clamp = True
        nt.links.new(cz, cm.inputs[0])
        nt.links.new(cav_f, cm.inputs[1])
        col_2 = _mix_rgba(nt, cm.outputs["Value"], col_2, (0.020, 0.016, 0.014))
        rou_2 = _mix_float(nt, cm.outputs["Value"], rou_2, 0.88)

    # Schicht 3c: Dunkle Ölschlieren um Verschluss, Auswurf & Zuführschacht (X = 3..15, Z = 1.5..10.2)!
    if oil_zone:
        oz = _pos_box_mask(nt, 3.5, 14.5, 1.8, 10.0, feather=2.8)
        on = nt.nodes.new("ShaderNodeTexNoise")
        on.inputs["Scale"].default_value = 0.28
        on.inputs["Detail"].default_value = 5.0
        nt.links.new(tc.outputs["Object"], on.inputs["Vector"])
        om = nt.nodes.new("ShaderNodeMath")
        om.operation = "MULTIPLY"
        om.use_clamp = True
        nt.links.new(oz, om.inputs[0])
        nt.links.new(on.outputs["Fac"], om.inputs[1])
        col_2 = _mix_rgba(nt, om.outputs["Value"], col_2, (0.012, 0.013, 0.015))
        rou_2 = _mix_float(nt, om.outputs["Value"], rou_2, 0.22)  # Feuchter dunkler Waffenöl-Glanz!

    # Schicht 3d: Kräftiger Mündungsruß & Hitzeanlassfarben an Bremse/Lauf (X > 60 cm)
    if muzzle_soot:
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
        mr_h = nt.nodes.new("ShaderNodeMapRange")
        mr_h.inputs["From Min"].default_value = 58.0
        mr_h.inputs["From Max"].default_value = 71.0
        mr_h.inputs["To Min"].default_value = 0.0
        mr_h.inputs["To Max"].default_value = 0.55
        nt.links.new(sep.outputs["X"], mr_h.inputs["Value"])
        col_2 = _mix_rgba(nt, mr_h.outputs["Result"], col_2, (0.14, 0.095, 0.062))

        mr_s = nt.nodes.new("ShaderNodeMapRange")
        mr_s.inputs["From Min"].default_value = 65.5
        mr_s.inputs["From Max"].default_value = 73.5
        mr_s.inputs["To Min"].default_value = 0.0
        mr_s.inputs["To Max"].default_value = 0.95
        nt.links.new(sep.outputs["X"], mr_s.inputs["Value"])
        soot_f = nt.nodes.new("ShaderNodeMath")
        soot_f.operation = "MULTIPLY"
        soot_f.use_clamp = True
        nt.links.new(mr_s.outputs["Result"], soot_f.inputs[0])
        # Ruß stark in Kammern UND leicht an den Auslasslippen
        soot_base = nt.nodes.new("ShaderNodeMath")
        soot_base.operation = "MAXIMUM"
        nt.links.new(cav_f, soot_base.inputs[0])
        soot_base.inputs[1].default_value = 0.35
        nt.links.new(soot_base.outputs["Value"], soot_f.inputs[1])
        col_2 = _mix_rgba(nt, soot_f.outputs["Value"], col_2, (0.010, 0.010, 0.011))
        met_2 = _mix_float(nt, soot_f.outputs["Value"], met_2, 0.0)
        rou_2 = _mix_float(nt, soot_f.outputs["Value"], rou_2, 0.94)

    nt.links.new(col_2, bsdf.inputs["Base Color"])
    nt.links.new(met_2, bsdf.inputs["Metallic"])
    nt.links.new(rou_2, bsdf.inputs["Roughness"])

    # Kombiniertes Mikro-Relief aus CC0-Scan + Kratzer-Tiefe!
    if scan_rough_img is not None:
        tx_b = _box_tex(nt, scan_rough_img, scale=scale)
        h_sock = tx_b.outputs["Color"]
        if scr_f is not None:
            sub = nt.nodes.new("ShaderNodeMath")
            sub.operation = "SUBTRACT"
            nt.links.new(h_sock, sub.inputs[0])
            sc_d = nt.nodes.new("ShaderNodeMath")
            sc_d.operation = "MULTIPLY"
            nt.links.new(scr_f, sc_d.inputs[0])
            sc_d.inputs[1].default_value = 0.45
            nt.links.new(sc_d.outputs["Value"], sub.inputs[1])
            h_sock = sub.outputs["Value"]
        bmp = nt.nodes.new("ShaderNodeBump")
        bmp.inputs["Strength"].default_value = bump_strength
        bmp.inputs["Distance"].default_value = 0.12
        nt.links.new(h_sock, bmp.inputs["Height"])
        nt.links.new(bmp.outputs["Normal"], bsdf.inputs["Normal"])

    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def create_patience_materials(cc0_dir):
    """Erstellt alle 11 verwitterten Helldivers-2-PBR-Werkstoffe (OHNE Riffelblech!) + M_Ammo_Patience + Prüfshader."""
    cc0 = Path(cc0_dir)
    # NUR echte, gewalzte/verwitterte CC0-Scans (KEIN metal_plate / metal_blue_metal_plate Riffelblech!)
    img_steel_r = _load_img(cc0 / "green_metal_rust_rough_1k.png")
    img_plaster_r = _load_img(cc0 / "plaster_grey_04_rough_1k.png")
    img_leather_r = _load_img(cc0 / "leather_brown_leather_Rough.png")

    mats = {}

    # 1. Kühle dunkle Phosphatier-Waffenstahl-Legierung + Ölschlieren an Verschluss/Zuführschacht + blanke Kanten
    mats["M_Patience_Steel"] = _build_weathered_mat(
        "M_Patience_Steel",
        base_rgb=(0.036, 0.041, 0.049),
        grime_var_rgb=(0.022, 0.025, 0.031),
        edge_rgb=(0.38, 0.41, 0.45),
        dirt_rgb=(0.052, 0.048, 0.040),
        base_met=0.88,
        edge_met=1.0,
        base_rough_range=(0.40, 0.56),
        edge_rough=0.18,
        dirt_rough=0.86,
        scan_rough_img=img_steel_r,
        grunge_img=img_steel_r,
        scale=0.14,
        bump_strength=0.09,
        edge_radius=0.22,
        ao_dist=1.8,
        cav_strength=0.58,
        scratch_strength=0.45,
        oil_zone=True,
    )

    # 2. 11-Jahre-Relikt-Keramik (Laufmantel): warmes gealtertes Elfenbein wie relikt.webp, scharfe Kantenabplatzer, Kühlfenster-Ruß!
    mats["M_Patience_Ceramic"] = _build_weathered_mat(
        "M_Patience_Ceramic",
        base_rgb=(0.64, 0.58, 0.46),
        grime_var_rgb=(0.46, 0.41, 0.32),
        edge_rgb=(0.085, 0.090, 0.098),  # Abgeplatzte scharfe Keramikkanten -> dunkler Grundstahl!
        dirt_rgb=(0.095, 0.082, 0.062),
        base_met=0.0,
        edge_met=0.88,
        base_rough_range=(0.62, 0.78),
        edge_rough=0.28,
        dirt_rough=0.90,
        scan_rough_img=img_plaster_r,
        grunge_img=img_steel_r,
        scale=0.12,
        bump_strength=0.12,
        edge_radius=0.26,
        ao_dist=1.7,
        cav_strength=0.52,
        scratch_strength=0.32,
        vent_soot=True,
        crack_scorch=True,
    )

    # 3. Große, kraftvolle Karmesin-Panzerplatte (unverkennbar ROT wie relikt.webp, blanke Metallabplatzer an Kanten!)
    mats["M_Patience_Crimson"] = _build_weathered_mat(
        "M_Patience_Crimson",
        base_rgb=(0.32, 0.024, 0.019),
        grime_var_rgb=(0.19, 0.014, 0.012),
        edge_rgb=(0.30, 0.32, 0.35),  # Blanker Stahl an abgeplatzten Panzerkanten!
        dirt_rgb=(0.055, 0.018, 0.014),
        base_met=0.04,
        edge_met=0.92,
        base_rough_range=(0.48, 0.64),
        edge_rough=0.24,
        dirt_rough=0.84,
        scan_rough_img=img_plaster_r,
        grunge_img=img_steel_r,
        scale=0.14,
        bump_strength=0.10,
        edge_radius=0.24,
        ao_dist=1.4,
        cav_strength=0.40,
        scratch_strength=0.36,
        crack_scorch=True,
    )

    # 4. Verwitterte Militär-Munitionskasten-Panzerung (warmes staubiges Knochen-Khaki wie relikt.webp, blank gescheuerte Rippen!)
    mats["M_Patience_BoxArmor"] = _build_weathered_mat(
        "M_Patience_BoxArmor",
        base_rgb=(0.44, 0.39, 0.30),
        grime_var_rgb=(0.28, 0.25, 0.19),
        edge_rgb=(0.28, 0.30, 0.32),
        dirt_rgb=(0.075, 0.065, 0.048),
        base_met=0.10,
        edge_met=0.92,
        base_rough_range=(0.60, 0.78),
        edge_rough=0.26,
        dirt_rough=0.90,
        scan_rough_img=img_steel_r,
        grunge_img=img_steel_r,
        scale=0.15,
        bump_strength=0.11,
        edge_radius=0.25,
        ao_dist=1.6,
        cav_strength=0.52,
        scratch_strength=0.42,
    )

    # 5. Mündungsbremse & Laufstahl (kräftiger Pulverruß in Kammern + Hitzeanlassfarben + blanke Fasen!)
    mats["M_Patience_BrakeSteel"] = _build_weathered_mat(
        "M_Patience_BrakeSteel",
        base_rgb=(0.068, 0.074, 0.084),
        grime_var_rgb=(0.036, 0.040, 0.046),
        edge_rgb=(0.42, 0.44, 0.48),
        dirt_rgb=(0.022, 0.021, 0.020),
        base_met=0.96,
        edge_met=1.0,
        base_rough_range=(0.28, 0.44),
        edge_rough=0.16,
        dirt_rough=0.88,
        scan_rough_img=img_steel_r,
        grunge_img=img_steel_r,
        scale=0.18,
        bump_strength=0.08,
        edge_radius=0.22,
        ao_dist=2.2,
        cav_strength=0.62,
        scratch_strength=0.35,
        muzzle_soot=True,
    )

    # 6. Gezogenes Patronenmessing
    mats["M_Patience_Brass"] = _build_weathered_mat(
        "M_Patience_Brass",
        base_rgb=(0.62, 0.40, 0.095),
        grime_var_rgb=(0.42, 0.26, 0.060),
        edge_rgb=(0.82, 0.62, 0.22),
        dirt_rgb=(0.10, 0.065, 0.022),
        base_met=1.0,
        edge_met=1.0,
        base_rough_range=(0.22, 0.36),
        edge_rough=0.15,
        dirt_rough=0.60,
        scan_rough_img=img_steel_r,
        grunge_img=img_steel_r,
        scale=0.24,
        bump_strength=0.04,
        edge_radius=0.12,
        ao_dist=1.2,
        cav_strength=0.45,
        scratch_strength=0.20,
    )

    # 7. Kupfer-Mantelgeschosse (klar vom Messing abgesetzt!)
    mats["M_Patience_Copper"] = _build_weathered_mat(
        "M_Patience_Copper",
        base_rgb=(0.54, 0.175, 0.068),
        grime_var_rgb=(0.34, 0.110, 0.042),
        edge_rgb=(0.76, 0.32, 0.14),
        dirt_rgb=(0.09, 0.038, 0.018),
        base_met=1.0,
        edge_met=1.0,
        base_rough_range=(0.22, 0.36),
        edge_rough=0.16,
        dirt_rough=0.58,
        scan_rough_img=img_steel_r,
        grunge_img=img_steel_r,
        scale=0.26,
        bump_strength=0.04,
        edge_radius=0.12,
        ao_dist=1.1,
        cav_strength=0.42,
        scratch_strength=0.18,
    )

    # 8. Strahlendes gehämmertes Kintsugi-Reparaturgold (leuchtet klar auf der roten Platte wie relikt.webp!)
    mats["M_Patience_KintsugiGold"] = _build_weathered_mat(
        "M_Patience_KintsugiGold",
        base_rgb=(0.86, 0.56, 0.095),
        grime_var_rgb=(0.64, 0.40, 0.065),
        edge_rgb=(1.0, 0.80, 0.26),
        dirt_rgb=(0.14, 0.085, 0.018),
        base_met=0.99,
        edge_met=1.0,
        base_rough_range=(0.18, 0.32),
        edge_rough=0.14,
        dirt_rough=0.58,
        scan_rough_img=img_steel_r,
        grunge_img=img_steel_r,
        scale=0.26,
        bump_strength=0.10,
        edge_radius=0.12,
        ao_dist=0.9,
        cav_strength=0.32,
        scratch_strength=0.15,
    )

    # 9. Tief patiniertes Gussgold für das Cult-of-the-First-Engine-Siegel (helle Reliefgrate, tiefdunkle Rillen!)
    mats["M_Patience_SealGold"] = _build_weathered_mat(
        "M_Patience_SealGold",
        base_rgb=(0.72, 0.44, 0.075),
        grime_var_rgb=(0.48, 0.28, 0.048),
        edge_rgb=(0.98, 0.74, 0.22),
        dirt_rgb=(0.022, 0.014, 0.005),  # Tiefschwarze Antik-Patina in den Siegel-Rillen!
        base_met=0.96,
        edge_met=1.0,
        base_rough_range=(0.24, 0.42),
        edge_rough=0.16,
        dirt_rough=0.78,
        scan_rough_img=img_steel_r,
        grunge_img=img_steel_r,
        scale=0.26,
        bump_strength=0.09,
        edge_radius=0.10,
        ao_dist=1.25,
        cav_strength=0.72,
        scratch_strength=0.18,
    )

    # 10. Tiefmattes Anthrazit-Gummi (Pistolengriff, Vorderschaft, Schaftkappe – KEINE braunen Camo-Flecken!)
    mats["M_Patience_Rubber"] = _build_weathered_mat(
        "M_Patience_Rubber",
        base_rgb=(0.018, 0.019, 0.022),
        grime_var_rgb=(0.024, 0.025, 0.028),
        edge_rgb=(0.050, 0.052, 0.056),  # Leicht abgegriffene Handkontaktstellen!
        dirt_rgb=(0.052, 0.048, 0.040),  # Dezenter Staub tief in Griff-Rillen!
        base_met=0.0,
        edge_met=0.0,
        base_rough_range=(0.76, 0.90),
        edge_rough=0.56,
        dirt_rough=0.94,
        scan_rough_img=img_leather_r,
        grunge_img=img_steel_r,
        scale=0.28,
        bump_strength=0.12,
        edge_radius=0.20,
        ao_dist=1.4,
        cav_strength=0.42,
        scratch_strength=0.15,
    )

    # 11. Entspiegeltes dunkles Optikglas
    m_glass = bpy.data.materials.new("M_Patience_OpticGlass")
    nt = m_glass.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (0.010, 0.038, 0.032, 1.0)
    bsdf.inputs["Metallic"].default_value = 0.0
    bsdf.inputs["Roughness"].default_value = 0.06
    bsdf.inputs["IOR"].default_value = 1.52
    if "Coat Weight" in bsdf.inputs:
        bsdf.inputs["Coat Weight"].default_value = 0.85
        bsdf.inputs["Coat Roughness"].default_value = 0.05
        bsdf.inputs["Coat Tint"].default_value = (0.42, 0.90, 0.62, 1.0)
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    mats["M_Patience_OpticGlass"] = m_glass

    # 12. Dezentes M_Ammo_Patience (UV0.x < Fill -> gedämpftes taktisches Bernsteinrot, kein greller Pfirsichbalken!)
    m_ammo = bpy.data.materials.new("M_Ammo_Patience")
    nt = m_ammo.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    uv = nt.nodes.new("ShaderNodeUVMap")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    fill_val = nt.nodes.new("ShaderNodeValue")
    fill_val.name = "Fill"
    fill_val.outputs[0].default_value = 0.80
    lt = nt.nodes.new("ShaderNodeMath")
    lt.operation = "LESS_THAN"
    nt.links.new(uv.outputs["UV"], sep.inputs["Vector"])
    nt.links.new(sep.outputs["X"], lt.inputs[0])
    nt.links.new(fill_val.outputs[0], lt.inputs[1])

    bsdf.inputs["Base Color"].default_value = (0.025, 0.026, 0.030, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.22
    em_col = _mix_rgba(nt, lt.outputs["Value"], (0.0, 0.0, 0.0), (0.85, 0.24, 0.03))
    nt.links.new(em_col, bsdf.inputs["Emission Color"])
    em_str = _mix_float(nt, lt.outputs["Value"], 0.0, 1.35)
    nt.links.new(em_str, bsdf.inputs["Emission Strength"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    def make_simple(mname, rgb, rough=0.56, alpha=1.0, wire=False):
        m = bpy.data.materials.new(mname)
        n = m.node_tree
        n.nodes.clear()
        o = n.nodes.new("ShaderNodeOutputMaterial")
        b = n.nodes.new("ShaderNodeBsdfPrincipled")
        b.inputs["Roughness"].default_value = rough
        if wire:
            wf = n.nodes.new("ShaderNodeWireframe")
            wf.use_pixel_size = True
            wf.inputs["Size"].default_value = 1.1
            mx = n.nodes.new("ShaderNodeMix")
            mx.data_type = "RGBA"
            mx.inputs[6].default_value = (*rgb, 1.0)
            mx.inputs[7].default_value = (0.03, 0.035, 0.045, 1.0)
            n.links.new(wf.outputs["Fac"], mx.inputs["Factor"])
            n.links.new(mx.outputs[2], b.inputs["Base Color"])
        else:
            b.inputs["Base Color"].default_value = (*rgb, 1.0)
        if alpha < 0.999:
            b.inputs["Alpha"].default_value = alpha
        n.links.new(b.outputs["BSDF"], o.inputs["Surface"])
        return m

    aux = {
        "ammo": m_ammo,
        "pure_clay": make_simple("Inspect_PureClay", (0.42, 0.42, 0.42), rough=0.56),
        "wire_clay": make_simple("Inspect_WireClay", (0.70, 0.70, 0.70), rough=0.64, wire=True),
        "glove_r": make_simple("Inspect_GloveR", (0.72, 0.42, 0.20), rough=0.68, alpha=0.52),
        "glove_l": make_simple("Inspect_GloveL", (0.72, 0.42, 0.20), rough=0.68, alpha=0.52),
        "glove_l_back8": make_simple("Inspect_GloveLBack8", (0.18, 0.68, 0.48), rough=0.68, alpha=0.52),
        "watchbill": make_simple("Inspect_Watchbill", (0.18, 0.48, 0.80), rough=0.64, alpha=0.40),
    }
    return mats, aux


def build_baked_eval_material(
    name,
    c_path,
    n_path,
    orm_path,
    detail_n_path=None,
    detail_r_path=None,
    detail_scale=24.0,
    detail_n_strength=0.42,
    detail_r_strength=0.14,
):
    """Unreal-äquivalentes PBR-Material aus gebackenen Karten (DirectX -Y -> GL +Y) + kachelnder 512er Detailkarte."""
    mat = bpy.data.materials.new(name)
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")

    tc = nt.nodes.new("ShaderNodeTexCoord")

    # Base Color (sRGB) + subtile gebackene AO-Vertiefung (wie UE5 Material AO)
    tx_c = nt.nodes.new("ShaderNodeTexImage")
    tx_c.image = _load_img(c_path, non_color=False)
    nt.links.new(tc.outputs["UV"], tx_c.inputs["Vector"])

    # ORM (linear: R=AO, G=Roughness, B=Metallic)
    tx_orm = nt.nodes.new("ShaderNodeTexImage")
    tx_orm.image = _load_img(orm_path, non_color=True)
    nt.links.new(tc.outputs["UV"], tx_orm.inputs["Vector"])
    sep_orm = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(tx_orm.outputs["Color"], sep_orm.inputs["Color"])

    # AO nur ganz dezent auf Base Color (0.12, da Fugen-Schmutz bereits in Base Color gebacken ist!)
    ao_mix = nt.nodes.new("ShaderNodeMix")
    ao_mix.data_type = "RGBA"
    ao_mix.blend_type = "MULTIPLY"
    ao_mix.inputs["Factor"].default_value = 0.12
    nt.links.new(tx_c.outputs["Color"], ao_mix.inputs[6])
    nt.links.new(sep_orm.outputs["Red"], ao_mix.inputs[7])
    nt.links.new(ao_mix.outputs[2], bsdf.inputs["Base Color"])
    nt.links.new(sep_orm.outputs["Blue"], bsdf.inputs["Metallic"])

    # Optional: kachelnde 512er Detail-Rauheit einmischen
    if detail_r_path and Path(detail_r_path).exists():
        mp_d = nt.nodes.new("ShaderNodeMapping")
        mp_d.inputs["Scale"].default_value = (detail_scale, detail_scale, detail_scale)
        nt.links.new(tc.outputs["UV"], mp_d.inputs["Vector"])
        tx_dr = nt.nodes.new("ShaderNodeTexImage")
        tx_dr.image = _load_img(detail_r_path, non_color=True)
        nt.links.new(mp_d.outputs["Vector"], tx_dr.inputs["Vector"])
        sub_r = nt.nodes.new("ShaderNodeMath")
        sub_r.operation = "SUBTRACT"
        nt.links.new(tx_dr.outputs["Color"], sub_r.inputs[0])
        sub_r.inputs[1].default_value = 0.5
        mul_r = nt.nodes.new("ShaderNodeMath")
        mul_r.operation = "MULTIPLY"
        nt.links.new(sub_r.outputs["Value"], mul_r.inputs[0])
        mul_r.inputs[1].default_value = detail_r_strength
        add_r = nt.nodes.new("ShaderNodeMath")
        add_r.operation = "ADD"
        add_r.use_clamp = True
        nt.links.new(sep_orm.outputs["Green"], add_r.inputs[0])
        nt.links.new(mul_r.outputs["Value"], add_r.inputs[1])
        nt.links.new(add_r.outputs["Value"], bsdf.inputs["Roughness"])
    else:
        nt.links.new(sep_orm.outputs["Green"], bsdf.inputs["Roughness"])

    # DirectX (-Y) Basis-Normalenkarte einlesen
    tx_n = nt.nodes.new("ShaderNodeTexImage")
    tx_n.image = _load_img(n_path, non_color=True)
    nt.links.new(tc.outputs["UV"], tx_n.inputs["Vector"])
    sep_n = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(tx_n.outputs["Color"], sep_n.inputs["Color"])

    r_sock = sep_n.outputs["Red"]
    g_sock = sep_n.outputs["Green"]
    b_sock = sep_n.outputs["Blue"]

    # Optional: Tangentenraum-Detailnormale (ebenfalls DirectX -Y) via UDN-Addition sauber einmischen!
    if detail_n_path and Path(detail_n_path).exists():
        mp_dn = nt.nodes.new("ShaderNodeMapping")
        mp_dn.inputs["Scale"].default_value = (detail_scale, detail_scale, detail_scale)
        nt.links.new(tc.outputs["UV"], mp_dn.inputs["Vector"])
        tx_dn = nt.nodes.new("ShaderNodeTexImage")
        tx_dn.image = _load_img(detail_n_path, non_color=True)
        nt.links.new(mp_dn.outputs["Vector"], tx_dn.inputs["Vector"])
        sep_dn = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(tx_dn.outputs["Color"], sep_dn.inputs["Color"])

        def blend_ch(base_s, det_s):
            sub = nt.nodes.new("ShaderNodeMath")
            sub.operation = "SUBTRACT"
            nt.links.new(det_s, sub.inputs[0])
            sub.inputs[1].default_value = 0.5
            mul = nt.nodes.new("ShaderNodeMath")
            mul.operation = "MULTIPLY"
            nt.links.new(sub.outputs["Value"], mul.inputs[0])
            mul.inputs[1].default_value = detail_n_strength
            add = nt.nodes.new("ShaderNodeMath")
            add.operation = "ADD"
            add.use_clamp = True
            nt.links.new(base_s, add.inputs[0])
            nt.links.new(mul.outputs["Value"], add.inputs[1])
            return add.outputs["Value"]

        r_sock = blend_ch(r_sock, sep_dn.outputs["Red"])
        g_sock = blend_ch(g_sock, sep_dn.outputs["Green"])

    # DirectX (-Y) -> Blender OpenGL (+Y) zurückspiegeln
    inv_g = nt.nodes.new("ShaderNodeMath")
    inv_g.operation = "SUBTRACT"
    inv_g.inputs[0].default_value = 1.0
    nt.links.new(g_sock, inv_g.inputs[1])
    comb_n = nt.nodes.new("ShaderNodeCombineColor")
    nt.links.new(r_sock, comb_n.inputs["Red"])
    nt.links.new(inv_g.outputs["Value"], comb_n.inputs["Green"])
    nt.links.new(b_sock, comb_n.inputs["Blue"])

    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nmap.inputs["Strength"].default_value = 1.0
    nt.links.new(comb_n.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])

    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def create_baked_material_set(prefix, c_path, n_path, orm_path, base_mats, detail_dir=None):
    """Baut pro Werkstoff-Slot das passende Unreal-äquivalente Material (mit werkstoffspezifischer 512er Detailkarte)."""
    det = Path(detail_dir) if detail_dir else None
    metal_slots = {
        "M_Patience_Steel",
        "M_Patience_BrakeSteel",
        "M_Patience_Brass",
        "M_Patience_Copper",
        "M_Patience_KintsugiGold",
        "M_Patience_SealGold",
    }
    ceramic_slots = {"M_Patience_Ceramic", "M_Patience_Crimson", "M_Patience_BoxArmor"}
    rubber_slots = {"M_Patience_Rubber"}

    out = {}
    if det is not None:
        m_metal = build_baked_eval_material(
            f"{prefix}_Metal",
            c_path,
            n_path,
            orm_path,
            det / "T_Detail_Metal_512_N.png",
            det / "T_Detail_Metal_512_R.png",
            detail_scale=26.0,
            detail_n_strength=0.45,
            detail_r_strength=0.14,
        )
        m_cer = build_baked_eval_material(
            f"{prefix}_Ceramic",
            c_path,
            n_path,
            orm_path,
            det / "T_Detail_Ceramic_512_N.png",
            det / "T_Detail_Ceramic_512_R.png",
            detail_scale=20.0,
            detail_n_strength=0.48,
            detail_r_strength=0.16,
        )
        m_rub = build_baked_eval_material(
            f"{prefix}_Rubber",
            c_path,
            n_path,
            orm_path,
            det / "T_Detail_Rubber_512_N.png",
            det / "T_Detail_Rubber_512_R.png",
            detail_scale=30.0,
            detail_n_strength=0.52,
            detail_r_strength=0.14,
        )
    else:
        m_plain = build_baked_eval_material(f"{prefix}_Plain", c_path, n_path, orm_path)
        m_metal = m_cer = m_rub = m_plain

    for slot_name in base_mats:
        if slot_name == "M_Patience_OpticGlass":
            out[slot_name] = base_mats[slot_name]
        elif slot_name in metal_slots:
            out[slot_name] = m_metal
        elif slot_name in ceramic_slots:
            out[slot_name] = m_cer
        elif slot_name in rubber_slots:
            out[slot_name] = m_rub
        else:
            out[slot_name] = m_metal
    return out
