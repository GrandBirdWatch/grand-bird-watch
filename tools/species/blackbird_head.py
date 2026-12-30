"""Facial proportions of an adult Chinese blackbird on the robin mesh.

Coordinates in mm, with the sight line from the eye centre to the bill tip
as the longitudinal axis. Profile traced on Sun Jiao's Wuhan side view
(see docs/MotionReferences.zh-CN.md), checked against the Zhengzhou male.
"""
import numpy as np
from scipy.interpolate import PchipInterpolator

from sculpt import lerp, smooth


# Robin after the coarse rest-frame transformation. Symmetric about X=0.
EYE = np.array([0., 51.10, 37.87])
PITCH = .101
C, S = np.cos(PITCH), np.sin(PITCH)
AXES = np.array([[1., 0., 0.], [0., C, -S], [0., S, C]])


def _curve(points):
    x, y = np.array(points, float).T
    p = PchipInterpolator(x, y)
    return lambda t: p(np.clip(t, x[0], x[-1]))


# Eye-to-tip length 29.28. The upper mandible meets the frontal feathers
# in a shallow saddle before rising again above the nares.
_crown = _curve([(-26, -10.4), (-21.8, -3.94), (-18.5, .97), (-15.8, 3.56),
                 (-12.8, 5.56), (-9, 7.03), (-4.7, 7.67), (-.53, 7.61),
                 (3, 7.09), (6.46, 5.59), (9.79, 4.1), (11.67, 3.39),
                 (13.97, 3.34), (17.38, 3.54), (21.4, 3.28), (24.56, 2.69),
                 (27.02, 1.74), (28.4, .92), (29.28, 0)])
_gape = _curve([(4.36, -3.85), (7.34, -2.73), (10.74, -1.76), (13.55, -1.16),
                (16.33, -.77), (21.36, .17), (24.67, .38), (26.85, .29), (29.28, 0)])
_chin = _curve([(3.15, -14.98), (5.78, -9), (9.84, -4.72), (12.74, -3.36),
                (16.11, -2.66), (20.01, -2.03), (23.94, -1.18), (26.86, -.54),
                (28.49, -.18), (29.28, 0)])
# Stations along the original sagittal contour and edges of both mandibles.
_roof = _curve([(-25.77, -11.6), (-22.52, -7.03), (-19.82, -2.14),
                (-18.5, .65), (-16.31, 3.37), (-13.57, 4.81), (-8.86, 6.35),
                (-3.41, 7.34), (1.58, 7.3), (5.67, 6.91), (8.66, 6.51),
                (11.26, 5.94), (12.69, 5.26), (13.29, 4.61), (15.51, 4.23),
                (18.92, 3.73), (22.03, 3.16), (24.62, 2.62), (27.38, 1.85),
                (28.62, 1.06), (29.28, 0)])
_edge = _curve([(7.9, -1.6), (9.27, -1.18), (10.52, -.77), (12.58, -.36),
                (15.39, -.04), (18.55, .18), (21.26, .36), (24.11, .44),
                (26.75, .55), (28.33, .28), (29.28, 0)])
_floor = _curve([(10.62, -13.84), (12.41, -7.82), (14.98, -3.68), (17.99, -2.54),
                 (21.47, -2.04), (24.12, -1.45), (26.94, -.50), (28.4, -.01)])


# Compensation for the slight head roll, the nape bend of the posed four
# cervical joints, and the transition from the crop to the lower mandible.
_poll = _curve([(-27., 0.), (-17., .32), (-12., .58), (-6., .69), (.3, .43),
                (3.8, .25), (8., .17), (12., .35), (21., .18), (29., 0.)])
_nape = _curve([(-56., 0.), (-44., 1.1), (-32., 7.6), (-28., 8.5), (-25.7, 7.45),
                (-22.5, 3.94), (-19.82, 1.59), (-18.5, .71), (-16.31, .80),
                (-13.57, .69), (-9., .3), (0., 0.)])
_throat = _curve([(-36., 0.), (-28., 2.15), (-21., 2.95), (-18., 2.42),
                  (-14., 1.15), (-10., .91), (-7.8, .55), (-4.1, .72), (-1.8, 0.)])


