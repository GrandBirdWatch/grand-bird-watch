"""Fit the night heron to its own bind skeleton, retaining the native axes."""
from copy import deepcopy

import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.spatial.transform import Rotation

from dive import clip
from half_neck import blend
from heron_transfer import HeronSurface, compressed_neck
from native_bird import bounds
from rig import global_pose, inverse_bind, pose, skin
from sculpt import sculpt, smooth

RIG = 'crb_nightheron_rig_00'
# Lower both ankle joints vertically in the perched pose. At 3.4x scale the
# extra length is 30.6 mm. The controller adds this drop to its foot offset.
DROP = .009
PERCH_HEIGHT = .0538 + DROP
TUCK = np.array([0., -.004, .0035])


def ground_pose(model, q):
    """Plant both soles on a bank, preserving the upper body of a perched frame."""
    if len(q) != 1:
        raise ValueError('Expected one standing reference frame')
    rest = pose(model)[1]
    bind = global_pose(model, rest[None])[0]
    world = global_pose(model, q)[0]
    result = q.copy()
    ids = {n['name']: i for i, n in enumerate(model.g['nodes'])}

    def align(a, b):
        a = a/np.linalg.norm(a)
        b = b/np.linalg.norm(b)
        return Rotation.from_quat(np.r_[np.cross(a, b), 1.+np.dot(a, b)]).as_matrix()

    for side, x, z, yaw in [('L', .015, -.0068, .42), ('R', -.013, -.014, -.28)]:
        upper, lower, foot = [ids[f'SKEL_{side}_{k}'] for k in ('Thigh', 'Calf', 'Foot')]
        hip, knee, ankle = world[[upper, lower, foot], :3, 3]
        target = np.array([x, -PERCH_HEIGHT+.00173, z])
        a, b = np.linalg.norm(knee-hip), np.linalg.norm(ankle-knee)
        d = np.linalg.norm(target-hip)
        if not abs(a-b) < d < a+b:
            raise ValueError('Night heron cannot reach the ground')
        axis = (target-hip)/d
        # In the front three-quarter view the hocks lie inside the feet.
        # https://commons.wikimedia.org/wiki/File:Black-crowned_night_heron_in_PP_(36594).jpg
        pole = np.array([-np.sign(x)*.18, 0., -1.])
        pole -= np.dot(pole, axis)*axis
        pole /= np.linalg.norm(pole)
        run = (a*a-b*b+d*d)/(2*d)
        hinge = hip+run*axis+np.sqrt(a*a-run*run)*pole
        thigh = align(knee-hip, hinge-hip) @ world[upper, :3, :3]
        calf = align(ankle-knee, target-hinge) @ world[lower, :3, :3]
        sole = Rotation.from_euler('y', yaw).as_matrix() @ bind[foot, :3, :3]
        turns = [world[ids['SKEL_Pelvis'], :3, :3].T @ thigh, thigh.T @ calf, calf.T @ sole]
        result[0, [upper, lower, foot]] = Rotation.from_matrix(np.stack(turns)).as_quat()
        for name, joint in ids.items():
            if name.startswith(f'SKEL_{side}_Toe'):
                result[0, joint] = rest[joint]
    return result


def _joints(model, perch, donor):
    nodes = model.g['nodes']
    index = {n['name']: i for i, n in enumerate(nodes)}
    parents = {c: i for i, n in enumerate(nodes) for c in n.get('children', ())}
    old = global_pose(model, perch)[0]
    bind = global_pose(model, pose(model)[1][None])[0]
    # Push the lower neck forward and fold the upper neck back, so the
    # curved chain has room to extend while the head rests on the mantle.
    shifts = {
        'SKEL_L_Foot': (0., -DROP, 0.), 'SKEL_R_Foot': (0., -DROP, 0.),
        'SKEL_Tail0': (0., .015, 0.),
        'SKEL_L_UpperArm': (0., .013, 0.), 'SKEL_R_UpperArm': (0., .013, 0.),
        'SKEL_Head': TUCK,
    }
    for i, (dy, dz) in enumerate(compressed_neck(donor)):
        shifts[f'SKEL_Neck{i}'] = (0., -.0012-.00135*i+dy, .0025+.0004*i+dz)
    for name, shift in shifts.items():
        node = index[name]
        parent = parents[node]
        delta = shift - np.asarray(shifts.get(nodes[parent]['name'], (0., 0., 0.)))
        local = old[parent, :3, :3].T @ delta
        nodes[node]['translation'] = (nodes[node]['translation'] + local).tolist()
    now = global_pose(model, perch)[0]
    for name, shift in shifts.items():
        i = index[name]
        if not np.allclose(now[i, :3, 3] - old[i, :3, 3], shift, atol=1.e-7):
            raise ValueError(f'Night heron joint offset mismatch: {name}')
    # Preserve native rotation precision. Only translation lanes are emitted
    # to the fragment. The toes, helpers, gaze and jaw inherit parent shifts.
    joints = model.g['skins'][0]['joints']
    moved = global_pose(model, pose(model)[1][None])[0]
    delta = moved[joints, :3, 3] - bind[joints, :3, 3]
    ib = inverse_bind(model)
    ib[:, :3, 3] -= np.einsum('ijk,ik->ij', ib[:, :3, :3], delta)
    return now[joints] @ ib


