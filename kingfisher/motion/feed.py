"""Kingfisher returns to an X-aligned branch and eats the catch. Units are metres."""
import numpy as np
from scipy.interpolate import PchipInterpolator
from rig import R, global_pose, inverse_bind
from dive import dive, clip, blend, rotate, landmarks, tiger_shark, smooth

FPS = 60
LAND = 96
HITS = (146, 175, 203, 230)
STUN = HITS[-1]
TURN = 268
SWALLOW = 324
REST = 366
END = 480
RADIUS = .0071
GRIP = np.array([0., .0573, 6.0057])


def curve(t, pairs):
    x, y = np.asarray(pairs).T
    return PchipInterpolator(x,y)(np.clip(t,x[0],x[-1]))


def align(a, b):
    """Shortest rotation taking a to b for each sample."""
    a = a/np.linalg.norm(a,axis=-1,keepdims=True)
    b = b/np.linalg.norm(b,axis=-1,keepdims=True)
    return R.from_quat(np.column_stack([np.cross(a,b), 1.+np.sum(a*b,axis=-1)]))


def roll_to(m, q, bone, angles):
    p, = [i for i,n in enumerate(m.g['nodes']) if bone in n.get('children',())]
    parent = R.from_matrix(global_pose(m,q)[:,p,:3,:3])
    d = R.from_euler('YXZ',angles,degrees=True)
    q[:,bone] = (parent.inv()*d*parent*R.from_quat(q[:,bone])).as_quat()


def return_flight(m, t, last):
    phase = t/FPS
    flight = .014 + (1.2-.622)*2.08 + 2.08*phase + .046*smooth(69,95,t)
    # Repeat the centred wingbeat cycles, not the source's first/last frame.
    air = clip(m,'sparrow-sparrow',flight % (40/30),[51,99])
    perch = clip(m,'perch',np.zeros(len(t)),[89,176])
    for thigh in (5,20):
        for i,deg in enumerate((63,-33,44)):
            rotate(m,air,thigh+i,np.full(len(t),deg))
    air[:,126] = R.from_euler('x',curve(t,[(0,26),(15,29),(56,28),(77,18),(91,-9),(96,-5)]),degrees=True).as_quat()
    air[:,125] = last[125]
    for bone, scale in ((65,.2),(69,.32),(71,.48)):
        rotate(m,air,bone,scale*curve(t,[(0,-14),(15,-18),(70,-15),(89,7),(96,6)]))
    q = blend(air,perch,smooth(80,LAND,t))
    legs = np.r_[5:35]
    wings = np.r_[40:64,74:98]
    q[:,legs] = blend(air[:,legs],perch[:,legs],smooth(72,94,t))
    q[:,wings] = blend(air[:,wings],perch[:,wings],smooth(89,LAND,t))
    q = blend(np.broadcast_to(last, q.shape),q,smooth(0,3,t))
    q[0] = last
    # A low approach, brief climb above the branch and vertical settling.
    z = curve(t,[(0,0.),(12,.669),(55,3.971),(76,5.438),(87,5.884),(94,6.003),(LAND,GRIP[2])])
    y = curve(t,[(0,0.),(12,.028),(45,.045),(71,.102),(86,.122),(92,.083),(LAND,GRIP[1])])
    y += .0021*np.sin(phase*49.)*smooth(0,7,t)*(1.-smooth(78,94,t))
    return q, np.column_stack([0.*t,y,z])


