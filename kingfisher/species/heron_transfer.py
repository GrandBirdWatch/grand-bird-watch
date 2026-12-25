"""Project the tricolored heron's bind mesh and neck curve onto the game clip rig.

Cross sections use actual triangle intersections in millimetres. The shared
deformation applies to all render parts, including the eye and jaw inserts.
"""
import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.ndimage import gaussian_filter1d

from rig import global_pose, pose
from sculpt import smooth


def _mesh(model, part, shape=None):
    mesh, = [m for m in model.g['meshes'] if f'_{part}_00' in m['name']]
    primitive, = mesh['primitives']
    a = primitive['attributes']
    v = model.view(a['POSITION']).astype(float)*1000.
    if shape is not None:
        v = shape(v)
    names = np.array([model.g['nodes'][j]['name'] for j in model.g['skins'][0]['joints']])
    ids = model.view(a['JOINTS_0'])
    dominant = names[ids[np.arange(len(v)), model.view(a['WEIGHTS_0']).argmax(axis=1)]]
    return v, model.view(primitive['indices']).reshape(-1, 3), dominant


def _sections(mesh, axis, cuts, region=None):
    v, triangles, _ = mesh
    if region is not None:
        triangles = triangles[region[triangles].all(1)]
    # Intersect each mesh edge once per section. Bounds preserve curvature
    # between sparse feather tips where nearest-vertex sampling is unstable.
    a = v[triangles].reshape(-1, 3)
    b = v[np.roll(triangles, 1, axis=1)].reshape(-1, 3)
    keep = [i for i in range(3) if i != axis]
    result = []
    for cut in cuts:
        hits = (a[:, axis] < cut) & (b[:, axis] >= cut)
        step = b[hits] - a[hits]
        pts = a[hits] + step*((cut-a[hits, axis])/step[:, axis])[:, None]
        if not len(pts):
            raise ValueError(f'Empty heron mesh section at {cut} on axis {axis}')
        result.append([*pts[:, keep].min(0), *pts[:, keep].max(0)])
    return np.asarray(result)


def _profile(x, delta):
    curve = PchipInterpolator(x, gaussian_filter1d(delta, .85, axis=0))
    return lambda points: curve(np.clip(points, x[0], x[-1])).T


def _torso(mesh):
    return np.char.startswith(mesh[2], 'SKEL_Spine') | np.char.startswith(mesh[2], 'SKEL_Tail')


def _leg(mesh):
    return np.isin(mesh[2], ('SKEL_L_Thigh', 'SKEL_L_Calf', 'SKEL_L_Foot'))


