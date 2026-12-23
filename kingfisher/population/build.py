"""Validate the live pool template and build VISE texture additions."""
from __future__ import annotations

import argparse
from pathlib import Path
import sys
import struct
import subprocess

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from textures import build_textures

POOL = '0x77357E99'
SPARROW = '0xA65F5AC3'
KINGFISHER = '0xAB3FFDFF'
TABLE = Path('data.rpf/data/ai/ambientpedmodelsets.zmt')


def require(condition, message):
    if not condition:
        raise ValueError(message)


def pool_records(data):
    """Read the actual PSIN array reference, ignoring obsolete unreferenced bytes."""
    require(data[:4] == b'PSIN', 'invalid model table')
    end = int.from_bytes(data[4:8], 'big')
    pos, headers = 8, []
    while data[pos+8:pos+16] == bytes([0xaa])*8:
        headers.append(struct.unpack_from('<II', data, pos))
        pos += 16
    blocks = []
    for tag, size in headers:
        pos = (pos+15) & ~15
        require(pos+size <= end <= len(data), 'truncated PSIN')
        blocks.append((tag, data[pos:pos+size]))
        pos += size
    tables = [b for t, b in blocks if t == 0x84BD36A0]
    require(len(tables) == 1 and len(tables[0]) == 5392 * 80, 'unexpected model table layout')
    entries = tables[0]
    result = {}
    for kind in (POOL, '0x49043F5B'):
        offsets = [i for i in range(8, len(entries), 80) if struct.unpack_from('<I', entries, i)[0] == int(kind,16)]
        require(len(offsets) == 1, 'invalid model group')
        ref, n, capacity = struct.unpack_from('<QHH', entries, offsets[0]+8)
        block = ref & 0xfff
        require(0 < block <= len(blocks) and n <= capacity, 'invalid group pointer')
        tag, buf = blocks[block-1]
        start = ref >> 20
        require(tag == 0x5FD3E106 and start+n*72 <= len(buf), 'invalid member pointer')
        result[kind] = [buf[i:i+72] for i in range(start, start+n*72, 72)]
    return result


def build(args):
    game, tool, out = args.game.resolve(), args.tool.resolve(), args.out.resolve()
    require(not out.is_relative_to(game), 'staging directory must be outside the game')
    # Validate the template only. The plugin derives the extra row from the
    # live sparrow definition and restores each directory slot on unload.
    data = subprocess.check_output([tool, 'cat', game/TABLE, '--names', args.names])
    entries = pool_records(data)[POOL]
    keys = [struct.unpack_from('<I', row, 32)[0] for row in entries]
    require(len(keys) == 12 and keys[0] == int(SPARROW, 16) and int(KINGFISHER, 16) not in keys,
            'unexpected small bird group')
    require(struct.unpack_from('<f', entries[0], 16)[0] == 1.0, 'unexpected sparrow weight')
    print('PASS stock small-bird pool, no ambientpedmodelsets override')
    if not args.pool_only:
        out.mkdir(parents=True, exist_ok=True)
        build_textures(game, args.images, out)


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    for opt in ('game','names','tool','out'):
        ap.add_argument('--'+opt,type=Path,required=True)
    ap.add_argument('--images',type=Path)
    ap.add_argument('--pool-only',action='store_true')
    options = ap.parse_args()
    if not options.pool_only and options.images is None:
        ap.error('--images is required when building the VISE textures')
    build(options)
