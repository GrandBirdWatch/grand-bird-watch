"""Rasterize a compact land/water backdrop from the same data as perch_sites."""
from pathlib import Path
import xml.etree.ElementTree as ET

import numpy as np


def write_map(root: Path, dest: Path):
    # Grid of cell centers, north up. Keep in sync with shore::Terrain.
    xs = np.arange(-10240 + 10, 3080, 20)
    ys = np.arange(10240 - 10, -8720, -20)
    ground = np.full((ys.size, xs.size), np.nan, dtype=np.float32)
    water = np.full_like(ground, -999)
    for path in root.rglob('watersystemheightmap.dds'):
        name = path.parent.stem.split('-')[-1]
        if not name.isdigit():
            continue
        r, c = divmod(int(name), 32)
        row, col = 24576 - ys - r * 512, xs + 13312 - c * 512
        i, j = np.where((row >= 0) & (row < 512))[0], np.where((col >= 0) & (col < 512))[0]
        if i.size and j.size:
            tile = np.fromfile(path, '<u2', offset=148).reshape(512, 512)
            ground[np.ix_(i, j)] = tile[np.ix_(row[i], col[j])]
    for quad in ET.parse(next(root.rglob('water.zmt.xml'))).getroot()[1]:
        x0, y0, x1, y1, h = (float(quad[k].text) for k in (0, 1, 2, 3, 14))
        a, b = np.searchsorted(-ys, [-y1, -y0])
        c, d = np.searchsorted(xs, [x0, x1])
        cells = water[a:b, c:d]
        np.maximum(cells, h, out=cells)
    land = (ground - 32768) / 40.96 >= water
    if land.shape != (948, 666) or not land.any():
        raise ValueError('Unexpected spawn map terrain')
    data = np.packbits(land)
    with dest.open('w', encoding='ascii') as file:
        for start in range(0, len(data), 64):
            file.write(','.join(map(str, data[start:start+64])) + ',\n')
    print(f'PASS spawn map: {land.sum()} land cells, {data.size} bytes')
