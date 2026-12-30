"""Chinese blackbird (Turdus mandarinus), using the American robin rig."""
import numpy as np
from scipy.spatial.transform import Rotation

from blackbird_robin import fit, shape, textures
from blackbird_song import animate
from blackbird_walk import ground_pose


RIG = 'crb_blackbird_rig_00'
PULL_SECONDS = 144 / 60
PULL_GRAB = 57 / 60
PULL_FREE = 65 / 60
PULL_SWALLOW = 118 / 60


def pull(model, q, t):
    """Probe the turf, pull a worm free, reposition and swallow. Normalized time."""
    from dive import rotate
    from scipy.interpolate import PchipInterpolator

    # Anton Porsche, Amselmännchen Futtersuche (Turdus merula), CC BY 4.0.
    # https://commons.wikimedia.org/wiki/File:Amselm%C3%A4nnchen_Futtersuche.webm
    # 25 fps, first frame PTS .04. Map source frames 71–94 (2.88–3.80 s)
    # to frames 36–91. Bill turns down first, disappears into grass on
    # 79–80, lifts sharply on 82–83 and steadies on 86–90. A second
    # head flick follows on 91–94. The bird already carries worms and
    # keeps them. Approach, hidden soil contact and swallow are authored.
    # Cross-check: NaIzletuSi, Ljubljana botanical garden, 2022-06-08
    # https://commons.wikimedia.org/wiki/File:2022-06-08_LJUBLJANA_Botani%C4%8Dni_vrt_PASSERIFORMES_Turdus_merula_KOS.webm
    # F392-394 low, F395 pull back, F398 clear, F400 swing (30000/1001 fps).
    # Frame, spine pitch, neck pitch, bill pitch, tail pitch, head turn, gape.
    keys = np.array([
        [  0,  0,    0,   0,   0,   0,  0],
        [  5,  0,    2,   6,   0,  -4,  0],
        [ 12,  6,   17,  21,   5, -12,  0],
        [ 18,  8,   21,  24,   7, -11,  0],
        [ 29, 31,   65,  26,  24, -18,  0],
        [ 36, 37,   71,  24,  29, -21,  0],
        [ 43, 40,   71,  24,  29, -20,  0],
        [ 46, 42,   76,  44,  29, -13,  2],
        [ 49, 45,   81,  67,  29,  -6,  6],
        [ 52, 49,   86,  70,  30,  -4, 10],
        [ 55, 54.5, 97,  69,  31,  -2,  8],
        [ 57, 57.7, 99,  69,  31,   0,  3],
        [ 58, 57.7, 99,  69,  31,   0,  3],
        [ 60, 53,   94,  62,  30,   1,  3],
        [ 62, 46,   75,  30,  28,   4,  3],
        [ 65, 39,   64,  12,  26,  -7,  4],
        [ 67, 34,   58,  16,  24,   7,  3],
        [ 70, 27,   49,  12,  22,   2,  4],
        [ 72, 24,   46,   8,  20,   0,  3],
        [ 82, 24,   46,   8,  20,   0,  3],
        [ 84, 22,   48,   3,  20,  -6,  6],
        [ 86, 21,   43,   9,  19,   6,  3],
        [ 89, 16,   34,  13,  18,  -3,  5],
        [ 91, 13,   28,   6,  16,   0,  3],
        [ 98, 13,   28,   6,  15,   0,  3],
        [102, 12,   32,  13,  14,  -3,  5],
        [107,  2,   -3, -25,  10,   1, 25],
        [110,  0,   -7, -29,   6,   0, 13],
        [113,  1,   -3, -18,   4,  -1,  7],
        [118,  1,   -4, -13,   2,   0,  0],
        [123,  0,    2,  -2,   0,   0,  0],
        [130,  0,   -1,  -5,   1,   6,  0],
        [141,  0,    0,   0,   0,   0,  0],
        [144,  0,    0,   0,   0,   0,  0],
    ])
    frames = t * PULL_SECONDS * 60
    lean, neck, bill, tail, turn, gape = PchipInterpolator(keys[:, 0], keys[:, 1:])(frames).T
    bones = {node['name']: i for i, node in enumerate(model.g['nodes'])}
    q = ground_pose(model, q, t, PULL_SECONDS)
    # The taller stance needs extra forward bend during soil contact.
    # Pitch above the pelvis so both feet remain fixed. Counter-rotate
    # the folded wings to keep the tips next to the rising tail.
    for name, pitch in [('Spine0', .38*lean), ('Spine1', .50*lean), ('Spine2', .12*lean),
                        ('L_UpperArm', -0.39*lean), ('R_UpperArm', -0.39*lean),
                        ('Tail0', tail), ('Head', bill-neck)]:
        rotate(model, q, bones['SKEL_' + name], pitch)
    for i, share in enumerate((.28, .34, .23, .15)):
        rotate(model, q, bones[f'SKEL_Neck{i}'], share * (neck - lean))
    rotate(model, q, bones['SKEL_Head'], turn, 'y')
    jaw = bones['FACIAL_C_Jaw']
    q[:, jaw] = (Rotation.from_quat(q[:, jaw]) *
                 Rotation.from_euler('x', gape, degrees=True)).as_quat()
    return q
