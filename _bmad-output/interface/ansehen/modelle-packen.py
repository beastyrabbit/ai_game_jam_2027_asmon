# Packt Waffen und Spares Rüstungsteile aus dem Branch jam/modelle klein für den HTML-Entwurf. Die Originale bleiben dort.
# Aufruf: python modelle-packen.py <Checkout von jam/modelle>   (braucht bpy, numpy)
import bpy, sys, os, json, gzip
import numpy as np
Q = sys.argv[-1]; Z = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'modelle'); info = {}; toene = {}
def lose(o, weg):
    # Flächen ohne die losen Teile, für die weg(lo, hi) gilt. So kommen Visiere und Zielfernrohre ab
    m = o.data; n = len(m.vertices); p = list(range(n))
    def f(a):
        while p[a] != a: p[a] = p[p[a]]; a = p[a]
        return a
    for e in m.edges: a, b = f(e.vertices[0]), f(e.vertices[1]); p[a] = b
    W = np.array(o.matrix_world); co = np.array([v.co for v in m.vertices]) @ W[:3, :3].T + W[:3, 3]; w = np.array([f(i) for i in range(n)]); raus = {k for k in set(w) if weg(co[w == k].min(0), co[w == k].max(0))}; print('  ab:', len(raus), 'Teile')
    return np.array([w[q.vertices[0]] not in raus for q in m.polygons])
