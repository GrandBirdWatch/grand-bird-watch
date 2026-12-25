"""Fit the extra native mesh in each unsuffixed bird ZDD.

vicerpf exports only the drawable's +0x50 model list. The +0x58 list has its
own geometry, quantization axes, palette, meshlets and model-space bounds.
Follow the dictionary pointers, never physical buffer order (which varies).
The two suffixed drawables have a single list each.
"""
from struct import pack_into, unpack_from

import numpy as np


def _require(test, message):
    if not test:
        raise ValueError(f'Unexpected nested bird geometry: {message}')


def _decode_normal(word):
    bits = np.where(word >> 31, 10, 8).astype('u4')
    mask = (1 << bits) - 1
    x = (word & mask) * 2. / mask - 1.
    y = ((word >> bits) & mask) * 2. / mask - 1.
    z = 1. - np.abs(x) - np.abs(y)
    t = np.maximum(-z, 0.)
    n = np.column_stack((x - np.copysign(t, x), y - np.copysign(t, y), z))
    return n / np.linalg.norm(n, axis=1, keepdims=True)


def _encode_normal(word, normal):
    bits = np.where(word >> 31, 10, 8).astype('u4')
    mask = (1 << bits) - 1
    n = normal / np.abs(normal).sum(1, keepdims=True)
    xy = n[:, :2]
    folded = np.copysign(1. - np.abs(xy[:, ::-1]), xy)
    uv = np.where(n[:, 2:] < 0, folded, xy)
    x, y = np.rint((uv + 1.) * (.5 * mask[:, None])).astype('u4').T
    return (word & ~(mask | (mask << bits))) | x | (y << bits)


# Order of the two 24-bit fields and one 16-bit field in native XYZ.
AXES = ((2, 1, 0), (2, 0, 1), (0, 1, 2))
LIMIT = np.array([0xffffff, 0xffffff, 0xffff])


def _decode_position(word, axis, offset, scale):
    fields = np.column_stack(((word >> 8) & 0xffffff,
                              ((word >> 32) & 0xffff) * 256 + (word & 255), word >> 48))
    return (fields * scale + offset)[:, np.argsort(AXES[axis])]


def _encode_position(xyz, axis):
    v = xyz[:, AXES[axis]]
    offset = v.min(0).astype('<f4')
    scale = (np.maximum(np.ptp(v, axis=0), 1.e-12) / LIMIT).astype('<f4')
    a, b, c = np.clip(np.rint((v - offset) / scale), 0, LIMIT).astype('<u8').T
    return (a << 8) | (b & 255) | ((b >> 8) << 32) | (c << 48), offset, scale


def _radii(data, start, old, new):
    # Conservatively expand each original culling sphere by its maximum
    # vertex displacement. Keep the native cone, centre and topology.
    count, _, faces, refs = unpack_from('<HHII', data, start)
    first = start + 12
    indices = np.frombuffer(data, '<u2', refs, first + 16*count + 4*faces)
    _require(count and refs and indices.max() < len(old), 'meshlet indices')
    delta = np.linalg.norm(new - old, axis=1)
    end = 0
    for i in range(count):
        address = first + 16*i
        info, radius, begin = unpack_from('<HeH', data, address)
        _require(begin == end and 0 < radius < 1, 'meshlet range')
        end += (info & 127) + 1
        value = radius + delta[indices[begin:end]].max()
        rounded = np.float16(value)
        if rounded < value:
            rounded = np.nextafter(rounded, np.float16(np.inf))
        pack_into('<e', data, address+2, rounded)
    _require(end == refs, 'meshlet count')


