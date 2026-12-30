"""Grey Nightjar (Caprimulgus jotaka), in the small bird's bind coordinates."""

from copy import deepcopy

import numpy as np
from scipy.ndimage import gaussian_filter
from scipy.interpolate import PchipInterpolator
from scipy.spatial.transform import Rotation

from dive import clip
from half_neck import blend
from native_bird import bounds
from rig import global_pose, inverse_bind, pose, skin
from sculpt import lerp, sculpt, smooth, uv_surface


def shape(xyz):
    """Millimetres, +Y up, +Z forward. Keep foot contacts and feather roots."""
    x, y, z = xyz.T
    head = smooth(20., 40., y) * smooth(5., 23., z)
    # Enlarge the eye socket and the separate eyeball with the same field.
    orbit = ((y - 49.5) / 6.7)**2 + ((z - 37.9) / 6.5)**2
    eye = np.exp(-orbit) * smooth(3., 8., abs(x))
    bill = smooth(41., 48., z) * smooth(29., 37., y)
    lip = np.maximum(z - 44., 0) * bill
    # Primaries extend behind the folded wing, well beyond the secondaries.
    wing = np.maximum(abs(x) - 64., 0) * .37
    tail = np.maximum(-z - 62., 0) * .21
    # The long primaries are fitted when the wing is folded, below.
    socket = smooth(12., 34., z) * smooth(46., 40., z) * smooth(28., 43., y)
    return np.stack((
        x * (1 + .33 * head + .23 * bill + .04 * eye) + np.sign(x) * wing,
        y - (y - 44.) * .22 * head + (y - 49.5) * .96 * eye
        - (y - 43.) * .33 * bill - .06 * lip - .16 * wing - .24 * tail,
        z + (z - 37.9) * 1.13 * eye - .47 * lip - tail - .09 * wing - 8.1 * socket + 3.15 * bill,
    ), axis=1)


def _roost(v):
    """Fold the back down toward the branch while keeping the gaze level."""
    _, y, z = v.T
    hip = np.array([0., -.009, -.006])
    skull = np.array([0., .048, .029])
    look = smooth(.004, .032, y) * smooth(-.002, .016, z)
    counter = Rotation.from_euler('x', -47. * look, degrees=True)
    head = counter.apply(v - skull) + skull
    pitch = Rotation.from_euler('x', 23., degrees=True)
    low = pitch.apply(head - hip) + hip - [0., .018, 0.]
    # The taper applies to the shank only. A tail feather may reach the
    # same height as the toes but still needs to follow the trunk.
    trunk = np.maximum(smooth(-.051, -.012, y), smooth(-.020, -.046, z))
    trunk = np.maximum(trunk, smooth(-.003, .019, z) * smooth(-.054, -.035, y))
    # Keep the nape close to the scapulars. Lift the long tail and the
    # folded primaries together to avoid a separate strand below the wing.
    low[:, 1] += .18 * np.maximum(-low[:, 2] - .015, 0.) - .010 * smooth(-.01, .041, y)
    low[:, 1] += .005 * smooth(-.022, .016, y) * smooth(-.032, .008, z) * smooth(.037, .008, z)
    # Round the nape into a continuous line above the shoulder, and tuck
    # the short tarsi under the belly instead of stretching the toe chain.
    nape = np.exp(-((low[:, 2] - .026) / .011)**2)
    low[:, 1] += .009 * nape * smooth(.016, .031, y)
    low[:, 1] -= .003 * smooth(.023, .04, low[:, 2])
    crown = np.exp(-((low[:, 2] - .053) / .012)**2)
    low[:, 1] += .0043 * smooth(.001, .008, low[:, 1]) * crown
    low[:, 1] -= (.005 * smooth(-.054, -.032, y) * smooth(-.004, -.021, y)
                  * smooth(-.036, -.014, z) * smooth(.008, -.01, z))
    return v + (low - v) * trunk[:, None]


