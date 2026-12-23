"""Orthographic comparison of the two GLB previews, with a shared camera and light."""
from __future__ import annotations

import argparse
from io import BytesIO
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import map_coordinates

from sculpt import BIRD, FEMALE_PREVIEW, Model


def normalize(a):
    return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1.e-8)


def raster(path, width, height):
    model = Model(path)
    # Identical close-up projection and soft key on the two appearances.
    forward = normalize(np.array([-1., .025, .05]))
    right = normalize(np.cross([0., 1., 0.], forward))
    axes = np.stack([right, -np.cross(forward, right), forward])
    light = normalize(forward*.64 - axes[1]*1.09 + axes[0]*.48)
    half = normalize(light + forward)
    depth = np.full((height, width), -np.inf, 'f4')
    uv = np.zeros((height, width, 2), 'f4')
    normal = np.zeros((height, width, 3), 'f4')
    part = np.zeros((height, width), 'i1')
    mats = [i for i in model.g['images'] if i['name'] == BIRD + '_body_albedo']
    view = model.g['bufferViews'][mats[0]['bufferView']]
    offset = view.get('byteOffset', 0)
    with Image.open(BytesIO(model.bin[offset:offset+view['byteLength']])) as image:
        atlas = np.array(image).astype('f4')

    for name, attrs, triangles in model.parts():
        # Only the head is in frame. Eyes and tongue use the same body texture.
        if name == 'feather':
            continue
        pos = (model.view(attrs['POSITION'])*1000.-[0., 42., 49.]) @ axes.T
        pos[:, :2] = pos[:, :2] * (width/86.) + [width/2., height/2.]
        st = model.view(attrs['TEXCOORD_0']) % 1.
        normals = model.view(attrs['NORMAL'])
        for tri in triangles:
            points = pos[tri]
            left, top = np.maximum(0, np.ceil(points[:, :2].min(0))).astype(int)
            end, bottom = np.minimum([width, height], np.floor(points[:, :2].max(0))+1).astype(int)
            if left >= end or top >= bottom:
                continue
            origin, a, b = points[:, :2]
            dx, dy = a-origin
            ex, ey = b-origin
            det = dx*ey-dy*ex
            if abs(det) < 1.e-8:
                continue
            y, x = np.mgrid[top:bottom, left:end]
            vx, vy = x-origin[0], y-origin[1]
            u, v = (vx*ey-vy*ex)/det, (dx*vy-dy*vx)/det
            inside = (u >= 0) & (v >= 0) & (u+v <= 1)
            ys, xs = y[inside], x[inside]
            weights = np.stack([1-u[inside]-v[inside], u[inside], v[inside]], axis=-1)
            z = weights @ points[:, 2]
            closer = z > depth[ys, xs]
            ys, xs = ys[closer], xs[closer]
            depth[ys, xs] = z[closer]
            part[ys, xs] = 2 if name == 'teeth' else 1
            uv[ys, xs] = weights[closer] @ st[tri]
            normal[ys, xs] = weights[closer] @ normals[tri]

    hit = part > 0
    coords = (uv[hit, ::-1]*atlas.shape[:2]-.5).T
    color = np.stack([map_coordinates(atlas[..., i], coords, order=1, mode='grid-wrap')
                      for i in range(3)], axis=-1)
    norm = normalize(normal[hit])
    norm *= np.where(norm @ forward[:, None] < 0, -1., 1.)
    diffuse = np.maximum(0., norm @ light)
    rim = (1.-np.clip(norm @ forward, 0., 1.))**5
    highlight = np.clip(norm @ half, 0., 1.)
    eye = part[hit] == 2
    specular = np.where(eye, 168.*highlight**100, 14.*highlight**45)
    frame = np.zeros((height, width, 3), 'f4')
    frame[:] = [229, 240, 240] + np.linspace(0., 1., height)[:, None, None]*[17, 8, 3]
    frame[hit] = color * (.76 + .4*diffuse[:, None]) + (13.*rim + specular)[:, None]
    return np.clip(frame, 0., 255.).astype('u1')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('directory', type=Path)
    ap.add_argument('--font', default='msyhbd.ttc')
    args = ap.parse_args()
    out = args.directory
    width, height = 960, 590
    render = np.hstack([raster(out/name, 2*width, 2*height)
                        for name in (f'{BIRD}.glb', FEMALE_PREVIEW)])
    # Resolve 2x supersampling, then draw the key on a separate caption strip.
    frame = Image.new('RGB', (2*width, height+104), '#0e353f')
    frame.paste(Image.fromarray(render).resize((2*width, height), Image.Resampling.LANCZOS))
    draw = ImageDraw.Draw(frame)
    draw.line((width, 0, width, height+104), fill='#a6c0c1', width=2)
    title = ImageFont.truetype(args.font, 37)
    info = ImageFont.truetype(args.font, 26)
    for x, sex, description, tint in [(0, '雄鸟', '上下喙均为黑色', '#8ce1e6'),
                                      (width, '雌鸟', '上喙黑色，下喙橙红，尖端留黑', '#ff9664')]:
        draw.text((x + 42, height+50), sex, font=title, fill=tint, anchor='lm')
        draw.text((x + 148, height+51), description, font=info, fill='#f0f9f8', anchor='lm')
    frame.save(out/'bill-comparison.png')


if __name__ == '__main__':
    main()
