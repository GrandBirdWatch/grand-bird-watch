"""Compile the shared dive into a VISE ClipStore dictionary and runtime samples."""
from pathlib import Path
import argparse
import sys
import subprocess
import struct
import tempfile
from types import FunctionType

ROOT = Path(__file__).resolve().parents[2]
SCRIPTS = ROOT / 'build/deps/VISE-0.9.5/scripts'
sys.path[:0] = [str(SCRIPTS/'stream-anim'), str(ROOT/'kingfisher/motion'), str(ROOT/'kingfisher')]
from flock import KINGFISHER_MOTION
import zcd_write as zcd
import zcd_inspect
from dive import BIRD, Model, R, TIME, GRAB, dive, tiger_shark, np, pose

DICT = KINGFISHER_MOTION
DIVE_DICT = DICT+'_water'
CLIP = 'hover_catch'
FISH = 'gbw_kingfisher_prey'


def ensure_sources(args):
    clips = {
        'perch':'ambient/scenarios/clip_creatures.rpf/ambient@scenarios@creatures@air@bird@sparrow@land@perched@base',
        'osprey-sparrow':'scripted/clip_non_interactive_events.rpf/scripted@non_interactive_events@creatures@air@bird@eagle@air@eagle_catch_fish@eagle',
        'sparrow-sparrow':'gameplay/creatures/air/clip_bird.rpf/gameplay@creatures@air@bird@sparrow@air@flap@medium',
    }
    source = args.game/'packs.rpf/packs/base/models'
    tiger = 'crf_shark_tiger_m_00_body_00+hi.zdd'
    dest = ROOT/'build/kingfisher-fish/tiger'
    if not any(dest.rglob(tiger+'.glb')):
        subprocess.run([args.tool,'convert',source/'metapeds_c.rpf'/tiger,
                        '--names',args.names,'-o',dest],check=True)
    for name, entry in clips.items():
        dest = ROOT/'build/kingfisher-fish'/name
        if not any(dest.rglob('*.glb')):
            subprocess.run([args.tool,'convert',source/'metapeds_c.rpf','--join',
                            'crb_sparrow_house_m_00_body_00+hi.zdd','--skeleton',
                            source/'metaped_fragments.rpf/crb_sparrow_house_m_00.zft',
                            '--clip',args.game/'anim.rpf/anim/ingame'/(entry+'.zcd'),
                            '--names',args.names,'-o',dest],check=True)


def grouped_channels(tracks, frames, bits, root_space):
    """The native decoder consumes *all* four addresses in kind 2 and 7."""
    table, channels = zcd._build_channels(tracks, frames, bits, root_space)
    # Keep the joint and the exact rotation. Encode a few fixed rotations
    # as XYZ + reconstructed W so all four lanes correspond to real joints.
    need = -sum(c.kind == 7 for c in channels) % 4
    fixed = sorted((c for c in channels if c.kind == 0),
                   key=lambda c: sum(x*x for x in c.payload))
    if len(fixed) < need:
        raise ValueError('Insufficient fixed joints for a complete quaternion group')
    for c in fixed[:need]:
        channels.remove(c)
        channels.extend(zcd._Chan(2, c.track, i, value) for i, value in enumerate(c.payload))
        channels.append(zcd._Chan(7, c.track, 3, None))
    # Constant scalar tails are also read four at a time. A zero-range
    # sampled scalar stores the exact same float in the scalar decoder.
    scalars = [c for c in channels if c.kind == 2]
    scalars.sort(key=lambda c: table[c.track][1] != zcd.TRACKS['boneTranslation'][0])
    for c in scalars[:len(scalars) % 4]:
        c.kind = 4
        c.payload = zcd._quantize([c.payload] * frames, 1)
    return table, sorted(channels, key=lambda c: (c.track, c.slot))


# Use a private writer namespace. Do not patch the installed SDK or change
# the behaviour of zcd_write for any other compiler in this Python process.
compile_grouped = FunctionType(zcd.compile_clips.__code__,
                               dict(vars(zcd), _build_channels=grouped_channels),
                               argdefs=zcd.compile_clips.__defaults__)


