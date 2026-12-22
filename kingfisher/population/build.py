"""Build the GTA VI 1.0.2.1 small-bird pool and VISE texture additions, offline."""
from __future__ import annotations

import argparse
from copy import deepcopy
from pathlib import Path
import sys
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from textures import build_textures

BIRD = 'crb_kingfisher_m_00'
POOL = '0x77357E99'
SPARROW = '0xA65F5AC3'
KINGFISHER = '0xAB3FFDFF'
SET_NAME = '_0xACEC22BE'
MEMBERS = '_0xB6B16457'
PED_REF = '_0xCAD4FAD7'
TABLE = Path('data.rpf/data/ai/ambientpedmodelsets.zmt')
LOOSE = Path('platform/data/ai/ambientpedmodelsets.zmt')


def require(condition, message):
    if not condition:
        raise ValueError(message)


def append_bird(tree):
    sets = tree.getroot().find('_0x07A0526C')
    require(sets is not None, 'missing model sets')
    matched = [s for s in sets if s.findtext(SET_NAME) == POOL]
    require(len(matched) == 1, 'missing or ambiguous small bird set')
    require(not any(n.text == KINGFISHER for n in sets.iter(PED_REF)), 'kingfisher already present')
    pool = matched[0].find(MEMBERS)
    require(pool is not None and len(pool) == 12 and pool.get('n') == '12', 'unexpected pool version')
    donors = [m for m in pool if m.findtext(PED_REF) == SPARROW]
    require(len(donors) == 1 and donors[0].findtext('_0x18514390') == '1', 'unexpected sparrow definition')
    # Only the shared ambient pool. The dedicated bathing pool remains sparrow-only.
    row = deepcopy(donors[0])
    row.find(PED_REF).text = KINGFISHER
    pool.append(row)
    pool.set('n', str(len(pool)))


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


def verify_pool(before, after):
    old = pool_records(before)
    new = pool_records(after)
    require(len(old[POOL]) == 12 and new[POOL][:-1] == old[POOL], 'stock bird row changed')
    require(new['0x49043F5B'] == old['0x49043F5B'], 'bathing set changed')
    donor, = [row for row in old[POOL] if row[32:36] == struct.pack('<I', int(SPARROW,16))]
    require(new[POOL][-1] == donor[:32]+struct.pack('<I', int(KINGFISHER,16))+donor[36:],
            'wrong identity or behavior settings')


def build(args):
    game, tool, out = args.game.resolve(), args.tool.resolve(), args.out.resolve()
    require(not out.is_relative_to(game), 'staging directory must be outside the game')
    out.mkdir(parents=True, exist_ok=True)

    def run(*cmd):
        return subprocess.check_output([tool,*cmd])

    require(b'0.7.0' in run('--version'), 'expected vicerpf 0.7.0')
    with tempfile.TemporaryDirectory(dir=out.parent, prefix='kingfisher-') as tmp:
        work = Path(tmp)
        raw, src, built = work/'raw', work/'src', work/'built'
        run('convert', game/TABLE, '--names', args.names, '-o', raw)
        xml = TABLE.with_suffix('.zmt.xml')
        tree = ET.parse(raw/xml)
        append_bird(tree)
        (src/xml).parent.mkdir(parents=True)
        tree.write(src/xml, encoding='utf-8', xml_declaration=True)
        run('mod','pack',game,src,'--loose','--names',args.names,'-o',built)
        verify_pool(run('cat',game/TABLE,'--names',args.names), (built/LOOSE).read_bytes())
        print('PASS: 12 original bird records unchanged, 1 new record, bathing pool unchanged')
        dest = out / LOOSE
        dest.parent.mkdir(parents=True, exist_ok=True)
        (built / LOOSE).replace(dest)
        if not args.pool_only:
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