def netz(name, objekte, flaechen=None, drehen=True, stellen=None):
    P, N, U, C, I, n0 = [], [], [], [], [], 0; glut = []; magazin = None
    for o in objekte:
        m = o.data; m.calc_loop_triangles(); t = len(m.loop_triangles); li = np.empty(t * 3, 'i4'); vi = np.empty(t * 3, 'i4'); pi = np.empty(t, 'i4'); m.loop_triangles.foreach_get('loops', li); m.loop_triangles.foreach_get('vertices', vi); m.loop_triangles.foreach_get('polygon_index', pi)
        if flaechen and o.name in flaechen: k = np.repeat(flaechen[o.name][pi], 3); li, vi = li[k], vi[k]
        if not len(li): continue
        co = np.empty(len(m.vertices) * 3, 'f4'); m.vertices.foreach_get('co', co); co = co.reshape(-1, 3); W = np.array(o.matrix_world); co = co @ W[:3, :3].T + W[:3, 3]
        no = np.empty(len(m.loops) * 3, 'f4'); m.corner_normals.foreach_get('vector', no); no = no.reshape(-1, 3) @ np.linalg.inv(W[:3, :3]); no /= np.linalg.norm(no, axis=1, keepdims=True) + 1e-9
        uv = np.zeros((len(m.loops), 2), 'f4')
        if m.uv_layers: u = np.empty(len(m.loops) * 2, 'f4'); m.uv_layers[0].data.foreach_get('uv', u); uv = u.reshape(-1, 2)
        # Der Farbton je Material wandert halbiert in die Punktfarbe
        ton = np.array([toene.get(q.name, (1, 1, 1)) if q else (1, 1, 1) for q in m.materials] or [(1, 1, 1)], 'f4') / 2; mi = np.empty(len(m.polygons), 'i4'); m.polygons.foreach_get('material_index', mi); pk = np.repeat(pi, 3); pk = pk[np.repeat(flaechen[o.name][pi], 3)] if flaechen and o.name in flaechen else pk; farbe = ton[np.minimum(mi[pk], len(ton) - 1)]
        alles = np.concatenate([co[vi], no[li], uv[li], farbe], 1); u, inv = np.unique(np.round(alles, 4), axis=0, return_inverse=True); inv = inv.reshape(-1)
        if 'Ammo' in o.name or 'Health' in o.name: glut.append([sum(map(len, I)), len(inv)])
        if 'Feed' in o.name: magazin = [sum(map(len, I)), len(inv)]; mb = (u[:, :3].min(0), u[:, :3].max(0))
        P.append(u[:, :3]); N.append(u[:, 3:6]); U.append(u[:, 6:8]); C.append(u[:, 8:]); I.append(inv + n0); n0 += len(u)
    P, N, U, C, I = (np.concatenate(x) for x in (P, N, U, C, I))
    if name == 'handschuhe':  # beide Hände nebeneinander legen
        for s in (-1, 1): k = P[:, 1] * s > 0; P[k, 1] -= s * (np.abs(P[k, 1]).min() - 0.05)
    P = P[:, [1, 2, 0]] if drehen else P; N = N[:, [1, 2, 0]] if drehen else N
    lo, hi = P.min(0), P.max(0); mitte = (lo + hi) / 2; r = float((hi - lo).max() / 2); um, us = U.min(0), float(max((U.max(0) - U.min(0)).max(), 1e-6)); gross = n0 > 65535
    roh = b''.join([np.round((P - mitte) / r * 32767).astype('<i2').tobytes(), np.round(U * 0 + (U - um) / us * 65535).astype('<u2').tobytes(), np.round(np.c_[N, np.zeros(n0)] * 127).astype('i1').tobytes(), np.round(np.c_[C.clip(0, 1), np.ones(n0)] * 255).astype('u1').tobytes(), I.astype('<u4' if gross else '<u2').tobytes()])
    p = gzip.compress(roh, 9, mtime=0); open(f'{Z}/{name}.bin.gz', 'wb').write(p); info[name] = dict(n=n0, i=len(I), gross=gross, r=round(r, 4), masse=[round(float(v), 3) for v in hi - lo], um=[float(v) for v in um], us=us, glut=glut); norm = lambda q: [round(float(v), 4) for v in (np.array([q[1], q[2], q[0]]) - mitte) / r]
    if stellen: info[name].update(magazin=magazin, magmass=[norm(mb[0]), norm(mb[1])], stellen={k: norm(v) for k, v in stellen.items()})
    print(name, n0, 'Punkte', len(I) // 3, 'Dreiecke', len(p) // 1024, 'KB')
bpy.ops.wm.open_mainfile(filepath=Q + '/art-source/weapons/arsenal.blend')
f = bpy.data.materials.get('M_Field') or [m for m in bpy.data.materials if 'Ammo' not in m.name][0]; print('Material', f.name, [(n.type, getattr(n, 'attribute_name', getattr(n, 'layer_name', ''))) for n in f.node_tree.nodes]); print('Farben', [(a.name, a.domain) for a in bpy.data.objects['W02_Hull'].data.color_attributes], [u.name for u in bpy.data.objects['W02_Hull'].data.uv_layers])
for q in bpy.data.materials:
    x = [n for n in q.node_tree.nodes if n.type == 'MIX_RGB'] if q.node_tree else []
    if x: toene[q.name] = tuple(x[0].inputs[2].default_value)[:3]
for i in bpy.data.images:
    if i.name.startswith('T_Field'): i.filepath_raw = f'/tmp/dch-work/{i.name}.png'; i.file_format = 'PNG'; i.save()
# Was ab muss, und wo Visier, Anhänger und Siegel sitzen: Punkte in den Maßen der Vorlage, Zentimeter, +X ist vorn
WEG = {2: lambda a, b: a[2] > 114.4 and b[2] > 117.4, 3: lambda a, b: a[2] > 55.99 and a[0] > 34, 4: lambda a, b: a[2] > 60.1 and a[0] > -34, 5: lambda a, b: a[2] > 14.05 and b[2] > 16.5, 6: lambda a, b: a[2] > 8 and b[2] > 9.5}
ORT = {1: dict(visier=(66, 0, 117.03), haken=(51, 0, 110), siegel=(43, 0, 113)), 2: dict(visier=(-70.5, 0, 116.14), haken=(-84, 0, 108), siegel=(-76, 0, 111.5)), 3: dict(visier=(54, 0, 56.76), haken=(37, 0, 50), siegel=(27, 0, 50)), 4: dict(visier=(-74, 0, 61.15), haken=(-86, 0, 53), siegel=(-69, 0, 56)), 5: dict(visier=(45, 0, 15.18), haken=(33, 0, 2), siegel=(35, 0, 7.5)), 6: dict(visier=(-71, 0, 8.84), haken=(-79, 0, 2), siegel=(-64.5, 0, 3.4))}
for nr, name in ((1, 'karabiner'), (2, 'maschinenpistole'), (3, 'scharfschuetze'), (4, 'schrotflinte'), (5, 'patience'), (6, 'pistole')):
    ob = [o for o in bpy.data.objects if o.type == 'MESH' and o.name.split('_')[-1 if 'Ammo' in o.name else 0] == f'W{nr:02d}']
    netz(name, ob, {o.name: lose(o, WEG[nr]) for o in ob if nr in WEG and ('Hull' in o.name or 'Carriage' in o.name)}, stellen=ORT[nr])
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=Q + '/art-source/export/spare/SK_Spare_LOD1.fbx'); ob = {o.name.replace('_LOD1', ''): o for o in bpy.data.objects if o.type == 'MESH'}
suit = ob['Suit']; g = [v.name for v in suit.vertex_groups]; teil = lambda n: 2 if n[:5] in ('hand_', 'lower') or n.split('_')[0] in ('index', 'middle', 'ring', 'pinky', 'thumb') else 4 if n[:4] in ('foot', 'calf', 'ball') else 3 if n[:5] in ('thigh', 'pelvi') else 1
art = np.array([teil(g[max(v.groups, key=lambda q: q.weight).group]) if len(v.groups) else 1 for v in suit.data.vertices]); fl = np.array([np.bincount(art[list(p.vertices)]).argmax() for p in suit.data.polygons]); S = lambda k: {suit.name: fl == k}
netz('helm', [ob['Helmet']]); netz('brust', [suit, ob['Pauldrons'], ob['Pack'], ob['Health']], S(1)); netz('handschuhe', [suit], S(2)); netz('beine', [suit, ob['Pouches'], ob['Holster']], S(3)); netz('stiefel', [suit], S(4))
json.dump(info, open(Z + '/info.json', 'w'), indent=1)