def direct_channels(tracks, frames, bits, root_space):
    """Use a single pass over XYZW for each moving joint on the shared bird rig.

    A reduced pose can map several culled joints to a shared slot. Do not
    read that slot back in another pass to reconstruct a missing component.
    Keep signed quaternions continuous, including through a zero W.
    """
    if root_space != 'native':
        raise ValueError('Expected native bird axes')
    table, _ = zcd._build_channels(tracks, frames, bits, root_space)
    source = {(zcd.joaat(t['bone']), zcd.TRACKS[t['kind']][0]): t for t in tracks}
    channels, fixed = [], []
    for i, (bone, kind, _) in enumerate(table):
        v = np.array(source[bone, kind]['keyframes'], dtype=float)
        if kind == zcd.TRACKS['boneRotation'][0]:
            v /= np.linalg.norm(v, axis=1, keepdims=True)
            if len(v) == 1:
                fixed.append((i, v[0] if v[0, 3] >= 0 else -v[0]))
                continue
            if np.any(np.sum(v[:-1] * v[1:], axis=1) <= 0):
                raise ValueError('Non-contiguous quaternion signs')
        elif kind != zcd.TRACKS['boneTranslation'][0]:
            raise ValueError('Unexpected bird motion track')
        if len(v) != frames or not np.isfinite(v).all():
            raise ValueError('Invalid bird motion samples')
        for lane, col in enumerate(v.T):
            samples = zcd._quantize(col.tolist(), bits if np.ptp(col) else 1)
            channels.append(zcd._Chan(4, i, lane, samples))
    # Keep the static XYZ decoder in whole groups too. Give near-half-turn
    # constants priority for an explicit W to avoid sqrt cancellation.
    fixed.sort(key=lambda row: row[1][3])
    for j, (i, q) in enumerate(fixed):
        if j < len(fixed) % 4:
            channels.extend(zcd._Chan(2, i, k, x) for k, x in enumerate(q))
        else:
            channels.append(zcd._Chan(0, i, 0, q[:3]))
    return table, sorted(channels, key=lambda c: (c.track, c.slot))


compile_direct = FunctionType(zcd.compile_clips.__code__,
                              dict(vars(zcd), _build_channels=direct_channels),
                              argdefs=zcd.compile_clips.__defaults__)


def check_groups(block, track_count):
    for kind in (2, 7):
        items = block['items'][kind]
        if len(items) % 4 or len(items) != block['counts'][kind]:
            raise ValueError(f'Incomplete four-lane group in channel kind {kind}')
        if any(i < 0 or i >= 4 * track_count for i in items):
            raise ValueError(f'Out-of-range motion track in channel kind {kind}')


def encode_pose(dictionary, name, frames, tracks, *, direct=False):
    """Use stock slot padding and reconstruct a stable quaternion component."""
    omitted = {}
    encoded = []
    original = {}
    for tr in tracks:
        key = (zcd.joaat(tr['bone']), zcd.TRACKS[tr['kind']][0])
        values = np.asarray(tr['keyframes'])
        original[key] = values
        if not direct and tr['kind']=='boneRotation' and len(values)>1:
            # Store the three smaller components, even if W crosses zero.
            # Native ZCD stores three consecutive values. Only the kind-7
            # selector says where to insert the reconstructed component.
            missing = int(np.argmax(np.min(np.abs(values),axis=0)))
            order = [i for i in range(4) if i!=missing]+[missing]
            omitted[key] = missing
            tr = dict(tr,keyframes=values[:,order].tolist())
        encoded.append(tr)
    # emit_clip already supplies native root axes. Avoid VISE's extra half-turn.
    clip = dict(name=name,frames=frames,fps=60,tracks=encoded,root_space='native')
    compiler = compile_direct if direct else compile_grouped
    data = bytearray(compiler(dictionary,[clip]))
    # VISE one-clip writer layout, validated against the animation table.
    anim = 16+0xb0+0x90+0x70
    def ptr(i):
        return struct.unpack_from('<Q',data,i)[0]-zcd.VBASE+16
    seq = ptr(ptr(anim+0x50))
    table = ptr(anim+0x60)
    count, = struct.unpack_from('<H',data,anim+0x68)
    keys = [struct.unpack_from('<II',data,table+12*i) for i in range(count)]
    assert len(original)==count and set(keys)==set(original)
    def decode():
        return zcd_inspect._decode_block(data,len(data),seq,count)
    block = decode()
    assert block['frames']==frames and block['channels']
    if direct and (block['counts'][0] % 4 or block['counts'][7]):
        raise ValueError('Unexpected partial group or quaternion reconstruction')
    cursor = seq+32+block['frame_off']+frames*block['frame_len']+22
    for kind, slots in enumerate(block['items']):
        for slot in slots:
            idx,lane = divmod(slot,4)
            if keys[idx] in omitted:
                if kind == 7:
                    if lane != 3:
                        raise ValueError("Unexpected derived quaternion selector")
                    struct.pack_into('<H',data,cursor,4*idx+omitted[keys[idx]])
                elif kind not in (2,4) or lane >= 3:
                    raise ValueError("Expected three packed rotation components")
            cursor += 2
        # Zero means the first bone (right upper arm), not an unused lane.
        for _ in range(-len(slots)%4):
            struct.pack_into('<H',data,cursor,4*count)
            cursor += 2
    assert cursor==seq+32+block['data_len']
    struct.pack_into('<I',data,seq+16,cursor-seq)
    # Read the file by its serialized track table, not by the writer's lane
    # permutation. A selector of 0..2 never creates a fourth stored scalar.
    out = unpack_pose(data, keys, frames)
    worst = 0.
    for i,key in enumerate(keys):
        ref = original[key]
        if ref.shape[1]==3:
            assert np.max(np.abs(out[:,i,:3]-ref))<.0001
        else:
            actual = R.from_quat(out[:,i])
            worst = max(worst,np.degrees((actual.inv()*R.from_quat(ref)).magnitude()).max())
    assert worst<.3, worst
    print(f'PASS {name}: {frames} frames, {count} tracks, max rotation error {worst:.4f} deg')
    return data


