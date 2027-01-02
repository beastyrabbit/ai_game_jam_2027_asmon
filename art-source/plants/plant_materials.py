"""Run from the staging output in the Unreal Python editor after import_models.py."""

import json
from pathlib import Path
from functools import lru_cache


def bindings(key, slots, bark):
    if key in slots:
        return slots[key]
    if key.startswith("SM_Dach_"):
        return ["Honig" if "Faecher" in key else "Krone"]
    if key.startswith("SM_Auf_"):
        return ["Aufsitzer"]
    if key.startswith("SM_Wald_Krone"):
        return ["Krone", "Bueschel"]
    if key == "SM_Wald_Bild":
        return ["Hain"]
    if key in ("SM_P_Ast", "SM_P_Harz", "SM_Totholz"):
        return ["Wetland"]
    family = key.split("_")[1]
    if family not in bark:
        raise ValueError(key)
    return [family]


def recipe(role, spec):
    if role in ("Fahrbahn", "Streulaub"):
        key = "T_Fahrbahn" if role == "Fahrbahn" else "T_Organe"
        return dict(
            base=key,
            normal=key + "_NormalDX",
            vertex=True,
            packed=True,
            gain=1.72 if role == "Fahrbahn" else 2.35,
        )
    if role == "Wildspur":
        return dict(
            base="T_Wildspur",
            normal="T_Wildspur_NormalDX",
            packed=True,
            vertex=True,
            gain=2.7,
        )
    if role == "Wegstein":
        return dict(base="T_Wegstein", vertex=True)
    if role == "Wegbohle":
        return dict(base="T_Rinde_Farbe", vertex=True)
    if role == "Wegboden":
        return dict(base="forest_floor_diff", vertex=True)
    if role == "Wegstahl":
        return dict(
            base="T_Organe",
            normal="T_Organe_NormalDX",
            packed=True,
            vertex=True,
            gain=2.45,
        )
    if role == "Mastlicht":
        return dict(vertex=True)
    if role == "Weglache":
        return dict(vertex=True)
    if role in spec["linear"]:
        return dict(
            base="T_Organe",
            normal="T_Organe_NormalDX",
            packed=True,
            tint=[v * 2.7 for v in spec["linear"][role]],
        )
    if role in spec["bark"]:
        return dict(
            base="T_Rinde_Farbe",
            tint=spec["bark"][role]["tint"],
            normal="T_Rinde_NormalDX",
            rough="T_Rinde_Relief",
        )
    if role == "Honig":
        return dict(base="T_Krone", tint=[2.46, 1.37, 0.065], channel="G")
    if role in ("fern_02", "moss_01"):
        return dict(base=role + "_diff", mask=role + "_alpha")
    if role == "bark_debris_01":
        return dict(base=role + "_diff")
    return dict(base="T_" + role, clip=role in ("Bueschel", "Hain"))