def _silhouette(v, flight_feathers):
    x, y, z = v.T
    collar = smooth(-.009, .032, y) * smooth(-.011, .012, z) * smooth(.028, .015, abs(x))
    shin = smooth(-.029, -.055, y) * smooth(-.040, -.023, z)
    target = v + collar[:, None]*TUCK
    # Projected profile of ramidos, Nycticorax nycticorax 457953189 (CC BY 4.0)
    # https://commons.wikimedia.org/wiki/File:Nycticorax_nycticorax_457953189.jpg
    # Raise the tail and mantle together. Avoid bending the tarsus or dragging
    # the heel toward the tail when raising the otherwise low rump.
    shoulder = smooth(.034, -.079, z)
    back = .025 * shoulder * smooth(-.048, -.022, y)
    back += (.025 - back) * smooth(-.036, -.077, z)
    mantle = .016 * smooth(-.015, .016, y) * smooth(-.061, -.012, z) * smooth(.032, .012, z)
    back += np.minimum(mantle, .52 * np.maximum(.048+.36*z-y-back, 0.))
    back += .006 * smooth(-.006, .016, y) * smooth(-.037, -.003, z) * smooth(.026, .011, z)
    back += .0040*np.exp(-((z-.007)/.011)**2)*smooth(.008, .024, y)
    back -= .0024*np.exp(-((z-.016)/.005)**2)*smooth(-.012, .022, y)
    target[:, 1] += back
    target[:, 1] -= DROP*shin
    # The folded primary tips approach the end of the short, square tail.
    outer = smooth(-.031, -.067, z) * flight_feathers
    target[:, 2] -= .009*outer
    target[:, 1] -= .004*outer
    return target


# Register the skinned profile against ramidos' 960-pixel side view. Horizontal
# coordinate goes from the bill towards the tail, vertical goes down. Residuals
# follow the crown, shoulder coverts, lower mandible and tucked breast.
_CROWN = PchipInterpolator([137, 170, 205, 231, 255, 277, 296, 317, 347, 379, 411,
                            443, 481, 530, 598, 666, 732, 817],
                           [3, 3, 6, 6, 0, 1, 1, -1, 0, -1, 7, -2, -5, -3, 7, 4, -1, 0])
_BREAST = PchipInterpolator([295, 312, 330, 340, 354, 369, 387, 408, 437, 475, 530],
                            [0, -4, -3, -10, -12, -9, 5, 7, -15, -13, 0])