def feed(model):
    """Same five channels as dive(), sampled at 60 Hz, with the fish hidden from SWALLOW."""
    m = model
    q0, _, _, _, fq0, *_ = dive(m)
    t = np.arange(END+1,dtype=float)
    q, root = return_flight(m,t,q0[-1])
    ib = inverse_bind(m)
    _,_,top,bottom = landmarks(m)
    def ramp(a,b):
        return smooth(a,b,t)
    def keys(*pairs):
        return curve(t,pairs)
    def mix(a,b,s):
        return R.from_quat(blend(a.as_quat()[:,None],b.as_quat()[:,None],s)[:,0])
    # Swing from the torso through the neck, leaving the pelvis and planted feet alone.
    hit = np.zeros_like(t)
    swing = np.zeros_like(t)
    windup = np.zeros_like(t)
    counter = np.zeros_like(t)
    chin = np.zeros_like(t)
    for i,h in enumerate(HITS):
        # Lift the catch across the body before whipping it down. The rebound
        # flows into the next windup on the same side of the bird.
        lift = keys((h-21,0),(h-16,.55),(h-12,1),(h-10,.90),(h-6,.18),(h-3,0))
        windup += lift
        counter -= lift*(-1)**i
        # Guide the chin over the branch until the last part of the stroke.
        chin += keys((h-9,0),(h-5,10),(h-3,22),(h,0),(h+3,17),(h+8,0))
        w = keys((h-10,0),(h-6,.23),(h-2,.74),(h,1),(h+1,.94),(h+5,.24),(h+10,0))
        hit += w
        swing += w*(-1)**i
    swallow = ramp(286,304)*(1-ramp(321,344))
    recovery = ramp(LAND,LAND+4)*(1-ramp(LAND+4,LAND+15))
    torso = np.column_stack([38*swing+9*counter, 26*hit+6*recovery-5*swallow-6*windup,
                             -19*swing-4*counter])
    roll_to(m,q,35,torso)
    # A small extension along the neck when the bird looks up to swallow.
    look = keys((96,0),(108,9),(121,-14),(131,0),(158,8),(187,-7),(216,6),
                (242,-11),(258,2),(282,-4),(298,0),(REST,0))
    pitch = keys((96,0),(101,8),(114,0),(131,-11),(157,-17),(187,-15),(216,-13),
                 (241,2),(251,12),(264,3),(275,-14),(283,-4),(303,-62),(319,-68),
                 (333,-17),(352,0))
    head = np.column_stack([look+45*swing+37*counter,
                            pitch*(1-hit)+50*hit-23*windup-chin,
                            -8*swing+6*counter])
    for i,s in ((65,.26),(69,.34),(71,.40)):
        roll_to(m,q,i,head*s)
    # Advance a short bulge under the throat by flexing the three existing
    # ventral skin controls, with the lower one lagging behind the upper.
    for i,peak,deg in ((70,316,12),(39,326,12),(38,332,-6)):
        rotate(m,q,i,deg*(np.exp(-((t-peak)/5.6)**2)-.45*np.exp(-((t-peak-7)/7.)**2)))
    # Retain the transverse grip, then relax it twice to turn the fish head first.
    gape = keys((0,0),(75,0),(96,16),(246,16),(253,19),(259,15),(264,19),
                (268,15),(278,15),(288,18),(302,23),(313,24),(321,14),(325,0),(339,3),(345,0))
    rotate(m,q,125,gape)
    q[:LAND,125] = q0[-1,125]

    def matrices():
        return global_pose(m,q)[:,m.g['skins'][0]['joints']] @ ib
    mats = matrices()
    def grip(ms):
        return ((ms[:,71]@top)+(ms[:,125]@bottom))[:,:3]/2
    # Lateral tail beats start at the exact orientation of the dive's final
    # frame and taper off after the last blow.
    struggle = (1-ramp(HITS[0]-4,STUN))*(1-ramp(STUN-6,STUN))
    tremor = 2*np.pi*(6.35*t/FPS+.09*np.sin(.5*t))
    baseline = R.from_euler('xyz',np.column_stack([4*np.sin(tremor)*struggle,
                 -15+18*np.sin(tremor+.3)*struggle,7+22*np.sin(tremor)*struggle]),degrees=True)
    attached = R.from_matrix(mats[:,71,:3,:3])*baseline
    carried = mix(R.from_quat(np.tile(fq0[-1],(len(t),1))),attached,ramp(0,9))
    # Nose (-X) strikes first. Find the vertical support of the actual fish
    # mesh on the cylindrical branch, then solve the bill's contact sphere.
    fishverts = tiger_shark()[0]
    impacts = np.zeros_like(t)
    hitgoal = np.zeros((len(t),3))
    for i,h in enumerate(HITS):
        side_sign = (-1)**i
        axis = np.array([.58*side_sign,.69,-.435*side_sign])
        axis = axis/np.linalg.norm(axis)
        aimed = align(np.tile([1.,0,0],(1,1)),axis[None])
        points = aimed.apply(fishverts)
        z = axis[2]*.030
        dz = z+points[:,2]
        support = np.where(abs(dz)<RADIUS,np.sqrt(np.maximum(0,RADIUS**2-dz**2))-RADIUS-points[:,1],-np.inf)
        assert fishverts[support.argmax(),0] <= -.026
        amount = ramp(h-9,h-1)*(1-ramp(h+1,h+8))
        carried = mix(carried,R.from_quat(np.tile(aimed.as_quat(),(len(t),1))),amount)
        hitgoal[h-9:h+9] = [side_sign,support.max(),z]
        # Rebound off the bark rather than remaining in contact on either
        # side of the blow. The upward easing compensates for the torso tilt.
        hitgoal[h-2:h+3,1] += [.0035, .0015, 0, .0018, .0035]
        impacts += ramp(h-8,h)*(1-ramp(h,h+7))
    pivots = global_pose(m,q)[:,71,:3,3]+root
    def direct(local, target, weight):
        rel = local+root-pivots
        dy = target[:,1]-pivots[:,1]
        dz = target[:,2]+6.-pivots[:,2]
        reach = np.sum(rel*rel,axis=1)-dy*dy-dz*dz
        assert np.min(reach[weight>.9999])>0
        wanted = np.column_stack([target[:,0]*np.sqrt(np.maximum(0,reach)),dy,dz])
        delta = align(rel,wanted)
        correction = R.from_rotvec(delta.as_rotvec()*weight[:,None])
        parent = R.from_matrix(global_pose(m,q)[:,69,:3,:3])
        q[:,71] = (parent.inv()*correction*parent*R.from_quat(q[:,71])).as_quat()
    direct(grip(mats),hitgoal,impacts)
    q /= np.linalg.norm(q,axis=-1,keepdims=True)
    q[1:] *= np.cumprod(np.where((q[1:]*q[:-1]).sum(2,keepdims=True)<0,-1.,1.),axis=0)
    mats = matrices()
    mats[:,:,:3,3] += root[:,None]
    fish = grip(mats)
    throat = (mats[:,71] @ np.r_[np.linalg.inv(ib[71])[:3,3],1.])[:,:3]
    outward = fish-throat
    # Orient the tiger shark head towards the gape, so the tail passes the jaws last.
    turn = ramp(251,TURN)
    length = np.linalg.norm(outward,axis=1,keepdims=True)
    headfirst = align(np.tile([1.,0.,0.],(len(t),1)),outward)
    fq = mix(carried,headfirst,turn).as_quat()
    fq[1:] *= np.cumprod(np.where((fq[1:]*fq[:-1]).sum(1,keepdims=True)<0,-1.,1.),axis=0)
    advance = keys((274,0),(282,.005),(290,.003),(302,.021),(309,.034),(317,.058),(SWALLOW,.082))
    fish -= advance[:,None]*outward/length
    # Once the snout reaches the gape, guide it toward the breast. Continuing
    # along the bill axis would push the long nose out through the nape.
    bend = ramp(307,323)
    down = R.from_euler('x',-15*bend,degrees=True)
    pivot = outward/length*.021
    fish += pivot-down.apply(pivot)
    fq = (down*R.from_quat(fq)).as_quat()
    return q,root,mats,fish,fq