def fit_nested(path, original, native, piece, skin=None):
    """Patch a fresh vicerpf output once, before publishing under its new name."""
    from native_bird import fit_vertices
    data = bytearray(path.read_bytes())
    part = _Part(data, True)
    base = part.pointer(part.vb+24, True)
    decl = part.decl

    def slot(k, stride, fmt):
        _require(data[decl+208+k] == stride and data[decl+260+k] == fmt, f'slot {k}')
        return base + unpack_from('<I', data, decl+4*k)[0]

    pos, normal = slot(0, 8, 16), slot(4, 4, 41)
    count, remainder = divmod(normal-pos, 8)
    _require(count > 0 and not remainder and slot(16, 4, 28) == normal+4*count, 'vertex count')
    words = np.frombuffer(data, '<u8', count, pos)
    normals = np.frombuffer(data, '<u4', count, normal)
    axis, = unpack_from('<I', data, base+108)
    _require(axis < 3, 'quantization axis')

    def decode():
        return _decode_position(words, axis, np.frombuffer(data, '<f4', 3, base+96),
                                np.frombuffer(data, '<f4', 3, base+112))

    old = decode()
    bounds = np.frombuffer(data, '<f4', 8, part.bounds).reshape(2, 4)
    _require(np.allclose(bounds[:, :3], [old.min(0), old.max(0)], atol=1.e-6), 'model bounds')
    p = old[:, [0, 2, 1]] * [1, 1, -1]
    n = _decode_normal(normals)[:, [0, 2, 1]] * [1, 1, -1]
    src = next(a for key, a, _ in original.parts() if key == piece)
    dest = next(a for key, a, _ in native.parts() if key == piece)
    _require(src == dest, 'high mesh accessor order')
    fitted, changed = fit_vertices(p, n, native, original, src)
    goal = fitted[:, [0, 2, 1]] * [1, -1, 1]
    direction = changed[:, [0, 2, 1]] * [1, -1, 1]
    _require(np.isfinite(goal).all() and np.isfinite(direction).all(), 'non-finite vertices')
    if skin:
        palette = np.frombuffer(data, '<u4', part.bones, part.palette)

        def lanes(k, fmt):
            return [np.frombuffer(data, 'u1', 4*count, slot(i, 4, fmt)).reshape(count, 4)
                    for i in (k, k+1)]

        skin(original, native, src, p, palette, lanes(20, 30), lanes(16, 28))

    encoded, offset, scale = _encode_position(goal, axis)
    pack_into('<3fI3f', data, base+96, *offset, axis, *scale)
    words[:] = encoded
    normals[:] = _encode_normal(normals, direction)
    result = decode()
    error = np.max(np.abs(result-goal))
    _require(error < .000005 and not np.array_equal(result, old), 'position readback')
    _require(np.min((_decode_normal(normals)*direction).sum(1)) > .999, 'normal readback')
    bounds[:] = np.stack([result.min(0), result.max(0)])[:, [0, 1, 2, 0]]
    _radii(data, part.pointer(part.mb+24, True), old, result)
    path.write_bytes(data)
    print(f'PASS {path.name} embedded LOD: {count} vertices, {error*1000:.5f} mm')


class _Part:
    """Known single-geometry bird lists. Resolve each pointer in its own RSC8."""
    def __init__(self, data, nested, *, level=None):
        self.data = data
        self.boundary = 16 + (unpack_from('<I', data, 8)[0] & ~15)
        _require(data[:4] == b'RSC8' and len(data) == self.boundary +
                 (unpack_from('<I', data, 12)[0] & ~15), 'RSC8 sizes')
        self.key = unpack_from('<I', data, self.pointer(16+32))[0]
        drawable = self.single(16+48)
        levels = unpack_from('<4Q', data, drawable+80)
        _require(tuple(map(bool, levels)) == (True, nested, False, False), 'LOD lists')
        _require(levels[0] != levels[1], 'aliased LOD lists')
        index = int(nested) if level is None else level
        _require(index in range(1 + int(nested)), 'LOD index')
        self.model = self.single(self.pointer(drawable+80+8*index))
        self.geometry = self.single(self.model+8)
        self.vb = self.pointer(self.geometry+8)
        self.decl = self.pointer(self.vb+64)
        self.bounds = self.pointer(self.model+24)
        self.bones = unpack_from('<H', data, self.model+20)[0]
        self.palette = self.pointer(self.model+40)
        self.mesh = self.pointer(self.geometry+64)
        self.mb = self.pointer(self.mesh)
        shader = self.single(self.pointer(drawable+16)+16)
        self.shader = data[shader:shader+8]

    def pointer(self, at, physical=False):
        value, = unpack_from('<Q', self.data, at)
        if physical:
            value += self.boundary - 0x60000000
            _require(self.boundary <= value < len(self.data), 'physical pointer')
        else:
            value += 16 - 0x50000000
            _require(16 <= value < self.boundary, 'virtual pointer')
        return value

    def single(self, at):
        _require(unpack_from('<H', self.data, at+8)[0] == 1, 'expected single entry')
        return self.pointer(self.pointer(at))

    def buffer(self, at):
        count, width = unpack_from('<IH', self.data, at+8)
        start = self.pointer(at+24, True)
        _require(width == 4 and start+4*count <= len(self.data), 'graphics buffer')
        return self.data[start:start+4*count]


