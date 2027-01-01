"""One centimetre-space shader, parameterized per species without texture copies."""

profiles = json.loads((src.parent / "export/plants/hain/Rinde.json").read_text())


def bark(source, family):
    ns = dict(bpy=bpy, src=src, material=source, profile=profiles[family])
    exec((src / "schirm/bark.py").read_text(), ns)
    m = ns["material"]
    m.name = "M_Rinde_" + family
    nt = m.node_tree
    local_pos = nt.nodes.new("ShaderNodeTexCoord").outputs["Object"]
    for node in list(nt.nodes):
        if node.type == "NEW_GEOMETRY":
            for edge in list(node.outputs["Position"].links):
                nt.links.new(local_pos, edge.to_socket)
    return m
