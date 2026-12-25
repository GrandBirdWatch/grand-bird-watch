"""Drive all four native draw lists with the independently decoded clip."""
from struct import unpack_from
from typing import NamedTuple

import numpy as np
from scipy.sparse import csr_matrix
from scipy.spatial import cKDTree

from nested_lod import _Part, _decode_normal, _decode_position, _require
from rig import global_pose, inverse_bind
from sculpt import PIECES
from assets import zcd


LEVELS = (('+hi', 0), ('', 0), ('', 1), ('+lo', 0))


class Mesh(NamedTuple):
    vertices: np.ndarray
    normals: np.ndarray
    uv: np.ndarray
    faces: np.ndarray
    joints: np.ndarray
    weights: np.ndarray

    def operator(self, points, size):
        # Each nonzero contributes its local homogeneous vector to one joint.
        rows, lanes = np.nonzero(self.weights)
        indices = 4*self.joints[rows, lanes, None] + np.arange(4)
        values = points[rows] * (self.weights[rows, lanes, None]/255.)
        return csr_matrix((values.ravel(), (np.repeat(rows, 4), indices.ravel())),
                          shape=(len(points), 4*size))

    def deform(self, mats, normals=False):
        v = self.normals if normals else self.vertices
        op = self.operator(np.column_stack((v, np.full(len(v), 0. if normals else 1.))), mats.shape[1])
        flat = mats[:, :, :3, :].transpose(1, 3, 0, 2).reshape(op.shape[1], -1)
        return (op @ flat).reshape(len(v), -1, 3).transpose(1, 0, 2)


def read_mesh(path, level, lookup):
    data = path.read_bytes()
    part = _Part(data, '+' not in path.stem, level=level)
    decl = part.decl
    base = part.pointer(part.vb+24, True)
    offset = lambda k: unpack_from('<I', data, decl+4*k)[0]
    count, rem = divmod(offset(4)-offset(0), 8)
    _require(count > 0 and not rem, 'invalid position stream')

    def slot(k, dtype, fmt, n=1):
        _require(data[decl+208+k] == n*np.dtype(dtype).itemsize and
                 data[decl+260+k] == fmt, f'invalid slot {k}')
        return np.frombuffer(data, dtype, n*count, base+offset(k)).reshape(count, n)

    def lanes(k, fmt):
        return np.hstack([slot(j, 'u1', fmt, 4) for j in (k, k+1) if data[decl+208+j]])

    xyz = _decode_position(slot(0, '<u8', 16)[:, 0], unpack_from('<I', data, base+108)[0],
                           np.frombuffer(data, '<f4', 3, base+96), np.frombuffer(data, '<f4', 3, base+112))
    normal = _decode_normal(slot(4, '<u4', 41)[:, 0])
    uv = slot(28, '<i2', 38, 2)/8192.
    palette = np.frombuffer(data, '<u4', part.bones, part.palette)
    mapped = np.array([lookup.get(int(h), -1) for h in palette])
    ids, weights = lanes(20, 30), lanes(16, 28)
    _require(ids.shape == weights.shape and np.all(weights.sum(1) == 255), 'skin weights')
    active = weights > 0
    _require(ids[active].max() < part.bones, 'joint index')
    joints = mapped[np.where(active, ids, 0)]
    _require(joints[active].min() >= 0, 'unmapped bone')
    start = part.pointer(part.mb+24, True)
    count_mesh, _, nf, nr = unpack_from('<HHII', data, start)
    chunks = np.frombuffer(data, '<u2', count_mesh*8, start+12).reshape(-1, 8)
    tri_base = start+12+count_mesh*16
    triangles = np.frombuffer(data, '<u4', nf, tri_base)
    refs = np.frombuffer(data, '<u2', nr, tri_base+4*nf)
    group = triangles >> 21
    local = (triangles[:, None] >> np.array([0, 7, 14])) & 127
    _require(len(refs) > 0 and refs.max() < count and group.max() < count_mesh, 'meshlet')
    _require(np.all(local <= (chunks[group, 0:1] & 127)), 'meshlet vertex')
    faces = refs[chunks[group, 2:3] + local].astype('i4')
    return Mesh(xyz[:, [0, 2, 1]]*[1, 1, -1], normal[:, [0, 2, 1]]*[1, 1, -1],
                uv, faces, joints, weights)