def unpack_pose(data, keys, frames):
    report = zcd_inspect.inspect_bytes(data)
    if not report['valid']:
        raise ValueError(report['errors'])
    clip, = report['clips']
    anim, = clip['anims']
    block, = anim['blocks']
    if (block['frames'] != frames or keys != [(t['bone'], t['kind']) for t in anim['tracks']]):
        raise ValueError("Unexpected serialized motion tracks")
    check_groups(block, len(keys))
    # Kind 0 supplies XYZ and positive W. A moving rotation either has
    # three scalars plus kind 7, or all four signed components explicitly.
    packed = np.zeros((frames, len(keys), 4))
    seen = np.zeros((len(keys), 4), dtype=bool)
    selector = {}
    for ch in block['channels']:
        i, lane = divmod(ch['item'], 4)
        kind = ch['kind']
        if kind in (0, 7):
            if i in selector or seen[i, 3] or keys[i][1] != zcd.TRACKS['boneRotation'][0]:
                raise ValueError("Invalid quaternion selector")
            selector[i] = 3 if kind == 0 else lane
            if kind == 0:
                if lane or seen[i].any():
                    raise ValueError("Invalid static rotation")
                packed[:, i, :3] = ch['xyz']
                seen[i, :3] = True
        elif kind in (2, 4):
            if seen[i, lane] or (lane == 3 and (i in selector or
                    keys[i][1] != zcd.TRACKS['boneRotation'][0] or not seen[i, :3].all())):
                raise ValueError(f"Invalid packed XYZ lane {lane} on track {i}")
            packed[:, i, lane] = ch['value'] if kind == 2 else ch['values']
            seen[i, lane] = True
        else:
            raise ValueError(f"Unexpected channel kind {kind}")
    if not seen[:, :3].all():
        raise ValueError("Missing packed XYZ component")
    out = np.zeros((frames, len(keys), 4))
    for i, (_, track_type) in enumerate(keys):
        v = packed[:, i, :3]
        if track_type == zcd.TRACKS['boneRotation'][0]:
            if seen[i, 3]:
                q = packed[:, i]
                if (not np.allclose(np.linalg.norm(q, axis=1), 1., atol=.0005) or
                        np.any(np.sum(q[:-1]*q[1:], axis=1) <= 0)):
                    raise ValueError('Invalid signed XYZW track')
                out[:, i] = q
                continue
            if i not in selector:
                raise ValueError('Missing rotation component')
            lane = selector[i]
            out[:, i, :lane] = v[:, :lane]
            out[:, i, lane+1:] = v[:, lane:]
            out[:, i, lane] = np.sqrt(np.maximum(0., 1. - np.sum(v*v, axis=1)))
        else:
            out[:, i, :3] = v
    return out