def verify(m):
    """Check the actual mesh against a horizontal cylinder, including the rebounds."""
    q, root, mats, fish, fq = feed(m)
    previous, origin, _, prey, attitude, *_ = dive(m)
    assert np.allclose(q[0], previous[-1]) and np.array_equal(root[0], np.zeros(3))
    assert np.allclose(fish[0], prey[-1]-origin[-1]) and np.allclose(fq[0], attitude[-1])
    assert np.allclose(root[LAND:], GRIP)
    assert np.allclose(mats[LAND:, 7:35], mats[LAND, 7:35])
    assert np.allclose(q[REST:], q[REST])
    assert np.allclose(np.linalg.norm(q, axis=2), 1.)
    def gap(p):
        return np.linalg.norm(p[..., 1:]-[-RADIUS, 6.], axis=-1) - RADIUS
    vertices = tiger_shark()[0]
    prey = fish[:,None]+(R.from_quat(fq).as_matrix()@vertices.T).transpose(0,2,1)
    distances = gap(prey[:SWALLOW])
    assert distances.min() > -1.e-7
    assert np.array_equal(np.flatnonzero(distances.min(1)<1.e-7), HITS)
    assert (vertices[distances[list(HITS)].argmin(1),0] <= -.026).all()
    head = global_pose(m,q)[:,71,:3,3]+root
    assert np.linalg.norm(prey[TURN,vertices[:,0].argmin()]-head[TURN]) < np.linalg.norm(fish[TURN]-head[TURN])
    # The longer fish extends down into the body. Its tail needs to clear
    # the throat before the mesh is removed.
    tail = vertices[:,0] > .030
    assert np.max(np.linalg.norm(prey[SWALLOW,tail]-head[SWALLOW],axis=1)) < .025
    assert np.max(prey[SWALLOW,:,1]) < head[SWALLOW,1]+.025
    eye, bill, *_ = landmarks(m)
    tip = (mats[:,71] @ bill)[:,:3]
    forward = tip-(mats[:,71] @ eye)[:,:3]
    forward /= np.linalg.norm(forward,axis=1,keepdims=True)
    angles = []
    for i,h in enumerate(HITS):
        lift = h-12
        assert (-1)**i * (tip[h,0]-tip[lift,0]) > .12
        assert tip[lift,1]-tip[h,1] > .10
        angles.append(np.degrees(np.arccos(np.clip(forward[lift] @ forward[h],-1,1))))
    assert min(angles)>140
    print('Windup to impact (degrees):',np.round(angles,1))
    assert np.min(gap(tip)) > -1.e-7
    assert np.allclose(tip[REST:],tip[REST])
    print('PASS dive handoff, planted feet, four head contacts, head-first swallow and still perch')


if __name__ == '__main__':
    from dive import OUT, FEMALE_PREVIEW, Model
    verify(Model(OUT/FEMALE_PREVIEW))
