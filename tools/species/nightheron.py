"""Adult black-crowned night heron (Nycticorax nycticorax).

All lengths in the sculpt and paint stages are template millimetres. The
runtime is responsible for the 3.4x species scale, including the beak path.
"""
import numpy as np
from scipy.ndimage import gaussian_filter
from scipy.spatial.transform import Rotation

from dive import blend, clip
from sculpt import lerp, smooth, uv_surface
from rig import global_pose


IDLE_SECONDS = 10


def idle(model, q, t):
    """Watch from one spot. The feet, jaw and folded wings stay at rest."""
    # Marc Plomp / Stichting Natuurbeelden, Volwassen kwak-4961834, 0–10 s.
    # https://commons.wikimedia.org/wiki/File:Volwassen_kwak-4961834.webm
    # The eye-to-bill line drops ~19 degrees below horizontal until 1.64 s,
    # ~17 at 2.12 s, then ~15.9 from 2.8 s to 10 s. Match the change relative
    # to our own resting angle. Ease back during the last second to loop.
    t = np.asarray(t)
    seconds = IDLE_SECONDS*t
    rise = (.64*smooth(1.64, 2.12, seconds) + .36*smooth(2.12, 2.80, seconds))
    look = rise*smooth(10., 9., seconds)
    turn = 1.6*smooth(1.64, 1.98, seconds)*smooth(9.96, 9.12, seconds)
    phase = 8*np.pi*t + .25*np.sin(2*np.pi*t)
    breath = .31*np.sin(phase) * smooth(0., .36, seconds)*smooth(10., 9.64, seconds)

    result = q.copy()
    ids = {node['name']: i for i, node in enumerate(model.g['nodes'])}
    axes = global_pose(model, q[:1])[0, :, :3, :3]
    # Counter-rotate the base of the neck so breathing barely moves the bill.
    for name, angle in [('SKEL_Spine0', breath), ('SKEL_Neck0', -.85*look-breath),
                        ('SKEL_Head', -2.25*look)]:
        i = ids[name]
        change = Rotation.from_euler('x', angle, degrees=True)
        if name == 'SKEL_Head':
            change = Rotation.from_euler('y', turn, degrees=True) * change
        local = axes[i].T @ change.as_matrix() @ axes[i]
        result[:, i] = (Rotation.from_quat(q[:, i]) * Rotation.from_matrix(local)).as_quat()
    result[[0, -1]] = q[[0, -1]]
    return result


def shape(xyz):
    x, y, z = xyz.T
    # Retain the toe and ankle anchors. Raise the belly above the tarsi and
    # carry the broad mantle up behind the tucked head.
    chest = smooth(-55, -22, y) * smooth(37, -20, y)
    breast = chest * smooth(-40, -8, z) * smooth(35, 21, abs(x))
    neck = smooth(9, 31, y) * smooth(56, 33, y) * smooth(-3, 14, z)
    cheek = smooth(25, 44, y) * smooth(5, 19, z)
    # The head, lower mandible, eyes and tongue share the same deformation.
    # Lengthen both bill edges together, retaining a stout base at the gape.
    bill = smooth(43.5, 49, z) * smooth(31, 36, y)
    reach = 1.13 * np.maximum(z - 45.5, 0.) * bill
    ridge = 43.8 - .28 * (z - 46.)
    cut = .53 * np.maximum(-z - 49, 0.)
    eye = .51*smooth(7.9, 2.65, np.hypot(y-49.5, z-38.1))*smooth(4., 8., abs(x))
    return np.stack((
        x * (1 + .165*neck + .105*cheek - .13*bill - .011*cut),
        y + 7.5*breast + 2.7*chest - .16*(y-44)*cheek +
        .18*(ridge-y)*bill - .365*reach + .39*cut + eye*(y-49.5),
        z + 1.9*neck + .105*(z-28)*cheek + reach + cut + eye*(z-38.1),
    ), axis=1)


def _paint(source, colour):
    out = source.copy()
    out[..., :3] = np.clip(np.rint(colour), 0, 255)
    return out


def _saddle(x, y, z):
    # Continue the same scapular band across both sides of the UV seam.
    edge = 35.+.16*z
    stop = 12.+7.*smooth(16., 22., x)+7.5*smooth(34., 50., y)
    return (smooth(edge+7., edge-5., x)*smooth(-2., 8., y-.48*z)
            * smooth(stop+3., stop-3., z)*smooth(-60., -49., z))


def _scapulars():
    # Several overlapping feather cards share the same texels. Trace their
    # upper rows on the original 512 px atlas in the folded wing pose.
    v, u = np.indices((512, 512))
    front = smooth(410., 427., u)*smooth(377., 325., v)*smooth(180., 202., v)
    shoulder = smooth(328., 346., u)*smooth(369., 352., u)*smooth(318., 330., v)*smooth(357., 339., v)
    rear = smooth(213., 253., u)*smooth(274., 261., u)*smooth(401., 364., v)
    rear *= smooth(249., 275., v)
    return np.maximum(np.maximum(front, shoulder), rear)