def emit_clip(model, folder, dictionary, name, q, height):
    '''Map glTF bone axes to the native rig. The controller supplies world motion.'''
    q = q.copy()
    arm = R.from_euler('y',180,degrees=True)*R.from_quat(q[:,126])
    q[:,0] = (arm*R.from_quat(q[:,0])).as_quat()
    xyz, rest = pose(model)
    shift = arm.apply(xyz[0])
    shift[:,1] += height
    tracks = [dict(kind='boneTranslation',bone='SKEL_ROOT',
                   keyframes=(shift[:,[0,2,1]]*[1,-1,1]).tolist())]
    bird = dictionary.startswith('wildlife@gbw_')
    for i, node in enumerate(model.g['nodes'][:126]):
        # Keep the complete Night Call mapping even on closed-mouth clips.
        # Always supply the neutral throat and jaw when they are at rest.
        face = bird and node['name'] in ('MH_Neck', 'FACIAL_C_Jaw')
        if not face and not node['name'].lower().startswith(('skel_', 'facial_')):
            continue
        values = q[:,i]
        # Grounded toes equal the bind rotation. Keep explicit fixed tracks
        # so a previously playing perch cannot contribute curled toes.
        toe = dictionary.startswith('wildlife@gbw_blackbird') and '_Toe_' in node['name']
        # The carry clip otherwise has 91 moving joints and no static
        # rotation. Its native pelvis stays in bind pose for the whole clip.
        pelvis = name == 'carry_land' and node['name'] == 'SKEL_Pelvis'
        if not (toe or pelvis or face) and np.allclose(values,rest[i],atol=1e-5):
            continue
        # Bind rotations are stored as float32 and may be just shorter
        # than unit length. Test angular difference with unit vectors.
        unit = values / np.linalg.norm(values,axis=1,keepdims=True)
        if np.min(np.abs(unit@unit[0])) > .9999999:
            values = values[:1]
        tracks.append(dict(kind='boneRotation',bone=node['name'],
                           keyframes=(values[:,[0,2,1,3]]*[1,-1,1,1]).tolist()))
    data = encode_pose(dictionary,name,len(q),tracks,direct=bird and name!='calling')
    folder.mkdir(parents=True,exist_ok=True)
    dest = folder/(dictionary+'.zcd')
    dest.write_bytes(data)
    subprocess.run([sys.executable,'-I',SCRIPTS/'stream-anim/zcd_inspect.py',dest],check=True)
    return zcd.joaat(dictionary), zcd.joaat(name), round((len(q)-1)*1000/60)


def fish_angles(fq):
    '''Convert all three axes to native ZXY order, in radians.'''
    basis = R.from_euler('x',90,degrees=True)
    native = R.from_euler('z',180,degrees=True)*basis*R.from_quat(fq)*basis.inv()
    zxy = native.as_euler('ZXY')
    assert np.allclose(R.from_euler('ZXY',zxy).as_matrix(), native.as_matrix(), atol=1e-6)
    return zxy[:,[1,2,0]]


def compile_motion(model, folder, inc):
    import feed
    q, root, _, fish, fq, _, crossing = dive(model)
    # The ped's collision volume crosses the water with its body. Baking
    # negative height into the skeleton as well would double the plunge.
    dive_info = emit_clip(model,folder,DIVE_DICT,CLIP,q[::3],0.)
    # Before the catch the fish swims independently in world space.
    rows = np.column_stack([-root[:,0]+root[0,0],root[:,2]-root[0,2],root[:,1],
                            -fish[:,0]+root[0,0],fish[:,2]-root[0,2],fish[:,1],fish_angles(fq)])
    assert np.isfinite(rows).all() and -.151 < np.min(rows[:,2]) < -.149
    assert rows[GRAB,2]<0 and rows[-1,2]>0
    assert len(rows)==415 and crossing[0]<GRAB<crossing[1]
    # Separate dictionaries keep each native system image under 0xfff0 bytes.
    # Repeat the joint pose at touchdown so both clips share a boundary frame.
    joints, body, _, prey, facing = feed.feed(model)
    land = feed.LAND
    assert np.allclose(body[0],0,atol=1e-5)
    assert np.allclose(prey[0],fish[-1]-root[-1],atol=.001)
    assert np.allclose(np.abs(np.sum(q[-1]*joints[0],axis=1)),1,atol=1.e-4)
    assert land < min(feed.HITS) <= max(feed.HITS) <= feed.STUN < feed.TURN < feed.SWALLOW < feed.REST < len(body)
    carry_info = emit_clip(model,folder,DICT+'_return','carry_land',joints[:land+1],0.)
    meal_info = emit_clip(model,folder,DICT+'_tiger_feed','strike_swallow_rest',joints[land:],0.)
    # After the catch, keep offsets local to the bird on the curved route to the branch.
    offset = prey-body
    meal = np.column_stack([-body[:,0],body[:,2],body[:,1],
                            -offset[:,0],offset[:,2],offset[:,1],fish_angles(facing)])
    assert np.isfinite(meal).all()
    inc.parent.mkdir(parents=True,exist_ok=True)
    with inc.open('w',encoding='ascii') as out:
        for name, info in [('hunt',dive_info), ('carry',carry_info), ('eat',meal_info)]:
            out.write('constexpr Motion %s{0x%08Xu,0x%08Xu,%u};\n' % (name,*info))
        for name in ('LAND','STUN','TURN','SWALLOW','REST'):
            out.write(f'constexpr unsigned {name}={getattr(feed,name)};\n')
        out.write(f'constexpr unsigned GRAB={GRAB};\n')
        out.write('constexpr unsigned hits[] = {'+', '.join(map(str,feed.HITS))+'};\n')
        for name, samples in [('path',rows), ('meal',meal)]:
            out.write(f'constexpr Sample {name}[] = {{\n')
            for row in samples:
                out.write('    {'+', '.join(f'{n:.8f}f' for n in row)+'},\n')
            out.write('};\n')


