"""Sample local rotations from vicerpf GLBs, retaining the target bind offsets."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'model'))
from sculpt import Model, np, BIRD
from scipy.spatial.transform import Rotation as R, Slerp


def pose(m):
    nodes=m.g['nodes']
    xyz=np.array([n.get('translation',[0,0,0]) for n in nodes])
    rot=np.array([n.get('rotation',[0,0,0,1]) for n in nodes])
    return xyz,rot


def sample(m, times, lengths):
    anim=m.g['animations'][0]
    out={}
    for ch in anim['channels']:
        if ch['target']['path'] != 'rotation':
            continue
        sm=anim['samplers'][ch['sampler']]
        t=m.view(sm['input']).ravel()
        if len(t) not in lengths:
            continue
        name=m.g['nodes'][ch['target']['node']]['name']
        if name in out:
            raise ValueError(name)
        out[name]=Slerp(t,R.from_quat(m.view(sm['output'])))(np.clip(times,t[0],t[-1])).as_quat()
    return out


def project(m, tracks, times):
    xyz,q=pose(m)
    return np.stack([tracks.get(n['name'],np.tile(q[i],(len(times),1)))
                     for i,n in enumerate(m.g['nodes'])],axis=1)


def global_pose(m,qs):
    xyz,_=pose(m)
    r=R.from_quat(qs.reshape(-1,4)).as_matrix().reshape(*qs.shape[:2],3,3)
    mat=np.tile(np.eye(4), (*qs.shape[:2],1,1))
    mat[:,:,:3,:3]=r
    mat[:,:,:3,3]=xyz
    def walk(i):
        for kid in m.g['nodes'][i].get('children',[]):
            mat[:,kid]=mat[:,i]@mat[:,kid]
            walk(kid)
    for root in m.g['scenes'][0]['nodes']:
        walk(root)
    return mat

def inverse_bind(m):
    a=m.g['accessors'][m.g['skins'][0]['inverseBindMatrices']]
    v=m.g['bufferViews'][a['bufferView']]
    return np.frombuffer(m.bin,'<f4',a['count']*16,offset=v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,4,4).transpose(0,2,1)


def skin(m, a, mats):
    keys=[i for i in ('0','1') if 'JOINTS_'+i in a]
    ids=np.hstack([m.view(a['JOINTS_'+i]) for i in keys])
    weights=np.hstack([m.view(a['WEIGHTS_'+i]) for i in keys])
    weights=weights/np.maximum(weights.sum(1,keepdims=True),1.e-8)
    xform=np.einsum('nj,njab->nab',weights,mats[ids,:3])
    pos=np.einsum('nij,nj->ni',xform[:,:,:3],m.view(a['POSITION']))+xform[:,:,3]
    normals=np.einsum('nij,nj->ni',xform[:,:,:3],m.view(a['NORMAL']))
    return pos,normals