def _copy_geometry(out, dest, source):
    # Keep all virtual pointers in the destination. Each list owns its
    # graphics buffers, even when multiple lists share the same topology.
    a, b = dest, source
    for to, start, size in (
            (a.decl, b.decl, 320), (a.bounds, b.bounds, 32),
            (a.model+20, b.model+20, 4), (a.model+48, b.model+48, 8),
            (a.geometry+44, b.geometry+44, 20), (a.mesh+8, b.mesh+8, 8),
            (a.palette, b.palette, 4*b.bones)):
        out[to:to+size] = b.data[start:start+size]
    if a.bones > b.bones:
        out[a.palette+4*b.bones:a.palette+4*a.bones] = bytes(4*(a.bones-b.bones))
    for target, src in [(a.vb, b.vb), (a.mb, b.mb)]:
        buf = b.buffer(src)
        pack_into('<I', out, target+8, len(buf)//4)
        pack_into('<Q', out, target+24, 0x60000000 + len(out)-a.boundary)
        out.extend(buf)
        out.extend(bytes(-len(out) % 16))


def face_details(high, middle):
    """Keep both eyelids, eyes and the moving tongue even in the reduced list.

    Stock +0x58 has a single triangle, no eyes and only the head in its
    palette. These three small inlays occupy a single graphics page.
    """
    src = _Part(high, False)
    _require(src.bones == 2 and unpack_from('<II', high, src.palette) ==
             (0x34c53e77, 0xbf347eb6), 'expected head and lower jaw')
    _require(b'_teeth_00.#dr' in high and b'_teeth_00.#dr' in middle, 'face identity')
    targets = [_Part(middle, True, level=i) for i in (0, 1)]
    out = bytearray(middle[:targets[0].boundary])
    for target in targets:
        _require(target.key == src.key and target.shader == src.shader and
                 middle[target.decl+208:target.decl+312] == high[src.decl+208:src.decl+312],
                 'face shader or layout')
        # In these RSC8s each palette has a 16-byte allocation. Only use
        # the second word if it is already the jaw or is verified padding.
        _require(target.palette % 16 == 0 and target.bones in (1, 2) and
                 middle[target.palette:target.palette+4*target.bones] ==
                 high[src.palette:src.palette+4*target.bones] and
                 not any(middle[target.palette+4*target.bones:target.palette+16]),
                 'face palette')
        _copy_geometry(out, target, src)
    size = len(out)-targets[0].boundary
    _require(size < 65536 and high[:8] == middle[:8], 'face page size')
    pack_into('<I', out, 12, size | (middle[12] & 15))
    for i in (0, 1):
        read = _Part(out, True, level=i)
        _require(read.buffer(read.vb) == src.buffer(src.vb) and
                 read.buffer(read.mb) == src.buffer(src.mb) and read.bones == 2 and
                 out[read.palette:read.palette+8] == high[src.palette:src.palette+8],
                 'face readback')
    return bytes(out)


def compact_low(high, middle, low):
    """Place just the repaired +0x58 geometry in a single-list resource.

    The stock +lo shader has four skin lanes and reduced UVs. Its sibling
    +hi has the same dictionary key and single-list layout, plus the exact
    shader and eight-lane declaration used by the embedded mesh. Reuse its
    virtual structure and replace both physical buffers with compact ones.
    """
    a = _Part(high, False)
    b = _Part(middle, True)
    target = _Part(low, False)
    _require(a.key == b.key == target.key and a.shader == b.shader, 'part identity or shader')
    _require(a.bones >= b.bones and high[a.decl+208:a.decl+312] ==
             middle[b.decl+208:b.decl+312], 'palette or vertex layout')
    _require(high[:8] == low[:8] and high[a.pointer(24)+8:a.pointer(24)+10] == b'\x01\x01',
             'single-page template')
    out = bytearray(high[:a.boundary])
    _copy_geometry(out, a, b)
    size = len(out)-a.boundary
    _require(0 < size < 65536, 'compact physical page size')
    pack_into('<I', out, 12, size | (low[12] & 15))
    result = _Part(out, False)
    _require(result.buffer(result.vb) == b.buffer(b.vb) and
             result.buffer(result.mb) == b.buffer(b.mb) and
             result.bones == b.bones and result.shader == b.shader, 'low readback')
    return bytes(out)


def finish_low(folder, stem, pieces):
    for piece in pieces:
        name = f'{stem}_{piece}_00'
        low = folder / (name+'+lo.zdd')
        data = compact_low((folder / (name+'+hi.zdd')).read_bytes(),
                           (folder / (name+'.zdd')).read_bytes(), low.read_bytes())
        low.write_bytes(data)
        print(f'PASS {low.name}: one compact LOD, {len(data)} bytes')