class HeronSurface:
    def __init__(self, original, donor, shape):
        self.shape = shape
        native = _mesh(donor, 'body')
        body = _mesh(original, 'body', shape)
        # Shorten the fishing spear and broaden the crown for Nycticorax.
        # Register the occiput, forehead, gape, and tip independently.
        z = np.linspace(20., 77., 40)
        dz = np.interp(z, [20., 31., 44., 50., 77.], [208., 283., 352., 403., 686.])
        h = _sections(native, 2, dz, native[0][:, 1] > 650.)
        b = _sections(body, 2, z, body[0][:, 1] > 28.)
        half_width = h[:, 2] * (.36-.12*smooth(44., 68., z))
        roof = 57.5 + (h[:, 3]-813.)*.17 - 1.6*smooth(48., 77., z)
        floor = roof - (h[:, 3]-h[:, 1]) * .205
        self.head = _profile(z, np.column_stack((half_width/b[:, 2]-1., roof-b[:, 3],
                                                  floor-b[:, 1], b[:, 1], b[:, 3])))

        # The extra scapular mesh on the large bird defines the outer mantle.
        # Transfer this layer to the back of the compatible three-slot body.
        z = np.linspace(-49., 9., 30)
        dz = np.interp(z, [-49., -25., -6., 9.], [-264., -104., 18., 142.])
        s = _sections(_mesh(donor, 'scapulars'), 2, dz)
        h = _sections(native, 2, dz, _torso(native))
        b = _sections(body, 2, z, _torso(body))
        self.trunk = _profile(z, np.column_stack((s[:, 2]*.17/b[:, 2]-1.,
                                                  s[:, 3]*.132-15.-b[:, 3],
                                                  h[:, 1]*.132-18.-b[:, 1], b[:, 1], b[:, 3])))

        # Remap primary and secondary chords across the outstretched wing.
        x = np.linspace(31., 139., 27)
        dx = np.interp(x, [31., 55., 105., 139.], [237., 555., 881., 1163.])
        h = _sections(_mesh(donor, 'feather'), 0, dx)
        b = _sections(_mesh(original, 'feather', shape), 0, x)
        # Sweep the far tips toward the leading edge so the narrower folded
        # primaries lie along the tail rather than crossing its upper margin.
        sweep = 11.*smooth(87., 137., x)
        self.wing = _profile(x, np.column_stack((h[:, 0]*.145-29.-b[:, 0],
                                                 h[:, 2]*.112-13.-b[:, 2],
                                                 h[:, 1]*.164-5.+sweep-b[:, 1],
                                                 h[:, 3]*.112+sweep-b[:, 3], b)))

        # Keep the toe spread at the contact patch but use the heron's
        # slimmer tarsus and its distinct flare just under the hock.
        y = np.linspace(-58., -20., 25)
        dy = np.interp(y, [-58., -33., -20.], [-589., -293., -175.])
        h = _sections(native, 1, dy, _leg(native))
        b = _sections(body, 1, y, _leg(body))
        ratio = .155*(h[:, 2:]-h[:, :2])/(b[:, 2:]-b[:, :2])
        self.leg = _profile(y, np.column_stack((ratio-1., (b[:, 2:]+b[:, :2])*.5)))

    def __call__(self, points):
        v = self.shape(points)
        x, y, z = v.T.copy()
        side = np.abs(x)
        width, upper, lower, bottom, top = self.head(z)
        mask = smooth(18., 28., z)*smooth(24., 38., y)
        v[:, 0] += .62*x*width*mask
        v[:, 1] += .76*mask*((1.-smooth(bottom, top, y))*lower*smooth(43., 50., z)
                              + smooth(bottom, top, y)*upper)
        width, upper, lower, bottom, top = self.trunk(z)
        mask = smooth(-56., -36., z)*smooth(19., 5., z)*smooth(30., 18., side)
        mask *= smooth(-37., -24., y)*smooth(44., 30., y)
        v[:, 0] += .45*x*width*mask
        v[:, 1] += mask*(.65*lower*(1.-smooth(bottom, top, y))+.55*upper*smooth(bottom, top, y))

        low, high, rear, front, y0, z0, y1, z1 = self.wing(side)
        mask = smooth(27., 42., side)
        v[:, 1] += .65*mask*(low+(high-low)*smooth(y0, y1, y))
        v[:, 2] += .55*mask*(rear+(front-rear)*smooth(z0, z1, z))
        w, d, cx, cz = self.leg(y)
        mask = smooth(-54., -49., y)*smooth(-16., -27., y)*smooth(-24., -16., z)
        mask *= smooth(25., 21., side)*smooth(8., 12., side)
        v[:, 0] += .77*mask*w*(side-cx)*np.sign(x)
        v[:, 2] += .77*mask*d*(z-cz)
        return v


def compressed_neck(donor):
    """Sample the nine-segment S curve at the four smaller cervical joints."""
    names = {n['name']: i for i, n in enumerate(donor.g['nodes'])}
    chain = [names[f'SKEL_Neck{i}'] for i in range(9)] + [names['SKEL_Head']]
    yz = global_pose(donor, pose(donor)[1][None])[0, chain, 1:3, 3]
    arclength = np.r_[0., np.cumsum(np.linalg.norm(np.diff(yz, axis=0), axis=1))]
    u = np.array([0., .25, .51, .76])
    curve = PchipInterpolator(arclength/arclength[-1], yz)(u)
    residual = curve - (yz[0] + u[:, None]*(yz[-1]-yz[0]))
    return residual * [.037, .083]