def _profile(v):
    """Shape the bill, eye and crown after iNaturalist 98355127 and 141373535."""
    low = _roost(v)
    x, y, z = low.T.copy()
    head = smooth(.018, .048, z) * smooth(-.036, -.006, y)
    chest = smooth(-.067, -.010, z) * smooth(.077, .046, z)
    underside = smooth(-.010, -.043, y)
    # Extend the breast down to the substrate, with a continuous rounded
    # transition to a flatter belly. The claws fold inside this volume.
    low[:, 0] += x * (.08 * chest - .095 * head)
    y += .004 * chest * (1. - underside) + .0147 * head
    y += .006 * head * smooth(.054, .076, z)
    # Level the large eye islands and their rims together on the tapered skull.
    orbit = np.exp(-((z - .050) / .008)**2 - ((y - .017) / .007)**2)
    y += .47 * (z - .050) * orbit * smooth(.004, .009, abs(x))
    # The lids, orbit and separate cornea follow the same almond-shaped aperture.
    orbit = np.exp(-((z - .050) / .009)**4 - ((y - .018) / .008)**4)
    orbit *= smooth(.003, .008, abs(x))
    y -= (.00185 + .29 * (y - .018)) * orbit
    low[:, 2] += orbit * (-.0021 + .10 * (z - .050))
    y -= .0011 * smooth(.020, .030, y)
    y += .004 * smooth(-.054, -.006, z) * smooth(.040, .018, z) * smooth(-.021, .0, y)
    y -= .0177 * chest * underside
    y -= .009 * smooth(-.054, -.109, z)
    low[:, 1] = -.058 + .0035 * np.logaddexp(0., (y + .058) / .0035)
    # The rictus reaches under the eye but only the terminal third of the
    # eye-to-tip span is bare keratin. Give the base width, not extra reach.
    low[:, 2] += .002 * head * smooth(.059, .076, z)
    bill = smooth(.066, .078, z) * smooth(.012, .017, y)
    low[:, 1] += bill * (.0007 - .08 * (y - .0193))
    low[:, 1] -= .0034 * smooth(.049, .077, z) * smooth(.004, .019, y)
    low[:, 1] -= .0015 * smooth(.068, .077, z) * smooth(.012, .016, y)
    low[:, 0] += .16 * (x - .002) * smooth(.053, .063, z) * smooth(.077, .070, z) * head
    low[:, 2] += .004 * smooth(.018, .055, z) * smooth(-.049, -.016, y) * smooth(.018, .002, y)
    low[:, 2] += smooth(.051, .066, z) * (
        .0028 * np.exp(-((y - .012) / .0036)**2)
        - .0018 * np.exp(-((y - .004) / .0047)**2))
    # Round off the two supraorbital ridges and blend the crown into the nape.
    xx = low[:, 0] - .0024
    along = low[:, 2] - .046
    crown = .0287 - 18.7 * along**2 - 25. * xx**2
    lift = smooth(.013, .026, low[:, 1]) * smooth(.027, .039, low[:, 2])
    low[:, 1] += .0019 * lift * smooth(.012, .004, abs(xx))
    cap = crown - .0015 * np.logaddexp(0., (crown - low[:, 1]) / .0015)
    upper = smooth(.027, .039, low[:, 2]) * smooth(.069, .056, low[:, 2])
    low[:, 1] += .90 * upper * smooth(.024, .014, abs(xx)) * (cap - low[:, 1])
    # Shape a sloping nape from the mantle without flattening the crown.
    nape = smooth(-.006, .036, low[:, 2]) * smooth(.043, .035, low[:, 2])
    low[:, 2] -= .013 * nape * smooth(-.014, .009, low[:, 1]) * smooth(.029, .017, low[:, 1])
    low[:, 1] += .0038 * np.exp(-((low[:, 2] - .020) / .014)**2) * smooth(-.009, .006, low[:, 1])
    low[:, 1] -= .0031 * np.exp(-((low[:, 2] - .027) / .0075)**2) * smooth(.015, .023, low[:, 1])
    slope = smooth(.004, .015, low[:, 1]) * smooth(.020, .015, low[:, 1])
    low[:, 1] += .002 * np.exp(-((low[:, 2] - .021) / .006)**2) * slope
    low[:, 1] += .00085 * np.exp(-((low[:, 2] - .061) / .006)**2) * smooth(.014, .022, y)
    low[:, 1] -= .0019 * smooth(.054, .078, z) * smooth(.001, .012, y)
    low[:, 1] += .00062 * np.exp(-((low[:, 2] - .0162) / .006)**2) * smooth(.001, .013, low[:, 1])
    low[:, 1] -= .00019 * np.exp(-((low[:, 2] - .024) / .006)**2) * smooth(.001, .013, low[:, 1])
    # Blend the broad forehead into the narrower mandible in three-quarter views.
    cheek = low[:, 0] - .002
    front = low[:, 2] + abs(cheek)
    edge = .0778 - .003 * smooth(.016, .021, low[:, 1])
    overhang = .0009 * np.logaddexp(0., (front - edge) / .0009)
    soften = overhang * smooth(.001, .005, abs(cheek)) * smooth(.005, .011, low[:, 1])
    low[:, 0] -= .57 * soften * np.sign(cheek)
    low[:, 2] -= .38 * soften
    chin = smooth(.054, .070, low[:, 2]) * smooth(.013, .008, low[:, 1]) * smooth(.077, .072, low[:, 2])
    low[:, 2] += .0021 * chin * smooth(-.004, .008, low[:, 1])
    return low


def _mantle(result):
    """Grade the roosted back and lower contour into the folded tail."""
    # Rescale each section between the donor's ridge and keel to the
    # observed side silhouette (iNaturalist 98355127), in millimetres.
    _, y, z = result.T
    stations = [-140., -112., -96., -76., -56., -39., -25., -12., 0., 15., 26., 40.]

    def height(data):
        return .001 * np.interp(z * 1000., stations, data)

    upper = height([-41., -33., -29., -23., -16., -7., 2., 7., 11., 16., 21., 26.])
    lower = height([-46., -48., -51., -54., -55., -56., -57., -57., -57., -57., -57., -54.])
    ridge = height([-15., -14., -11., -10., -10., -4., -2., 1., 6., 16., 21., 26.])
    keel = height([-25., -22., -20., -24., -34., -44., -53., -56., -57., -57., -57., -54.])
    u = (y - keel) / (ridge - keel)
    fit = lower + u * (upper - lower)
    result[:, 1] += (fit - y) * smooth(.024, .014, z)
    result[:, 2] += .0031 * smooth(.008, -.015, y) * smooth(-.047, -.028, y) * smooth(.028, .062, z)
    # Level the corneal rim and the upper eyelid together.
    lid = np.exp(-((y - .0216) / .0028)**2 - ((z - .0485) / .004)**2)
    result[:, 1] -= .00065 * lid
    result[:, 2] -= .0003 * lid
    # The awake eye is rounder in the calling footage than in the
    # daylight roost. Keep the cornea and both lids on the same surface.
    aperture = smooth(.003, .008, abs(result[:, 0] - .0022))
    aperture *= np.exp(-((z - .0485) / .009)**4 - ((y - .0168) / .0065)**4)
    result[:, 1] += .31 * (y - .0168) * aperture
    result[:, 2] += .06 * (z - .0485) * aperture
    # Round the contour where the upper arm meets the sides of the breast.
    axis = .001 * smooth(-.02, .018, z)
    dx = result[:, 0] - axis
    flank = .030 - .0089 * smooth(-.015, -.050, y)
    limit = np.maximum(abs(dx) - flank, 0.)
    result[:, 0] -= .90 * np.sign(dx) * limit * smooth(-.027, .010, z)
    result[:, 0] *= 1. - .18 * smooth(-.022, -.036, y) * smooth(.012, .026, z)
    result[:, 0] *= 1. - .21 * smooth(-.039, -.056, y) * smooth(-.050, -.016, z)
    return result


