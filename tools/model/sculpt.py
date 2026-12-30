"""Bake a kingfisher's proportions and plumage to the existing small-bird rig.

Input is the user's own, unmodified single-part GLB exports. The nine GLBs
generated here are packaging intermediates, NOT installable replacements.
"""
from __future__ import annotations

import argparse
from io import BytesIO
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter

DONOR = 'crb_sparrow_house_m_00'
BIRD = 'crb_kingfisher_m_00'
FEMALE_ALBEDO = f'{BIRD}_body_c0_001_ab.png'
FEMALE_PREVIEW = 'crb_kingfisher_f_00.glb'  # preview file only, never a second ped
PIECES = ('body', 'feather', 'teeth')
LODS = ('+hi', '', '+lo')
TEX_IDS = {'2a3699ba7863ecaf': 'body', 'c188c7fdd5f15778': 'feather',
           '03234f1184b6c338': 'body', '3b61e7f07332ce93': 'feather'}


class Model:
    def __init__(self, path):
        b = path.read_bytes()
        magic, ver, total, size, kind = struct.unpack_from('<4sIII4s', b, 0)
        if (magic, ver, total, kind) != (b'glTF', 2, len(b), b'JSON'):
            raise ValueError(f'Expected binary glTF 2: {path}')
        self.g = json.loads(b[20:20 + size])
        if b[24 + size:28 + size] != b'BIN\0':
            raise ValueError('GLB contains no binary chunk')
        self.bin = bytearray(b[28 + size:])

    def save(self, path):
        path.parent.mkdir(parents=True, exist_ok=True)
        self.g['buffers'][0]['byteLength'] = len(self.bin)
        meta = json.dumps(self.g, separators=(',', ':')).encode()
        meta += b' ' * (-len(meta) % 4)
        self.bin.extend(b'\x00' * (-len(self.bin) % 4))
        header = struct.pack('<4sIII4s', b'glTF', 2, 28 + len(meta) + len(self.bin), len(meta), b'JSON')
        path.write_bytes(header + meta + struct.pack('<I4s', len(self.bin), b'BIN\0') + self.bin)

    def view(self, i):
        a = self.g['accessors'][i]
        v = self.g['bufferViews'][a['bufferView']]
        dtype = np.dtype({5121: 'u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}[a['componentType']])
        n = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a['type']]
        return np.ndarray((a['count'], n), dtype, self.bin,
                          v.get('byteOffset', 0) + a.get('byteOffset', 0),
                          strides=(v.get('byteStride', dtype.itemsize * n), dtype.itemsize))

    def parts(self):
        for mesh in self.g['meshes']:
            piece = next(t for t in PIECES if f'_{t}_00' in mesh['name'])
            for p in mesh['primitives']:
                a = p['attributes']
                yield piece, a, self.view(p['indices']).reshape(-1, 3)

    def original_texture(self, part):
        for im in self.g['images']:
            if TEX_IDS.get(im['name']) == part:
                v = self.g['bufferViews'][im['bufferView']]
                start = v.get('byteOffset', 0)
                with Image.open(BytesIO(self.bin[start:start + v['byteLength']])) as img:
                    return np.array(img.convert('RGBA'))
        raise ValueError(f'No embedded {part} albedo')

    def set_materials(self, textures):
        # Rebuild buffer views so the combined preview contains only the new albedos.
        views, data = self.g['bufferViews'], bytearray()
        changed = {}
        for im in self.g['images']:
            key = TEX_IDS.get(im['name'])
            if key is not None:
                changed[im['bufferView']] = textures[key]
                im['name'] = f'{BIRD}_{key}_albedo'
        for i, v in enumerate(views):
            off = v.get('byteOffset', 0)
            blob = changed.get(i, self.bin[off:off + v['byteLength']])
            data += b'\0' * (-len(data) % 4)
            v.update(byteOffset=len(data), byteLength=len(blob))
            data.extend(blob)
        self.bin = data


def smooth(lo, hi, x):
    t = np.clip((x - lo) / (hi - lo), 0., 1.)
    return t * t * (3 - 2 * t)


def shape(xyz):
    # Input rest pose in millimetres: +Y up, +Z forward. One continuous field
    # across eyes, tongue and head keeps the lid and mouth seams coincident.
    x, y, z = xyz.T
    head = smooth(17, 38, y) * smooth(7, 21, z)
    bill = smooth(43.4, 49.5, z) * smooth(33, 38, y)
    ext = np.maximum(z - 45.8, 0) * 1.69 * bill
    # Pull all tail vanes in along the fan. The flight feathers stop well
    # ahead of this zone. Neither the wing roots nor the toes move.
    cut = np.maximum(-z - 53., 0.) * .445
    taper = 1 - .18 * bill
    thick = np.maximum(0, 1 - (z - 45) / 14.)
    center = 43.3 - .297 * (z - 46.)
    thin = (center - y) * (.24 + .12 * thick) * bill
    return np.stack((x * (1 + .17 * head) * taper * (1 - .009 * cut),
                     y + (y - 44) * .15 * head + thin - ext * .302 + .395 * cut,
                     z + (z - 30) * .155 * head + ext + cut), axis=1)


def sculpt(model, shape=shape):
    for _, a, _ in model.parts():
        pos, normals = model.view(a['POSITION']), model.view(a['NORMAL'])
        x = pos.astype('f8') * 1000.
        # Inverse transpose of the local deformation gradient, retaining the
        # artist's split normals on the original UV and feather-card seams.
        jac = np.stack([(shape(x + d) - shape(x - d)) / .002 for d in np.eye(3) * .001], axis=1)
        if np.linalg.det(jac).min() <= 0:
            raise ValueError('Non-invertible warp')
        n = np.linalg.solve(jac, normals[..., None])[..., 0]
        normals[:] = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1.e-8)
        pos[:] = shape(x) * .001
        model.g['accessors'][a['POSITION']].update(min=pos.min(0).tolist(), max=pos.max(0).tolist())