def _registered(v, leg, feather, secondaries):
    pixel = 698./.15666
    x, y, z = v.T
    u, h = 490.-z*pixel, 399.-y*pixel
    crown = _CROWN(np.clip(u, 137., 817.))
    top = smooth(256., 186., h)*smooth(222., 279., u) + smooth(280., 226., u)
    top += (1.-top)*smooth(464., 324., h)*smooth(438., 552., u)
    # Keep the culmen convex, increase depth under the gape and blend the
    # feathered chin back into the chest, which is well behind the lores.
    lower = smooth(174., 263., u)*smooth(308., 262., u)*smooth(228., 263., h)
    dy = top*crown + 9.*lower + 3.*smooth(265., 284., h)*smooth(264., 170., u)
    dx = 48.*smooth(237., 363., h)*smooth(510., 371., h)*smooth(568., 324., u)
    dx *= smooth(223., 275., u)
    dx += 13.*smooth(231., 281., h)*smooth(335., 278., h)*smooth(241., 280., u)*smooth(361., 286., u)
    # Raise the keel into the folded wing. Leave the planted claws untouched.
    belly = smooth(242., 424., h)*smooth(530., 440., h)
    belly *= smooth(275., 382., u)*smooth(747., 485., u)
    dy -= 54.*belly
    dy -= 24.*np.exp(-((u-387.)/82.)**2)*smooth(279., 373., h)*smooth(480., 437., h)
    # Bring the primary tips over the end of the short tail.
    outer = smooth(606., 772., u)*smooth(333., 405., h)
    dy += 12.*outer*feather
    dx += (23.+11.*smooth(396., 448., h))*outer*feather
    # Curve the distal primary tips over the tail and close the gap under
    # the shoulder, retaining the tail's attachment and final silhouette.
    coverts = smooth(345., 459., u)*smooth(695., 510., u)*smooth(255., 385., h)
    dy += feather*(35.*coverts+7.*smooth(604., 730., u)*smooth(436., 377., h))
    tail = smooth(732., 819., u)*(~feather)
    dy -= tail*(11.*smooth(450., 475., h))
    dx -= tail*(1.+18.*smooth(.0055, .014, abs(x)))
    # Each hock lies behind its ankle, with a slightly different lean.
    # Feathering covers the upper thigh. The ankle and foot retain grip.
    side = np.tanh(x/.006)
    hock = smooth(410., 501., h)*smooth(661., 502., h)
    lift = smooth(414., 492., h)*smooth(604., 506., h)
    dx += leg*((-18.-18.*side)*hock - 17.*smooth(371., 427., h)*smooth(508., 414., h))
    dy += leg*(21.*lift-13.*side*lift)
    keel = smooth(.016, .004, abs(x))*smooth(240., 290., h)*smooth(543., 455., h)
    dy += _BREAST(np.clip(u+dx, 295., 530.))*keel
    # Blend the lower mandible into the throat without moving the tip.
    chin = smooth(240., 266., h+dy)*smooth(299., 276., h+dy)
    dy += (4.8*np.exp(-((u+dx-258.)/27.)**2) - 5.9*np.exp(-((u+dx-304.)/15.)**2))*chin
    dy -= 4.85*smooth(137., 208., u)*smooth(268., 212., u)
    # In the Brooklyn portrait the cap sits slightly higher above the
    # red iris than in the crouched profile. Add loft to the central
    # feather rows and let the lateral rows roll towards the brow.
    hood = smooth(204., 168., h+dy)*smooth(236., 313., u)*smooth(435., 381., u)
    hood *= smooth(.017, .005, abs(x))
    dy -= (3.6 + 2.35*np.exp(-((u-341.)/52.)**2))*hood
    # Let the inner flight feathers reach almost to the primary tips and
    # tuck the small shoulder coverts underneath the mantle.
    fold = secondaries*smooth(585., 747., u+dx)
    dx += 68.*fold
    dy += 31.*fold
    shoulder = smooth(667., 519., u+dx)*smooth(406., 246., h+dy)*feather
    flank = smooth(.013, .033, abs(x))*smooth(262., 399., h+dy)*smooth(484., 424., h+dy)
    return v - np.column_stack((x*pixel*(.245*shoulder+.074*flank), dy, dx))/pixel


def _coverts(normal, p, piece, leg):
    # Folded covert cards follow a common convex surface. Blend their split
    # edge normals towards that surface, retaining the original face winding.
    x, y, z = p.T
    mask = smooth(.005, .017, abs(x))*smooth(.024, .006, z)*smooth(-.028, -.001, y)
    if piece == 'feather':
        mask = np.maximum(mask, .83*smooth(.006, .019, abs(x)))
    n = np.column_stack((np.sign(x), (y-.014)/.052, (z+.012)/.086))
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1.e-6)
    normal /= np.linalg.norm(normal, axis=1, keepdims=True)
    n *= np.where((n*normal).sum(axis=1)<0., -1., 1.)[:, None]
    normal += (.82*mask[:, None])*(n-normal)
    if piece == 'body':
        # The keel and upper thigh used to face in opposite directions
        # after tucking the neck. Keep their normals on the convex contour.
        front = smooth(.018, .010, abs(x))*smooth(.043, .032, z)*smooth(-.078, -.047, z)
        front *= smooth(.032, .021, y)*smooth(-.014, -.008, y)*(~leg)
        keel = np.column_stack((x/.062, (y-.031)/.030, (z+.068)/.098))
        keel /= np.maximum(np.linalg.norm(keel, axis=1, keepdims=True), 1.e-6)
        normal += (.91*front[:, None])*(keel-normal)
        thigh = leg*smooth(-.025, -.007, y)*smooth(.023, .018, abs(x))
        radial = np.column_stack(((x-.013*np.sign(x))/.018, np.full_like(x, -.36), .72+z*13.))
        radial /= np.linalg.norm(radial, axis=1, keepdims=True)
        normal += (.87*thigh[:, None])*(radial-normal)
    return normal


