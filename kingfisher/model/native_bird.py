"""Bake the final study onto the game's four original topology levels.

The separate fragment keeps native bone names and animated axes. Its joint
offsets are solved at frame zero of the native perch. This avoids embedding
the folded wing rotations into a mesh that must also flap and dive.
"""
from copy import deepcopy
import hashlib
import subprocess
from struct import unpack_from, pack_into
from scipy.spatial import cKDTree
from PIL import Image
import numpy as np

import half_neck as hn
from half_neck import sl, ns, br, ps, Model, pose, inverse_bind, global_pose, skin
from rig import sample, project
import sculpt
from sculpt import BIRD, DONOR, FEMALE_ALBEDO, LODS
import profile_fit
import head_fit

RIG = 'crb_kingfisher_rig_00'
FRAGMENT_SHA = '5451cfd9c902bdd1fc416bb2c557ecc100ab1ec7bd4bc539b88d31267f8c9a22'

FRAGMENTS = {
    FRAGMENT_SHA: DONOR,
    '177b508bfdf5d1f9e128898f7d3d0d9e34d1b0e600c159a8179b135a42d1a9cd': 'crb_robin_american_m_00',
}


def study(path):
    model = Model(path)
    profile_fit.plumage(model)
    sculpt.sculpt(model, profile_fit.profile)
    reference = deepcopy(model)
    sl.shorten(model)
    ns.feathers(model)
    ns.fit(model)
    ps.perch(model, gaze=11.5, reference=reference)
    head_fit.plumage(model)
    head_fit.resculpt(model)
    head_fit.finish(model)
    br.adjust(model)
    br.pigment(model)
    before = deepcopy(model)
    hn.fit(model)
    hn.verify(before, model)
    return model


def game_vec(vec):
    return np.asarray(vec)[[0,2,1]] * [1,-1,1]


def fragment(raw, original, native, rig=RIG):
    # 1.0.2.1 fragment, layout per vicerpf FORMAT.md. Do not touch the
    # fourth float of each vector: these slots contain bone metadata.
    source = FRAGMENTS.get(hashlib.sha256(raw[16:]).hexdigest())
    if (raw[:4] != b'RSC8' or not source or
            not all(source in m['name'] for m in original.g['meshes'])):
        raise ValueError('Unsupported bird fragment')
    buf = bytearray(raw[16:])
    skel = 0xbd20
    assert unpack_from('<H',buf,skel+108)[0] == 124
    bones, inv, local = [unpack_from('<Q',buf,skel+k)[0]-0x50000000 for k in (40,48,56)]
    for suffix in ('.#ft',''):
        src = (source+suffix+'\0').encode()
        assert buf.count(src)==1
        name = (rig+suffix+'\0').encode('ascii')
        if len(name)>len(src):
            raise ValueError('Fragment name exceeds the native slot')
        buf = buf.replace(src,name.ljust(len(src),b'\0'))
    for address, stride, start, old, new in [
        (bones,80,16,pose(original)[0],pose(native)[0]),
        (local,64,48,pose(original)[0],pose(native)[0]),
        (inv,64,48,inverse_bind(original)[:,:3,3],inverse_bind(native)[:,:3,3]),
    ]:
        for i in range(124):
            off = address + stride*i + start
            if not np.allclose(unpack_from('<3f',buf,off),game_vec(old[i]),atol=1e-7):
                raise ValueError(f'Unexpected original joint {i}')
            if not np.allclose(old[i],new[i],atol=1e-8,rtol=0):
                pack_into('<3f',buf,off,*game_vec(new[i]))
            assert np.allclose(unpack_from('<3f',buf,off),game_vec(new[i]),atol=1e-7)
    return raw[:16]+buf


def bounds(m,a):
    v=m.view(a['POSITION'])
    m.g['accessors'][a['POSITION']].update(min=v.min(0).tolist(),max=v.max(0).tolist())


def solve(m,approved,qs):
    base=global_pose(m,qs)[0]
    target=hn.world(approved)
    for i in [3,4,5,6,7,20,21,22,*range(35,105)]:
        parent=next(j for j,n in enumerate(m.g['nodes']) if i in n.get('children',[]))
        origin=base[parent,:3,3] if i==3 else target[parent,:3,3]
        m.g['nodes'][i]['translation']=(base[parent,:3,:3].T@(target[i,:3,3]-origin)).tolist()
    inverse_bind(m)[:]=np.linalg.inv(hn.world(m)[:126])
    mats=global_pose(m,qs)[0][:126]@inverse_bind(m)
    for (nm,a,t),(_,aa,tt) in zip(m.parts(),approved.parts()):
        v=m.view(a['POSITION'])
        assert np.array_equal(m.view(a['TEXCOORD_0']), approved.view(aa['TEXCOORD_0'])[:len(v)])
        goal,nn=skin(approved,aa,hn.ps.matrices(approved))
        tx=hn.blend(m,a,mats)
        v[:]=np.linalg.solve(tx[:,:,:3],(goal[:len(v)]-tx[:,:,3])[:,:,None])[:,:,0]
        normals=np.linalg.solve(tx[:,:,:3],nn[:len(v),:,None])[:,:,0]
        m.view(a['NORMAL'])[:]=normals/np.linalg.norm(normals,axis=1,keepdims=True)
        bounds(m,a)
        assert np.allclose(skin(m,a,mats)[0],goal[:len(v)],atol=1e-7)
    return mats


