"""Produce isolated kingfisher stream models and albedos from local game assets.

Requires Python 3.10+, NumPy, SciPy, Pillow and vicerpf 0.7.0. Outputs stay in
the build directory. This does not register the new species or change the game.
"""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import numpy as np
from PIL import Image

from sculpt import BIRD, DONOR, FEMALE_ALBEDO, FEMALE_PREVIEW, LODS, PIECES, Model, uv_surface

MODELS = Path('packs.rpf/packs/base/models')
GEOMETRY = MODELS / 'metapeds_c.rpf'
NAMES = [f'{DONOR}_{piece}_00{lod}.zdd' for piece in PIECES for lod in LODS]


def check_appearances(source: Path, preview: Path, materials: Path):
    """Only the lower mandible changes. Geometry and every other layer stay paired."""
    male, female = Model(preview), Model(preview.with_name(FEMALE_PREVIEW))
    for section in ('meshes', 'accessors', 'nodes', 'skins', 'textures', 'materials', 'images'):
        if male.g[section] != female.g[section]:
            raise ValueError(f'Appearance geometry or bindings differ: {section}')

    def view_bytes(model, index):
        view = model.g['bufferViews'][index]
        offset = view.get('byteOffset', 0)
        return model.bin[offset:offset + view['byteLength']]

    body_view, = [img['bufferView'] for img in male.g['images'] if img['name'] == f'{BIRD}_body_albedo']
    for i in range(len(male.g['bufferViews'])):
        if i != body_view and view_bytes(male, i) != view_bytes(female, i):
            raise ValueError('Non-body GLB content differs between appearances')
    pixels = []
    for model, name in ((male, f'{BIRD}_body_c0_000_ab.png'), (female, FEMALE_ALBEDO)):
        if view_bytes(model, body_view) != (materials/name).read_bytes():
            raise ValueError(f'Preview does not embed the generated albedo: {name}')
        with Image.open(materials/name) as im:
            pixels.append(np.array(im))
    m, f = pixels
    body, teeth = [Model(source/GEOMETRY/f'{DONOR}_{part}_00+hi.zdd.glb') for part in ('body', 'teeth')]
    xyz, inlay, jaw = uv_surface([body, teeth], 512)
    changed = (m != f).any(axis=2)
    y, z = xyz[..., 1], xyz[..., 2]
    lower = (jaw > .55) & (y > 36.) & (z > 44.2) & (z < 57.45) & ~inlay
    if np.any(changed & ~lower) or not np.array_equal(m[..., 3], f[..., 3]):
        raise ValueError('Modified upper bill, tip, eye, tongue, alpha or plumage')
    core = (jaw > .95) & (z > 49.) & (z < 55.) & ~inlay
    if (core.sum() < 250 or np.median(m[core, 0]) > 45 or
            np.median(f[core, 0]) < 175 or np.median(f[core, 1]) > 115):
        raise ValueError('Expected a black male and red-orange female lower bill')


