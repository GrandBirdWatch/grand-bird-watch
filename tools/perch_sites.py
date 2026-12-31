"""Build the private shoreline and wildlife indices from the local 1.0.2.1 map."""
import argparse
from collections import defaultdict
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ET

import numpy as np
from scipy.spatial import cKDTree


# Animal_*_perched only. Eating, flying, fishing and resting are distinct scenarios.
TYPES = {0x832FB856, 0xF8E69766, 0x5A82762E, 0x7BAC33FE, 0x8A46FF03,
         0x2D38D770, 0x4C1A2CE9, 0x34CC3991, 0xDAC08F74, 0x81179D60,
         0xFC7C5FFE, 0x03006886, 0xA7C21853}

# Native activity, output array, expected distinct anchors. The same sparrow
# perch may also be a kingfisher candidate when it's near the shoreline.
SPARROW_EAT = 0x7255BA00
WILD = {
    0xDBCE0401: ('heronFishing', 1651),     # Animal_heron_catch_fish
    SPARROW_EAT: ('blackbirdFeeding', 13670),
    0x03006886: ('nightjarResting', 8275),   # Animal_sparrow_perched
}


# Lowercase joaat("animal_<species>_<activity>"). Only birds provide
# contact vectors. Rabbit and deer activity marks nearby cover and meadows.
WADERS = {0x2D38D770, 0x190A337A, 0x4C1A2CE9, 0x90E7CB6A}  # heron, egret, ibis, crane
SONGBIRDS = {0x03006886, 0x76B1608D, 0x7D30DF30}  # sparrow, cardinal, mockingbird
WOODLAND = {0xD6184C34, 0xF8E69766, 0x34CC3991}  # owl, crow, parrot
GROUND_FEEDERS = {0xA670BA80, 0x7471F626}  # Animal_crow_eat, Animal_turkey_eat
REST = {0x850C194E, 0xCFD76E24, 0x6FBDA2B4}  # rabbit rest, deer rest/sleep
GRAZE = {0x916188A3, 0x83941407}  # rabbit and deer grazing
MAMMALS = REST | GRAZE
HABITAT = WADERS | SONGBIRDS | WOODLAND | MAMMALS | GROUND_FEEDERS | {SPARROW_EAT}


def extract_sites(root, habitat=None):
    keys = TYPES | WILD.keys()
    if habitat is not None:
        keys |= HABITAT
    kinds = re.compile(b'|'.join(re.escape(struct.pack('<I', n)) for n in sorted(keys)))
    points = {}
    wild = {kind: {} for kind in WILD}
    for path in root.rglob('*.zmt'):
        data = path.read_bytes()
        for m in kinds.finditer(data):
            if m.start() % 4 or m.start()+56 > len(data):
                continue
            # The packed scenario vector is (x, y, z, heading in radians).
            x, y, z, yaw = struct.unpack_from('<4f', data, m.start()+40)
            if -12000 < x < 5500 and -9000 < y < 11000 and -100 < z < 800:
                kind = int.from_bytes(m[0], 'little')
                xyz = x, y, z
                if kind in TYPES:
                    points[xyz] = kind
                if habitat is not None and kind in HABITAT and -3.142 <= yaw <= 3.142:
                    # A shared anchor must stay excluded regardless of file order.
                    if kind in MAMMALS or xyz not in habitat:
                        habitat[xyz] = (kind, yaw)
                if kind in wild:
                    if not -3.142 <= yaw <= 3.142 or wild[kind].setdefault(xyz, yaw) != yaw:
                        raise ValueError(f'Invalid or conflicting scenario heading at {xyz}')
    if len(points) != 32694:
        raise ValueError(f'Incomplete map or unexpected build: {len(points)} perches')
    for kind, (name, expected) in WILD.items():
        if len(wild[kind]) != expected:
            raise ValueError(f'Unexpected {name} count: {len(wild[kind])}, expected {expected}')
    return points, wild


def extract(root):
    return extract_sites(root)[0]


def write_wild(dest, wild, roles):
    with dest.open('w', encoding='ascii') as f:
        arrays = {name: wild[k] for k, (name, _) in WILD.items()}
        for name, sites in {**arrays, **roles}.items():
            f.write('static constexpr Point %s[] = {\n' % name)
            for xyz, yaw in sorted(sites.items()):
                f.write('{{%.9ef,%.9ef,%.9ef},%.9ef},\n' % (*xyz, yaw))
            f.write('};\n')
    print('PASS wildlife anchors:', ', '.join(f'{name}={len(wild[k])}' for k, (name, _) in WILD.items()))
    print('PASS habitat anchors:', ', '.join(f'{name}={len(sites)}' for name, sites in roles.items()))


def terrain(root):
    quads = np.array([[float(row[k].text) for k in (0, 1, 2, 3, 14)]
                      for row in ET.parse(next(root.rglob('water.zmt.xml'))).getroot()[1]])
    tiles = {int(path.parent.stem.split('-')[-1]): path
             for path in root.rglob('watersystemheightmap.dds')
             if path.parent.stem.split('-')[-1].isdigit()}
    if len(tiles) != 737 or len(quads) != 2629:
        raise ValueError('Incomplete water atlas')
    return quads, tiles


