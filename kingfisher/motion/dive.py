"""Bake a local kingfisher dive study from the user's exported bird clips.
Run python -B kingfisher/motion/dive.py from the project root. Preview only.
"""
from rig import Model, R, global_pose, inverse_bind, np, Path, pose, project, sample
from sculpt import FEMALE_PREVIEW, BIRD, smooth
from scipy.interpolate import PchipInterpolator as Curve

ROOT = Path(__file__).resolve().parents[2]
WORK = ROOT / 'build/kingfisher-fish'
OUT = ROOT / 'build/kingfisher/model'
FPS = 180
LAUNCH = 198
TIME = np.arange(LAUNCH + 217) / FPS
GRAB = LAUNCH + 96
def landmarks(m):
    # High-detail body vertices on opposite sides of the contact, just
    # behind the point. They follow different bones as the jaw closes.
    body,_,eyes = [a for _,a,_ in m.parts()]
    pts = m.view(body['POSITION'])
    globes = m.view(eyes['POSITION'])
    center = globes[np.abs(globes[:,0])>.005].mean(0)
    assert m.view(body['JOINTS_0'])[1880,0]==71
    assert m.view(body['JOINTS_0'])[1839,0]==125
    return tuple(np.r_[p,1.] for p in (center,pts[pts[:,2].argmax()],pts[1880],pts[1839]))


def clip(m, folder, times, counts):
    donor, = (WORK / folder).rglob('*.glb')
    tracks = sample(Model(donor), times, counts)
    assert 'SKEL_L_UpperArm' in tracks and 'SKEL_R_UpperArm' in tracks
    return project(m, tracks, times)


def blend(a, b, amount):
    w = amount[:, None, None]
    sign = np.where((a*b).sum(axis=2, keepdims=True) < 0, -1., 1.)
    out = (1-w)*a + w*b*sign
    return out / np.linalg.norm(out, axis=2, keepdims=True)


def rotate(m, q, bone, degrees, axis='x'):
    parent, = [i for i, n in enumerate(m.g['nodes']) if bone in n.get('children', [])]
    p = R.from_matrix(global_pose(m, q)[:, parent, :3, :3])
    q[:, bone] = (p.inv()*R.from_euler(axis, degrees, degrees=True)*p*R.from_quat(q[:, bone])).as_quat()


def hover(m, q, root, t, target):
    """Brake with the tail, beat both wings, and keep the eyes steady over the prey."""
    hold = 1-smooth(-.145, .065, t)
    # The source has eight 30 Hz samples per wingbeat. Finish on the upstroke.
    cycle = 11.6*t + .065*np.sin(12*t) + .032*np.sin(21*t) + .06
    phase = cycle*2*np.pi
    beat = clip(m, 'sparrow-sparrow', (cycle % 1 + 1)*8/30, [51, 99])
    wings = np.r_[40:64, 74:98]
    q[:, wings] = blend(q[:, wings], beat[:, wings], 1-smooth(-.032, .038, t))
    for arm, side in [(40, 1), (74, -1)]:
        rotate(m, q, arm, side*hold*(6+10*np.cos(phase)), 'z')
    rotate(m, q, 98, -hold*(14+2.2*np.sin(phase-.45)))
    for feather, side in [(99, 1), (101, -1)]:
        rotate(m, q, feather, -side*hold*(12+2*np.sin(12*t)), 'y')

    # Counter-rotate the neck as the chest rocks. Only the small residual is
    # solved at the head, preserving the target's neck lengths.
    pitch = 16 + 2.4*np.cos(phase-.2) + 2*np.sin(8*t)
    roll = 2.6*np.sin(9*t) + .7*np.cos(phase)
    body = R.from_euler('xz', np.column_stack([pitch, roll]), degrees=True).as_quat()
    q[:,126:127] = blend(q[:,126:127], body[:,None], hold)
    for bone, fraction in [(65,.29), (69,.42)]:
        rotate(m, q, bone, hold*fraction*(39-2.4*np.cos(phase-.2)))
    anchor = np.column_stack([.0018*np.sin(7*t),
                              .637+.0013*np.sin(9*t)+.00032*np.cos(phase),
                              -.339+.0016*np.cos(8*t)])
    aim = target - anchor
    yaw = np.arctan2(aim[:,0], aim[:,2])
    down = np.arctan2(-aim[:,1], np.hypot(aim[:,0], aim[:,2]))
    EYE,TIP,_,_=landmarks(m)
    neutral = np.arctan2(EYE[1]-TIP[1], TIP[2]-EYE[2])
    gaze = R.from_euler('YX', np.column_stack([yaw, down-neutral]))
    bind = inverse_bind(m)[71]
    parent = R.from_matrix(global_pose(m,q)[:,69,:3,:3])
    local = parent.inv()*gaze*R.from_matrix(bind[:3,:3]).inv()
    q[:,71:72] = blend(q[:,71:72], local.as_quat()[:,None], hold)
    eyes = (global_pose(m,q)[:,71] @ bind @ EYE)[:,:3]
    root += hold[:,None]*(anchor-eyes-root)