def _tuck(v):
    """Shorten the folded tarsus and keep every digit beneath the flank."""
    return (v - [0., -.044, -.007]) * [.38, .28, .44] + [0., -.028, -.004]


def _surfaces(bird):
    """Read bind-space surfaces even when several primitives share a material."""
    groups = {'wing': [], 'tail': [], 'back': []}
    names = np.array([bird.g['nodes'][i]['name'] for i in bird.g['skins'][0]['joints']])
    for mesh in bird.g['meshes']:
        for prim in mesh['primitives']:
            a = prim['attributes']
            v = bird.view(a['POSITION']).astype(float) * 1000.
            v[:, 0] = abs(v[:, 0])
            w = bird.view(a['WEIGHTS_0'])
            index = bird.view(a['JOINTS_0'])[np.arange(len(v)), w.argmax(1)]
            bones = names[index]
            if '_feather_' in mesh['name']:
                tail = np.char.find(bones, 'Tail') >= 0
                wing = np.array([s.startswith(('SKEL_L_', 'SKEL_R_')) for s in bones])
                groups['tail'].append(v[tail])
                groups['wing'].append(v[wing & ~tail])
            groups['back'].append(v[np.char.find(bones, 'Spine') >= 0])
    return {key: np.vstack(value) for key, value in groups.items()}


def _sections(axis, samples, count=17):
    """Smooth cross-sectional envelopes along the span or body axis."""
    stations = np.linspace(0., 1., count)
    distance = abs(stations[:, None] - axis)
    mask = distance < np.maximum(.055, distance.min(axis=1, keepdims=True) + .025)
    high = np.where(mask, samples, -np.inf).max(1)
    low = np.where(mask, samples, np.inf).min(1)
    return PchipInterpolator(stations, gaussian_filter(np.stack((low, high)), (0., .9)), axis=1)


def _peregrine(original, donor, design):
    """Reproject the peregrine onto the streamable vertex and joint layout."""
    if not any('falcon_peregrineamerican' in m['name'] for m in donor.g['meshes']):
        raise ValueError('Nightjar requires the American peregrine model')
    target, source = _surfaces(original), _surfaces(donor)
    wing_profiles, tail_profiles, backs = [], [], []
    for surfaces in (target, source):
        x, y, z = surfaces['wing'].T
        span = x.max()
        wing_profiles.append(_sections(x / span, z / span))
        x, y, z = surfaces['tail'].T
        along = (z.max() - z) / np.ptp(z)
        tail_profiles.append(_sections(along, x / np.ptp(z), 9))
        x, y, z = surfaces['back'].T
        # Compare the dorsal contour between rump and nape, independent of scale.
        along = (z - z.min()) / np.ptp(z)
        backs.append(_sections(along, (y - y.min()) / np.ptp(y), 11))
    span = target['wing'][:, 0].max()
    rectrices = target['tail'][:, 2]
    back = target['back'][:, 2]

    def remap(xyz):
        p = design.shape(xyz)
        x, y, z = xyz.T
        # Transfer both leading and trailing edges at each span station.
        u = np.clip(abs(x) / span, 0., 1.)
        a, b = span * wing_profiles[0](u)
        c, d = span * wing_profiles[1](u)
        chord = np.clip((z - a) / np.maximum(b - a, 1.), 0., 1.)
        shift = (1. - chord) * (c - a) + chord * (d - b)
        p[:, 2] += .78 * smooth(.17, .51, u) * smooth(-32., 0., y) * shift
        # Keep the longer nightjar tail but fit the narrower falcon fan.
        u = np.clip((rectrices.max() - z) / np.ptp(rectrices), 0., 1.)
        width = tail_profiles[1](u)[1] / tail_profiles[0](u)[1]
        p[:, 0] *= 1. + .75 * smooth(.04, .58, u) * (np.clip(width, .60, 1.18) - 1.)
        # Fit the mantle to the actual peregrine back and scapular feathers.
        u = np.clip((z - back.min()) / np.ptp(back), 0., 1.)
        mantle = smooth(27., 12., abs(x)) * smooth(-13., 9., y)
        mantle *= smooth(0., .23, u) * smooth(.98, .72, u)
        p[:, 1] += 22. * mantle * (backs[1](u)[1] - backs[0](u)[1])
        return p

    sculpt(original, remap)
    return span / source['wing'][:, 0].max()


def _flight_joints(model, donor, scale, offsets, before, rest):
    """Transfer arm, fan and pinion directions without changing the clip IDs."""
    source = global_pose(donor, pose(donor)[1][None])[0]
    pivots = {n['name']: source[i, :3, 3] for i, n in enumerate(donor.g['nodes'])}
    nodes = model.g['nodes']
    rig = global_pose(model, rest)[0]
    # The falcon uses Tail2/3 for the lateral rectrices and Tail1/2 centrally.
    def name(i):
        key = nodes[i]['name']
        if i in (99, 100, 101, 102):
            return key[:-1] + str(int(key[-1]) + 1)
        return key

    adjustment = np.zeros_like(offsets)
    for parent, node in enumerate(nodes):
        for child in node.get('children', ()):
            if not (41 <= child < 64 or 75 <= child < 98 or 99 <= child < 105):
                continue
            segment = pivots[name(child)] - pivots[name(parent)]
            local = rig[parent, :3, :3].T @ (segment * scale)
            native = before[parent, :3, :3] @ local
            old = before[child, :3, 3] - before[parent, :3, 3]
            # Keep the nightjar's outer reach and longer central tail.
            if child >= 99:
                native *= np.linalg.norm(old) / np.linalg.norm(native)
            adjustment[child] = adjustment[parent] + .53 * (native - old)
    offsets += adjustment