def uv_surface(models, size):
    # Rasterize bind-space points per texel, incl. the mirrored right-hand UV
    # tile. Dilation avoids dabs of unrelated colours at minified island edges.
    xyz = np.zeros((size, size, 3), 'f4')
    hit = np.zeros((size, size), bool)
    inlay = np.zeros_like(hit)
    jaw = np.zeros_like(hit, dtype='f4')
    for model in models:
        for piece, a, t in model.parts():
            uv = (model.view(a['TEXCOORD_0']) % 1.) * size - .5
            pos = model.view(a['POSITION']) * 1000
            influence = np.zeros(len(pos), dtype='f4')
            if piece == 'body':
                # Read the moving lower mandible from the rig. The top bill is
                # attached to the skull, even where both surfaces touch.
                nodes = model.g['nodes']
                joints = model.g['skins'][0]['joints']
                jaw_id, = [i for i, j in enumerate(joints)
                           if nodes[j]['name'] in ('FACIAL_C_Jaw', 'bf347eb6')]
                for key, index in a.items():
                    if key.startswith('JOINTS_'):
                        weight = model.view(a[key.replace('JOINTS_', 'WEIGHTS_')])
                        scale = np.iinfo(weight.dtype).max if weight.dtype.kind == 'u' else 1.
                        influence += ((model.view(index) == jaw_id) * weight).sum(axis=1) / scale
            for tri in t:
                vs = uv[tri]
                lx, ly = np.maximum(0, np.ceil(vs.min(0))).astype(int)
                hx, hy = np.minimum(size, np.floor(vs.max(0)) + 1).astype(int)
                if lx >= hx or ly >= hy:
                    continue
                a0, b0, c0 = vs
                dx, dy = b0 - a0
                ex, ey = c0 - a0
                det = dx * ey - dy * ex
                if abs(det) < 1.e-7:
                    continue
                iy, ix = np.mgrid[ly:hy, lx:hx]
                vx, vy = ix - a0[0], iy - a0[1]
                u = (vx * ey - vy * ex) / det
                v = (dx * vy - dy * vx) / det
                valid = (u >= 0) & (v >= 0) & (u + v <= 1)
                hit[iy[valid], ix[valid]] = True
                inlay[iy[valid], ix[valid]] = model is models[-1]
                p, q, r = pos[tri]
                xyz[iy[valid], ix[valid]] = p + u[valid, None]*(q-p) + v[valid, None]*(r-p)
                d, e, f = influence[tri]
                jaw[iy[valid], ix[valid]] = d + u[valid]*(e-d) + v[valid]*(f-d)
    yy, xx = distance_transform_edt(~hit, return_distances=False, return_indices=True)
    return xyz[yy, xx], inlay[yy, xx], jaw[yy, xx]


