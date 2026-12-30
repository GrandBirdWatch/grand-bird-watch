"""Stop-and-go foraging on level ground. The controller moves the root."""
import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.spatial.transform import Rotation

from rig import global_pose, pose
from sculpt import smooth


# wudong.mp4, 24 Hz, zero-based. In F114–139 alternating legs pass under
# a lowered breast. F481–494 shows the side of the bird before the stop
# at F495. F628–649 is followed by a long watch. At F705–713 the bird
# drops its head below the tail despite moving uphill. Keep the turns of
# the head but straighten the path and compress the longer waits.
WALK_SECONDS = 300 / 60
# First and last motion sample, alternating footfalls, unscaled metres.
_RUNS = ((12, 54, 6, .200), (116, 164, 7, .236), (234, 270, 5, .164))
# Folded legs sit ahead of the belly. Centre the ankles beneath the
# raised pelvis, staggering the two feet when stationary.
_STANCE = (-.006, -.016)
WALK_METRES = sum(run[3] for run in _RUNS)

# End frame, then (push, plant, steps, metres) for each bout. Only switch
# clips on the common two-foot stance. Coordinates are at model scale.
PATTERNS = {
    '': (300, _RUNS),
    'dash': (96, ((11, 41, 4, .123),)),                       # F481–495
    'watch': (207, ((13, 67, 7, .232),)),                    # F628–649, watch to F696
    'double': (150, ((11, 46, 5, .158), (78, 104, 4, .113))),
    'search': (276, ((12, 74, 8, .265), (183, 220, 5, .158))),  # F114–139, F705–713
}


def _observations(pattern):
    # Measured behaviour: settle before pushing off, brake low, then lift
    # the head. Gaze turns occur between fixations on planted feet.
    end, runs = PATTERNS[pattern]
    poses = [(0, 0, 0, 0, 0, 0, 0)]
    for i, (start, plant, _, _) in enumerate(runs):
        side = -1 if (pattern in ('dash', 'double')) ^ bool(i) else 1
        down = pattern == 'search' and i == 1
        poses.extend([
            (start-9, 4, 10, 5, 4, -2*side, 0),
            (start, 34, 70, 17, 35, 0, 0),
            ((start+plant)//2, 40 if down else 35, 94 if down else 73,
             51 if down else 19, 41 if down else 37, 2*side, -side),
            (plant, 33, 67, 14, 34, 0, 0),
            (plant+5, 17, 28, -3, 21, 7*side, side),
            (plant+10, 8, 10, -9, 10, 14*side, 2*side),
        ])
    poses.extend({
        'dash': [(60, 9, 13, -6, 10, -15, -2), (65, 10, 17, -3, 9, 6, 1),
                 (83, 9, 15, -4, 9, 6, 1)],
        'watch': [(96, 8, 11, -7, 10, 14, 2), (102, 10, 16, -3, 12, -11, -2),
                  (137, 10, 16, -3, 11, -11, -2), (143, 7, 10, -8, 9, 4, 0),
                  (192, 7, 9, -9, 9, 4, 0)],
        'double': [(59, 9, 12, -7, 10, -14, -2), (127, 10, 12, -7, 11, 14, 2),
                   (133, 13, 23, 2, 12, -6, -1), (140, 13, 23, 2, 12, -6, -1)],
        'search': [(100, 9, 12, -6, 11, 14, 2), (105, 14, 23, 2, 14, -18, -3),
                   (133, 14, 23, 2, 14, -18, -3), (139, 11, 15, -4, 11, 9, 1),
                   (166, 10, 15, -4, 11, 9, 1), (245, 10, 15, -4, 10, -13, -2),
                   (251, 11, 18, -2, 10, 8, 1), (263, 11, 18, -2, 10, 8, 1)],
    }[pattern])
    poses.append((end, 0, 0, 0, 0, 0, 0))
    return np.array(sorted(poses))


def _progress(f, start, end, count):
    # Linear speed ramp over one step at either end. Clamping before
    # evaluation makes every stationary sample exactly identical.
    s = np.clip((f - start) * count / (end - start), 0., count)
    return np.where(s < 1., .5 * s**2,
                    np.where(s > count - 1., count - 1. - .5 * (count - s)**2,
                             s - .5)) / (count - 1.)


def travel(t, pattern=''):
    """Normalized root progress with independent acceleration and braking."""
    end_frame, runs = PATTERNS[pattern]
    f = np.asarray(t) * end_frame
    return sum(length * _progress(f, start, end, count)
               for start, end, count, length in runs) / sum(run[3] for run in runs)


def _unit(v):
    return v / np.linalg.norm(v, axis=-1, keepdims=True)


