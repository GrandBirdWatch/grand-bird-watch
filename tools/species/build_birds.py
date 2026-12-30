"""Build the three additional species, their previews and native clips."""
import argparse
from copy import deepcopy
from io import BytesIO
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)] + [str(HERE.parent / d) for d in ('model', 'motion', 'runtime')]

import blackbird
import blackbird_song
import blackbird_walk
import heron_rig
import nightheron
import nightjar
from assets import emit_clip
from check_motion import verify_clips
from build_model import MODELS, GEOMETRY, NAMES
from dive import clip
from drawable_skin import nested_skin, write_skin
from flock import BLACKBIRD_SONGS, BLACKBIRD_WALKS, EXTRA, walk_suffix
from native_bird import bounds, fragment, transfer, verify_drawable
from nested_lod import fit_nested, finish_low, face_details
from rig import global_pose, inverse_bind, pose
from sculpt import BIRD, DONOR, Model, PIECES
from short_legs import render


# Horizontal framing in unscaled metres for the guide's 3:2 thumbnails.
DESIGNS = {
    'nightheron': (nightheron, .248, .0),
    'blackbird': (blackbird, .231, -.021),
    'nightjar': (nightjar, .245, -.025),
}
ALIASES = {'SKEL_R_HAND': 'b35aba83', 'SKEL_R_FOOT': 'afce3373',
           'SKEL_L_HAND': 'a49bbd43', 'SKEL_L_FOOT': '3ec3bb37'}


def paint(source, design, bird, out, donor=DONOR):
    parts = [Model(source / GEOMETRY / f'{donor}_{piece}_00+hi.zdd.glb') for piece in PIECES]
    textures = design.textures(*parts)
    png = {}
    for key, part, index in [('body', 'body', 0), ('body_female', 'body', 1),
                             ('feather', 'feather', 0)]:
        pixels = textures[key]
        original = parts[PIECES.index(part)].original_texture(part)
        if (pixels.dtype != np.uint8 or pixels.shape != (512, 512, 4)
                or not np.array_equal(pixels[..., 3], original[..., 3])
                or np.array_equal(pixels[..., :3], original[..., :3])):
            raise ValueError(f'Invalid {bird} {key} albedo')
        data = BytesIO()
        Image.fromarray(pixels).save(data, 'PNG')
        png[key] = data.getvalue()
        (out / f'{bird}_{part}_c0_{index:03d}_ab.png').write_bytes(png[key])
    return png


def checked_pose(model, code, animate, frames, sleeping=False, **options):
    base = clip(model, 'perch', np.array([0.]), [89, 176])
    rest = np.repeat(base, frames, axis=0)
    q = animate(model, rest, np.linspace(0., 1., frames), **options)
    # Ground clips always meet at the same flat stance. A frozen preview
    # holds the last sample indefinitely, including its toe rotations.
    if code == 'blackbird':
        base = blackbird_walk.ground_pose(model, base, np.zeros(1), 0.)
    # Sleep loops in its own tucked pose.
    if (q.shape != rest.shape or not np.allclose(q[0], q[-1], atol=1.e-6)
            or np.allclose(q[0], base[0], atol=1.e-6) == sleeping
            or not np.allclose(np.linalg.norm(q, axis=2), 1.)
            or np.min(np.sum(q[1:] * q[:-1], axis=2)) < .9
            or np.allclose(q, q[:1])):
        raise ValueError(f'Invalid or discontinuous {code} {animate.__name__} motion')
    world = global_pose(model, q)
    feet = [i for i, node in enumerate(model.g['nodes'])
            if node['name'].startswith(('SKEL_L_Foot', 'SKEL_R_Foot', 'SKEL_L_Toe', 'SKEL_R_Toe'))]
    if animate is blackbird_walk.walk:
        if not feet or np.ptp(world[:, feet, 2, 3], axis=0).max() < .01:
            raise ValueError('Blackbird does not step')
    else:
        if not feet or not np.allclose(world[:, feet], world[:1, feet], atol=1.e-7):
            raise ValueError(f'Foot contact changed in {code} {animate.__name__}')
    return q, world


