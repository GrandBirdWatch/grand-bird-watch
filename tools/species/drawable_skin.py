"""Transfer edited skinning into a native drawable without changing its layout."""
from struct import unpack_from

import numpy as np
from scipy.spatial import cKDTree


def _streams(model, attrs):
    lanes = ['0', '1'] if 'JOINTS_1' in attrs else ['0']
    return tuple(np.hstack([model.view(attrs[key + k]) for k in lanes])
                 for key in ('JOINTS_', 'WEIGHTS_'))


def _names(model):
    return [model.g['nodes'][i]['name'] for i in model.g['skins'][0]['joints']]


def _mapping(a, b, weights):
    """A palette entry can occur as padding. Resolve only live slots."""
    if a.shape != b.shape or a.shape != weights.shape:
        raise ValueError('Mismatched bird skin layouts')
    keep = weights > 0
    src, dest = np.unique(np.column_stack((a[keep], b[keep])), axis=0).T
    if len(np.unique(src)) != len(src) or len(np.unique(dest)) != len(dest):
        raise ValueError('Ambiguous bone palette')
    return dict(zip(src.tolist(), dest.tolist()))


def _sample(original, native, src, p, width):
    old, before = _streams(original, src)
    new, after = _streams(native, src)
    moved = ((before != after) | ((old != new) & (after != 0))).any(1)
    if not np.any(moved):
        return None

    if np.any(after[moved].sum(1) != 255):
        raise ValueError('Skinning lost normalization')

    x = original.view(src['POSITION'])
    if np.array_equal(x, p):
        use, active, value = moved, new[moved], after[moved]
    else:
        # Interpolate the weights of the edited region on the same surface
        # used for position transfer. Leave all other vertices byte-identical.
        dist, close = cKDTree(x).query(p, k=list(range(1, min(len(x), 6)+1)))
        use = moved[close[:, 0]]
        d, near = dist[use], close[use]
        kernel = 1. / np.maximum(d, 1.e-7)**3
        kernel[d[:, 0] < .00001, 1:] = 0.
        kernel /= kernel.sum(1, keepdims=True)
        merged = np.zeros((len(near), len(original.g['skins'][0]['joints'])))
        np.add.at(merged, (np.arange(len(near))[:, None, None], new[near]),
                  after[near] * kernel[..., None])
        active = np.argsort(-merged, axis=1, kind='stable')[:, :width]
        retained = np.take_along_axis(merged, active, axis=1)
        value = np.rint(255. * retained / retained.sum(1, keepdims=True)).astype(int)
        value[:, 0] += 255 - value.sum(1)
        if active.shape[1] < width:
            padding = ((0, 0), (0, width-active.shape[1]))
            value = np.pad(value, padding)
            active = np.pad(active, padding)
    return use, active, value


def nested_skin(original, native, src, p, palette, joints, weights):
    """Native model lists carry independent, hash-sorted joint palettes."""
    from zcd_write import joaat
    sampled = _sample(original, native, src, p, 4*len(joints))
    if sampled is None:
        return
    use, active, value = sampled
    names = _names(original)
    lookup = {h: i for i, h in enumerate(palette)}
    lut = np.zeros(len(names), dtype=int)
    for idx in np.unique(active[value > 0]):
        lut[idx] = lookup[joaat(names[idx])]
    packed = lut[active]
    if np.any(value.sum(1) != 255) or value.min() < 0 or packed.max() >= len(palette):
        raise ValueError('Invalid nested skin transfer')
    for i, (j, w) in enumerate(zip(joints, weights, strict=True)):
        lane = slice(4*i, 4*i+4)
        w[use] = value[:, lane]
        j[use] = np.where(w[use] > 0, packed[:, lane], j[use])
    if not np.array_equal(np.hstack(weights)[use], value):
        raise ValueError('Nested skin readback failed')


def _target(part, hi_part, original, native):
    name, attrs, _ = next(part.parts())
    src = next(a for key, a, _ in original.parts() if key == name)
    ids, weights = _streams(part, attrs)
    sampled = _sample(original, native, src, part.view(attrs['POSITION']), ids.shape[1])
    if sampled is None:
        return
    use, active, value = sampled
    # Single-part GLBs and joined GLBs use independent joint numbers. The
    # high meshes match vertex for vertex. Lower levels reorder the palette.
    old, before = _streams(original, src)
    _, ref, _ = next(hi_part.parts())
    local, source = _streams(hi_part, ref)
    if (not np.array_equal(before, source) or
            not np.array_equal(original.view(src['POSITION']), hi_part.view(ref['POSITION']))):
        raise ValueError('Mismatched source mesh')
    index = _mapping(old, local, before)
    names, current = _names(hi_part), _names(part)
    lut = np.zeros(len(original.g['skins'][0]['joints']), dtype=int)
    for idx in np.unique(active[value > 0]):
        lut[idx] = current.index(names[index[idx]])
    ids[use] = lut[active]
    weights[use] = value
    return use, ids, weights


def write_skin(path, layout, part, hi_part, original, native):
    """Read and compare the original streams before repacking changed vertices."""
    target = _target(part, hi_part, original, native)
    if target is None:
        return
    use, joints, weights = target
    _, attrs, _ = next(part.parts())
    ids, raw = _streams(part, attrs)
    base, decl = layout
    data = bytearray(path.read_bytes())

    # The verified vertex declaration points to packed RGBA8 lanes.
    def slots(buf, first, fmt):
        lanes = []
        for k in range(first, first + ids.shape[1] // 4):
            if buf[decl+208+k] != 4 or buf[decl+260+k] != fmt:
                raise ValueError(f'Unknown skin slot {k}')
            start = base + unpack_from('<I', buf, decl + k*4)[0]
            lanes.append(np.frombuffer(buf, 'u1', 4*len(ids), start).reshape(-1, 4))
        return lanes

    wl = slots(data, 16, 28)
    jl = slots(data, 20, 30)
    if not np.array_equal(np.hstack(wl), raw):
        raise ValueError('Unexpected original weights')
    lookup = _mapping(ids, np.hstack(jl), raw)
    if not set(np.unique(joints[weights > 0])).issubset(lookup):
        raise ValueError('Bone missing from native palette')
    lut = np.zeros(len(_names(part)), dtype=int)
    for i, entry in lookup.items():
        lut[i] = entry
    packed = lut[joints]
    for i, (w, j) in enumerate(zip(wl, jl, strict=True)):
        lane = slice(4*i, 4*i+4)
        w[use] = weights[use, lane]
        active = use[:, None] & (w > 0)
        j[active] = packed[:, lane][active]
    path.write_bytes(data)
    final = path.read_bytes()
    if (not np.array_equal(np.hstack(slots(final, 16, 28)), weights) or
            not np.array_equal(np.hstack(slots(final, 20, 30))[weights > 0], packed[weights > 0])):
        raise ValueError('Skin readback failed')
    print(f'PASS {path.name}: {use.sum()} fitted vertices')