def fit(original, design, donor):
    model = deepcopy(original)
    sculpt(model, HeronSurface(original, donor, design.shape))
    perch = clip(model, 'perch', np.zeros(1), [89, 176])
    joints = model.g['skins'][0]['joints']
    before = global_pose(model, perch)[0, joints] @ inverse_bind(model)
    after = _joints(model, perch, donor)
    for piece, a, _ in model.parts():
        # Solve the skinned target back into bind space. This preserves the
        # current motion weights, including the lower leg and tongue blends.
        v, n = skin(model, a, before)
        flight = (piece == 'feather') & ~np.isin(model.view(a['JOINTS_0']), np.arange(98,105)).any(1)
        goal = _silhouette(v, flight)
        jac = np.stack([(_silhouette(v+d, flight)-_silhouette(v-d, flight))/2.e-6
                        for d in np.eye(3)*1.e-6], axis=1)
        if np.min(np.linalg.det(jac)) < .3:
            raise ValueError('Night heron invalid neck or leg warp')
        normal = np.linalg.solve(jac, n[..., None])[..., 0]
        ids = model.view(a['JOINTS_0'])
        main = ids[np.arange(len(ids)), model.view(a['WEIGHTS_0']).argmax(axis=1)]
        names = [model.g['nodes'][joints[i]]['name'] for i in main]
        leg = np.asarray([n.endswith(('_Thigh', '_Calf')) for n in names])
        secondary = np.asarray(['_Secondaries_' in n or '_Humerals_' in n for n in names]) & flight

        def register(p):
            return _registered(p, leg, flight, secondary)

        jac = np.stack([(register(goal+d)-register(goal-d))/2.e-6 for d in np.eye(3)*1.e-6], axis=1)
        if np.linalg.det(jac).min() <= 0:
            raise ValueError('Night heron invalid static profile')
        goal = register(goal)
        normal = np.linalg.solve(jac, normal[..., None])[..., 0]
        normal = _coverts(normal, goal, piece, leg)
        mat = blend(model, a, after)
        local = np.linalg.solve(mat[:, :, :3], (goal-mat[:, :, 3])[..., None])[..., 0]
        normal = np.linalg.solve(mat[:, :, :3], normal[..., None])[..., 0]
        model.view(a['POSITION'])[:] = local
        model.view(a['NORMAL'])[:] = normal / np.linalg.norm(normal, axis=1, keepdims=True)
        bounds(model, a)
        if not np.allclose(skin(model, a, after)[0], goal, atol=1.e-7):
            raise ValueError('Night heron pose did not survive skinning')
    return model


def _check_profile(model, body, mat):
    # Adult side view credited above, measured on the 960 x 791 photograph.
    # Image coordinates: bill (137,302), iris (298,213), crown y=161,
    # tail (835,453), support y=679. All lengths share the bill-to-tail span.
    photo = np.array([679-161, 679-213, 298-137, 302-213, 679-453, 213-161]) / (835-137)
    parts = {name: skin(model, a, mat)[0] for name, a, _ in model.parts() if name != 'body'}
    tip = body[np.argmax(body[:, 2])]
    tail = parts['feather'][np.argmin(parts['feather'][:, 2])]
    eye = parts['teeth'][parts['teeth'][:, 0] > .006].mean(axis=0)
    crown = body[:, 1].max()
    actual = np.array([crown + PERCH_HEIGHT, eye[1] + PERCH_HEIGHT, tip[2] - eye[2],
                       eye[1] - tip[1], tail[1] + PERCH_HEIGHT, crown - eye[1]]) / (tip[2] - tail[2])
    if not np.allclose(actual, photo, rtol=0., atol=.015):
        raise ValueError(f'Night heron profile differs from reference: {actual} vs {photo}')
    print(f'PASS night heron crown, eye, bill dx/dy, tail, cap: {actual.round(4)}')


def check_strike(model, world):
    """Read actual skinned vertices, including the embedded tongue and toes."""
    body = next(a for name, a, _ in model.parts() if name == 'body')
    vertices = model.view(body['POSITION'])
    tip = np.argmax(vertices[:, 2])
    toes = vertices[:, 1] < -.066
    m = world[:, model.g['skins'][0]['joints']] @ inverse_bind(model)
    points = np.stack([skin(model, body, mat)[0] for mat in m])
    _check_profile(model, points[0], m[0])
    if not toes.any() or not np.allclose(points[:, toes], points[0, toes], atol=1.e-6):
        raise ValueError('Night heron claws move during strike')
    height = points[:, tip, 1] + PERCH_HEIGHT
    if not (58 <= height.argmin() <= 63 and -.008 < height.min() < -.002
            and height[0] > .06 and points[height.argmin(), tip, 2] > .06):
        raise ValueError('Night heron strike misses waterline')
    if np.ptp(world[60, [42, 76], 0, 3]) < .08:
        raise ValueError('Night heron wings did not open')
    print(f'PASS night heron water contact {-height.min()*1000:.2f} mm below surface at template scale')
