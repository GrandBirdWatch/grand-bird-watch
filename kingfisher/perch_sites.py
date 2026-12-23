"""Build the private shoreline perch index directly from the local 1.0.2.1 map."""
import argparse
from collections import defaultdict
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ET

import numpy as np


# Animal_*_perched only. Eating, flying, fishing and resting are distinct scenarios.
TYPES = {0x832FB856, 0xF8E69766, 0x5A82762E, 0x7BAC33FE, 0x8A46FF03,
         0x2D38D770, 0x4C1A2CE9, 0x34CC3991, 0xDAC08F74, 0x81179D60,
         0xFC7C5FFE, 0x03006886, 0xA7C21853}


def extract(root):
    kinds = re.compile(b'|'.join(re.escape(struct.pack('<I', n)) for n in sorted(TYPES)))
    points = {}
    for path in root.rglob('*.zmt'):
        data = path.read_bytes()
        for m in kinds.finditer(data):
            if m.start() % 4 or m.start()+52 > len(data):
                continue
            xyz = struct.unpack_from('<3f', data, m.start()+40)
            x, y, z = xyz
            if -12000 < x < 5500 and -9000 < y < 11000 and -100 < z < 800:
                points[xyz] = int.from_bytes(m[0], 'little')
    if len(points) != 32694:
        raise ValueError(f'Incomplete map or unexpected build: {len(points)} perches')
    return points


def shoreline(root, points):
    quads = np.array([[float(row[k].text) for k in (0, 1, 2, 3, 14)]
                      for row in ET.parse(next(root.rglob('water.zmt.xml'))).getroot()[1]])
    tiles = {int(path.parent.stem.split('-')[-1]): path
             for path in root.rglob('watersystemheightmap.dds')
             if path.parent.stem.split('-')[-1].isdigit()}
    if len(tiles) != 737 or len(quads) != 2629:
        raise ValueError('Incomplete water atlas')
    # 1 m cells. Pad each grid tile with neighbors before testing the distance
    # to the closest opposite surface (land for a dock over water, else water).
    groups = defaultdict(list)
    for x, y, z in points:
        groups[int(24576-y)//512, int(x+13312)//512].append((x,y,z))
    pad = 52
    span = 512+2*pad
    for (tr, tc), group in groups.items():
        top, left = tr*512-pad, tc*512-pad
        ground = np.full((span,span), np.nan, dtype='f4')
        water = np.full_like(ground, -999)
        for rr in range(tr-1,tr+2):
            for cc in range(tc-1,tc+2):
                if not 0 <= cc < 32 or rr*32+cc not in tiles:
                    continue
                tile = np.fromfile(tiles[rr*32+cc], '<u2', offset=148).reshape(512,512)
                i, j = rr*512-top, cc*512-left
                a, b = max(0,i), max(0,j)
                u, v = min(span,i+512), min(span,j+512)
                ground[a:u,b:v] = tile[a-i:u-i,b-j:v-j]
        ground = (ground-32768)/40.96
        overlap = ((quads[:,0]<left+span-13312) & (quads[:,2]>left-13312) &
                   (quads[:,1]<24576-top) & (quads[:,3]>24576-top-span))
        for x0,y0,x1,y1,h in quads[overlap]:
            cells = water[max(0,int(24576-y1)-top):int(24576-y0)-top,
                          max(0,int(x0+13312)-left):int(x1+13312)-left]
            np.maximum(cells,h,out=cells)
        wet = ground<water
        # Prefer a patch with water around the entry, away from the bank.
        # Only a hint. The live water surface and flight route are rechecked.
        depth = water-ground
        margin = np.lib.stride_tricks.sliding_window_view(depth,(3,3)).min(axis=(2,3))
        for xyz in group:
            x, y, z = xyz
            r, c = 24576-y-top, x+13312-left
            i, j = int(r), int(c)
            area = np.s_[i-27:i+28, j-27:j+28]
            dy = np.maximum(0,abs(np.arange(i-27,i+28)+.5-r)-.5)
            dx = np.maximum(0,abs(np.arange(j-27,j+28)+.5-c)-.5)
            other = (wet[area]!=wet[i,j]) & np.isfinite(ground[area])
            d2 = np.where(other, dy[:,None]**2 + dx**2, np.inf)
            idx = d2.argmin()
            if d2.flat[idx] > 25**2:
                continue
            level = water[i,j] if wet[i,j] else water[area].flat[idx]
            elevated = .5 <= z-level <= 5 and z-ground[i,j] >= .5
            rows,cols = np.nonzero(margin[i-51:i+50,j-51:j+50] > 0)
            rows += i-50
            cols += j-50
            d = np.hypot(cols+.5-c, rows+.5-r)
            score = d + 8*np.maximum(0,1-margin[rows-1,cols-1])
            score[(d<4) | (d>50)] = np.inf
            hints = []
            for _ in range(8):
                if not score.size:
                    break
                k = score.argmin()
                if not np.isfinite(score[k]):
                    break
                u,v = rows[k],cols[k]
                hints.append((x+v+.5-c,y+r-u-.5,water[u,v]))
                score[(rows-u)**2+(cols-v)**2 < 8**2] = np.inf
            yield xyz, points[xyz], bool(elevated), hints


def main():
    ap = argparse.ArgumentParser()
    for k in ('game','tool','names','out'):
        ap.add_argument('--'+k, type=Path, required=True)
    args = ap.parse_args()
    base = args.game/'levels.rpf/levels/americas'
    with tempfile.TemporaryDirectory(dir=args.out.parent, prefix='perch-atlas-') as tmp:
        root = Path(tmp)
        for command, src, *opts in [
                ('extract', 'scenario/scenarioregions.rpf'),
                ('convert', 'water.zmt'),
                ('convert', 'watersystemheightmap/watersystemheightmap.rpf','--dds')]:
            subprocess.run([args.tool, command, base/src, '--names',args.names,'-o',root,*opts],check=True)
        rows = sorted(shoreline(root,extract(root)))
    if len(rows)!=7946 or sum(high for _,_,high,_ in rows)!=2698:
        raise ValueError(f'Unexpected shoreline index: {len(rows)} sites')
    with args.out.open('w',encoding='ascii') as f:
        for xyz,kind,high,hints in rows:
            water = ','.join('{%.1ff,%.1ff,%.5ff}'%p for p in hints)
            f.write('{{%.9ef,%.9ef,%.9ef},0x%08xu,%s,%d,{%s}},\n'%(*xyz,kind,str(high).lower(),len(hints),water))
    print('Water targets:',sum(len(row[3]) for row in rows),'at',sum(bool(row[3]) for row in rows),'perches')
    print('PASS 7,946 native shoreline perches including 2,698 elevated sites')


if __name__=='__main__':
    main()