def fit(original, design, donor):
    """Move the bind joints, then solve each skinned vertex in the new rig."""
    model = deepcopy(original)
    scale = _peregrine(model, donor, design)
    perch = clip(model, 'perch', np.zeros(1), [89, 176])
    nodes = model.g['nodes']
    joints = model.g['skins'][0]['joints']
    before = global_pose(model, perch)[0]
    rest = pose(model)[1][None]
    bind = global_pose(model, rest)[0, joints, :3, 3]
    ib = inverse_bind(model)
    old_mats = before[joints] @ ib
    # Preserve root and bone identities for the shared flight animation.
    # Fold both toe chains and their bind offsets together with the mesh.
    offsets = np.zeros((len(nodes), 3))
    torso = np.arange(4, 105)
    xyz = before[torso, :3, 3]
    offsets[torso] = _mantle(_profile(xyz)) - xyz
    _flight_joints(model, donor, scale, offsets, before, rest)
    feet = np.r_[7:20, 22:35]
    foot_xyz = before[feet, :3, 3]
    offsets[feet] = _tuck(foot_xyz) - foot_xyz
    # Keep the neck pivots near the skull. Both facial nodes live in
    # the native drawable and inherit their offsets from the head.
    skull = before[71, :3, 3] + offsets[71]
    offsets[68] = skull - [0., .001, .001] - before[68, :3, 3]
    offsets[69] = skull - [0., .0005, .0004] - before[69, :3, 3]
    for parent, node in enumerate(nodes):
        for child in node.get('children', ()):
            if child not in torso:
                offsets[child] = offsets[parent]
            delta = offsets[child] - offsets[parent]
            if np.any(delta):
                local = before[parent, :3, :3].T @ delta
                nodes[child]['translation'] = (nodes[child]['translation'] + local).tolist()
    after = global_pose(model, perch)[0]
    if not np.allclose(_tuck(foot_xyz), after[feet, :3, 3], atol=1.e-7):
        raise ValueError('Nightjar feet did not fold under the belly')
    moved = global_pose(model, rest)[0, joints, :3, 3]
    ib[:, :3, 3] -= np.einsum('ijk,ik->ij', ib[:, :3, :3], moved - bind)
    new_mats = after[joints] @ ib
    for piece, a, _ in model.parts():
        v, n = skin(model, a, old_mats)
        source = model.view(a['POSITION'])
        if piece == 'body':
            base = original.view(a['POSITION']) * 1000.
            # The upper mandible overhangs the shorter lower jaw. See the
            # open-mouth reference https://www.inaturalist.org/observations/101935727
            lower = sum(np.sum((model.view(a['JOINTS_' + key]) == 125)
                               * model.view(a['WEIGHTS_' + key]), axis=1)
                        for key in ('0', '1')) / 255.
            nose = np.exp(-((abs(base[:, 0]) - 4.7) / 2.)**2
                          - ((base[:, 1] - 45.) / 1.6)**2 - ((base[:, 2] - 48.) / 2.)**2)
        folded = smooth(-.035, -.044, source[:, 1]) if piece == 'body' else np.zeros(len(v))
        primary = smooth(.064, .120, abs(source[:, 0])) if piece == 'feather' else np.zeros(len(v))

        def warp(points):
            result = _profile(points)
            if piece == 'body':
                z = result[:, 2].copy()
                tip = smooth(.071, .078, z)
                result[:, 2] -= .00078 * lower * tip
                curve = smooth(.0745, .0783, result[:, 2])
                result[:, 1] += .0016 * nose - .0016 * curve**2
                result[:, 1] -= .00011 * (1. - 2. * lower) * tip * (1. - curve)
            result[:, 2] -= .0163 * primary
            # Fold the long tips onto the tail rather than splaying the
            # exposed primaries above it when the shoulder is at rest.
            tip = smooth(-.041, -.097, result[:, 2]) * primary
            result[:, 0] *= 1. - .37 * tip
            result[:, 1] += .58 * tip * (-.017 - result[:, 1])
            result = _mantle(result)
            if piece == 'body':
                # Extend the exposed tip beyond the nares by 1.1 mm on the
                # template. The jaws share a continuous field, so the upper
                # hook still overlaps the lower edge with the mouth shut.
                reach = smooth(.0724, .0775, result[:, 2])
                hook = smooth(.0765, .0782, result[:, 2])
                result[:, 2] += .0011 * reach
                result[:, 1] -= .00012 * hook
            if piece == 'teeth':
                # Tuck the tongue behind the shorter mandible.
                result[:, 2] -= .0015 * smooth(.068, .076, result[:, 2])
            if piece == 'feather':
                # Rectrices lie above the primaries. Keep the coverts
                # high on the shoulder and the closed tips close together.
                x, y, z = result.T
                tail = smooth(-.037, -.091, z)
                fan = -.033 + .26 * (z + .115)
                y += tail * (fan - y) * .71 * (1. - primary)
                y += tail * (-.043 - y) * .49 * primary
                y += .81 * np.maximum(-.049 - y, 0.)
                y += .0108 * smooth(.000, -.034, y) * smooth(-.083, .008, z)
                y -= .0044 * smooth(-.011, -.037, y) * smooth(.017, -.014, z) * smooth(-.078, -.042, z)
                y += .0034 * smooth(-.056, -.094, z) * smooth(-.041, -.034, y) * primary
                y -= .0039 * smooth(-.064, -.115, z) * smooth(.006, .015, abs(x)) * (1. - primary)
                top = -.0375 + .27 * (z + .105)
                y -= .87 * np.maximum(y - top, 0.) * primary * smooth(-.060, -.100, z)
                x *= 1. - .11 * smooth(-.002, -.042, y) * smooth(-.074, -.011, z)
                # Draw primaries in under the fan and tuck projecting
                # secondary tips into the contour of the folded wing.
                fold = smooth(-.023, -.065, z)
                x *= 1. - .45 * fold * primary
                y += .24 * fold * primary * (fan - .015 - y)
                cover = smooth(-.069, -.044, z)
                margin = .031 - .011 * smooth(-.018, -.036, y) - .0033 * smooth(-.039, -.048, y) - .0045 * smooth(-.011, .006, y)
                axis = .0014 * smooth(-.036, .015, z)
                x -= np.sign(x - axis) * .95 * np.maximum(abs(x - axis) - margin, 0.) * cover
                z += .013 * smooth(-.044, -.011, z) * smooth(.032, .009, z)

            return result + (_tuck(points) - result) * folded[:, None]

        target = warp(v)
        jac = np.stack([(warp(v + d) - warp(v - d)) / 2.e-6
                        for d in np.eye(3) * 1.e-6], axis=1)
        if np.min(np.linalg.det(jac)) < 1.e-4:
            raise ValueError('Invalid nightjar roost deformation')
        normal = np.linalg.solve(jac, n[..., None])
        mat = blend(model, a, new_mats)
        model.view(a['POSITION'])[:] = np.linalg.solve(
            mat[:, :, :3], (target - mat[:, :, 3])[..., None])[..., 0]
        normal = np.linalg.solve(mat[:, :, :3], normal)[..., 0]
        model.view(a['NORMAL'])[:] = normal / np.linalg.norm(normal, axis=1, keepdims=True)
        bounds(model, a)
        if not np.allclose(skin(model, a, new_mats)[0], target, atol=1.e-7):
            raise ValueError('Nightjar pose did not survive skinning')
    return model