def dive(m):
    t = TIME - TIME[LAUNCH]
    def curve(keys, values):
        return Curve(keys, values)(np.maximum(0., t))
    # Flight legs and spine stay on the small bird. Retain no donor translations.
    flight = np.maximum(0., t-.622)*2.08 + .014
    q = clip(m, 'sparrow-sparrow', flight, [51, 99])
    glide = clip(m, 'osprey-sparrow', 2.48+np.maximum(t,0.)*4.55, [123, 245])
    tuck = clip(m, 'perch', np.zeros_like(t), [89, 176])
    wings = np.r_[40:64, 74:98]
    approach = blend(glide[:, wings], q[:, wings], smooth(.45, .56, t))
    closed = smooth(.205, .362, t)*(1-smooth(.599, .696, t))
    q[:, wings] = blend(approach, tuck[:, wings], closed)
    for leg in [5, 20]:
        rotate(m, q, leg, 63+4*closed)
        rotate(m, q, leg+1, -33+0*t)
        rotate(m, q, leg+2, 44+0*t)
    keys = [0, .13, .24, .34, .42, .477, .53, .584, .648, .735, .87, 1.05, 1.2]
    y = curve(keys, [.612, .535, .373, .193, 0, -.108, -.15, -.117, 0, .133, .267, .357, .393])
    z = curve(keys, [-.401, -.315, -.191, -.078, 0, .05, .115, .19, .278, .429, .746, 1.23, 1.66])
    pitch = curve(keys, [42, 56, 73, 90, 100, 86, 40, 1, -11, -5, 10, 20, 26])
    # Align the long bill with the path before entry, then lead the turn with the head.
    head = curve(keys, [15, 1, -13, -26, -28, -38, -45, -36, -29, -15, -8, -9, -14])
    # Compensate for the upturned bill in the new bind pose during approach.
    # Ease out of that correction when the bird returns to the native flap.
    head += 25*(1-smooth(.86,1.2,t))
    for bone, fraction in [(65, .2), (69, .32), (71, .48)]:
        rotate(m, q, bone, head*fraction)
    rotate(m, q, 125, 24*smooth(.437, .502, t)-8*smooth(.513, t[GRAB], t))
    q[:, 126] = R.from_euler('x', pitch, degrees=True).as_quat()
    root = np.column_stack([t*0, y, z])
    # Solve contact first so the eye target and the fish share one trajectory.
    contact = GRAB-4
    lead = 1.-smooth(t[GRAB-5],t[GRAB],t)
    _,TIP,upper,lower=landmarks(m)
    def mouth(mats):
        mid=((mats[:,71]@upper)+(mats[:,125]@lower))[:,:3]*.5
        return mid+lead[:,None]*(mats[:,71,:3,:3]@np.array([0.,-.012,.042]))
    jaws=global_pose(m,q)[:,:126]@inverse_bind(m)
    point=root[contact]+mouth(jaws)[contact]
    free = point + (t-t[contact])[:,None]*[-.036,.014,.098]
    hover(m, q, root, t, free)
    q /= np.linalg.norm(q, axis=-1, keepdims=True)
    q[1:] *= np.cumprod(np.where((q[1:]*q[:-1]).sum(2, keepdims=True)<0, -1., 1.), axis=0)
    mats = global_pose(m, q)[:, m.g['skins'][0]['joints']] @ inverse_bind(m)
    mats[:, :, :3, 3] += root[:, None]
    tip = (mats[:, 71] @ TIP)[:, :3]
    # Transverse fish at the contact between the two mandibles.
    # Approach the open bill from beyond the tip, then close the jaw.
    guide = mouth(mats)
    fish = free+(guide-free)*smooth(t[GRAB-6],t[GRAB-2],t)[:,None]
    assert np.allclose(fish[GRAB:],((mats[GRAB:,71]@upper)+(mats[GRAB:,125]@lower))[:,:3]*.5)
    angles = np.stack([.75*np.sin(t*31), -44+5*np.sin(t*42), 12+9*np.sin(t*37)], axis=1)
    angles[:GRAB] = angles[GRAB] + np.sin((t[:GRAB]-t[GRAB])[:,None]*45)*[0, 6, 2]
    fq = R.from_euler('xyz', angles, degrees=True).as_quat()
    entry, leave = np.flatnonzero(np.diff(tip[:,1]<0))+1
    print("Water entry, catch, exit and tip lead (m)", entry,GRAB,leave,root[entry,1]-tip[entry,1])
    eye_at_entry = mats[entry,71] @ landmarks(m)[0]
    assert entry < GRAB < leave and tip[GRAB,1] < 0 and tip[entry,1] < root[entry,1]-.06
    assert eye_at_entry[1]-tip[entry,1] > .048
    return q, root, mats, fish, fq, tip, (entry, leave)


