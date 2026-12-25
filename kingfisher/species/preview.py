"""Render the local fitted GLBs with their display poses, without launching GTA.

Run python -B kingfisher/species/preview.py after building. Each column frames
its own subject. This is a motion check, not a comparison of physical sizes.
"""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from build_birds import DESIGNS, EXTRA, Model, clip, global_pose, inverse_bind, render, heron_rig
from bird_raster import unit
from rig import skin

BUILD = Path(__file__).resolve().parents[2] / 'build'
WIDTH, HEIGHT = 448, 328
DIRECTION = (-1., .095, .315)
ACTIONS = {'nightheron': '探身捕鱼', 'blackbird': '仰头鸣唱', 'nightjar': '提翼压尾'}


def sequence(source, species):
    model = Model(source / (species.stem + '.glb'))
    design = DESIGNS[species.code][0]
    base = clip(model, 'perch', np.zeros(1), [89, 176])
    n = species.duration_ms * 60 // 1000 + 1
    q = design.animate(model, np.repeat(base, n, axis=0), np.linspace(0., 1., n))
    # The preview GLB already carries the final inverse bind matrices.
    poses = global_pose(model, q)[:, model.g['skins'][0]['joints']] @ inverse_bind(model)
    if species.code == 'nightheron':
        poses[:, :, 1, 3] += heron_rig.DROP
    view = unit(DIRECTION)
    right = unit(np.cross([0., 1., 0.], view))
    axes = np.array([right, np.cross(right, view), view])
    # Frame a whole movement with one fixed camera and leave a margin.
    # Keep the original speed. Sample the first two seconds in the three-up preview.
    poses = poses[:120:3]
    points = np.concatenate([skin(model, a, mat)[0] @ axes.T
                             for mat in poses for _, a, _ in model.parts()])
    low, high = points.min(0), points.max(0)
    center = ((high + low) * .5) @ axes
    span = max(high[0] - low[0], (high[1] - low[1]) * WIDTH / HEIGHT) * 1.165
    return (render(model, True, WIDTH, HEIGHT, direction=DIRECTION,
                   center=center, span=span, mats=mat) for mat in poses)


def compare(source, out):
    out.mkdir(parents=True, exist_ok=True)
    label = ImageFont.truetype('msyhbd.ttc', 21)
    english = ImageFont.truetype('segoeui.ttf', 16)
    caption = ImageFont.truetype('msyh.ttc', 16)
    base = Image.new('RGB', (len(EXTRA) * (WIDTH + 2) - 2, HEIGHT + 72), '#f8f7f0')
    draw = ImageDraw.Draw(base)
    for i, species in enumerate(EXTRA):
        x = (WIDTH + 2) * i
        if i:
            draw.rectangle((x - 2, 0, x - 1, base.height), fill='#b7c7bf')
        draw.text((x + 18, HEIGHT + 20), species.chinese, fill='#142e31', font=label, anchor='lm')
        draw.text((x + 18, HEIGHT + 50), species.english, fill='#395956', font=english, anchor='lm')
        draw.text((x + WIDTH - 22, HEIGHT + 22), ACTIONS[species.code],
                  fill='#98502b', font=caption, anchor='rm')
    frames = []
    for tiles in zip(*(sequence(source, species) for species in EXTRA), strict=True):
        frame = base.copy()
        for i, tile in enumerate(tiles):
            frame.paste(tile, ((WIDTH + 2) * i, 0))
        frames.append(frame)
    frames[21].save(out / 'compare.png')
    frames[0].save(out / 'display.gif', save_all=True, append_images=frames[1:], duration=50, loop=0)
    print(f'Rendered {len(frames)} frames to {out}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, default=BUILD / 'kingfisher/flock')
    parser.add_argument('--out', type=Path, default=BUILD / 'bird-preview')
    args = parser.parse_args()
    compare(args.source, args.out)
