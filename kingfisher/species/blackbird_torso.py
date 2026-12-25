"""Fit the robin's torso and folded plumage before refining the high LOD."""
import numpy as np
from scipy.sparse import coo_matrix

from dive import clip
from rig import global_pose, inverse_bind, pose, skin
from sculpt import smooth


def _unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1.e-12)


def _skin_weights(model, body, index, neighbours, gain):
    """Diffuse shoulder and breast influences across welded UV seams."""
    ids = np.hstack([model.view(body['JOINTS_' + k]) for k in '01'])
    raw = np.hstack([model.view(body['WEIGHTS_' + k]) for k in '01'])
    weights = np.zeros((len(gain), len(model.g['skins'][0]['joints'])))
    np.add.at(weights, (index[:, None], ids), raw)
    weights /= weights.sum(axis=1, keepdims=True)
    spine = weights[:, 35:40].sum(1) + weights[:, 64:70].sum(1)
    amount = gain * smooth(0., .6, spine)
    for _ in range(4):
        weights += .53 * amount[:, None] * (neighbours @ weights - weights)

    # Keep eight native slots. Place quantisation residue on the dominant
    # bone and clear unused indices to the donor's zero padding value.
    selected = np.argsort(-weights, axis=1, kind='stable')[:, :8]
    values = np.take_along_axis(weights, selected, axis=1)
    packed = np.rint(values / values.sum(axis=1, keepdims=True) * 255).astype(int)
    packed[:, 0] += 255 - packed.sum(axis=1)
    selected[packed == 0] = 0
    use = amount[index] > 0.
    if not np.isin(selected[index[use]], ids).all():
        raise ValueError('Unknown blackbird body influence')
    for k, lane in [('0', slice(4)), ('1', slice(4, 8))]:
        model.view(body['JOINTS_' + k])[use] = selected[index[use], lane]
        model.view(body['WEIGHTS_' + k])[use] = packed[index[use], lane]


def _torso(model, body, triangles):
    pos = model.view(body['POSITION'])
    xyz, index = np.unique(np.round(pos.astype(float) * 1000., 3), axis=0, return_inverse=True)
    index = index.ravel()
    tri = index[triangles]
    edges = (tri.ravel(), np.roll(tri, -1, axis=1).ravel())
    adjacent = coo_matrix((np.ones(tri.size), edges), shape=(len(xyz), len(xyz))).tocsr()
    adjacent = adjacent + adjacent.T
    adjacent.data[:] = 1.
    degree = np.asarray(adjacent.sum(axis=1))
    adjacent = adjacent.multiply(1. / np.maximum(degree, 1.)).tocsr()

    # Millimetres in the bind frame. Blend the shoulder into the mantle
    # and carry the curve of the breast under the folded flight feathers.
    x, y, z = xyz.T
    # Protect the face, bill and jaw even if the upper profile is edited.
    cranial = np.zeros(len(xyz))
    for k in '01':
        joint = model.view(body['JOINTS_' + k])
        weight = model.view(body['WEIGHTS_' + k])
        skull = (np.isin(joint, (71, 124, 125)) * weight).sum(1)
        np.maximum.at(cranial, index, skull)
    side = smooth(28., 10., abs(x)) * smooth(89., 6., cranial)
    back = side * smooth(-21., 0., y) * smooth(47., 28., y)
    belly = side * smooth(8., -20., y) * smooth(-52., -40., y)
    gain = side * smooth(-54., -38., z) * smooth(48., 31., y) * smooth(-46., -29., y)
    offset = np.zeros_like(xyz)
    offset[:, 1] += belly * (-.4 + 2. * np.exp(-((z + 11.) / 7.)**2) - 1.3 * smooth(3., 24., z))
    offset[:, 1] += back * (3.9 * smooth(-2., -33., z) - smooth(-22., -2., z) * smooth(18., 0., z))
    offset[:, 2] += side * 5.4 * smooth(13., 42., z) * smooth(-27., -3., y) * smooth(35., 12., y)
    # Let the contour feathers cover the leading edge of the tucked wing.
    mantle = smooth(-52., -25., z) * smooth(15., -6., z) * smooth(-9., 15., y)
    offset[:, 1] += 2.7 * mantle * side
    chest = side * smooth(-44., -27., y)
    offset[:, 0] += .07 * x * chest * smooth(-36., -4., z) * smooth(38., 20., z)
    offset[:, 1] -= 1.5 * chest * smooth(-13., 5., z) * smooth(28., 10., z) * smooth(10., -24., y)
    fitted = xyz + offset
    for _ in range(4):
        fitted += .37 * gain[:, None] * (adjacent @ fitted - fitted)
    pos += (fitted - xyz)[index] * .001
    _skin_weights(model, body, index, adjacent, gain * smooth(-40., -24., y))

    # Area-weighted normals across the welded contour. Fade back to the
    # authored split normals before the face, flight feathers and shanks.
    a, b, c = fitted[tri].transpose(1, 0, 2)
    area = np.cross(b - a, c - a)
    normal = np.zeros_like(fitted)
    for col in tri.T:
        np.add.at(normal, col, area)
    n = model.view(body['NORMAL'])
    target = _unit(normal[index])
    blend = .84 * gain[index, None] * (np.sum(n * target, axis=1) > 0.)[:, None]
    n[:] = _unit(n + blend * (target - n))