def blackbird_variations(model, species, stream, jobs):
    """One physical path per clip. Pair each bill movement with its own audio."""
    lines = ['struct WalkTake { Motion clip; const float* metres; unsigned frames; };\n']
    walks = []
    for i, pattern in enumerate(BLACKBIRD_WALKS):
        last, runs = blackbird_walk.PATTERNS[pattern]
        q, _ = checked_pose(model, species.code, blackbird_walk.walk, last+1, pattern=pattern)
        name = species.motion + walk_suffix(pattern)
        jobs[name] = (species.drawable_source, model, q)
        info = emit_clip(model, stream, name, 'walk', q, 0.)
        distance = blackbird_walk.travel(np.linspace(0., 1., last+1), pattern) * sum(r[3] for r in runs)
        if (not np.isfinite(distance).all() or abs(distance[0]) > 1e-8 or np.any(np.diff(distance) < -1e-8)
                or info[2]*60 != last*1000):
            raise ValueError(f'Invalid path for {name}')
        key = 'walkPath' + (str(i) if i else '')
        lines.append(f'constexpr float {key}[]={{' + ','.join(f'{x:.8f}f' for x in distance) + '};\n')
        walks.append(('{{0x%08Xu,0x%08Xu,%u},' % info) + f'{key},std::size({key})}}')
    lines.append('constexpr WalkTake walkTakes[]={' + ',\n'.join(walks) + '};\n')
    lines.append('constexpr Motion groundWalk=walkTakes[0].clip;\n')
    songs = [(species.dictionary, 0x17D82A47, species.duration_ms)]
    for take in BLACKBIRD_SONGS[1:]:
        frames = 1 + blackbird_song.intervals(take)
        q, _ = checked_pose(model, species.code, blackbird_song.animate, frames, take=take)
        name = species.motion + '_' + take.lower()
        jobs[name] = (species.drawable_source, model, q)
        songs.append(emit_clip(model, stream, name, 'display', q, 0.))
    lines.append('constexpr Motion songClips[]={' +
                 ','.join('{0x%08Xu,0x%08Xu,%u}' % info for info in songs) + '};\n')
    return lines


def field_clips(model, species, stream, header, jobs):
    lines = []
    if species.code == 'nightheron':
        actions = [('heronIdle', nightheron.idle, nightheron.IDLE_SECONDS)]
    else:
        lines = blackbird_variations(model, species, stream, jobs)
        actions = [('wormPull', blackbird.pull, blackbird.PULL_SECONDS)]
    for key, action, seconds in actions:
        frames = 1 + round(seconds * 60)
        q, world = checked_pose(model, species.code, action, frames)
        dictionary = species.motion+'_'+action.__name__
        jobs[dictionary] = (species.drawable_source, model, q)
        info = emit_clip(model, stream, dictionary, action.__name__, q, 0.)
        lines.append('constexpr Motion %s{0x%08Xu,0x%08Xu,%u};\n' % (key, *info))
        if key == 'wormPull':
            mats = world[:, model.g['skins'][0]['joints']] @ inverse_bind(model)
            body = next(a for piece, a, _ in model.parts() if piece == 'body')
            points = model.view(body['POSITION'])
            apex = points[:, 2].argmax()
            head = int(model.view(body['JOINTS_0'])[apex, 0])
            if model.g['nodes'][model.g['skins'][0]['joints'][head]]['name'] != 'SKEL_Head':
                raise ValueError('Blackbird bill is not attached to the head')
            tip = (mats[:, head] @ np.r_[points[apex], 1.])[:, :3]
            grab, free, swallow = [round(t*60) for t in
                                   (blackbird.PULL_GRAB, blackbird.PULL_FREE, blackbird.PULL_SWALLOW)]
            if abs(tip[grab,1]+.0538)>.002 or not (0<grab<free<swallow<frames):
                raise ValueError('Blackbird bill misses the earthworm')
            lines.append(f'constexpr unsigned gripFrame={grab}, freeFrame={free}, swallowFrame={swallow};\n')
            # #430 is on the inside of the upper mandible, 2.79 mm behind
            # the tip. The prop hangs from its top, not its centre.
            contact = 430
            if (model.view(body['JOINTS_0'])[contact, 0] != head or
                    not .0026 < np.linalg.norm(points[contact] - points[apex]) < .003):
                raise ValueError('Recalibrate the robin bill contact')
            bones = {node['name']: i for i, node in enumerate(model.g['nodes'])}
            # emit_clip rotates the root 180 degrees before axis conversion.
            def local(v):
                return v[:, [0, 2, 1]] * [-1, 1, 1]
            grip = local((mats[:, head] @ np.r_[points[contact], 1.])[:, :3])
            lower_joint = int(model.view(body['JOINTS_0'])[404, 0])
            if model.g['skins'][0]['joints'][lower_joint] != bones['FACIAL_C_Jaw']:
                raise ValueError('Lower bill contact is not bound to the jaw')
            lower = local((mats[:, lower_joint] @ np.r_[points[404], 1.])[:, :3])
            center, jaw, nape = (local(world[:, bones[name], :3, 3])
                                 for name in ('SKEL_Head', 'FACIAL_C_Jaw', 'MH_Nape_End'))
            a, b = jaw - center, nape - center
            basis = np.stack([a, b, np.cross(a, b)], axis=2)
            x, y, z = np.linalg.solve(basis[grab], grip[grab] - center[grab])
            if np.max(np.linalg.norm(center + basis @ [x, y, z] - grip, axis=1)) > .00001:
                raise ValueError('Bill contact moves relative to the head')
            lines.append(f'constexpr float wormBasis[]={{' + f'{x:.9f}f,{y:.9f}f,{z:.9f}f' + '};\n')
            lines.append('constexpr float pullGrip[][12]={\n')
            for row in np.concatenate([grip, jaw, center, lower - grip], axis=1):
                lines.append('{' + ','.join(f'{v:.8f}f' for v in row) + '},\n')
            lines.append('};\n')
    header.write_text(''.join(lines), encoding='ascii')