def _rgba(rgb, source):
    out = np.empty_like(source)
    out[..., :3] = np.clip(np.rint(rgb), 0, 255)
    out[..., 3] = source[..., 3]
    return out


def _relief(image):
    value = image[..., :3].mean(axis=2)
    return np.clip(value - gaussian_filter(value, 2.2), -28., 28.)


def _wing(source):
    """Separate long primaries, scalloped coverts and barred rectrices."""
    v, u = np.indices(source.shape[:2], dtype=np.float32)
    # Each shaft lies off-centre in the asymmetric remiges atlas.
    shaft = np.array([30., 88., 157., 224., 289., 354., 412., 474.])
    col = np.searchsorted([68, 130, 197, 269, 326, 389, 451], u)
    across = u - shaft[col]
    tail = (col == 7) & (v < 342)
    tip = np.where(col < 4, np.where(v < 257, 11., 263.),
                   np.where(col == 5, np.where(v < 214, 12., np.where(v < 341, 221., 343.)),
                            np.where(v < 179, 12., 181.)))
    length = v - tip
    edge = smooth(13., 26., abs(across))
    detail = _relief(source)
    vein = np.sin(length * 1.25 - .89 * abs(across))
    arc = length - .023 * across**2 + .04 * detail
    # The outer flights read as long near-black vanes with pale margins.
    long = lerp([28, 28, 34], [105, 101, 102], .56 * edge + .37 * smooth(0., 165., length))
    bars = smooth(.52, .94, np.cos(.144 * arc + .24 * vein))
    long = lerp(long, [141, 124, 108], bars * (.34 + .38 * edge) * smooth(22., 128., length))
    crossing = smooth(8., 5., abs(arc - 59.)) * (col == 0)
    long = lerp(long, [224, 221, 205], .81 * crossing)
    long = lerp(long, [145, 143, 138], smooth(8., 2., abs(arc + 1.)) * .67)
    # Small overlapping shoulder feathers carry a cream distal crescent.
    covert = lerp([42, 43, 51], [103, 99, 102], smooth(16., 76., length))
    scallop = (arc + .8 * vein + .7 * detail) % 54.
    crescent = smooth(13., 3., abs(scallop - 17.)) * smooth(1., 14., abs(across))
    covert = lerp(covert, [208, 192, 167], crescent * .87)
    covert = lerp(covert, [143, 135, 122], .6 * edge)
    broad = lerp(long, covert, smooth(0., 3., col))
    # Narrow, evenly spaced cross bands on the exposed tail. Preserve the
    # paired white terminal marks visible from the side in the field clip.
    band = smooth(.10, .74, np.cos(.225 * arc))
    fan = lerp([62, 61, 66], [144, 137, 134], band)
    fan = lerp(fan, [203, 205, 209], smooth(25., 7., length))
    colour = lerp(broad, fan, tail.astype(float))
    mantle = smooth(1., 2., col) * smooth(7., 6., col)
    crescent = smooth(10., 1., abs((arc + 2. * vein + .3 * detail) % 51. - 22.))
    covert = lerp([22, 24, 29], [112, 114, 120], smooth(-.3, .7, np.sin(arc * .105)))
    covert = lerp(covert, [212, 183, 137], .82 * crescent * edge)
    colour = lerp(colour, covert, .8 * mantle)
    bar = smooth(.2, .75, np.cos(.147 * arc + .026 * detail))
    patch = smooth(.55, 2., col) * smooth(3.5, 2., col)
    colour = lerp(colour, [187, 154, 109], patch * bar * edge * .65)
    colour = lerp(colour, [116, 109, 102], .46 * smooth(1.7, .3, abs(across)))
    hatch = np.random.default_rng(815591).standard_normal(detail.shape)
    motes = gaussian_filter(hatch, .83) * 3.1
    broken = smooth(.48, 1.6, motes) * smooth(0., 3., col)
    colour = lerp(colour, [204, 182, 150], .55 * broken)
    return _rgba(colour + (4. * vein + .7 * detail + 9. * hatch + 7. * motes)[..., None], source)