def _tuck(x, y, width):
    """Taper the outermost points smoothly under the folded wing outline."""
    limit = width - 1.45 * smooth(-5., 10., y)
    excess = np.maximum(abs(x) - (limit - 3.8), 0.)
    return np.sign(x) * (3.8 * np.tanh(excess / 3.8) - excess)


def _shoulders(model, mats):
    """Tuck the metacarpal pad under the leading edge of each folded wing."""
    body = next(attrs for name, attrs, _ in model.parts() if name == 'body')
    joint = np.hstack([model.view(body['JOINTS_' + k]) for k in '01'])
    weight = np.hstack([model.view(body['WEIGHTS_' + k]) for k in '01']).astype(float)
    weight /= weight.sum(axis=1, keepdims=True)
    arm = np.isin(joint, np.r_[40:64, 74:98])
    posed = skin(model, body, mats)[0] * 1000.
    x, y, z = posed.T
    pad = (weight * arm).sum(axis=1)
    factor = pad * smooth(3., 22., z)
    shift = np.column_stack((-.177 * x, -.12 * (y - 1.), -.15 * z)) * factor[:, None]
    new_x = x + shift[:, 0]
    shift[:, 0] += _tuck(new_x, y, 25.05) * smooth(-20., -7., y) * smooth(23., 14., y)
    shift[:, 0] += .049 * x * (1. - pad) * smooth(-26., -12., y) * smooth(7., -4., y)
    active = np.any(shift != 0., axis=1)
    linear = np.einsum('ij,ijab->iab', weight[active], mats[joint[active], :3, :3])
    model.view(body['POSITION'])[active] += np.linalg.solve(linear, shift[active, :, None])[..., 0] * .001


