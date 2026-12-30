"""Measure the final skinned GLBs in an orthographic side view.

The inlay carries two eye islands and the tongue. Average the positive-X eye.
See docs/MotionReferences.zh-CN.md for the photo landmarks and limitations.
"""
import argparse
from pathlib import Path

import numpy as np

from build_birds import EXTRA, Model, clip, global_pose, inverse_bind, heron_rig
from rig import skin

# Pixel landmarks on 960 px Commons thumbnails. A measurement is the difference
# between two coordinates along the same axis divided by bill-to-tail span.
REFERENCE = {
    'nightheron': (835-137, {'bill_eye': 298-137, 'crown_eye': 213-161,
                             'crown_perch': 679-161, 'tail_perch': 679-453,
                             'bill_drop': 302-213}),
    'blackbird': (712-110, {'bill_eye': 712-618, 'crown_eye': 145-122,
                            'crown_tail': 438-122}),
    # The calling profile in yeying.mp4, 4 s, 1280 px wide.
    'nightjar': (730-42, {'bill_eye': 730-636, 'bill_wing': 730-110, 'crown_perch': 270}),
}


def measure(source, bird):
    m = Model(source / (bird.stem + '.glb'))
    pose = clip(m, 'perch', np.zeros(1), [89, 176])
    mat = global_pose(m, pose)[0, m.g['skins'][0]['joints']] @ inverse_bind(m)
    parts = {name: (skin(m, a, mat)[0], a) for name, a, _ in m.parts()}
    body, feathers, eye = (parts[k][0] for k in ('body', 'feather', 'teeth'))
    # The wider nightjar tongue can extend beyond 6 mm. The final inlay
    # has 17 vertices per eye, with the tongue between the two islands.
    if len(eye) != (78 if bird.code == 'blackbird' else 68):
        raise ValueError('Unknown eye and tongue topology')
    eye = eye[np.argsort(eye[:, 0])[-17:]].mean(axis=0)
    crown = body[:, 1].max()
    bill = body[:, 2].max()
    tail = feathers[feathers[:, 2].argmin()]
    span = bill - tail[2]
    flight = ~np.isin(m.view(parts['feather'][1]['JOINTS_0']), np.arange(98, 105)).any(axis=1)
    wing = feathers[flight, 2].min()
    contact = -.0538 - (heron_rig.DROP if bird.code == 'nightheron' else 0.)
    metrics = dict(bill_eye=bill-eye[2], crown_eye=crown-eye[1], crown_tail=crown-tail[1],
                   bill_drop=eye[1]-body[body[:, 2].argmax(), 1],
                   bill_wing=bill-wing, crown_perch=crown-contact, tail_perch=tail[1]-contact)
    pixels, points = REFERENCE[bird.code]
    print(f'{bird.code}  profile span {span*bird.scale*100:.1f} cm at nominal scale')
    checks = [(k, v/pixels, metrics[k]/span) for k, v in points.items()]
    if bird.code == 'blackbird':
        # Hong Kong, Charles Lam, 5469741496, rendered 960 pixels wide.
        checks.append(('folded_wing', (774-161)/(940-161), (bill-wing)/span))
    if bird.code == 'nightjar':
        # Daylight roosts, both 1024 px wide. The parapet hides the lower
        # body in 141373535. Use the unobscured belly in 98355127 instead.
        checks.append(('roost_eye', (878-775)/(878-167), (bill-eye[2])/span))
        checks.append(('roost_depth', (535-206)/(980-208), (crown-body[:, 1].min())/span))
    for name, reference, projection in checks:
        print(f'  {name:14} photo {reference:.3f}  model {projection:.3f}  delta {projection-reference:+.3f}')
        if not np.isfinite(projection) or abs(projection-reference) > .015:
            raise ValueError(f'{bird.code} {name} differs from the reference by over 1.5% of the profile span')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source', type=Path, default=Path(__file__).resolve().parents[2] / 'build/kingfisher/flock')
    args = p.parse_args()
    for species in EXTRA:
        measure(args.source, species)
