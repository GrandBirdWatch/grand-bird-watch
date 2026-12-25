"""Read the packaged bird dictionaries through vicerpf, independently of the writer.

The converter resolves channels against the game's native donor hierarchy.
Retarget those named local rotations to the fitted bird (same parents and bind
rotations, different bone lengths) before comparing all frames in world space.
"""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import numpy as np
from scipy.spatial.transform import Rotation

from rig import global_pose, inverse_bind, pose, skin
from sculpt import Model


def read_motion(fitted, decoded, frames):
    anim, = decoded.g['animations']
    joints = {node['name']: i for i, node in enumerate(fitted.g['nodes'][:126])}
    q = np.repeat(pose(fitted)[1][None], frames, axis=0)
    loaded = set()
    for channel in anim['channels']:
        target = channel['target']
        if target['path'] != 'rotation':
            continue
        name = decoded.g['nodes'][target['node']]['name']
        index = joints[name]
        if index in loaded:
            raise ValueError(f'Duplicate motion channel {name}')
        loaded.add(index)
        sampler = anim['samplers'][channel['sampler']]
        times = decoded.view(sampler['input']).ravel()
        values = decoded.view(sampler['output'])
        if (len(times) != frames or not np.allclose(times, np.arange(frames)/60., atol=1.e-5)
                or values.shape != (frames, 4) or not np.isfinite(values).all()):
            raise ValueError(f'Unexpected motion samples on {name}')
        q[:, index] = values
    return q, loaded


def verify_feet(label, fitted, q):
    """Check the skinned claws, including both endpoints of a held clip."""
    body, = [a for name, a, _ in fitted.parts() if name == 'body']
    joints = np.array(fitted.g['skins'][0]['joints'])
    owners = joints[fitted.view(body['JOINTS_0'])[:, 0]]
    names = [fitted.g['nodes'][i]['name'] for i in owners]
    feet = [np.array([name.startswith((f'SKEL_{side}_Foot', f'SKEL_{side}_Toe_'))
                      for name in names]) for side in ('L', 'R')]
    mats = global_pose(fitted, q)[:, joints] @ inverse_bind(fitted)
    clearance = []
    for mat in mats:
        v, _ = skin(fitted, body, mat)
        clearance.append([v[mask, 1].min() + .0538 for mask in feet])
    mm = np.array(clearance) * 1000.
    # At least one foot supports the body. Both must be planted while
    # stationary, and neither may pass through the ground during a step.
    error = np.abs(mm.min(axis=1))
    if label.endswith('_walk'):
        if np.any(mm.max(axis=0) < 3.):
            raise ValueError(f'{label}: each foot must lift during a stride')
        error[[0, -1]] = np.abs(mm[[0, -1]]).max(axis=1)
    else:
        error = np.abs(mm).max(axis=1)
    if error.max() > .15:
        raise ValueError(f'{label}: ground contact at frame {error.argmax()} off by {error.max():.4f} mm')
    print(f'PASS claw contact {label}: max support error {error.max():.4f} mm at model scale')


def verify_pose(label, fitted, decoded, reference):
    q, loaded = read_motion(fitted, decoded, len(reference))
    rest = pose(fitted)[1]
    # vicerpf omits entity-root motion. The recording's root is checked
    # separately in assets.encode_pose and placed by the runtime.
    expected = {i for i, node in enumerate(fitted.g['nodes'][:126])
                if i and (node['name'] in ('MH_Neck', 'FACIAL_C_Jaw')
                          or (node['name'].startswith(('SKEL_', 'FACIAL_'))
                              and (not np.allclose(reference[:, i], rest[i], atol=1.e-5)
                                   or ('gbw_blackbird' in label and '_Toe_' in node['name']))))}
    if loaded != expected:
        missing = [fitted.g['nodes'][i]['name'] for i in sorted(expected-loaded)]
        raise ValueError(f'{label}: missing rotations {missing}, unexpected indices {loaded-expected}')
    ids = sorted(expected)
    a = Rotation.from_quat(reference[:, ids].reshape(-1, 4))
    b = Rotation.from_quat(q[:, ids].reshape(-1, 4))
    error = np.rad2deg((a.inv()*b).magnitude()).reshape(len(q), -1)
    frame, joint = np.unravel_index(error.argmax(), error.shape)
    if error.max() > .3:
        name = fitted.g['nodes'][ids[joint]]['name']
        raise ValueError(f'{label}: {name} at frame {frame} off by {error.max():.3f} degrees')
    # Compare the locations of the actual joints as well. Exclude attachment
    # helpers not driven by the game clip, including the gaze reference axes.
    ref = np.broadcast_to(rest, q.shape).copy()
    ref[:, ids] = reference[:, ids]
    a = global_pose(fitted, ref)[:, ids, :3, 3]
    b = global_pose(fitted, q)[:, ids, :3, 3]
    distance = np.linalg.norm(a-b, axis=2).max()*1000.
    if distance > .35:
        raise ValueError(f'{label}: joint drift {distance:.4f} mm')
    print(f'PASS native motion {label}: {len(ids)} rotations x {len(q)} frames, '
          f'{error.max():.4f} deg, {distance:.4f} mm at model scale')
    if 'gbw_blackbird' in label:
        verify_feet(label, fitted, q)
    return q


def verify_clips(game, exe, names, stream, jobs, *, geometry=None):
    """Pack copies in a disposable archive. vicerpf --clip needs RPF entries."""
    from assets import zcd_inspect
    from check_lod_motion import read_lods, verify_lods
    from flock import EXTRA
    geometry = geometry or stream
    lods = {}
    template = None
    with TemporaryDirectory(prefix='clip-readback-', dir=stream.parent) as temp:
        root = Path(temp)
        files = root / 'clips'
        files.mkdir()
        for dictionary in jobs:
            path = stream / (dictionary+'.zcd')
            raw = path.read_bytes()
            if raw[:4] != b'RSC8':
                raise ValueError(f'Not a loose clip: {path}')
            anim = zcd_inspect.inspect_bytes(raw)['clips'][0]['anims'][0]
            layout = [(t['bone'], t['kind']) for t in anim['tracks']]
            if len(layout) != 89 or len(set(layout)) != 89 or (template and layout != template):
                raise ValueError(f'{dictionary}: inconsistent bird pose mapping')
            template = layout
            (files / path.name).write_bytes(raw[16:])
        archive = root / 'motion.rpf'
        subprocess.run([exe, 'repack', game/'appdata0.rpf', files, '--only', '--names', names,
                        '-o', archive], check=True, stdout=subprocess.DEVNULL)
        models = game / 'packs.rpf/packs/base/models'
        for dictionary, (donor, fitted, reference) in jobs.items():
            output = root / dictionary
            subprocess.run([exe, 'convert', models/'metapeds_c.rpf',
                            '--join', donor+'_*+hi.zdd',
                            '--skeleton', models/'metaped_fragments.rpf'/(donor+'.zft'),
                            '--clip', archive/(dictionary+'.zcd'), '--names', names,
                            '-o', output], check=True, stdout=subprocess.DEVNULL)
            result, = output.rglob('*.glb')
            q = verify_pose(dictionary, fitted, Model(result), reference)
            bird = next(s for s in EXTRA if dictionary.startswith(s.motion))
            if bird.stem not in lods:
                lods[bird.stem] = read_lods(fitted, geometry, bird.stem)
            verify_lods(dictionary, fitted, q, lods[bird.stem])