def read_lods(model, folder, stem, layer=None):
    nodes = model.g['nodes']
    lookup = {zcd.joaat(nodes[i]['name']): k for k, i in enumerate(model.g['skins'][0]['joints'])}
    return [{piece: read_mesh((layer if layer and suffix != '+hi' else folder) /
                              f'{stem}_{piece}_00{suffix}.zdd', level, lookup)
             for piece in PIECES} for suffix, level in LEVELS]


def lengths(points, links):
    if not len(links):
        return np.zeros((len(points), 1))
    a, b = links.T
    return np.linalg.norm(points[:, a] - points[:, b], axis=2)*1000.


def inspect_mesh(mesh, points):
    pairs = cKDTree(mesh.vertices).query_pairs(.000005, output_type='ndarray')
    f = mesh.faces
    edges = np.unique(np.sort(np.vstack((f[:, :2], f[:, 1:], f[:, [2, 0]])), axis=1), axis=0)
    initial = lengths(points[:1], edges)
    growth = seam = 0.
    for i in range(0, len(points), 32):
        chunk = points[i:i+32]
        growth = max(growth, float((lengths(chunk, edges)-initial).max()))
        seam = max(seam, float(lengths(chunk, pairs).max()))
    span = np.stack([points.min(1), points.max(1)], axis=1)*1000.
    speed = float(np.linalg.norm(np.diff(points, axis=0), axis=2).max()*1000.)
    return span, growth, seam, speed


def verify_lods(label, fitted, q, meshes):
    mats = global_pose(fitted, q)[:, fitted.g['skins'][0]['joints']] @ inverse_bind(fitted)
    summary = []
    near = {}
    if len(meshes) != 4 or any(set(parts) != set(PIECES) for parts in meshes):
        raise ValueError(f'{label}: incomplete LOD coverage')
    for level, parts in enumerate(meshes):
        for name, mesh in parts.items():
            points = mesh.deform(mats)
            if not np.isfinite(points).all():
                raise ValueError(f'{label} LOD {level} {name}: non-finite animated vertices')
            span, growth, seam, speed = inspect_mesh(mesh, points)
            reference = near.setdefault(name, span)
            delta = np.abs(span-reference)
            offset = float(delta.max())
            # The eye and tongue need the same UV islands and head/jaw
            # weights. A single triangle in the low inlay loses closed eyes.
            if name == 'teeth' and any(not np.array_equal(a, b) for a, b in
                                       zip(mesh, meshes[0][name], strict=True)):
                raise ValueError(f'{label} LOD {level}: changed facial inlay')
            # Native metres, before species scale. Keep separate envelopes
            # for flexible skin and the much stiffer primary feathers.
            if (seam > 1. or growth > (3. if name == 'feather' else 11.) or
                    speed > 19. or offset > (8. if name == 'feather' else 14.)):
                raise ValueError(f'{label} LOD {level} {name}: deformation outside limits '
                                 f'{seam=:.3f} {growth=:.3f} {speed=:.3f} {offset=:.3f} mm')
            if 'gbw_nightjar' in label and name == 'feather' and points[:, :, 1].min() < -.0538:
                raise ValueError(f'{label} LOD {level}: feather passes through ground')
            summary.append(dict(label=label, level=level, part=name, frames=len(q),
                                vertices=len(mesh.vertices), max_bound_delta_mm=offset,
                                bound_frame=int(np.unravel_index(delta.argmax(), delta.shape)[0]),
                                max_edge_growth_mm=growth, max_seam_mm=seam, max_step_mm=speed))
    print(f'LOD {label}: {len(q)} frames x 4 levels x 3 parts, '
          f'bounds {max(r["max_bound_delta_mm"] for r in summary):.3f} mm, '
          f'seams {max(r["max_seam_mm"] for r in summary):.3f} mm')
    return summary