def textures(body, feather, teeth):
    skin = body.original_texture('body')
    plumes = feather.original_texture('feather')
    points, inlay, jaw = uv_surface([body, teeth], 512)
    x, y, z = np.moveaxis(points, 2, 0)
    x = abs(x)
    luma = skin[..., :3] @ np.array([.28, .55, .17])
    fine = luma - gaussian_filter(luma, 3.5)
    texture = np.clip(1. + fine*.002, .78, 1.17)
    # Pearl underside, smoke-grey coverts, green-black saddle. A narrow
    # light forehead band separates the dark crown from the dark lores.
    wing = smooth(17, 24, x)*smooth(-22, -8, y)
    pearl = lerp([222, 218, 207], [252, 249, 231], smooth(8, 38, z))
    base = lerp(pearl, [170, 164, 159], wing)
    mantle = _saddle(x, y+.013*fine, z)
    cap = smooth(49.6, 51.7, y-.18*(z-36)+fine*.014) * smooth(45, 41, z)
    black = lerp([14, 25, 42], [25, 39, 55], smooth(5, 27, y))
    black = lerp(black, [59, 73, 83], smooth(6., 29., x))
    cap = np.maximum(cap, smooth(9., 4., x)*smooth(49., 46., z)*smooth(51., 54., y))
    base = lerp(base, black, np.maximum(cap, mantle))
    lore = smooth(5.3, 2.5, abs(y-48.8+.42*(z-38))) * smooth(32, 39, z)
    base = lerp(base, [102, 109, 103], lore)
    bill = smooth(42.4, 46.2, z)*smooth(33, 39, y)*smooth(54., 51., y)
    # Slate upper bill, paler mandible, dark cutting edge and elongated naris.
    keratin = lerp([52, 72, 87], [23, 29, 39], smooth(46., 57., z))
    keratin = lerp(keratin, [91, 103, 109], jaw*smooth(56., 44., z))
    seam = 43.7-.29*(z-46.)
    # Trace the gape onto the bare skin and taper it under the forward iris.
    seam -= 2.2*smooth(49., 45., z)+.08*np.maximum(45.-z, 0.)
    seam += .66*np.exp(-((z-48.12)/1.4)**2)+.66*smooth(44., 40., z)
    seam += .17*np.exp(-((z-45.5)/.86)**2)
    taper = smooth(42., 51., z)
    rim = smooth(.30+.27*taper, .03+.04*taper, abs(y-seam))
    keratin = lerp(keratin, [12, 15, 21], rim)
    nostril = np.hypot((z-49.1)/1.48, (y-46.85+.19*(z-49.1))/.57)
    keratin = lerp(keratin, [113, 126, 135], smooth(1.95, 1., nostril))
    keratin = lerp(keratin, [5, 11, 20], smooth(1.24, .55, nostril))
    bare = smooth(37., 41., z)*smooth(47., 43., z)
    bare *= smooth(seam-1.4, seam-.2, y)*smooth(49.8, 46., y)
    base = lerp(base, [124, 139, 145], bare)
    base = lerp(base, keratin, bill)
    base = lerp(base, [120, 132, 148], .5*bare*smooth(seam-.05, seam+.82, y))
    glint = smooth(52., 49., z)*smooth(43., 45., z)*smooth(.93, .2, abs(y-seam+.87))
    base = lerp(base, [147, 164, 179], .35*glint)
    gape = smooth(38.5, 41.5, z)*smooth(47., 44., z)
    base = lerp(base, [43, 30, 34], gape*rim)
    # The short white supercilium crosses the base of the bill and tapers
    # above the iris, rather than running all the way back to the nape.
    brow = smooth(2.4, .94, abs(y-52.55+.22*(z-38)+.011*fine))
    brow *= smooth(36.4, 40.5, z) * smooth(48.6, 46.9, z)
    base = lerp(base, [255, 255, 246], brow)
    legs = smooth(-35, -44, y) * smooth(-34, -23, z)
    base = lerp(base, [215, 184, 123], legs) * texture[..., None]
    # Project the socket and eye together, independently of their UV islands.
    # Rhododendrites, Black-crowned night heron in PP (36492), CC BY-SA 4.0.
    # https://commons.wikimedia.org/wiki/File:Black-crowned_night_heron_in_PP_(36492).jpg
    # At 900 px wide: iris 40 px, eye-to-bill distance 276 px. The standing
    # side view has a slightly wider iris and a narrower pupil.
    eye = inlay & (x > 5.)
    u = 7.15*(z-38.1)+.46*(y-49.5)
    v = 5.9*(y-49.5)-1.2*(z-38.1)
    radius = np.hypot(u/12.8, v/11.8)
    orbit = smooth(1.31, 1.10, radius)*smooth(4., 7., x)
    red = lerp([232, 32, 38], [119, 9, 22], smooth(-4., 10., v))
    iris = lerp([5, 8, 14], red, smooth(.47, .55, np.hypot((u-.94)/12.8, v/11.8)))
    iris = lerp(iris, [23, 19, 23], smooth(.89, 1.04, radius))
    sky = np.hypot((u-3.)/8., (v-6.)/3.3)
    iris = lerp(iris, [126, 155, 194], .56*smooth(1., .21, sky))
    iris = lerp(iris, [244, 252, 255], smooth(1.95, .90, np.hypot(u-5.9, v-4.)))
    base = lerp(base, iris, np.maximum(orbit, eye*smooth(1.28, 1., radius)))
    base[inlay & ~eye] = [135, 73, 66]
    # Both sexes share the same field marks. Keep only a slight difference
    # in the shade of the mantle in the second adult outfit.
    other = base + mantle[..., None] * [5, 4, 3]
    detail = plumes[..., :3].mean(axis=2)
    grain = np.clip((detail/120.)**.14, .77, 1.09)
    wing_xyz, _, _ = uv_surface([feather], 512)
    folded = abs(wing_xyz[..., 0])
    wings = lerp([166, 162, 161], [121, 118, 122], smooth(71., 143., folded))
    wings = lerp(wings, [56, 73, 85], _scapulars())
    wings *= grain[..., None]
    return {'body': _paint(skin, base), 'body_female': _paint(skin, other),
            'feather': _paint(plumes, wings)}