def _scales(cross, down, fine):
    """Stagger overlapping feather tips around the breast and flank."""
    row = np.floor(down)
    arc = (cross + .5 * (row % 2) + .035 * np.sin(3.4 * down)) % 1. - .5
    tip = down - row - .76 + 1.47 * arc**2 + .002 * fine
    edge = smooth(.17, .04, abs(tip)) * smooth(.5, .28, abs(arc))
    return edge * (.42 + .58 * smooth(-1., .7, np.sin(2.9 * cross + 1.63 * row)))


def textures(body, feather, teeth):
    """Follow the eye stripe, ear coverts and long gape across UV seams."""
    source = body.original_texture('body')
    wing = feather.original_texture('feather')
    if source.shape != (512, 512, 4) or wing.shape != source.shape:
        raise ValueError('Unexpected nightjar atlas dimensions')
    pts, inlay, jaw = uv_surface([body, teeth], 512)
    x, y, z = np.moveaxis(pts, 2, 0)
    x = abs(x)
    fine = _relief(source)

    # Cool slate underparts, with warmer, pale-edged shoulder coverts.
    # Broken pale margins and dark centres, grouped into individual feather tracts.
    grain = np.random.default_rng(815589).standard_normal(fine.shape)
    markings = gaussian_filter(grain, .76) * 2.5
    lacing = gaussian_filter(grain, 1.7) * 5.
    breast = _scales(6.3 * np.arctan2(x, z + 4.), -.16 * y - .087 * z, fine)
    colour = lerp([36, 37, 45], [104, 101, 100], breast * .84)
    flank = smooth(9., 20., x) * smooth(36., 22., y)
    scales = _scales(.125 * z - .076 * x - .064 * y, -.16 * y + .075 * x - .06 * z, fine)
    mantle_spot = smooth(-.8, 1., lacing) * .44 + scales * .66
    warm = lerp([33, 32, 36], [180, 151, 113], mantle_spot)
    colour = lerp(colour, warm, flank)
    back = smooth(-5., 8., y - .57 * z - 4.)
    track = x - .119 * z + .44 * np.sin(.23 * z) + .009 * fine
    shaft = np.sin(.94 * track)
    mantle = lerp([95, 94, 99], [37, 36, 44], smooth(-.2, .73, shaft + .02 * fine))
    mantle = lerp(mantle, [168, 160, 147], .62 * smooth(.79, .99, -shaft + .02 * fine))
    mantle = lerp(mantle, [57, 54, 57], .58 * scales)
    mantle = lerp(mantle, [30, 32, 37], smooth(-.4, .4, lacing) * .69)
    mantle = lerp(mantle, [184, 168, 144], smooth(.73, 1.4, markings) * .82)
    colour = lerp(colour, mantle, back)
    flank = smooth(29., 16., y) * smooth(-13., 2., y) * smooth(14., 21., x)
    colour = lerp(colour, warm, .95 * flank)
    saddle = smooth(6., .7, abs(y - 10. + .5 * z)) * smooth(16., 36., x)
    colour = lerp(colour, [196, 183, 163], saddle * scales)

    # Pale overlapping ovals beneath the cheek and on the breast.
    throat = smooth(5., 23., y) * smooth(35., 25., y) * smooth(25., 36., z)
    colour = lerp(colour, [187, 164, 131], throat * (.21 + .64 * breast))
    colour = lerp(colour, [28, 25, 25], throat * smooth(.13, 1.07, lacing))

    # Flat cap, dark central shaft and buff lateral band running rearward
    # from the eye. The ear patch beneath the stripe is warmer than the crown.
    head = smooth(24., 37., y) * smooth(6., 18., z)
    ear = smooth(27., 39., y) * smooth(48., 43., y) * smooth(17., 26., z)
    face = lerp([79, 77, 82], [79, 65, 56], ear)
    crest = smooth(44., 55., y) * smooth(46., 32., z)
    ink = smooth(3.7, 1.5, abs(x - 3.5 - .06 * (z - 20.)))
    face = lerp(face, [117, 115, 114], crest)
    face = lerp(face, [32, 32, 39], ink * crest)
    plumule = np.cos(2.85 * x + .54 * z + .25 * np.sin(y))
    face += (plumule * 11. + fine)[..., None]
    stripe = y - 49.2 - .19 * (z - 38.) + .72 * np.maximum(z - 39., 0.)
    face = lerp(face, [22, 21, 26], smooth(6., 2., abs(stripe)) * smooth(8., 22., z))
    buff = smooth(2.6, .49, abs(stripe - 4.15 + .42 * lacing)) * smooth(42., 36., z)
    broken = smooth(-.35, .75, markings)
    face = lerp(face, [159, 148, 130], (buff + (1. - buff) * ear * .62) * broken)
    face = lerp(face, [152, 149, 147], .33 * smooth(.5, 1.17, lacing))
    cheek = smooth(2., .65, abs(y - 36. - .06 * (z - 32.) + .014 * fine))
    face = lerp(face, [202, 194, 175], (cheek * (.36 + .60 * broken)) * smooth(19., 29., z) * smooth(43., 38., z))
    colour = lerp(colour, face, head)

    # A short blue-grey upper bill, raised nares and wide rictus.
    base = 45.2 + .68 * np.maximum(y - 47., 0.)
    culmen = smooth(base - .9, base + .8, z) * smooth(35., 40., y)
    keratin = lerp([44, 40, 48], [113, 113, 125], smooth(42., 47., y) * (1. - jaw))
    colour = lerp(colour, keratin, culmen)
    nostril = np.hypot((z - 48.1) / 1.58, (y - 44.8 + .32 * (z - 48.)) / .95)
    colour = lerp(colour, [147, 139, 134], smooth(1.57, .9, nostril))
    colour = lerp(colour, [21, 19, 26], smooth(1.03, .53, nostril))
    seam = y - np.interp(z, [29., 37., 43., 46., 50., 56., 59.],
                         [40., 41.2, 43., 43.7, 42.45, 40.82, 39.1])
    gape = smooth(29., 32., z) * smooth(1., 6., x + np.maximum(z - 44., 0.))
    colour = lerp(colour, [139, 119, 104], smooth(.85, .29, abs(seam + .45)) * gape)
    colour = lerp(colour, [17, 15, 20], smooth(.51, .18, abs(seam)) * gape)
    # A fan of tapered rictal bristles rooted in the white malar feathers.
    for i, (base, length) in enumerate([(37., 4.8), (38., 6.), (39., 6.1), (40.5, 5.4), (41., 5.8)]):
        u = (z - base) / length
        along = smooth(-.1, .06, u) * smooth(1., .68, u)
        bristle = y - (38.7 + i * 1.49 + (.42 * i - 1.5) * u + .69 * u**2)
        shaft = smooth(.44, .21, abs(bristle)) * smooth(.48, .12, u)
        colour = lerp(colour, [183, 168, 140], shaft * along)
        colour = lerp(colour, [26, 23, 28], smooth(.39, .08, abs(bristle)) * along)
    stipple = (1. - culmen) * (9. * grain + 11. * markings + 3. * lacing)
    colour += (.8 * fine + stipple)[..., None]
    # The inner mandibles occupy separate islands below the face on the
    # original UV atlas. Colour the lining only, with a darker rear fold.
    # A pink flash between the dark edges is visible at 3.97 and 4.17 s
    # in the local recording, much narrower than the defensive gape.
    row, col = np.indices(x.shape)
    inner = (row > 295) & (row < 395) & (col > 143) & (col < 252)
    inside = inner & (y > 36.) & (z > 38.) & ~inlay
    depth = smooth(44., 54., z) * smooth(58., 55.2, z)
    mid = smooth(4.6, .35, x)
    lining = lerp([66, 31, 42], [172, 87, 110], depth * (.56 + .44*mid))
    lining *= (.84 + .16*jaw + .0017*fine)[..., None]
    colour[inside] = lining[inside]
    tongue = inlay & (x <= 5)
    colour[tongue] = lerp([107, 48, 60], [173, 96, 112],
                          (smooth(42., 52., z)*smooth(3.8, .98, x))[tongue])
    iris = inlay & (x > 5)
    radius = np.hypot(y - 49.5, 1.16 * (z - 37.9))
    rim = smooth(.39, .1, abs(radius - 2.64)) * smooth(5., 8., x)
    lid = np.exp(-((y - 51.8) / .64)**2 - ((z - 38.) / 2.1)**2)
    colour = lerp(colour, [99, 81, 70], np.maximum(rim, lid))
    colour[iris] = lerp([11, 9, 16], [49, 37, 44], smooth(1.2, 2.6, radius[iris]))
    # Soft sky reflection and a small glint on the forward cornea.
    # Both eyes share the same UV island. The closed lid replaces it below.
    sky = np.exp(-((y - 50.46) / .65)**2 - ((z - 38.) / 1.69)**2)
    colour = lerp(colour, [80, 111, 139], .38 * sky * iris)
    glint = np.hypot((y - 49.95) / .36, (z - 39.12) / .245)
    colour = lerp(colour, [218, 245, 255], smooth(1.3, .29, glint) * iris)
    colour = lerp(colour, [91, 77, 62], smooth(50.97, 51.74, y) * iris)
    # Two white patches break the charcoal chin, leaving a dark central cleft.
    bib = y - 27.85 - .29 * np.maximum(x - 7., 0.) + .021 * fine + .20 * np.sin(2.7 * x)
    gorget = smooth(1.22, .59, (bib / 2.05)**2 + ((x - 8.6) / 8.6)**2) * smooth(25., 31., z)
    awake = _rgba(lerp(colour, [242, 242, 239], gorget * .98), source)
    return {'body': awake, 'body_female': sleep_texture(body, teeth, awake), 'feather': _wing(wing)}