def compile_prop(args, stream):
    v,colors,faces = tiger_shark()
    with tempfile.TemporaryDirectory() as work:
        tmp = Path(work)
        obj = tmp/'tiger_shark.obj'
        with obj.open('w') as f:
            for x,y,z in v:
                f.write(f'v {x} {-z} {y}\n')
            for tri in faces:
                # Quantize the stock albedo to the prop shader's fixed swatches.
                shade = colors[tri].mean()
                mat = ('eye' if shade<.13 else 'back' if shade<.30 else
                       'silver' if shade<.49 else 'rim' if shade<.68 else 'belly')
                f.write(f'usemtl {mat}\nf {tri[0]+1} {tri[1]+1} {tri[2]+1}\n')
        base = args.game/'levels.rpf/levels/americas/props/electronics'
        for file,name in [('am_electronics.rpf/prop_am_camera_action_01a.zdr','camera'),
                          ('am_electronics_metadata.rpf/am_electronics.ztyp','am_electronics.ztyp')]:
            raw = subprocess.check_output([args.tool,'cat',base/file,'--names',args.names])
            assert len(raw) == (97040 if name=='camera' else 720896)
            (tmp/name).write_bytes(raw)
        # VISE loads a standalone one-entry MapTypes resource alongside the drawable.
        sys.path.insert(0,str(SCRIPTS/'stream-prop'))
        import map_types
        if map_types.mm3_64(FISH) != 0x1FE8F873149DE3C7:
            raise ValueError("Prey model hash mismatch")
        subprocess.run([sys.executable,'-I',SCRIPTS/'stream-prop/stream_prop.py','--obj',obj,
                        '--name',FISH,'--donor-typ',tmp/'am_electronics.ztyp','--out',stream,'--donor-dr',tmp/'camera',
                        '--palette','eye=4,1','back=4,0','silver=1,2','belly=0,1','rim=2,3'],check=True)

        sys.path.insert(0, str(ROOT/'kingfisher/species'))
        import earthworm
        if map_types.mm3_64(earthworm.NAME) != earthworm.MODEL:
            raise ValueError("Worm model hash mismatch")
        obj = tmp / "earthworm.obj"
        earthworm.write_obj(obj)
        subprocess.run([sys.executable,'-I',SCRIPTS/'stream-prop/stream_prop.py','--obj',obj,
                        '--name',earthworm.NAME,'--donor-typ',tmp/'am_electronics.ztyp','--out',stream,
                        '--donor-dr',tmp/'camera','--palette',
                        *(k+'='+v for k,v in earthworm.PALETTE.items())],check=True)


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('--sources-only',action='store_true')
    for name in ['game','tool','names','out','preview','inc']:
        ap.add_argument('--'+name,type=Path,required=name in ('game','tool','names'))
    args = ap.parse_args()
    ensure_sources(args)
    if args.sources_only: sys.exit(0)
    if not all([args.out,args.preview,args.inc]):ap.error('missing output paths')
    stream = args.out/'mods/stream/Kingfisher/addon'
    compile_motion(Model(args.preview/(BIRD+'.glb')), stream, args.inc)
    compile_prop(args,stream.parent)