def tiger_shark():
    """Stock crf_shark_tiger_m_00 high LOD. Rotate +Z nose to -X and scale 1:55."""
    from io import BytesIO
    from PIL import Image
    path, = (WORK/'tiger').rglob('crf_shark_tiger_m_00_body_00+hi.zdd.glb')
    m = Model(path)
    prim, = m.g['meshes'][0]['primitives']
    v = m.view(prim['attributes']['POSITION']).astype(float)
    assert v.shape == (6920,3) and 4.03 < np.ptp(v[:,2]) < 4.05
    # The jaws grip the body just behind the gills. Preserve the native proportions.
    points = np.column_stack((.122-v[:,2],v[:,1]+.155,v[:,0]))/55.
    assert .073 < np.ptp(points[:,0]) < .074
    uv = m.view(prim['attributes']['TEXCOORD_0']) % 1.
    idx = m.g['materials'][prim['material']]['pbrMetallicRoughness']['baseColorTexture']['index']
    image = m.g['images'][m.g['textures'][idx]['source']]
    view = m.g['bufferViews'][image['bufferView']]
    off = view.get('byteOffset',0)
    with Image.open(BytesIO(m.bin[off:off+view['byteLength']])) as tex:
        x,y = (uv*np.array(tex.size)).astype(int).T
        colors = np.asarray(tex.convert('RGB'))[y,x]/255.
    faces = m.view(prim['indices']).reshape(-1,3).astype(int)
    assert len(faces)==11144 and faces.max()<len(points)
    return points,colors,faces


def save(m, path, q, root, fish, fq):
    g = m.g
    def add(data, kind, index=False):
        a = np.asarray(data, dtype='<u2' if index else '<f4')
        m.bin.extend(b'\0'*(-len(m.bin)%4))
        g['bufferViews'].append(dict(buffer=0, byteOffset=len(m.bin), byteLength=a.nbytes))
        m.bin.extend(a.tobytes())
        g['accessors'].append(dict(bufferView=len(g['bufferViews'])-1, componentType=5123 if index else 5126,
                                   count=len(a), type=kind, min=a.min(0).reshape(-1).tolist(), max=a.max(0).reshape(-1).tolist()))
        return len(g['accessors'])-1
    pos, col, tri = tiger_shark()
    g['materials'].append(dict(name='Silver', doubleSided=True, pbrMetallicRoughness=dict(metallicFactor=0., roughnessFactor=.5)))
    prim = dict(attributes=dict(POSITION=add(pos,'VEC3'), COLOR_0=add(col,'VEC3')),
                indices=add(tri.ravel(),'SCALAR',True), material=len(g['materials'])-1)
    g['meshes'].append(dict(name='Tiger Shark',primitives=[prim]))
    fi = len(g['nodes'])
    g['nodes'].append(dict(name='Tiger Shark',mesh=len(g['meshes'])-1,translation=fish[0].tolist()))
    g['scenes'][0]['nodes'].append(fi)
    animation = dict(name='Kingfisher_Dive',samplers=[],channels=[])
    g['animations'] = [animation]
    clock = add(TIME,'SCALAR')
    def track(i, values, name):
        idx = len(animation['samplers'])
        animation['samplers'].append(dict(input=clock,output=add(values,'VEC4' if name=='rotation' else 'VEC3')))
        animation['channels'].append(dict(sampler=idx, target=dict(node=i,path=name)))
    for i, rest in enumerate(pose(m)[1][:127]):
        if not np.allclose(q[:,i], rest, atol=2e-6):
            track(i,q[:,i],'rotation')
    track(126,root,'translation')
    track(fi,fish,'translation')
    track(fi,fq,'rotation')
    m.save(path)


if __name__ == '__main__':
    for sex, filename in [('female', FEMALE_PREVIEW), ('male', BIRD+'.glb')]:
        model = Model(OUT / filename)
        q, root, _, fish, fq, tip, crossing = dive(model)
        save(model, OUT / ('dive-'+sex+'.glb'), q, root, fish, fq)
        print(sex, 'water entry / exit', TIME[list(crossing)], 'fish contact', fish[GRAB])