def nightjar_clips(model, species, stream, header, jobs):
    lines = []
    for key, suffix, action, frames in [('daySleep', '_sleep', nightjar.sleep, 241),
                                        ('nightCall', '_call', nightjar.calling, 307)]:
        q, _ = checked_pose(model, species.code, action, frames, sleeping=action is nightjar.sleep)
        jobs[species.motion + suffix] = (species.drawable_source, model, q)
        info = emit_clip(model, stream, species.motion + suffix, action.__name__, q, 0.)
        lines.append('constexpr Motion %s{0x%08Xu,0x%08Xu,%u};\n' % (key, *info))
    header.write_text(''.join(lines), encoding='ascii')


def motion(model, design, species, stream, jobs):
    code = species.code
    q, world = checked_pose(model, code, design.animate, 1 + species.duration_ms * 60 // 1000)
    if code == 'nightheron':
        heron_rig.check_strike(model, world)
    jobs[species.motion] = (species.drawable_source, model, q)
    encoded = emit_clip(model, stream, species.motion, 'display', q, 0.)
    if encoded != (species.dictionary, 0x17D82A47, species.duration_ms):
        raise ValueError(f'Clip does not match runtime registry for {code}')
    if code == 'blackbird':
        # The field-guide illustration sits on a branch.
        world = global_pose(model, clip(model, 'perch', np.zeros(1), [89, 176]))
    return world[0, model.g['skins'][0]['joints']] @ inverse_bind(model)


def previews(native, code, bird, out, png, mats, span, center_z, donor=DONOR):
    for body, name in [('body', bird), ('body_female', bird.replace('_m_00', '_f_00'))]:
        model = deepcopy(native)
        model.set_materials({'body': png[body], 'feather': png['feather']})
        for key in ('nodes', 'meshes', 'images'):
            for entry in model.g[key]:
                entry['name'] = entry['name'].replace(donor, bird).replace(BIRD, bird)
        for mesh in model.g['meshes']:
            if '_feather_' in mesh['name']:
                for prim in mesh['primitives']:
                    model.g['materials'][prim['material']].update(alphaMode='MASK', alphaCutoff=.42)
        model.save(out / (name + '.glb'))
        if body == 'body':
            if code == 'nightheron':
                # The renderer uses a fixed-height perch. Match the game offset.
                mats = mats.copy()
                mats[:, 1, 3] += heron_rig.DROP
            y = -.025 if code == 'nightjar' else -.007
            render(model, True, 800, 533, direction=(-1., .095, .31),
                   center=np.array([0., y, center_z]), span=span, mats=mats).save(out / (code + '.png'))


def bake(joined, design, code, raw, out, profile):
    original = Model(joined)
    fit = heron_rig.fit if code == 'nightheron' else design.fit
    native = fit(original, design) if profile == joined else fit(original, design, Model(profile))
    if (native.g['skins'] != original.g['skins'] or
            not np.array_equal(pose(original)[1], pose(native)[1]) or
            np.array_equal(pose(original)[0], pose(native)[0])):
        raise ValueError(f'Invalid independent skeleton for {code}')
    # The native fragment only stores the first 124 joints. The face
    # joints belong to the unchanged drawable skeleton.
    if not np.allclose(pose(native)[0][124:126], pose(original)[0][124:126], atol=1.e-8):
        raise ValueError(f'{code} facial pivot differs from the drawable')
    name = f'crb_{code}_rig_00'
    (out / (name+'.zft')).write_bytes(fragment(raw, original, native, name))
    return original, native


def drawable(part, original, fitted):
    """Resample the same deformation onto all LODs without touching UVs."""
    name, attrs, _ = next(part.parts())
    src = next(a for key, a, _ in original.parts() if key == name)
    if np.array_equal(original.view(src['POSITION']), part.view(attrs['POSITION'])):
        for key in ('POSITION', 'NORMAL'):
            part.view(attrs[key])[:] = fitted.view(src[key])
        bounds(part, attrs)
    else:
        transfer(deepcopy(part), part, attrs, fitted, original, src)


def geometry(source, bird, stream, root, exe, game, names, original, native, donor=DONOR):
    staged, compiled = root / 'edited', root / 'packed'
    files = [name.replace(DONOR, donor) for name in NAMES]
    for name in files:
        rel = GEOMETRY / (name + '.glb')
        model = Model(source / rel)
        drawable(model, original, native)
        # Match the native hashed joint labels required by the GLB importer.
        for node in model.g['nodes']:
            if node.get('name') in ALIASES:
                node['name'] = ALIASES[node['name']]
        for _, attrs, _ in model.parts():
            if not all(np.isfinite(model.view(attrs[key])).all() for key in ('POSITION', 'NORMAL')):
                raise ValueError(f'Invalid {bird} vertices in {name}')
        model.save(staged / rel)
    subprocess.run([exe, 'mod', 'pack', '--loose', '--names', names,
                    game, staged, '-o', compiled], check=True)
    for name in files:
        path = compiled / 'stream' / name
        if path.read_bytes()[:4] != b'RSC8':
            raise ValueError(f'Unexpected resource format in {path}')
        layout = verify_drawable(path, Model(staged / GEOMETRY / (name + '.glb')))
        part = Model(source / GEOMETRY / (name + '.glb'))
        piece, _, _ = next(part.parts())
        high = Model(source / GEOMETRY / f'{donor}_{piece}_00+hi.zdd.glb')
        write_skin(path, layout, part, high, original, native)
        if '+' not in name:
            fit_nested(path, original, native, piece, nested_skin)
        path.replace(stream / name.replace(donor, bird))
    face = stream / f'{bird}_teeth_00.zdd'
    face.write_bytes(face_details((stream / f'{bird}_teeth_00+hi.zdd').read_bytes(), face.read_bytes()))
    finish_low(stream, bird, PIECES)


def build(game, exe, names, out):
    if out.is_relative_to(game):
        raise ValueError('Build outside the game installation')
    out.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix='birds-', dir=out) as temp:
        root = Path(temp)
        source, joined, result = root / 'original', root / 'joined', root / 'result'
        stream = result / 'packed' / 'stream'
        stream.mkdir(parents=True)
        skeletons = game / MODELS / 'metaped_fragments.rpf'
        combined, raw = {}, {}
        for donor in sorted({b.drawable_source for b in EXTRA}):
            for name in NAMES:
                subprocess.run([exe, 'convert', game / GEOMETRY / name.replace(DONOR, donor),
                                '--names', names, '-o', source], check=True)
            raw[donor] = subprocess.check_output([exe, 'cat', '--loose', skeletons / (donor+'.zft')])
        for bird in sorted({b.profile_source for b in EXTRA} | set(raw)):
            path = joined / bird
            subprocess.run([exe, 'convert', game / GEOMETRY, '--join', f'{bird}_*+hi.zdd',
                            '--skeleton', skeletons / (bird+'.zft'), '--names', names, '-o', path], check=True)
            combined[bird], = path.rglob('*.glb')
        jobs = {}
        for species in EXTRA:
            code, bird, donor = species.code, species.stem, species.drawable_source
            print(f'{bird} geometry from {species.profile_source}, native stream from {donor}', flush=True)
            design, span, center_z = DESIGNS[code]
            png = paint(source, design, bird, result, donor)
            original, native = bake(combined[donor], design, code, raw[donor], result, combined[species.profile_source])
            mats = motion(native, design, species, stream, jobs)
            if code == 'nightjar':
                nightjar_clips(native, species, stream, result / 'nightjar.inc', jobs)
            else:
                field_clips(native, species, stream, result / (code+'.inc'), jobs)
            previews(native, code, bird, result, png, mats, span, center_z, donor)
            geometry(source, bird, stream, root / code, exe, game, names, original, native, donor)
        verify_clips(game, exe, names, stream, jobs)
        (result / 'motion-files.txt').write_text(
            ''.join(f'{key}.zcd\n' for key in sorted(jobs)), encoding='ascii')
        # Do not publish any intermediate filenames or incomplete compiler output.
        for file in sorted(result.rglob('*')):
            if file.is_file():
                target = out / file.relative_to(result)
                target.parent.mkdir(exist_ok=True, parents=True)
                file.replace(target)
    print('PASS 27 drawables, 3 independent rigs, 9 albedos, 3 displays, heron idle, ground walk, worm pull, day sleep, night call, 6 model previews, 3 guide previews')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ('game', 'vicerpf', 'names', 'out'):
        parser.add_argument('--' + option, type=Path, required=True)
    args = parser.parse_args()
    build(args.game.resolve(strict=True), args.vicerpf.resolve(strict=True),
          args.names.resolve(strict=True), args.out.resolve())