def face(points):
    """Blend around the socket, leave the soft throat distinct from the bill."""
    x, h, z = ((points - EYE) @ AXES.T).T
    # Bring the feather boundary forward of the gape, rounding the lores.
    chin = smooth(-2., -9., h) * smooth(-31., -17., h)
    fore = smooth(2.9, 12.8, z)
    forward = z - 1.63 * fore * smooth(18.6, 12., z) * smooth(-35., -17., h)
    forward -= (3.5 + 1.9*smooth(-7., -13., h)) * chin * smooth(-7., 11., z) * smooth(17., 10., z)
    # Use the same map on both lip edges and the tongue to avoid tearing the
    # gape when the jaws are closed. Fade the correction at the throat.
    edge = _edge(z)
    roof = _roof(z)
    wh = smooth(-.5, 4.2, h) * smooth(4., 7., z)
    wh += (1. - wh) * smooth(7., 12., z) * smooth(edge, np.maximum(edge+.24, roof), h)
    wh = np.maximum(wh, smooth(6., 1., z) * smooth(roof-5.8, roof, h))
    wh *= smooth(-26., -17., z) * smooth(17., 6., abs(x))
    wl = smooth(edge, np.minimum(edge-.35, _floor(z)), h) * smooth(7., 14., z)
    wl *= smooth(-16., -7., h)
    beak = smooth(3.4, 8.5, z) * smooth(-10., -2., h)
    dh = (_crown(forward)-roof)*wh + (_gape(forward)-edge)*beak*(1.-wh)*(1.-wl)
    jaw_axis = np.interp(z, [10.62, 12.41, 14.98, 17.99], [4., 8., 13.94, 17.95])
    jaw_axis = np.where(z > 17.99, forward, jaw_axis)
    dh += (_chin(jaw_axis)-_floor(z))*wl
    # Round the orbital rim, flattening the aperture a little vertically.
    socket = smooth(6.4, 3.3, np.hypot(z, h)) * smooth(5., 8., abs(x))
    dh -= .125*h*socket
    forward += .035*z*socket
    cheek = smooth(3., 8., z) * smooth(14., 10., z) * smooth(-9., -2., h)
    width = x * (1. + .065*cheek - .07*smooth(13., 17., z))
    # Space the two ridges of the crown half a station apart. The lateral
    # section should fall away gradually from the culmen, then round into
    # the eye socket. Leave the eyelid, upper lip and nares alone.
    top = h + dh
    arc = smooth(-23., -15., z)*smooth(13.5, 7., z)*smooth(10., 4., abs(x))
    arc *= smooth(-2.46, -.15, top-_crown(forward))
    second = smooth(1.2, 4.2, abs(x))*smooth(7.5, 4.5, abs(x))
    forward += 1.98*second*arc
    radius = 1. - .62*smooth(4., 12., z)
    top += .57*arc*(_crown(forward)-.013*(x/radius)**2-top)
    top += _poll(z)*smooth(roof-3.7, roof, h)*smooth(14., 3., abs(x))
    forward -= _nape(z)*smooth(-43., -14., h)*smooth(20., 2., abs(x))
    forward -= _throat(h)*smooth(-4., 7., z)*smooth(16., 9., z)*smooth(12., 4., abs(x))
    # Distribute the curve of the throat between the centre and lateral
    # rows. The feather at the angle of the lower mandible hides its base.
    tip = smooth(3., 9., z)*smooth(16., 12.5, z)*smooth(5., 1., abs(x))
    top += tip*(1.2*smooth(-13., -8., h)*smooth(-3.5, -7.6, h)
                + .86*smooth(-19., -13.8, h)*smooth(-10., -14., h))
    return np.column_stack((width, top, forward)) @ AXES + EYE


def finish(model):
    """Apply the same deformation to both meshes, preserving split normals."""
    for name, a, _ in model.parts():
        if name not in ('body', 'teeth'):
            continue
        pos, normal = model.view(a['POSITION']), model.view(a['NORMAL'])
        src = pos.astype(float)*1000.
        local = (src-EYE) @ AXES.T
        mask = (local[:, 1] > -43.) & (local[:, 2] > -56.) & (abs(local[:, 0]) < 20.)
        p = src[mask]
        jac = np.stack([(face(p+d)-face(p-d))/.01 for d in np.eye(3)*.005], axis=1)
        if np.min(np.linalg.det(jac)) <= 0:
            raise ValueError('Folded blackbird face')
        n = np.linalg.solve(jac, normal[mask, :, None])[:, :, 0]
        normal[mask] = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1.e-8)
        pos[mask] = face(p)*.001
        model.g['accessors'][a['POSITION']].update(min=pos.min(0).tolist(), max=pos.max(0).tolist())