def _plumage(model, feather, triangles):
    # Judge the silhouette in the actual folded pose. Ground profiles
    # of T. mandarinus (references 47 and 61) place the folded wing tip
    # at about 79% of horizontal bill-to-tail span.
    posed = clip(model, 'perch', np.zeros(1), [89, 176])
    joints = model.g['skins'][0]['joints']
    mats = global_pose(model, posed)[0, joints] @ inverse_bind(model)
    _shoulders(model, mats)
    ids = model.view(feather['JOINTS_0'])
    weights = model.view(feather['WEIGHTS_0']).astype(float)
    weights /= weights.sum(axis=1, keepdims=True)
    linear = np.einsum('ij,ijab->iab', weights, mats[ids, :3, :3])
    xyz = skin(model, feather, mats)[0] * 1000.
    x, y, z = xyz.T
    wing = ids[:, 0] < 98
    length = smooth(25., -68., z)
    lift = 5. * smooth(-23., 7., y - .43 * z + 2.) - 1.
    shift = np.zeros_like(xyz)
    shift[wing, 2] = -18.12 * length[wing]**1.6
    curve = lift * smooth(40., -8., z) - 6. * length**3 + 3.7 * np.sin(np.pi * length)
    shift[wing, 1] = .96 * curve[wing]

    # The source perch spreads the right primaries about 7 mm farther
    # than the left ones. Settle both over the rump and the tail base.
    rear = smooth(-9., -60., z)
    root = smooth(-6., 29., z)
    fold = -x * (.26 * rear + .22 * root + .046 * smooth(-33., -8., z))
    fold += 6.6 * rear * (ids[:, 0] >= 74)
    tuck = smooth(-44., -21., z) * smooth(18., -5., z)
    fold -= .063 * x * tuck
    shift[wing, 0] = fold[wing]
    shift[wing, 2] -= (4. * root)[wing]
    shift[wing, 1] -= (rear * (5.4 + .21 * (y + 10.)))[wing]
    shift[wing, 1] -= (3.1 * smooth(-24., -55., z) * smooth(-83., -63., z))[wing]
    shift[wing, 1] -= (2.7 * tuck * smooth(-10., 10., y))[wing]

    # Keep the last scapular tips in contact with the folded layers.
    coverts = wing & np.isin(ids[:, 0], (58, 59, 60, 61, 92, 93, 94, 95))
    shift[coverts, 1] -= 2.1 * smooth(-8., -32., z[coverts])

    # Keep the central flight feathers just outside the rounded flanks.
    raised = smooth(-57., -25., z) * smooth(15., 0., z)
    shift[wing, 0] += (x * .14 * raised)[wing]
    shift[wing, 0] += _tuck((x + shift[:, 0])[wing], (y + shift[:, 1])[wing], 25.35)
    # A shallow transverse arch overlaps the outer rectrices. Taper and
    # round the end of the closed fan without shortening the centre pair.
    tail = ~wing
    u = smooth(-41., -76., z)
    edge = np.minimum(1., abs(x) / 17.)
    depth = 10. * (.25 - edge**1.65) * (1. - .76 * smooth(-85., -120., z))
    centre = -22.2 + .267 * (z + 45.)
    shift[tail, 0] = (-(.20 + .26 * smooth(-82., -116., z)) * x * u)[tail]
    shift[tail, 1] = (u * (.86 * (centre - y) + depth - 2.45 * smooth(-102., -119., z)))[tail]
    shift[tail, 1] += 3.15 * smooth(-70., -118., z[tail])
    end = smooth(-96., -112., z)
    shift[tail, 2] = (end * (-118.65 + 8.6 * edge**2 - z) * .77)[tail]
    # Narrow the profile of the closed, overlapping rectrices. Use the
    # corrected tip positions, since the outer pair ends nearer the rump.
    tx, ty, tz = (xyz+shift).T
    arch = -40.55 + .32*(tz+118.) - 2.46*(tx/10.)**2
    shift[tail, 1] += .68*(smooth(-74., -97., tz)*(arch-ty))[tail]
    pos = model.view(feather['POSITION'])
    before = pos.astype(float)
    pos += np.linalg.solve(linear, shift[..., None])[..., 0] * .001

    # Rotate each card's authored normal with the surface. Keep the two
    # sides separate so opposing normals cannot cancel across a seam.
    def facing(points):
        a, b, c = points[triangles].transpose(1, 0, 2)
        area = np.cross(b - a, c - a)
        n = np.zeros_like(points)
        for col in triangles.T:
            np.add.at(n, col, area)
        return _unit(n)
    a, b = facing(before), facing(pos.astype(float))
    cross = np.cross(a, b)
    dot = (a * b).sum(1, keepdims=True)
    if np.any(dot < 0.):
        raise ValueError('Blackbird wing card reversed')
    n = model.view(feather['NORMAL'])
    turn = np.cross(cross, n)
    n[:] = _unit(n + turn + np.cross(cross, turn) / (1. + dot))


def _legs(model):
    """Raise the pelvis while keeping the claws on the same ground plane."""
    lift = .01092
    nodes = model.g['nodes']
    rest = global_pose(model, pose(model)[1][None])[0]
    parents = {j: i for i, node in enumerate(nodes) for j in node.get('children', ())}
    # Lengthen both chains, chiefly the exposed tarsometatarsus.
    for i, share in [(4, 1.), (6, -.16), (7, -.84), (21, -.16), (22, -.84)]:
        delta = rest[parents[i], 1, :3] * (lift * share)
        nodes[i]['translation'] = (nodes[i]['translation'] + delta).tolist()
    changed = global_pose(model, pose(model)[1][None])[0]
    joints = model.g['skins'][0]['joints']
    delta = changed[joints, :3, 3] - rest[joints, :3, 3]
    ib = inverse_bind(model)
    ib[:, :3, 3] -= np.einsum('ijk,ik->ij', ib[:, :3, :3], delta)
    for part, attributes, _ in model.parts():
        pos = model.view(attributes['POSITION'])
        amount = smooth(-.059, -.030, pos[:, 1]) if part == 'body' else 1.
        pos[:, 1] += lift * amount
        if part == 'body':
            # Round the lower flanks on either side of the keel.
            x, y, z = (pos * 1000).T
            lateral = smooth(0., 8.4, abs(x)) * smooth(20., 11., abs(x))
            belly = smooth(-32., -24., y) * smooth(-9., -22., y)
            belly *= smooth(-32., -14., z) * smooth(18., 0., z)
            pos[:, 1] -= .00305 * lateral * belly
        model.g['accessors'][attributes['POSITION']].update(min=pos.min(0).tolist(),
                                                            max=pos.max(0).tolist())


def finish(model):
    """Apply to the joined high model after the common head/bill warp."""
    parts = {name: (a, t) for name, a, t in model.parts()}
    _torso(model, *parts['body'])
    _plumage(model, *parts['feather'])
    _legs(model)
    return model