def lerp(a, b, w):
    return a + (np.asarray(b) - a) * np.asarray(w)[..., None]


def material_body(body, eyes):
    # Bind-space plumage shader. Use the high-frequency detail on the donor's
    # feather atlas as microstructure, independent of its pigment.
    source = body.original_texture('body')
    if source.shape != (512, 512, 4):
        raise ValueError('Unexpected small-bird atlas dimensions')
    pts, inlay, jaw = uv_surface([body, eyes], 512)
    x, y, z = np.moveaxis(pts, 2, 0)
    x = abs(x)
    luma = source[..., :3].astype('f4') @ np.array([.28, .55, .17])
    fine = luma - gaussian_filter(luma, 4)
    mid = gaussian_filter(luma, 2) - gaussian_filter(luma, 15)
    fibres = np.clip(1 + fine * .007 + mid * .004, .43, 1.54)
    # Back, mantle and the long electric-blue rump panel.
    back = smooth(-1., 4., y - .59 * z - 7.5 + fine * .027)
    wing = smooth(18, 24, x) * smooth(-15, -1, y)
    base = lerp([199, 88, 23], [246, 152, 58], smooth(18, 2, x))
    cobalt = lerp([18, 65, 99], [9, 115, 139], smooth(-2, 18, y))
    dorsal = (1 - smooth(5., 11., x)) * smooth(28, 10, z)
    cobalt = lerp(cobalt, [12, 178, 217], dorsal)
    colour = lerp(base, cobalt, np.maximum(back, wing))
    # Small aqua markings on the coverts and crown, following feather rows.
    crown = smooth(40, 49, y)
    bars = np.sin((z + y * .36) * 2.35 + np.sin(x * 1.85) * .65 + .028*fine)
    dot = np.cos((x - .4*y) * 2.5) + np.cos(z * 2 + .7 * y)
    flecks = .33 + .65 * smooth(-.55, .41, np.cos(2.2 * x + .9 * z - .6 * y + .02 * fine))
    shine = .62 * crown * smooth(.05, .92, bars) * flecks + .44 * wing * smooth(.94, 1.85, dot)
    colour = lerp(colour, [70, 205, 218], np.clip(shine, 0, 1))
    # Cream throat and neck flash, orange ear patch, black ocular line.
    throat = smooth(33., 38., z) * smooth(11., 20., y) * smooth(43., 36., y)
    neck = smooth(1.22, .84, ((y - 38.5)/5.3)**2 + ((z - 25.7 - .6*(y-39))/5.9)**2)
    ear = smooth(1.28, .76, ((y - 44)/6.2)**2 + ((z - 32.6 - .62*(y-44))/7.9)**2)
    colour = lerp(colour, [245, 239, 216], np.maximum(throat, neck))
    colour = lerp(colour, [224, 102, 24], ear)
    stripe = smooth(3.3, 1.25, abs(y - 49.3 + .36 * (z - 38))) * smooth(25., 34., z)
    colour = lerp(colour, [12, 37, 48], stripe)
    bill = smooth(43., 47., z) * smooth(34., 39., y)
    colour = lerp(colour, [24, 29, 34], bill)
    legs = smooth(-34., -47., y) * smooth(-37., -18., z)
    colour = lerp(colour, [200, 64, 26], legs)
    colour *= fibres[..., None]
    # The eyes and tongue live on their own islands in the third part.
    iris = inlay & (x > 5)
    tongue = inlay & ~iris
    colour[iris] = source[iris, :3] * .78
    colour[tongue] = source[tongue, :3] * .73
    # Both appearances share every pixel except the outer lower bill. Coordinates
    # are in the unsculpted bind pose. Fade into black just before the tip.
    lower = smooth(.55, .91, jaw) * smooth(44.2, 46.7, z)
    lower *= smooth(36., 38., y) * smooth(57.45, 55.85, z) * ~inlay
    pigment = lerp([188, 44, 17], [251, 99, 39], smooth(43., 38., y))
    pigment *= np.clip(1 + fine * .003, .85, 1.12)[..., None]
    female = lerp(colour, pigment, lower)
    return rgba(colour, source), rgba(female, source)