def animate(model, q, t):
    """Watch the shallows, stab, close the bill, lift and settle, feet fixed."""
    t = np.asarray(t)
    def pulse(a, b, c, d):
        return smooth(a, b, t) * smooth(d, c, t)

    # Observed Marc Plomp, Volwassen kwak-4961834, Wikimedia Commons:
    # https://commons.wikimedia.org/wiki/File:Volwassen_kwak-4961834.webm
    # At 10.36–10.52 s the bill dips sharply with the shoulders still, holds
    # through 10.96 and rises partway by 11.32. In this clip use 0.28–0.44 s
    # for the dip, hold to 0.74 s, then release into our own strike at 0.86 s.
    # The video shows the focus gesture only, not a successful catch.
    watch = pulse(.14, .22, .37, .46)
    lean = pulse(.335, .48, .535, .82)
    strike = pulse(.43, .50, .515, .68)
    swallow = pulse(.67, .775, .8, .97)
    open_bill = pulse(.445, .485, .50, .54) + .45*pulse(.71, .76, .79, .85)
    # World-space flexion is converted to each parent's local space. The leg
    # chain branches off the pelvis upstream of Spine0, so both feet stay put.
    breath = .7*np.sin(2*np.pi*t)*pulse(0, .13, .86, 1)
    trunk = 12*lean + 26*strike + breath
    # Share the strike between the thorax and the four neck joints. Fitted
    # to the same water contact with an edge-stretch penalty on all LODs.
    pitch = {
        'SKEL_Spine0': .46*trunk + 9.34*strike, 'SKEL_Spine1': .78*trunk + 16.35*strike,
        'SKEL_Spine2': trunk + 13.52*strike, 'SKEL_Tail0': 11*lean,
        'SKEL_Neck0': trunk + 20.76*strike - 4*swallow,
        'SKEL_Neck1': trunk + 44.57*strike - 9*swallow,
        'SKEL_Neck2': trunk + 51.80*strike - 10*swallow,
        'SKEL_Neck3': trunk + 17.66*strike - 14*swallow,
        'SKEL_Head': 27*watch + 9*lean + 34.92*strike - 31*swallow,
    }
    nodes = model.g['nodes']
    index = {node['name']: i for i, node in enumerate(nodes)}
    parents = {child: i for i, node in enumerate(nodes) for child in node.get('children', [])}
    pose = q.copy()
    rest = global_pose(model, q)
    turned = {}
    for name, angle in pitch.items():
        i = index[name]
        parent = parents[i]
        frame = turned.get(parent, rest[:, parent, :3, :3])
        rotation = Rotation.from_euler('x', angle, degrees=True)
        if name == 'SKEL_Head':
            rotation = Rotation.from_euler('y', -3*watch, degrees=True) * rotation
        turned[i] = rotation.as_matrix() @ rest[:, i, :3, :3]
        pose[:, i] = Rotation.from_matrix(frame.transpose(0, 2, 1) @ turned[i]).as_quat()
    jaw = index['FACIAL_C_Jaw']
    pose[:, jaw] = (Rotation.from_quat(q[:, jaw]) *
                    Rotation.from_euler('x', 9*open_bill, degrees=True)).as_quat()
    # Unfold the primaries for balance, then fold them as the head rises.
    # Keep the planted feet and spine independent of the wing motion.
    fan = .49*pulse(.39, .50, .55, .77)
    open_wings = clip(model, 'sparrow-sparrow', np.full(len(t), 9.5/30.), [51, 99])
    wings = np.r_[40:64, 74:98]
    pose[:, wings] = blend(pose[:, wings], open_wings[:, wings], fan)
    # Keep signed quaternion continuity for the clip compressor.
    pose = np.where((pose*q).sum(axis=2, keepdims=True) < 0, -pose, pose)
    pose[[0, -1]] = q[[0, -1]]
    return pose
