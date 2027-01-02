"""Phase-2-PBR-Werkstoffe (Helldivers-2-Maßstab) & 4K-Karten-Bäcker für Patience.

9 eigenständige Werkstoffe (plus M_Ammo_Patience) auf Basis von Poly-Haven-CC0-Scans,
geometriebasierter Dual-Bevel-Kantenabnutzung, Umgebungsabschattung (Fugenschmutz),
Mündungsruß & Wärmeanlassfarben – kein Einheitslook, kein falscher Plastikglanz.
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


def _box_tex(nt, img, scale=0.14, loc=(0, 0)):
    """Triplanare Box-Projektion (nahtlos über komplexe Hard-Surface-Körper)."""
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


def _edge_and_cavity_masks(nt, grunge_sock, edge_radius=0.32, ao_dist=2.2):
    """Dual-Bevel-Kantenmaske (Christopher-Fraser-Prinzip) + AO-Fugenmaske."""
    # Kantenmaske = |Bevel(r) - Bevel(0)| * Grunge-Aufbruch (nie gleichmäßig blank!)
    b0 = nt.nodes.new("ShaderNodeBevel")
    b0.samples = 4
    b0.inputs["Radius"].default_value = 0.0
    b1 = nt.nodes.new("ShaderNodeBevel")
    b1.samples = 6
    b1.inputs["Radius"].default_value = edge_radius

    vsub = nt.nodes.new("ShaderNodeVectorMath")
    vsub.operation = "DISTANCE"
    nt.links.new(b0.outputs["Normal"], vsub.inputs[0])
    nt.links.new(b1.outputs["Normal"], vsub.inputs[1])

    ramp_e = nt.nodes.new("ShaderNodeValToRGB")
    ramp_e.color_ramp.elements[0].position = 0.14
    ramp_e.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    ramp_e.color_ramp.elements[1].position = 0.58
    ramp_e.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    nt.links.new(vsub.outputs["Value"], ramp_e.inputs["Fac"])

    mul_e = nt.nodes.new("ShaderNodeMath")
    mul_e.operation = "MULTIPLY"
    mul_e.use_clamp = True
    nt.links.new(ramp_e.outputs["Color"], mul_e.inputs[0])
    if grunge_sock is not None:
        gr_ramp = nt.nodes.new("ShaderNodeValToRGB")
        gr_ramp.color_ramp.elements[0].position = 0.25
        gr_ramp.color_ramp.elements[0].color = (0.12, 0.12, 0.12, 1.0)
        gr_ramp.color_ramp.elements[1].position = 0.78
        gr_ramp.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
        nt.links.new(grunge_sock, gr_ramp.inputs["Fac"])
        nt.links.new(gr_ramp.outputs["Color"], mul_e.inputs[1])
    else:
        mul_e.inputs[1].default_value = 0.85

    # Fugen-/Schmutzmaske aus echtem Cycles Ambient Occlusion
    ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
    ao.samples = 8
    ao.inputs["Distance"].default_value = ao_dist
    inv_ao = nt.nodes.new("ShaderNodeMath")
    inv_ao.operation = "SUBTRACT"
    inv_ao.inputs[0].default_value = 1.0
    nt.links.new(ao.outputs["AO"], inv_ao.inputs[1])

    ramp_c = nt.nodes.new("ShaderNodeValToRGB")
    ramp_c.color_ramp.elements[0].position = 0.18
    ramp_c.color_ramp.elements[0].color = (0.0, 0.0, 0.0, 1.0)
    ramp_c.color_ramp.elements[1].position = 0.72
    ramp_c.color_ramp.elements[1].color = (1.0, 1.0, 1.0, 1.0)
    nt.links.new(inv_ao.outputs["Value"], ramp_c.inputs["Fac"])

    return mul_e.outputs["Value"], ramp_c.outputs["Color"]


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


def _add_micro_bump(nt, img_rough, scale, strength, bsdf):
    if img_rough is None:
        return
    tx = _box_tex(nt, img_rough, scale=scale)
    bmp = nt.nodes.new("ShaderNodeBump")
    bmp.inputs["Strength"].default_value = strength
    bmp.inputs["Distance"].default_value = 0.08
    nt.links.new(tx.outputs["Color"], bmp.inputs["Height"])
    nt.links.new(bmp.outputs["Normal"], bsdf.inputs["Normal"])


def _build_layered_mat(
    name,
    base_rgb,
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
    bump_strength=0.10,
    edge_radius=0.30,
    ao_dist=2.2,
    muzzle_soot=False,
):
    mat = bpy.data.materials.new(name)
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")

    tx_gr = _box_tex(nt, grunge_img, scale=0.065) if grunge_img else None
    tx_ro = _box_tex(nt, scan_rough_img, scale=scale) if scan_rough_img else None

    edge_f, cav_f = _edge_and_cavity_masks(
        nt, tx_gr.outputs["Color"] if tx_gr else None, edge_radius=edge_radius, ao_dist=ao_dist
    )

    # Leichte natürliche Flächenvariation über CC0-Grunge (nie sterile Einfarbe!)
    if tx_gr is not None:
        dark_var = tuple(c * 0.80 for c in base_rgb)
        base_col = _mix_rgba(nt, tx_gr.outputs["Color"], dark_var, base_rgb)
    else:
        base_col = base_rgb

    # Rauheitsband aus CC0-Scan
    if tx_ro is not None:
        mr = nt.nodes.new("ShaderNodeMapRange")
        mr.inputs["From Min"].default_value = 0.15
        mr.inputs["From Max"].default_value = 0.85
        mr.inputs["To Min"].default_value = base_rough_range[0]
        mr.inputs["To Max"].default_value = base_rough_range[1]
        nt.links.new(tx_ro.outputs["Color"], mr.inputs["Value"])
        base_r = mr.outputs["Result"]
    else:
        base_r = 0.5 * (base_rough_range[0] + base_rough_range[1])

    # Schicht 1: Kantenabrieb / Abplatzer
    col_1 = _mix_rgba(nt, edge_f, base_col, edge_rgb)
    met_1 = _mix_float(nt, edge_f, base_met, edge_met)
    rou_1 = _mix_float(nt, edge_f, base_r, edge_rough)

    # Schicht 2: Fugenschmutz / Staub in Vertiefungen (immer matt & nichtmetallisch!)
    col_2 = _mix_rgba(nt, cav_f, col_1, dirt_rgb)
    met_2 = _mix_float(nt, cav_f, met_1, 0.0)
    rou_2 = _mix_float(nt, cav_f, rou_1, dirt_rough)

    # Optional: Mündungsruß & Hitzeanlassfarben an Bremse/Lauf (X > 62 cm)
    if muzzle_soot:
        tc = nt.nodes.new("ShaderNodeTexCoord")
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
        # Hitzezone X = 60..71 cm
        mr_h = nt.nodes.new("ShaderNodeMapRange")
        mr_h.inputs["From Min"].default_value = 59.0
        mr_h.inputs["From Max"].default_value = 72.0
        mr_h.inputs["To Min"].default_value = 0.0
        mr_h.inputs["To Max"].default_value = 0.45
        nt.links.new(sep.outputs["X"], mr_h.inputs["Value"])
        col_2 = _mix_rgba(nt, mr_h.outputs["Result"], col_2, (0.14, 0.10, 0.075))
        # Pulverruß besonders tief in den Prallkammern ab X > 66.5
        mr_s = nt.nodes.new("ShaderNodeMapRange")
        mr_s.inputs["From Min"].default_value = 66.2
        mr_s.inputs["From Max"].default_value = 74.0
        mr_s.inputs["To Min"].default_value = 0.0
        mr_s.inputs["To Max"].default_value = 1.0
        nt.links.new(sep.outputs["X"], mr_s.inputs["Value"])
        soot_f = nt.nodes.new("ShaderNodeMath")
        soot_f.operation = "MULTIPLY"
        soot_f.use_clamp = True
        nt.links.new(mr_s.outputs["Result"], soot_f.inputs[0])
        nt.links.new(cav_f, soot_f.inputs[1])
        col_2 = _mix_rgba(nt, soot_f.outputs["Value"], col_2, (0.014, 0.014, 0.015))
        met_2 = _mix_float(nt, soot_f.outputs["Value"], met_2, 0.0)
        rou_2 = _mix_float(nt, soot_f.outputs["Value"], rou_2, 0.92)

    nt.links.new(col_2, bsdf.inputs["Base Color"])
    nt.links.new(met_2, bsdf.inputs["Metallic"])
    nt.links.new(rou_2, bsdf.inputs["Roughness"])
    _add_micro_bump(nt, scan_rough_img, scale=scale, strength=bump_strength, bsdf=bsdf)
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def create_patience_materials(cc0_dir):
    """Erstellt alle 9 Helldivers-2-PBR-Werkstoffe + M_Ammo_Patience + Prüfschader."""
    cc0 = Path(cc0_dir)
    img_metal_r = _load_img(cc0 / "metal_plate_rough_1k.png")
    img_rust_r = _load_img(cc0 / "green_metal_rust_rough_1k.png")
    img_plaster_r = _load_img(cc0 / "plaster_grey_04_rough_1k.png")
    img_leather_r = _load_img(cc0 / "leather_brown_leather_Rough.png")
    img_blue_r = _load_img(cc0 / "metal_blue_metal_plate_Rough.png")

    mats = {}

    # 1. Dunkler phosphatierter Waffenstahl (Gehäuse, Kastenrahmen, Gurtglieder)
    mats["M_Patience_Steel"] = _build_layered_mat(
        "M_Patience_Steel",
        base_rgb=(0.042, 0.046, 0.052),
        edge_rgb=(0.24, 0.26, 0.29),
        dirt_rgb=(0.075, 0.065, 0.050),
        base_met=0.86,
        edge_met=1.0,
        base_rough_range=(0.44, 0.60),
        edge_rough=0.22,
        dirt_rough=0.86,
        scan_rough_img=img_metal_r,
        grunge_img=img_rust_r,
        scale=0.14,
        bump_strength=0.09,
        edge_radius=0.26,
        ao_dist=2.4,
    )

    # 2. Helle matte Keramik-/Verbundpanzerung (Laufmantel, Kastenwangen – NICHTMETALL, MATT!)
    mats["M_Patience_Ceramic"] = _build_layered_mat(
        "M_Patience_Ceramic",
        base_rgb=(0.54, 0.49, 0.39),
        edge_rgb=(0.14, 0.145, 0.155),  # Abgeplatzte Kanten legen dunklen Stahl frei!
        dirt_rgb=(0.10, 0.088, 0.068),
        base_met=0.0,
        edge_met=0.88,
        base_rough_range=(0.64, 0.78),
        edge_rough=0.34,
        dirt_rough=0.88,
        scan_rough_img=img_plaster_r,
        grunge_img=img_rust_r,
        scale=0.12,
        bump_strength=0.11,
        edge_radius=0.34,
        ao_dist=2.6,
    )

    # 3. Große tiefrote Panzerplatte (entsättigtes Feldrot, matt, bricht an Kanten auf Stahl auf!)
    mats["M_Patience_Crimson"] = _build_layered_mat(
        "M_Patience_Crimson",
        base_rgb=(0.185, 0.022, 0.018),
        edge_rgb=(0.16, 0.17, 0.185),
        dirt_rgb=(0.045, 0.032, 0.025),
        base_met=0.0,
        edge_met=0.88,
        base_rough_range=(0.56, 0.70),
        edge_rough=0.32,
        dirt_rough=0.86,
        scan_rough_img=img_plaster_r,
        grunge_img=img_rust_r,
        scale=0.14,
        bump_strength=0.09,
        edge_radius=0.28,
        ao_dist=2.2,
    )

    # 4. Hitzebeanspruchter Lauf- & Mündungsbremsenstahl (mit Ruß in Prallkammern!)
    mats["M_Patience_BrakeSteel"] = _build_layered_mat(
        "M_Patience_BrakeSteel",
        base_rgb=(0.085, 0.090, 0.098),
        edge_rgb=(0.34, 0.36, 0.39),
        dirt_rgb=(0.035, 0.032, 0.028),
        base_met=0.96,
        edge_met=1.0,
        base_rough_range=(0.30, 0.46),
        edge_rough=0.18,
        dirt_rough=0.84,
        scan_rough_img=img_blue_r or img_metal_r,
        grunge_img=img_rust_r,
        scale=0.18,
        bump_strength=0.08,
        edge_radius=0.24,
        ao_dist=2.8,
        muzzle_soot=True,
    )

    # 5. Patronenmessing & Kupfer-Geschossspitzen (mit geglühtem dunklerem Hülsenhals!)
    mats["M_Patience_Brass"] = _build_layered_mat(
        "M_Patience_Brass",
        base_rgb=(0.58, 0.36, 0.085),
        edge_rgb=(0.76, 0.54, 0.18),
        dirt_rgb=(0.14, 0.09, 0.035),
        base_met=1.0,
        edge_met=1.0,
        base_rough_range=(0.22, 0.34),
        edge_rough=0.16,
        dirt_rough=0.58,
        scan_rough_img=img_metal_r,
        grunge_img=img_rust_r,
        scale=0.24,
        bump_strength=0.04,
        edge_radius=0.14,
        ao_dist=1.4,
    )

    # 6. Gehämmertes Kintsugi-Reparaturgold
    mats["M_Patience_KintsugiGold"] = _build_layered_mat(
        "M_Patience_KintsugiGold",
        base_rgb=(0.74, 0.46, 0.075),
        edge_rgb=(0.90, 0.68, 0.22),
        dirt_rgb=(0.16, 0.10, 0.025),
        base_met=0.98,
        edge_met=1.0,
        base_rough_range=(0.24, 0.38),
        edge_rough=0.16,
        dirt_rough=0.62,
        scan_rough_img=img_metal_r,
        grunge_img=img_rust_r,
        scale=0.22,
        bump_strength=0.14,
        edge_radius=0.16,
        ao_dist=1.2,
    )

    # 7. Gealtertes Gussgold für Cult-of-the-First-Engine-Siegel (hoher Reliefkontrast!)
    mats["M_Patience_SealGold"] = _build_layered_mat(
        "M_Patience_SealGold",
        base_rgb=(0.56, 0.34, 0.062),
        edge_rgb=(0.86, 0.62, 0.18),
        dirt_rgb=(0.065, 0.042, 0.014),
        base_met=0.94,
        edge_met=1.0,
        base_rough_range=(0.30, 0.46),
        edge_rough=0.20,
        dirt_rough=0.72,
        scan_rough_img=img_metal_r,
        grunge_img=img_rust_r,
        scale=0.26,
        bump_strength=0.10,
        edge_radius=0.12,
        ao_dist=1.0,
    )

    # 8. Vulkanisiertes mattes Gummi (Pistolengriff, weiche Vorderschaft-Rippen, Schaftkappe!)
    mats["M_Patience_Rubber"] = _build_layered_mat(
        "M_Patience_Rubber",
        base_rgb=(0.024, 0.025, 0.028),
        edge_rgb=(0.065, 0.068, 0.072),  # Leicht abgegriffene Handkontakt-Rippen!
        dirt_rgb=(0.085, 0.075, 0.058),  # Staub in Griff-Rillen!
        base_met=0.0,
        edge_met=0.0,
        base_rough_range=(0.74, 0.88),
        edge_rough=0.56,
        dirt_rough=0.92,
        scan_rough_img=img_leather_r,
        grunge_img=img_rust_r,
        scale=0.28,
        bump_strength=0.14,
        edge_radius=0.25,
        ao_dist=1.8,
    )

    # 9. Entspiegeltes dunkles Optikglas (tief in der Sonnenblende)
    m_glass = bpy.data.materials.new("M_Patience_OpticGlass")
    nt = m_glass.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (0.012, 0.042, 0.036, 1.0)
    bsdf.inputs["Metallic"].default_value = 0.0
    bsdf.inputs["Roughness"].default_value = 0.06
    bsdf.inputs["IOR"].default_value = 1.52
    if "Coat Weight" in bsdf.inputs:
        bsdf.inputs["Coat Weight"].default_value = 0.85
        bsdf.inputs["Coat Roughness"].default_value = 0.05
        bsdf.inputs["Coat Tint"].default_value = (0.45, 0.92, 0.65, 1.0)
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    mats["M_Patience_OpticGlass"] = m_glass

    # 10. M_Ammo_Patience (UV0.x < Fill -> warmes militärisches Bernsteinglühen)
    m_ammo = bpy.data.materials.new("M_Ammo_Patience")
    nt = m_ammo.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    uv = nt.nodes.new("ShaderNodeUVMap")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    fill_val = nt.nodes.new("ShaderNodeValue")
    fill_val.name = "Fill"
    fill_val.outputs[0].default_value = 0.82
    lt = nt.nodes.new("ShaderNodeMath")
    lt.operation = "LESS_THAN"
    nt.links.new(uv.outputs["UV"], sep.inputs["Vector"])
    nt.links.new(sep.outputs["X"], lt.inputs[0])
    nt.links.new(fill_val.outputs[0], lt.inputs[1])

    bsdf.inputs["Base Color"].default_value = (0.03, 0.032, 0.038, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.18
    em_col = _mix_rgba(nt, lt.outputs["Value"], (0.0, 0.0, 0.0), (0.95, 0.34, 0.04))
    nt.links.new(em_col, bsdf.inputs["Emission Color"])
    em_str = _mix_float(nt, lt.outputs["Value"], 0.0, 3.2)
    nt.links.new(em_str, bsdf.inputs["Emission Strength"])
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    # Prüfshader (Graubild ohne Normalenkarte, Gitternetz, Prüfkonturen)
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
        "glove_r": make_simple("Inspect_GloveR", (0.72, 0.42, 0.20), rough=0.68, alpha=0.55),
        "glove_l": make_simple("Inspect_GloveL", (0.72, 0.42, 0.20), rough=0.68, alpha=0.55),
        "glove_l_back10": make_simple("Inspect_GloveLBack10", (0.18, 0.68, 0.48), rough=0.68, alpha=0.55),
        "watchbill": make_simple("Inspect_Watchbill", (0.18, 0.48, 0.80), rough=0.64, alpha=0.42),
    }
    return mats, aux