def pigment(points, inlay, jaw, fine, male, female):
    x, h, z = np.moveaxis((points - EYE) @ AXES.T, 2, 0)
    x = abs(x)
    fine = np.clip(fine, -36., 36.)
    # Faint cold highlights on the nape, warm slate cheek and black lores.
    head = smooth(-22., -5., h) * smooth(-27., -18., z)
    plumage = lerp([46, 45, 49], [38, 42, 48], smooth(-6., 3., h))
    lores = smooth(-2., 7., z) * smooth(-6., -1., h)
    plumage = lerp(plumage, [29, 27, 26], lores)
    ear = np.hypot((z+5.1)/4.2, (h+.48-.27*(z+4.6))/1.29)
    plumage = lerp(plumage, [64, 64, 67], smooth(1.32, .1, ear))
    strands = np.clip(1. + .011 * fine, .67, 1.39)
    male = lerp(male, plumage*strands[..., None], head)
    # Short feather points overlap the bill at the sides. The yellow
    # commissure runs back below the eye considerably beyond the nostril.
    line = h - _gape(z)
    base = 10.98 + .33*h - .08*x + .012*fine
    base -= 1.56*smooth(2.6, .18, abs(line))
    base -= 1.3*smooth(-.1, -1.68, line)
    bill = smooth(-.42, .68, z-base) * smooth(-6.25, -4.05, h) * smooth(1.3, .94, h-_crown(z))
    bill *= smooth(8., 5.1, x) * smooth(4.2, 5.6, z)
    lip = smooth(4., 5., z) * smooth(.47, .11, abs(line+.025+.002*fine))
    lip *= smooth(.8, 2.7, x) * smooth(14., 7., z)
    nostril = np.hypot((z-15.32) / 1.46, (h-1.16-.24*(z-15.32)) / .63)
    shaft = .47*np.sin(13.*h - 1.3*z) + .28*np.sin(8.*x+4.6*h+.5*z)
    striae = .0041*fine+.039*shaft
    keratin = np.clip(.048*fine + .32*np.sin(7.*h+2.4*x+.23*z), -1., 1.)
    lower = np.maximum(smooth(.25, -.18, line), smooth(.33, .8, jaw))
    # The landmarked eye is a little wider than high. Paint a continuous
    # oval over the polygonal opening instead of tracing the UV islands.
    u = z-.126
    v = h+.112*u-.018*u*u
    r = np.hypot(u/3.32, v/2.82)
    outer = smooth(1.097, .943, r + .0006*fine) * smooth(5., 8., x)
    inner = smooth(.904, .778, r - .032*smooth(3., -3., u) - .029*smooth(2., -2., v))
    iris = inlay & (x > 5.)
    for sex, colour in enumerate((male, female)):
        upper = lerp([225, 167, 91], [240, 202, 150], smooth(.1, 3.5, line))
        bottom = lerp([196, 131, 54], [244, 175, 54], smooth(-2.6, -.25, line))
        if sex:
            upper = lerp([156, 103, 52], [93, 68, 52], smooth(.1, 3.5, line))
            bottom = lerp([138, 85, 46], [198, 130, 62], smooth(-2.6, 0., line))
        horn = lerp(upper, bottom, lower)
        horn = lerp(horn, [110, 84, 64], .91*smooth(20.5, 29., z + 1.44*keratin))
        horn *= np.clip(1. + striae, .81, 1.16)[..., None]
        horn = lerp(horn, [104, 63, 30], .72*smooth(.24, .018, abs(line))*smooth(7., 15., z))
        horn = lerp(horn, [254, 197, 118], .91*smooth(1.55, .95, nostril))
        horn = lerp(horn, [188, 94, 17] if not sex else [92, 50, 28],
                    smooth(1.12, .48, nostril)*smooth(.32, 1.2, x))
        internal = smooth(480., 492., np.indices(z.shape)[0]) * smooth(4., 9., z)
        horn = lerp(horn, [142, 78, 57], internal)
        colour[:] = lerp(colour, horn, bill)
        colour[:] = lerp(colour, [239, 187, 66] if not sex else [184, 116, 57], lip)
        ring = lerp([163, 125, 46], [225, 194, 87], smooth(-2., 2.3, u+.54*v))
        if sex:
            ring = ring * [.81, .71, .75]
        globe = lerp([6, 7, 10], [35, 28, 21], smooth(.29, .55, r)*smooth(1., .74, r))
        sky = smooth(1., .20, np.hypot((u+.9)/2.05, (v-1.22)/.94))
        globe = lerp(globe, [105, 126, 149], .70*sky)
        colour[:] = lerp(colour, lerp(ring, globe, inner), np.maximum(outer, iris*inner))
        colour[inlay & ~iris] = [153, 76, 66]
    return male, female