def material_wings(model):
    source = model.original_texture('feather')
    # Upper and lower shaft/flight feathers reuse the same texture coordinates
    # on many cards. Avoid per-vertex colour boundaries in this shared atlas.
    y, x = np.indices(source.shape[:2])
    detail = np.mean(source[..., :3], axis=2)
    scale = np.clip((detail/137.)**.92, .24, 1.48)
    tint = lerp([18, 57, 85], [14, 109, 134], smooth(270, 180, y))
    tint = lerp(tint, [14, 119, 161], smooth(385, 465, x))
    return rgba(tint * scale[..., None], source)


def rgba(rgb, source):
    out = source.copy()
    out[..., :3] = np.clip(np.rint(rgb), 0, 255)
    raw = BytesIO()
    Image.fromarray(out).save(raw, 'PNG')
    return raw.getvalue()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('exports', type=Path)
    ap.add_argument('edited', type=Path)
    ap.add_argument('--textures', type=Path, help='Separate albedo directory, outside compiler input')
    ap.add_argument('--joined', type=Path)
    ap.add_argument('--preview', type=Path)
    args = ap.parse_args()
    if args.edited.resolve() == args.exports.resolve():
        ap.error('Output must be separate from exports')
    models = {}
    for piece in PIECES:
        for lod in LODS:
            stem = f'{DONOR}_{piece}_00{lod}.zdd.glb'
            p, = args.exports.rglob(stem)
            models[piece, lod] = p, Model(p)
    male, female = material_body(models['body', '+hi'][1], models['teeth', '+hi'][1])
    mat = {'body': male, 'feather': material_wings(models['feather', '+hi'][1])}
    args.edited.mkdir(exist_ok=True, parents=True)
    textures = args.textures or args.edited
    textures.mkdir(exist_ok=True, parents=True)
    for k, data in mat.items():
        (textures/f'{BIRD}_{k}_c0_000_ab.png').write_bytes(data)
    (textures/FEMALE_ALBEDO).write_bytes(female)
    for (piece, lod), (p, model) in models.items():
        sculpt(model)
        # The packaging tool reads geometry only. Preserve source identifiers
        # here so the isolated compiler can resolve its donor; never deploy it.
        # vicerpf 0.7 export expands some hashed joint identifiers via names.txt.
        # Its GLB importer compares to the raw identifiers stored on the mesh.
        # Restore the four aliases only, retaining joint order and bind matrices.
        aliases = {'SKEL_R_HAND': 'b35aba83', 'SKEL_R_FOOT': 'afce3373',
                   'SKEL_L_HAND': 'a49bbd43', 'SKEL_L_FOOT': '3ec3bb37'}
        for node in model.g['nodes']:
            if node.get('name') in aliases:
                node['name'] = aliases[node['name']]
        model.save(args.edited/p.relative_to(args.exports))
    if args.joined:
        if not args.preview:
            ap.error('--joined requires --preview')
        for dest, body in [(args.preview, male), (args.preview.with_name(FEMALE_PREVIEW), female)]:
            preview = Model(args.joined)
            sculpt(preview)
            preview.set_materials({**mat, 'body': body})
            for k in ('meshes', 'nodes'):
                for obj in preview.g[k]:
                    obj['name'] = obj['name'].replace(DONOR, BIRD)
            for mesh in preview.g['meshes']:
                if '_feather_' in mesh['name']:
                    for prim in mesh['primitives']:
                        preview.g['materials'][prim['material']].update(alphaMode='MASK', alphaCutoff=.42)
            preview.save(dest)


if __name__ == '__main__':
    main()