def fit_vertices(p, norms, hi, src_hi, b):
    """Local affine fit of the high-res deformation on each reduced vertex set."""
    ref=src_hi.view(b['POSITION']).astype(float)
    target=hi.view(b['POSITION']).astype(float)
    p=p.astype(float)
    dist,idx=cKDTree(ref).query(p,k=18)
    w=1/(dist**2+.001**2)**1.5
    w/=w.sum(axis=1,keepdims=True)
    x=ref[idx]-p[:,None]
    delta=(target-ref)[idx]
    design=np.concatenate([x,np.ones_like(x[:,:,:1])],axis=2)
    left=design.transpose(0,2,1)*w[:,None]
    coef=np.linalg.solve(left@design+np.diag([3.e-7]*3+[0]),left@delta)
    fitted=p+coef[:,3]
    exact=dist[:,0]<.00001
    fitted[exact]=target[idx[exact,0]]
    # Transfer the correction rather than replacing split/card normals.
    correction=hi.view(b['NORMAL'])-src_hi.view(b['NORMAL'])
    n=norms.astype(float)+np.einsum('ni,nij->nj',w,correction[idx])
    return fitted,n/np.linalg.norm(n,axis=1,keepdims=True)


def transfer(src,dest,a,hi,src_hi,b):
    fitted,n=fit_vertices(src.view(a['POSITION']),src.view(a['NORMAL']),hi,src_hi,b)
    dest.view(a['POSITION'])[:]=fitted
    dest.view(a['NORMAL'])[:]=n
    bounds(dest,a)


def albedos(model):
    # Native small birds use a fixed shader and 512px TTDB layers. Bake
    # the blue glint mask to the albedo while retaining the original alpha.
    result={}
    for i,key in enumerate(('body','feather')):
        rgba=ns.texture(model,2*i)
        rgba=np.array(Image.fromarray(rgba).resize((512,512),Image.Resampling.LANCZOS))
        sheen=ns.texture(model,6+i)[:,:,2:3]/255.
        rgb=rgba[:,:,:3]+sheen*[18.,45.,64.]
        result[key]=sculpt.rgba(rgb,rgba)
    return result


def bake(source,staged,joined,preview,materials,out,exe,game):
    native=Model(joined)
    original=Model(joined)
    perch=Model(next((sl.ROOT/'build/kingfisher-fish/perch').rglob('*.glb')))
    t=np.zeros(1)
    qs=project(native,sample(perch,t,[89,176]),t)
    for i,name in enumerate(sl.NAMES):
        path=preview.with_name(name)
        approved=study(path)
        if not i:
            mats=solve(native,approved,qs)
        textures=albedos(approved)
        body=FEMALE_ALBEDO if i else f'{BIRD}_body_c0_000_ab.png'
        (materials/body).write_bytes(textures['body'])
        (materials/f'{BIRD}_feather_c0_000_ab.png').write_bytes(textures['feather'])
        obj=deepcopy(native)
        obj.set_materials(textures)
        for group in ('meshes','nodes'):
            for item in obj.g[group]:
                item['name']=item['name'].replace(DONOR,BIRD)
        obj.g['materials'][1].update(alphaMode='MASK',alphaCutoff=.42)
        obj.save(path)
        sl.render(obj,True,1000,800,direction=(-1,.046,-.31),span=.196,
                  center=np.array([0.,-.022,.002]),mats=mats).save(out/f'perch-{i}.png')
    for (part,b,_),(_,orig,_) in zip(native.parts(),original.parts(),strict=True):
        assert orig==b
        for lod in LODS:
            file,=source.rglob(f'{DONOR}_{part}_00{lod}.zdd.glb')
            dst=staged/file.relative_to(source)
            src,dest=Model(file),Model(dst)
            _,a,tri=next(src.parts())
            if lod=='+hi':
                assert np.array_equal(src.view(a['POSITION']),original.view(b['POSITION']))
                for key in ('POSITION','NORMAL'):
                    dest.view(a[key])[:]=native.view(b[key])
                bounds(dest,a)
            else:
                transfer(src,dest,a,native,original,b)
            assert np.array_equal(tri,next(dest.parts())[2])
            for key,idx in a.items():
                assert np.isfinite(dest.view(idx)).all()
                if key not in ('POSITION','NORMAL'):
                    assert np.array_equal(dest.view(idx),src.view(idx))
            dest.save(dst)
    raw=subprocess.check_output([exe,'cat','--loose',game/'packs.rpf/packs/base/models/metaped_fragments.rpf'/(DONOR+'.zft')])
    (out/(RIG+'.zft')).write_bytes(fragment(raw,original,native))
    print('PASS native perch, halved neck, independent fragment, nine LOD meshes')



def verify_drawable(path, model):
    """Decode the native position stream (RSC8, 24/24/16-bit format)."""
    data = path.read_bytes()
    size = unpack_from('<I',data,8)[0] & ~15
    _,attrs,_ = next(model.parts())
    pos = model.view(attrs['POSITION'])
    for offset in range(16,size-64,8):
        gfx = unpack_from('<Q',data,offset+24)[0]-0x60000000
        decl = unpack_from('<Q',data,offset+64)[0]-0x50000000+16
        if not (0<=gfx<len(data)-size-16 and 16<=decl<size-260 and data[decl+208]==8):
            continue
        base = 16+size+gfx
        start = base+unpack_from('<I',data,decl)[0]
        x,y,z,axis,sx,sy,sz = unpack_from('<3fI3f',data,base+96)
        word = np.frombuffer(data,'<u8',len(pos),start)
        a = ((word>>8)&0xffffff)*sx+x
        b = (((word>>32)&0xffff)*256+(word&255))*sy+y
        c = (word>>48)*sz+z
        native = np.stack([(c,b,a),(b,c,a),(a,b,c)][axis],1)
        err = np.max(abs(native-pos[:,[0,2,1]]*[1,-1,1]))
        if err < 5.e-6:
            print(f'PASS {path.name}: {len(pos)} positions, max error {err*1000:.5f} mm')
            return base, decl
    raise ValueError(f'Position readback failed: {path.name}')