def _align(start, end):
    """Shortest arc taking a resting limb segment to the solved direction."""
    a, b = _unit(start), _unit(end)
    return Rotation.from_quat(np.column_stack((np.cross(a, b), 1. + b @ a)))


def _foot_path(f, side, runs=_RUNS):
    # A planted foot has a constant world position. The next swing places
    # it ahead by half its coming support interval. End each bout with both
    # feet back under the pelvis before the head comes up.
    offset = np.zeros_like(f)
    lift = np.zeros_like(f)
    pitch = np.zeros_like(f)
    first = 0
    for start, end, count, length in runs:
        beats = np.linspace(start, end, count + 1)
        roots = length * _progress(beats, start, end, count)
        plants = np.r_[.5 * (roots[1:-2] + roots[2:-1]), length, length]
        # The ankle is behind the root in the fitted robin. Keeping stance
        # only at the ends overreaches by 11 mm on the running contacts,
        # pulling the thigh through the rump on alternate steps.
        plants[:-2] += .5 * sum(_STANCE)
        plants[-2:] += _STANCE[side]
        previous = _STANCE[side]
        distance = np.zeros_like(f)
        for j in range(side ^ first, count, 2):
            u = np.clip((f - beats[j]) / (beats[j+1] - beats[j]), 0., 1.)
            stride = plants[j] - previous
            distance += stride * smooth(0., 1., u)
            arc = np.sin(np.pi * u)**2
            height = .003 + .064 * stride
            lift += height * arc
            pitch += 1450. * height * np.sin(2. * np.pi * u) * arc
            previous = plants[j]
        offset += np.where((f > start) & (f < end),
                           distance - length * _progress(f, start, end, count), 0.)
        first ^= count % 2
    return offset, lift, pitch


def _step(q, rest, bind, thigh, path):
    """Solve hip and hock for a planted ankle. Preserve both bone lengths."""
    calf, foot = thigh + 1, thigh + 2
    hip, hock, ankle = rest[thigh:foot+1, :3, 3]
    dz, lift, pitch = path
    target = np.tile(ankle, (len(q), 1))
    # Flat bind claws extend 1.283 mm below the foot joint. The perch
    # pose supplied by the shared controller has the toes curled around it.
    target[:, 1] = lift - .052517
    target[:, 2] += dz
    axis = _unit(target - hip)
    d = np.linalg.norm(target - hip, axis=1)
    a, b = np.linalg.norm(hock - hip), np.linalg.norm(ankle - hock)
    if not np.all((abs(a - b) < d) & (d < a + b)):
        raise ValueError('Blackbird step exceeds leg reach')
    along = (a*a - b*b + d*d) / (2. * d)
    rest_axis = _unit(ankle - hip)
    pole = _unit(hock - hip - rest_axis * (rest_axis @ (hock - hip)))
    bend = _unit(pole - axis * (axis @ pole)[:, None])
    knee = hip + along[:, None] * axis + np.sqrt(a*a - along*along)[:, None] * bend
    upper = _align(hock - hip, knee - hip) * Rotation.from_matrix(rest[thigh, :3, :3])
    lower = _align(ankle - hock, target - knee) * Rotation.from_matrix(rest[calf, :3, :3])
    toes = Rotation.from_euler('x', pitch, degrees=True) * Rotation.from_matrix(bind[foot, :3, :3])
    pelvis = Rotation.from_matrix(rest[4, :3, :3])
    q[:, thigh] = (pelvis.inv() * upper).as_quat()
    q[:, calf] = (upper.inv() * lower).as_quat()
    q[:, foot] = (lower.inv() * toes).as_quat()


def ground_pose(model, q, t, seconds, stepping=False, runs=_RUNS):
    """Plant both feet on the same plane even at the entry and held frames."""
    result = q.copy()
    end = seconds * 60.
    f = np.asarray(t) * end
    rest = global_pose(model, q[:1])[0]
    rotations = pose(model)[1]
    bind = global_pose(model, rotations[None])[0]
    for side, thigh in enumerate((5, 20)):
        dz, lift, pitch = _foot_path(f, side, runs) if stepping else (np.zeros_like(f),) * 3
        _step(result, rest, bind, thigh, (dz + _STANCE[side], lift, pitch))
        toes = slice(thigh + 5, thigh + 15)
        result[:, toes] = rotations[toes]
    result[np.sum(q * result, axis=2) < 0.] *= -1.
    return result