def sleep_texture(body, teeth, base_texture):
    """Paint shut eyelids over the eyes, which are rigidly bound to the head."""
    points, inlay, _ = uv_surface([body, teeth], base_texture.shape[0])
    eyes = inlay & (abs(points[..., 0]) > 5.)
    _, y, z = points[eyes].T
    # Follow the curved edge of the lid on both mirrored eye islands.
    seam = y - 49.02 - .12 * (z - 37.9)**2
    shade = smooth(2.6, .35, abs(seam))
    lid = lerp([48, 39, 34], [127, 109, 89], shade)
    lid += (6. * np.sin(11. * z - 4. * y) * shade)[:, None]
    lid = lerp(lid, [21, 17, 15], smooth(.48, .13, abs(seam)))
    out = base_texture.copy()
    out[eyes, :3] = np.rint(lid)
    return out


def _turns(model, q):
    """Express pitch and yaw about the bird's resting axes in joint space."""
    result = q.copy()
    ids = {n['name']: i for i, n in enumerate(model.g['nodes'])}
    rest = global_pose(model, q[:1])[0, :, :3, :3]

    def turn(joint, axis, degrees):
        i = ids[joint]
        local = rest[i].T @ axis
        change = Rotation.from_rotvec(np.deg2rad(degrees)[:, None] * local)
        result[:, i] = (Rotation.from_quat(result[:, i]) * change).as_quat()

    return result, turn


