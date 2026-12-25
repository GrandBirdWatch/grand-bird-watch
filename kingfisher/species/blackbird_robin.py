"""Reshape the American robin donor into a Chinese blackbird (Turdus mandarinus)."""
from copy import deepcopy

import numpy as np
from scipy.ndimage import gaussian_filter

import blackbird_head
import blackbird_torso
from rig import global_pose, inverse_bind, pose
from sculpt import lerp, sculpt, smooth, uv_surface


def shape(xyz):
    """Rest-frame millimetres. The entire head, eyes and jaw move together."""
    # Side view: zinogre, Zhengzhou, 18 March 2022.
    # https://commons.wikimedia.org/wiki/File:Chinese_Blackbird,_Zhengzhou,_Henan,_China_07.jpg
    # Approximate eye-to-tip run 15.6% of span, tip 0.8% below eye, depth
    # from crown to belly 52.8%. Tarsus adjustment follows in the torso pass.
    x, y, z = xyz.T
    head = smooth(7., 40., y) * smooth(-2., 24., z)
    angle = np.deg2rad(29.) * head
    sine, cosine = np.sin(angle), np.cos(angle)
    reach = np.maximum(z - 46., 0.)
    bill = smooth(44., 53., z) * head
    h = y - 48.3
    d = z - 36.8
    dy = (cosine - 1.) * h + sine * d + 2.8 * head
    dz = (cosine - 1.) * d - sine * h + 1.1 * head + .105 * reach * bill
    # Lower the crown above the eye globes. Allow for the perched
    # head pitch to keep the nape and forehead curves continuous.
    cap = y + dy - .17 * (z + dz - 36.8)
    dy -= 2.95 * smooth(54.45, 61.8, cap) * smooth(12., 24., z)
    chest = smooth(-37., -11., y) * smooth(30., 8., y) * smooth(-26., 9., z)
    chest *= smooth(25., 14., abs(x))
    belly = smooth(-37., -10., z) * smooth(23., -6., z) * smooth(16., 3., abs(x))
    belly *= smooth(-12., -32., y) * smooth(-50., -36., y)
    dy -= 3.3 * belly
    tail = smooth(-43., -111., z) * smooth(57., 31., abs(x))
    return np.column_stack((x * (1. - .12 * bill + .05 * chest + .12 * tail),
                            y + dy - 3.1 * chest + 11.8 * tail,
                            z + dz + 3.4 * chest - 7.8 * tail))


def fit(original, design):
    """Preserve the donor's joint order and rest rotations, including jaw 124."""
    model = deepcopy(original)
    sculpt(model, design.shape)
    nodes = model.g['nodes']
    joints = model.g['skins'][0]['joints']
    parents = {j: i for i, node in enumerate(nodes) for j in node.get('children', ())}
    rest = global_pose(model, pose(model)[1][None])[0]
    target = rest[:, :3, 3].copy()
    # Keep pivot positions coincident with the sculpted head and tail.
    for i, node in enumerate(nodes):
        if node['name'].startswith(('SKEL_Neck', 'SKEL_Head', 'FACIAL_', 'MH_Nape',
                                    'MH_Neck', 'OH_LookDir', 'SKEL_Tail',
                                    'SKEL_L_Tail', 'SKEL_R_Tail')):
            target[i] = design.shape(target[i:i+1] * 1000.)[0] * .001
    delta = target - rest[:, :3, 3]
    # Jaw and FacialRoot belong to the native drawable, outside the 124
    # fragment joints. Preserve both offsets relative to the head.
    if [nodes[i]['name'] for i in (71, 124, 125)] != ['SKEL_Head', 'FACIAL_C_Jaw', 'FACIAL_C_FacialRoot']:
        raise ValueError('Unexpected robin facial skeleton')
    delta[124:126] = delta[71]
    for i, parent in parents.items():
        shift = delta[i] - delta[parent]
        if np.any(shift):
            local = rest[parent, :3, :3].T @ shift
            nodes[i]['translation'] = (nodes[i]['translation'] + local).tolist()
    ib = inverse_bind(model)
    ib[:, :3, 3] -= np.einsum('ijk,ik->ij', ib[:, :3, :3], delta[joints])
    blackbird_head.finish(model)
    return blackbird_torso.finish(model)


def _paint(source, colour):
    out = source.copy()
    out[..., :3] = np.clip(np.rint(colour), 0, 255).astype(np.uint8)
    return out


def textures(body, feather, teeth):
    """Paint robin UV islands. Keep shafts, feather edges and card coverage."""
    source = body.original_texture('body')
    wings = feather.original_texture('feather')
    xyz, _, _ = uv_surface([body, teeth], source.shape[0])
    x, y, z = np.moveaxis(xyz, 2, 0)
    x = abs(x)
    row, col = np.indices(source.shape[:2])
    value = source[..., :3].mean(axis=2)
    fine = value - gaussian_filter(value, 3.)
    fibres = np.clip(1. + .011 * fine, .66, 1.36)[..., None]
    mantle = np.maximum(smooth(-6., 16., y - .57*z), smooth(18., 25., x))
    head = smooth(24., 42., y)
    male = lerp([37, 34, 34], [27, 30, 37], mantle)
    male = lerp(male, [21, 20, 27], head)
    # Cool shoulder highlights fade into the dark breast and throat.
    shoulder = smooth(7., 20., x) * smooth(-21., 8., y) * smooth(41., 24., y)
    male += shoulder[..., None] * [7., 9., 12.]
    female = lerp([110, 79, 57], [70, 53, 44], mantle)
    throat = smooth(18., 34., z) * smooth(40., 30., y) * smooth(-9., 10., y)
    marks = smooth(.18, .9, np.cos(1.67*x + .28*z + .17*y + .025*fine))
    marks *= smooth(-.7, .5, np.cos(1.12*y + .78*x))
    female = lerp(female, lerp([149, 112, 82], [69, 46, 34], marks), throat)
    legs = smooth(-29., -44., y) * smooth(-40., -22., z)
    male = lerp(male, [60, 49, 44], legs) * fibres
    female = lerp(female, [88, 70, 57], legs) * fibres

    # Evaluate the pigment on the reconstructed surfaces themselves, so that
    # the painted orbital ring crosses cleanly from eyelid to cornea.
    face = [deepcopy(body), deepcopy(teeth)]
    for piece in face:
        for _, attrs, _ in piece.parts():
            pos = piece.view(attrs['POSITION'])
            pos[:] = blackbird_head.face(shape(pos.astype(float)*1000.))*.001
    points, iris, jaw = uv_surface(face, source.shape[0])
    male, female = blackbird_head.pigment(points, iris, jaw, fine, male, female)

    barbs = wings[..., :3].mean(axis=2)
    local = barbs - gaussian_filter(barbs, 5.)
    contrast = np.clip(1. + .009 * local, .55, 1.5)
    flight = lerp([32, 30, 32], [58, 51, 46], smooth(50., 200., barbs))
    fan = (col > 451) & (row < 342)
    cool = lerp([38, 39, 45], [60, 62, 66], smooth(50., 200., barbs))
    flight = np.where(fan[..., None], flight, cool)
    shaft = smooth(3., .3, abs(col - 479.))
    edging = smooth(12., 28., abs(col - 479.))
    flight += (fan * (5. * shaft + 7. * edging))[..., None] * [1., 1.2, 1.4]
    return {'body': _paint(source, male), 'body_female': _paint(source, female),
            'feather': _paint(wings, flight * contrast[..., None])}