def walk(model, q, t, pattern=''):
    """Complete bouts with a common flat entry and exit."""
    end_frame, runs = PATTERNS[pattern]
    result = ground_pose(model, q, t, end_frame / 60, stepping=True, runs=runs)
    f = np.asarray(t) * end_frame
    rest = global_pose(model, q[:1])[0]
    # Absolute pitch changes relative to the perch. Settle low before each
    # push. Only rise after braking. The last pass follows the stronger
    # downward glance at the end of the clip. Small, fast head saccades
    # alternate with longer fixations while the feet are planted.
    # frame, back, neck, bill, tail, head yaw, head tilt
    keys = _observations(pattern) if pattern else np.array([
        [  0,  0,  0,  0,  0,   0,  0],
        [  3,  2,  5,  6,  1,  -3,  0],
        [  9, 27, 59, 17, 27,  -1,  1],
        [ 12, 34, 71, 17, 36,   0,  0],
        [ 29, 35, 72, 19, 37,   1,  0],
        [ 45, 34, 69, 15, 36,  -2,  1],
        [ 54, 33, 67, 14, 35,  -3,  0],
        [ 59, 16, 25, -5, 24, -10, -2],
        [ 63, 10, 11, -8, 12, -14, -3],
        [ 68, 14, 23, -1, 13, -18, -3],
        [ 79, 14, 23, -1, 14, -18, -3],
        [ 83, 14, 24,  2, 14,  22,  3],
        [ 98, 14, 24,  2, 13,  22,  3],
        [103, 12, 22,  3, 12,   4,  0],
        [107, 13, 26,  8, 13,   3,  0],
        [114, 32, 67, 19, 30,  -1,  1],
        [116, 34, 71, 20, 36,  -1,  1],
        [137, 36, 74, 22, 37,   3,  0],
        [153, 34, 68, 14, 36,   1,  0],
        [164, 32, 66, 12, 35,   0,  0],
        [169, 18, 28, -3, 27,   9,  2],
        [174, 10, 12, -8, 11,  14,  2],
        [180, 12, 18, -4, 10,  14,  2],
        [193, 12, 18, -4, 11,  14,  2],
        [197, 13, 23,  5, 11, -18, -4],
        [203, 13, 24,  5, 12, -18, -4],
        [210, 12, 19, -2, 11,  -9, -1],
        [222, 12, 19, -2, 11,  -9, -1],
        [226, 15, 26,  8, 14,  -2,  0],
        [234, 34, 71, 23, 34,   0,  0],
        [245, 35, 73, 23, 36,  -3, -1],
        [257, 41, 99, 58, 43,  -5, -2],
        [262, 40, 95, 51, 41,   0, -1],
        [270, 33, 68, 17, 33,   2,  0],
        [275, 14, 25, -5, 22,   7,  1],
        [280,  7,  9,-10,  9,  10,  2],
        [284,  9, 15, -6,  9,  10,  2],
        [291,  9, 15, -6,  9,   9,  2],
        [296,  3,  5, -2,  3,   0,  0],
        [300,  0,  0,  0,  0,   0,  0],
    ])
    back, neck, bill, tail, yaw, roll = PchipInterpolator(keys[:, 0], keys[:, 1:])(f).T
    bob = np.zeros_like(f)
    sway = np.zeros_like(f)
    for start, end, count, _ in runs:
        phase = np.pi * np.clip((f - start) * count / (end - start), 0., count)
        speed = smooth(start, start + 6, f) * smooth(end, end - 6, f)
        bob += speed * np.cos(2. * phase)
        sway += speed * np.sin(phase)
    back += 1.65 * bob
    neck -= .7 * bob
    bill += .45 * bob
    tail -= 1.9 * bob

    def turn(i, axis, degrees):
        local = rest[i, :3, :3].T @ axis
        change = Rotation.from_rotvec(np.deg2rad(degrees)[:, None] * local)
        result[:, i] = (Rotation.from_quat(result[:, i]) * change).as_quat()

    # Lean over three vertebrae without reversing the lower back. The
    # folded wings rotate back against this lean to stay on the rump.
    # Four neck joints carry the head forward above the moving feet.
    pitch = (1., 0., 0.)
    for i, degrees in [(35, .08 * back), (36, .57 * back), (37, .35 * back),
                       (40, -.35 * back), (74, -.35 * back),
                       (98, tail), (71, bill - neck)]:
        turn(i, pitch, degrees)
    for i, share in [(64, .30), (65, .40), (68, .20), (69, .10)]:
        turn(i, pitch, share * (neck - back))
    turn(36, (0., 0., 1.), 2.1 * sway)
    turn(71, (0., 1., 0.), yaw)
    turn(71, (0., 0., 1.), roll - 1.65 * sway)
    result[np.sum(q * result, axis=2) < 0.] *= -1.
    return result