def habitats(root, anchors, wild):
    """Retain native contact vectors. Tree cover and quiet are inferred from
    species and neighbouring scenarios, never guaranteed by a height tile."""
    quads, tiles = terrain(root)
    coords = sorted(anchors)
    xyz = np.array(coords)
    x, y, z = xyz.T
    r, c = (24576-y).astype(int), (x+13312).astype(int)
    tile_ids = (r//512)*32+c//512
    ground = np.full(len(x), np.nan)
    water = np.full(len(x), -999.)
    for tile_id in np.unique(tile_ids):
        if tile_id not in tiles:
            continue
        ix = np.flatnonzero(tile_ids == tile_id)
        tile = np.fromfile(tiles[tile_id], '<u2', offset=148).reshape(512,512)
        ground[ix] = (tile[r[ix]%512, c[ix]%512].astype(float)-32768)/40.96
        xx, yy = x[ix], y[ix]
        nearby = ((quads[:,0] <= xx.max()) & (quads[:,2] >= xx.min()) &
                  (quads[:,1] <= yy.max()) & (quads[:,3] >= yy.min()))
        for x0,y0,x1,y1,h in quads[nearby]:
            hit = ix[(xx>=x0) & (xx<x1) & (yy>=y0) & (yy<y1)]
            water[hit] = np.maximum(water[hit], h)
    kinds = np.array([anchors[p][0] for p in coords])
    def activity(ids):
        return np.isin(kinds, list(ids))
    def nearest(points):
        return cKDTree(points[:, :2]).query(xyz[:, :2])[0]
    def select(mask):
        return {coords[i]: anchors[coords[i]][1] for i in np.flatnonzero(mask)}
    dry = (z >= water+.05) & (ground >= water)
    height = z-ground
    elevated = (height >= .65) & (height <= 14.) & (z >= water+.65)
    meadow = dry & (np.abs(height)<1.8) & activity(GRAZE)
    shelter = dry & (np.abs(height)<1.8) & activity(REST)
    birds = elevated & activity(SONGBIRDS | WOODLAND)
    # Fishing scenarios identify actual wetland habitat, unlike a pool or a
    # canal with no wading birds. Inland roosts use terrestrial animals as
    # cover indicators. The caller rechecks live water and occupancy.
    fish = nearest(np.array(list(wild[0xDBCE0401])))
    clearing = nearest(xyz[meadow])
    cover = nearest(xyz[shelter | (birds & activity({0xD6184C34}))])
    edge = nearest(xyz[birds | shelter])
    feeding = nearest(np.array(list(wild[SPARROW_EAT])))

    # Nightjars can rest or launch from dry bird feeding sites. Exclude an
    # 8 m horizontal radius around each mammal scenario, even across slopes.
    # The native heading and elevation stay paired with the chosen site.
    ground_birds = (dry & (np.abs(height)<.75) & (nearest(xyz[activity(MAMMALS)])>=8.) &
                    activity(GROUND_FEEDERS | {SPARROW_EAT}))

    def nightjar_sites(suitable):
        candidates = ground_birds & suitable
        preferred = candidates & activity(GROUND_FEEDERS)
        # Use the blackbird's sparrow sites only where there is no alternative
        # within one nightjar flight (50 m, Flock.h).
        return select(preferred | (candidates & (nearest(xyz[preferred])>50.)))

    roles = {
        'heronRoost': select(elevated & (fish<=220.) &
                            (activity(WADERS) | (activity(WOODLAND) & (fish<=75.)))),
        'blackbirdRoost': select(birds & dry & (height<=10.) &
                                (activity(SONGBIRDS) | (feeding<=100.))),
        'nightjarRoost': select(birds & dry & (height<=7.) &
                               ((cover<=120.) | (clearing<=65.))),
        'nightjarGround': nightjar_sites(cover<=50.),
        'nightjarHawking': nightjar_sites((clearing<=90.) & (edge>=4.) & (edge<=120.)),
    }
    if not all(roles.values()):
        raise ValueError('Incomplete terrestrial habitat index')
    return roles


def shoreline(root, points):
    quads, tiles = terrain(root)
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
        anchors = {}
        points, wild = extract_sites(root, anchors)
        roles = habitats(root, anchors, wild)
        rows = sorted(shoreline(root, points))
        from spawn_terrain import write_map
        write_map(root, args.out.with_name('spawn_terrain.inc'))
    if len(rows)!=7946 or sum(high for _,_,high,_ in rows)!=2698:
        raise ValueError(f'Unexpected shoreline index: {len(rows)} sites')
    with args.out.open('w',encoding='ascii') as f:
        for xyz,kind,high,hints in rows:
            water = ','.join('{%.1ff,%.1ff,%.5ff}'%p for p in hints)
            f.write('{{%.9ef,%.9ef,%.9ef},0x%08xu,%s,%d,{%s}},\n'%(*xyz,kind,str(high).lower(),len(hints),water))
    write_wild(args.out.with_name('wild_sites.inc'), wild, roles)
    print('Water targets:',sum(len(row[3]) for row in rows),'at',sum(bool(row[3]) for row in rows),'perches')
    print('PASS 7,946 native shoreline perches including 2,698 elevated sites')


if __name__=='__main__':
    main()