def install(root):
    import unreal as ue

    lib = ue.EditorAssetLibrary
    mel = ue.MaterialEditingLibrary
    spec = json.loads((root / "materials.json").read_text(encoding="utf-8"))
    entries = json.loads((root / "manifest.json").read_text(encoding="utf-8"))[
        "entries"
    ]
    folder = "/Game/World/Plants/KernMaterials"

    def load(path):
        obj = lib.load_asset(path)
        if not obj:
            raise RuntimeError(path)
        return obj

    @lru_cache(None)
    def material(role):
        cfg = recipe(role, spec)
        name = "M_Kern_" + role
        path = folder + "/" + name
        if lib.does_asset_exist(path):
            mat = load(path)
            mel.delete_all_material_expressions(mat)
        else:
            mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(
                name, folder, ue.Material, ue.MaterialFactoryNew()
            )
        mat.set_editor_property("two_sided", True)
        if cfg.get("clip") or "mask" in cfg:
            mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)
            mat.set_editor_property("opacity_mask_clip_value", 0.5)
        mel.set_base_material_usage(
            mat, ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, True
        )

        def node(cls, x, y, **params):
            obj = mel.create_material_expression(mat, cls, x, y)
            for k, v in params.items():
                obj.set_editor_property(k, v)
            return obj

        def connect(obj, output, prop):
            if not mel.connect_material_property(obj, output, prop):
                raise RuntimeError(f"{name} {prop}")

        def wire(obj, output, target, pin):
            if not mel.connect_material_expressions(obj, output, target, pin):
                raise RuntimeError(f"{name} {pin}")

        uv = (
            node(ue.MaterialExpressionTextureCoordinate, -1050, 0, coordinate_index=1)
            if "rough" in cfg
            else None
        )

        def sample(key, y, kind="COLOR"):
            tex = load("/Game/World/Plants/Shared/" + cfg[key])
            obj = node(
                ue.MaterialExpressionTextureSample,
                -750,
                y,
                texture=tex,
                sampler_type=getattr(ue.MaterialSamplerType, "SAMPLERTYPE_" + kind),
            )
            if uv:
                wire(uv, "", obj, "UVs")
            return obj

        prop = ue.MaterialProperty
        if "base" in cfg:
            base = sample("base", 0)
            if cfg.get("clip"):
                connect(base, "A", prop.MP_OPACITY_MASK)
            if "mask" in cfg:
                connect(sample("mask", 350, "MASKS"), "R", prop.MP_OPACITY_MASK)
            if "normal" in cfg:
                connect(sample("normal", 350, "NORMAL"), "RGB", prop.MP_NORMAL)
                if cfg.get("packed"):
                    connect(base, "A", prop.MP_ROUGHNESS)
                else:
                    connect(sample("rough", 700, "MASKS"), "G", prop.MP_ROUGHNESS)
        if cfg.get("vertex"):
            vertex = node(ue.MaterialExpressionVertexColor, -720, -240)
            if "base" in cfg:
                strength = node(
                    ue.MaterialExpressionMultiply,
                    -480,
                    0,
                    const_b=cfg["gain"]
                    if cfg.get("packed")
                    else 8.8
                    if role == "Wegbohle"
                    else 3.55
                    if role == "Wegstein"
                    else 3.1,
                )
                wire(base, "RGB", strength, "A")
                lift = node(
                    ue.MaterialExpressionAdd,
                    -310,
                    0,
                    const_b=0.0
                    if cfg.get("packed")
                    else 0.2
                    if role == "Wegbohle"
                    else 0
                    if role == "Wegstein"
                    else 0.32,
                )
                wire(strength, "", lift, "A")
                blend = node(ue.MaterialExpressionMultiply, -120, -130)
                wire(vertex, "", blend, "A")
                wire(lift, "", blend, "B")
                connect(blend, "", prop.MP_BASE_COLOR)
            else:
                connect(vertex, "", prop.MP_BASE_COLOR)
            if role == "Wegstahl":
                connect(
                    node(ue.MaterialExpressionConstant, -320, 460, r=0.42),
                    "",
                    prop.MP_METALLIC,
                )
            if role == "Mastlicht":
                glow = node(ue.MaterialExpressionMultiply, -320, -400, const_b=14.0)
                wire(vertex, "", glow, "A")
                connect(glow, "", prop.MP_EMISSIVE_COLOR)
        elif "tint" in cfg:
            color = node(
                ue.MaterialExpressionConstant3Vector,
                -750,
                -220,
                constant=ue.LinearColor(*cfg["tint"], 1.0),
            )
            if "base" in cfg:
                mult = node(ue.MaterialExpressionMultiply, -320, -40)
                wire(base, cfg.get("channel", "RGB"), mult, "A")
                wire(color, "", mult, "B")
                color = mult
            connect(color, "", prop.MP_BASE_COLOR)
            if role in ("Blase", "Harz", "Funke", "Segel", "Knospe"):
                glow = node(
                    ue.MaterialExpressionMultiply,
                    -110,
                    -370,
                    const_b=1.1 if role == "Funke" else 0.24,
                )
                wire(color, "", glow, "A")
                connect(glow, "", prop.MP_EMISSIVE_COLOR)
        else:
            connect(base, "RGB", prop.MP_BASE_COLOR)
        if "rough" not in cfg and not cfg.get("packed"):
            rough = 0.22 if role in ("Blase", "Harz", "Koralle", "Segel") else 0.68
            if cfg.get("vertex"):
                rough = 0.16 if role == "Weglache" else 0.83
            connect(
                node(ue.MaterialExpressionConstant, -320, 300, r=rough),
                "",
                prop.MP_ROUGHNESS,
            )
        mel.recompile_material(mat)
        if not lib.save_loaded_asset(mat, only_if_is_dirty=False):
            raise RuntimeError(path)
        return mat

    for entry in entries:
        key = entry["id"]
        mesh = load(entry["destContentPath"] + "/" + key)
        roles = bindings(key, spec["slots"], spec["bark"])
        slots = mesh.get_editor_property("static_materials")
        if not slots:
            raise RuntimeError(key + " has no material slots")
        for i, slot in enumerate(slots):
            imported = str(slot.get_editor_property("imported_material_slot_name"))
            role = imported if imported in roles else roles[i % len(roles)]
            mesh.set_material(i, material(role))
        if not lib.save_loaded_asset(mesh, only_if_is_dirty=False):
            raise RuntimeError(key)
    ue.log(f"Kernwald: {len(entries)} meshes assigned")


if __name__ == "__main__":
    install(Path(__file__).resolve().parent)