def sleep(model, q, t):
    """Four seconds of daytime roosting, with two shallow breaths."""
    result, turn = _turns(model, q)
    pitch = (1., 0., 0.)
    phase = 4. * np.pi * (t % 1.)
    inhale = np.sin(phase) + .12 * np.sin(2. * phase)
    follow = np.sin(phase - .48)
    # Keep the grounded torso still. The upper breast carries the breath.
    turn('SKEL_Spine1', pitch, 1.1 - .39 * inhale)
    turn('SKEL_Neck0', pitch, 6.4 + .49 * follow)
    turn('SKEL_Neck2', pitch, 3.2 + .29 * follow)
    turn('SKEL_Head', pitch, 11.4 + .24 * follow)
    turn('SKEL_Head', (0., 1., 0.), 9. + .24 * follow)
    turn('SKEL_Tail0', pitch, -2.7 + .38 * follow)
    return result


def calling(model, q, t):
    """Use the 29 natural syllables of XC815589, including its breath pause."""
    from pathlib import Path
    import wave
    from scipy.signal import find_peaks

    with wave.open(str(Path(__file__).resolve().parents[2] / 'assets/audio/nightjar/XC815589.wav')) as wav:
        samples = np.frombuffer(wav.readframes(wav.getnframes()), '<i2').astype(float)
    # 5 ms energy buckets and a 20 ms smoothing window isolate each call.
    rms = np.sqrt(np.mean(samples.reshape(-1, 240)**2, axis=1))
    env = np.convolve(rms, np.ones(4)/4., mode='same')
    ix, _ = find_peaks(env, distance=20, prominence=1000.)
    peaks = .005 * ix
    if len(peaks) != 29 or np.argmax(np.diff(peaks)) != 10:
        raise ValueError('Unexpected nightjar field recording cadence')
    result, turn = _turns(model, q)
    pitch = (1., 0., 0.)
    seconds = len(samples) / 48000. * t
    # In the supplied 30 fps footage (yeying.mp4, 2–10 s), the bill
    # flickers first. The white gorget peaks about one frame later,
    # e.g. 119/120, 125/126 and 198/199. The eye stays nearly fixed.
    # Preserve the field recording's syllable times and long pause.
    mids = (peaks[1:] + peaks[:-1]) / 2.
    begin = np.maximum(peaks-.10, np.r_[0., mids])
    end = np.minimum(peaks+.10, np.r_[mids, 5.1])
    strength = .46 + .54 * np.sqrt(env[ix] / env[ix].max())
    gape = sum(w * smooth(a, peak, seconds) * smooth(b, peak, seconds)
               for a, peak, b, w in zip(begin, peaks, end, strength))
    swell = sum(w * smooth(peak - .036, peak + .027, seconds)
                * smooth(min(b + .033, 5.10), peak + .027, seconds)
                for peak, b, w in zip(peaks, end, strength))
    # Frame 118: the tip is 4 px above the eye over 97 px of horizontal
    # reach (+2.4 degrees). Raise the resting -10.4 degree gaze once,
    # before the first syllable, and hold it even through the breath.
    ready = smooth(0., begin[0], seconds) * smooth(5.10, end[-1] + .033, seconds)
    turn('SKEL_Neck2', pitch, -12.8 * ready)
    # The helper has throat weights but no eyeball or crown influence.
    # A 16.67 degree peak gives 6 mm at the centre of the white patches.
    turn('MH_Neck', pitch, 16.67 * swell)
    turn('FACIAL_C_Jaw', pitch, 9.15 * gape)
    result[(t == 0.) | (t == 1.)] = q[(t == 0.) | (t == 1.)]
    return result


def animate(model, q, t):
    """Perched wing lift, opposing tail dip and quiet resettling."""
    # Marc Plomp / Stichting Natuurbeelden, Nachtzwaluw op tak of prikkeldraad
    # https://www.openbeelden.nl/media/720999 (C. europaeus, same genus).
    # 19.4–19.8 s: the folded tips dip and the head follows a little.
    # 19.8–20.6 s: two short wing lifts over a separately dipping tail.
    # 20.6–21.4 s: tips settle. Map to 0–.4, .4–1.2, 1.2–2 s and ease
    # the head back to neutral for the loop. No video or audio is embedded.
    result, turn = _turns(model, q)

    def pulse(start, up, down, end):
        return smooth(start, up, t) * smooth(end, down, t)

    lower = pulse(.02, .14, .19, .32)
    first = pulse(.18, .31, .35, .48)
    second = pulse(.39, .54, .59, .86)
    settle = pulse(.69, .81, .84, .995)
    # At 19.6 s the tail drops independently of the folded wings. On a
    # ground roost the tail has less clearance than on the filmed perch.
    # Open each shoulder outward as it lifts, then let the forearm follow.
    pitch = (1., 0., 0.)
    turn('SKEL_Spine0', pitch, .64 * lower - .48 * second + .35 * settle)
    turn('SKEL_Neck0', pitch, 2.5 * lower - 3.3 * second + 2.3 * settle)
    turn('SKEL_Head', pitch, -4 * lower + 4.5 * second - 3.2 * settle)
    turn('SKEL_Head', (0., 1., 0.), -5.2 * first + 2.3 * second)
    for side in ('L', 'R'):
        turn(f'SKEL_{side}_UpperArm', pitch, -.75 * lower + 4.7 * first + 6.6 * second)
        outward = -1. if side == 'L' else 1.
        turn(f'SKEL_{side}_UpperArm', (0., 1., 0.), outward * (2.0 * first + 3.2 * second))
        turn(f'SKEL_{side}_Forearm', pitch, 1.9 * pulse(.25, .35, .39, .51)
             + 1.8 * pulse(.46, .59, .63, .88) - 1.35 * settle)
    turn('SKEL_Tail0', pitch, -8. * pulse(.025, .14, .23, .41)
         - 5. * pulse(.38, .51, .64, .91) + 2. * first)
    return result
