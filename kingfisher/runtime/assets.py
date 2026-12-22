"""Compile the shared dive into a VISE ClipStore dictionary and runtime samples."""
from pathlib import Path
import argparse
import sys
import subprocess
import struct
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SCRIPTS = ROOT / 'build/deps/VISE-0.9.5/scripts'
sys.path[:0] = [str(SCRIPTS/'stream-anim'), str(ROOT/'kingfisher/motion')]
import zcd_write as zcd
import zcd_inspect
from dive import BIRD, Model, R, TIME, GRAB, dive, tiger_shark, np, pose

DICT = 'wildlife@kingfisher_v2'
DIVE_DICT = DICT+'_water'
CLIP = 'hover_catch'
FISH = 'ec_sea_monster_rc_blockout'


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


def encode_pose(dictionary, name, frames, tracks):
    """Use stock slot padding and reconstruct a stable quaternion component."""
    remap = {}
    encoded = []
    original = {}
    for tr in tracks:
        key = (zcd.joaat(tr['bone']), zcd.TRACKS[tr['kind']][0])
        values = np.asarray(tr['keyframes'])
        original[key] = values
        if tr['kind']=='boneRotation' and len(values)>1:
            # Store the three smaller components, even if W crosses zero.
            # The writer puts the derived lane last. Map it back below.
            missing = int(np.argmax(np.min(np.abs(values),axis=0)))
            order = [i for i in range(4) if i!=missing]+[missing]
            remap[key] = order
            tr = dict(tr,keyframes=values[:,order].tolist())
        encoded.append(tr)
    # emit_clip already supplies native root axes. Avoid VISE's extra half-turn.
    clip = dict(name=name,frames=frames,fps=60,tracks=encoded,root_space='native')
    data = bytearray(zcd.compile_clips(dictionary,[clip]))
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
    cursor = seq+32+block['frame_off']+frames*block['frame_len']+22
    for kind, slots in enumerate(block['items']):
        for slot in slots:
            idx,lane = divmod(slot,4)
            if keys[idx] in remap:
                assert kind in (2,4,7)
                struct.pack_into('<H',data,cursor,4*idx+remap[keys[idx]][lane])
            cursor += 2
        # Zero means the first bone (right upper arm), not an unused lane.
        for _ in range(-len(slots)%4):
            struct.pack_into('<H',data,cursor,4*count)
            cursor += 2
    assert cursor==seq+32+block['data_len']
    struct.pack_into('<I',data,seq+16,cursor-seq)
    # Reconstruct every frame from the serialized dictionary, including
    # static rotations, and bound the error against the source local pose.
    out = np.zeros((frames,count,4))
    for ch in decode()['channels']:
        i,lane = divmod(ch['item'],4)
        kind = ch['kind']
        if kind==0:
            out[:,i,:3] = ch['xyz']
            lane = 3
        if kind in (0,7):
            out[:,i,lane] = np.sqrt(np.maximum(0,1-(out[:,i]**2).sum(axis=1)))
        elif kind==2:
            out[:,i,lane] = ch['value']
        elif kind==4:
            out[:,i,lane] = ch['values']
        else:
            raise ValueError(kind)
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
    for i, node in enumerate(model.g['nodes'][:126]):
        if not node['name'].lower().startswith(('skel_', 'facial_')):
            continue
        values = q[:,i]
        if np.allclose(values,rest[i],atol=1e-5):
            continue
        if np.min(np.abs(values@values[0])) > .9999999:
            values = values[:1]
        tracks.append(dict(kind='boneRotation',bone=node['name'],
                           keyframes=(values[:,[0,2,1,3]]*[1,-1,1,1]).tolist()))
    data = encode_pose(dictionary,name,len(q),tracks)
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
        # Existing unused-in-map prototype slot, so VFS can swap the
        # drawable live without adding a type to an already loaded table.
        sys.path.insert(0,str(SCRIPTS/'stream-prop'))
        import map_types
        meta = map_types.Meta((tmp/'am_electronics.ztyp').read_bytes())
        _, entries = map_types._archetypes(meta)
        ptr = map_types._find(meta,entries,FISH)
        assert ptr and meta.u64(meta.where(ptr)+8)==meta.u64(meta.where(ptr)+32)==0x43CB05069CCE6EAC
        subprocess.run([sys.executable,'-I',SCRIPTS/'stream-prop/stream_prop.py','--obj',obj,
                        '--replace','--donor-model',FISH,'--out',stream,'--donor-dr',tmp/'camera',
                        '--palette','eye=4,1','back=4,0','silver=1,2','belly=0,1','rim=2,3'],check=True)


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