def check(source: Path, edited: Path, preview: Path, materials: Path):
    for name in NAMES:
        glb = GEOMETRY / (name + '.glb')
        original, out = Model(source/glb), Model(edited/glb)
        if original.g['skins'] != out.g['skins']:
            raise ValueError(f'Unexpected armature change: {name}')
        # Joint labels may use exporter aliases. Placement and hierarchy must match.
        for a, b in zip(original.g['nodes'], out.g['nodes'], strict=True):
            if {k: v for k, v in a.items() if k != 'name'} != {k: v for k, v in b.items() if k != 'name'}:
                raise ValueError(f'Joint transforms changed: {name}')
        for old, new in zip(original.parts(), out.parts(), strict=True):
            _, attrs, triangles = old
            piece, attrs2, triangles2 = new
            if attrs != attrs2 or not np.array_equal(triangles, triangles2):
                raise ValueError(f'Topology changed: {name}')
            for key, index in attrs.items():
                a, b = original.view(index), out.view(index)
                if not np.isfinite(b).all():
                    raise ValueError(f'Invalid {key}: {name}')
                if key not in ('POSITION', 'NORMAL') and not np.array_equal(a, b):
                    raise ValueError(f'UV or skin changed: {name} {key}')
                if key == 'POSITION':
                    if piece == 'body':
                        feet = a[:, 1] < -.056
                        if not feet.any() or not np.array_equal(a[feet], b[feet]):
                            raise ValueError(f'Feet displaced: {name}')
                        if not .082 < b[:, 2].max() < .088:
                            raise ValueError(f'Unexpected bill length: {name}')
                    if piece == 'feather' and not -.089 < b[:, 2].min() < -.082:
                        raise ValueError(f'Unexpected tail length: {name}')
    merged = Model(preview)
    if len(merged.g['meshes']) != 3 or any(DONOR in m['name'] for m in merged.g['meshes']):
        raise ValueError('Preview did not include all three kingfisher components')
    for part in ['body', 'feather']:
        atlas = Model(source/GEOMETRY/f'{DONOR}_{part}_00+hi.zdd.glb').original_texture(part)
        with Image.open(materials/f'{BIRD}_{part}_c0_000_ab.png') as im:
            bake = np.asarray(im)
        if atlas.shape != bake.shape or not np.array_equal(atlas[:, :, 3], bake[:, :, 3]):
            raise ValueError(f'Alpha mask or dimensions changed: {part}')
        if np.array_equal(atlas[:, :, :3], bake[:, :, :3]):
            raise ValueError(f'No new albedo: {part}')
    check_appearances(source, preview, materials)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--vicerpf', type=Path, required=True)
    p.add_argument('--game', type=Path, required=True)
    p.add_argument('--names', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    args = p.parse_args()
    exe = args.vicerpf.resolve(strict=True)
    game = args.game.resolve(strict=True)
    names = args.names.resolve(strict=True)
    out = args.out.resolve()
    if out.is_relative_to(game):
        p.error('Use a project build directory outside the installation')
    out.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix='bird-', dir=out) as work:
        root = Path(work)
        source = root/'source'
        staged = root/'intermediate'
        joined = root/'joined'
        compiled = root/'compiled'
        preview = root/f'{BIRD}.glb'
        materials = root/'textures'
        for name in NAMES:
            subprocess.run([exe, 'convert', game/GEOMETRY/name, '--names', names, '-o', source], check=True)
        subprocess.run([exe, 'convert', game/GEOMETRY, '--join', f'{DONOR}_*+hi.zdd',
                        '--skeleton', game/MODELS/'metaped_fragments.rpf'/f'{DONOR}.zft',
                        '--names', names, '-o', joined], check=True)
        joined_glb, = joined.rglob('*.glb')
        subprocess.run([sys.executable, '-B', Path(__file__).with_name('sculpt.py'),
                        source, staged, '--textures', materials,
                        '--joined', joined_glb, '--preview', preview], check=True)
        check(source, staged, preview, materials)
        from native_bird import bake, verify_drawable
        from nested_lod import fit_nested, finish_low
        bake(source, staged, joined_glb, preview, materials, out, exe, game)
        subprocess.run([exe, 'mod', 'pack', '--loose', '--names', names,
                        game, staged, '-o', compiled], check=True)
        stream = out/'packed'/'stream'
        if stream.exists() and any(DONOR in p.name for p in stream.iterdir()):
            raise ValueError('Refusing to mix new stream assets with donor replacements')
        original, fitted = Model(joined_glb), Model(preview)
        for name in NAMES:
            part = Model(staged/GEOMETRY/(name+'.glb'))
            verify_drawable(compiled/'stream'/name, part)
            if '+' not in name:
                fit_nested(compiled/'stream'/name, original, fitted, next(part.parts())[0])
            with (compiled/'stream'/name).open('rb') as f:
                if f.read(4) != b'RSC8':
                    raise ValueError(f'Unexpected resource format: {name}')
        finish_low(compiled/'stream', DONOR, PIECES)
        stream.mkdir(parents=True, exist_ok=True)
        # Only isolated filenames leave the scratch tree. The original part
        # names are needed by the local compiler, never by the installation.
        for name in NAMES:
            os.replace(compiled/'stream'/name, stream/name.replace(DONOR, BIRD))
        for path in (preview, root/FEMALE_PREVIEW, *materials.glob(f'{BIRD}_*.png')):
            os.replace(path, out/path.name)
    print('PASS 9 model files, 3 albedos, 2 previews, rig, topology, weights, UVs, foot contacts and lower bill')


if __name__ == '__main__':
    main()
