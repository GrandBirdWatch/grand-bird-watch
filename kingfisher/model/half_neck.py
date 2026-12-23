"""Half-length cervical chain for the perched male and female preview models."""
import numpy as np
from PIL import Image,ImageDraw,ImageFont
import bill_root as br
from bill_root import Model,ps,sl,ns,smooth,skin,REF
from rig import pose,global_pose,inverse_bind

OUT=sl.SRC/'half-neck'
CHAIN=[64,65,68,69,71]


def world(m):
    return global_pose(m,pose(m)[1][None])[0]


def blend(m,a,mats):
    keys=[k for k in a if k.startswith('JOINTS_')]
    joints=np.hstack([m.view(a[k]) for k in keys])
    w=np.hstack([m.view(a[k.replace('JOINTS_', 'WEIGHTS_')]) for k in keys]).astype(float)
    w/=w.sum(axis=1,keepdims=True)
    return np.einsum('nj,njab->nab',w,mats[joints,:3])


def fit(m):
    old=world(m)
    original=ps.matrices(m)
    rest=np.linalg.inv(inverse_bind(m).astype('f8'))
    assert m.g['skins'][0]['joints']==list(range(len(rest)))
    assert [m.g['nodes'][i]['name'] for i in CHAIN]==['SKEL_Neck0','SKEL_Neck1','SKEL_Neck2','SKEL_Neck3','SKEL_Head']
    # Shorten each cervical link in the posed and bind skeletons alike.
    # Helpers, skull, lower jaw and gaze nodes inherit the corresponding shift.
    def translate(i,d):
        rest[i,:3,3]+=d
        for child in m.g['nodes'][i].get('children',[]):
            translate(child,d)
    xyz=pose(m)[0]
    for parent,i in zip(CHAIN,CHAIN[1:]):
        m.g['nodes'][i]['translation']=(.5*xyz[i]).tolist()
        translate(i,.5*(rest[parent,:3,3]-rest[i,:3,3]))
    ib=inverse_bind(m)
    ib[64:74]=np.linalg.inv(rest[64:74])
    ib[124:126]=np.linalg.inv(rest[124:126])
    after=world(m)
    delta=after[71,:3,3]-old[71,:3,3]
    new=ps.matrices(m)
    # Smooth the shortening through the throat and nape. The full head
    # travels as one piece, without squashing the eye or flattening the crown.
    def tuck(v):
        x,y,z=v.T
        mantle=smooth(.009,.021,abs(x-.002))
        front=smooth(.011,.029,z)
        mantle*=1.-.73*smooth(.019,.029,z)
        w=smooth(-.006+.009*mantle-.004*front*(1-mantle),.0155+.003*mantle,y)*smooth(-.033,-.016,z)
        result=v+w[:,None]*delta
        front=smooth(.003,.024,z)
        depth=(1-front)*smooth(-.012,.023,y)+front*smooth(-.015,.017,y)
        depth*=smooth(-.033,-.015,z)*(1-mantle*smooth(.014,.002,y))
        result[:,2]=z+depth*delta[2]
        result[:,2]+=.00072*front*np.exp(-((y+.004)/.007)**2)*smooth(.022,.009,abs(x-.002))
        return result

    for part,a,_ in m.parts():
        if part=='feather':continue
        pos=m.view(a['POSITION'])
        normal=m.view(a['NORMAL'])
        v,n=skin(m,a,original)
        goal=tuck(v)
        jac=np.stack([(tuck(v+d)-tuck(v-d))/2.e-6 for d in np.eye(3)*1.e-6],axis=1)
        assert np.linalg.det(jac).min()>.08
        nn=np.linalg.solve(jac,n[...,None])[...,0]
        xform=blend(m,a,new)
        # Solve back into the bind mesh so the GLB renders the same pose.
        sel=(v[:,1]>-.022)|np.any(abs(xform-blend(m,a,original))>1e-10,axis=(1,2))
        def local(vec):
            return np.linalg.solve(xform[sel,:,:3],vec[sel,:,None])[...,0]
        pos[sel]=local(goal-xform[:,:,3])
        norms=local(nn)
        normal[sel]=norms/np.linalg.norm(norms,axis=1,keepdims=True)
        assert np.allclose(skin(m,a,new)[0],goal,atol=1.e-7)
        m.g['accessors'][a['POSITION']].update(min=pos.min(0).tolist(),max=pos.max(0).tolist())


def verify(old,m):
    a,b=world(old),world(m)
    def lengths(mat):
        return np.linalg.norm(np.diff(mat[CHAIN,:3,3],axis=0),axis=1)
    for x,y in [(a,b),(np.linalg.inv(inverse_bind(old)),np.linalg.inv(inverse_bind(m)))]:
        assert np.allclose(lengths(y),lengths(x)*.5,atol=1e-8)
    assert np.array_equal(a[:64],b[:64])
    assert np.array_equal(a[74:124],b[74:124])
    assert np.array_equal(a[:,:3,:3],b[:,:3,:3])
    delta=b[71,:3,3]-a[71,:3,3]
    for (name,attrs,tri),(_,prior,t) in zip(m.parts(),old.parts()):
        v,n=skin(m,attrs,ps.matrices(m))
        v0,_=skin(old,prior,ps.matrices(old))
        assert np.array_equal(tri,t) and np.all(np.isfinite(n))
        assert np.allclose(v[v0[:,1]<-.025],v0[v0[:,1]<-.025],atol=1.e-7)
        head=(v0[:,1]>.023)|(v0[:,2]>.038)
        assert np.allclose(v[head],v0[head]+delta,atol=1.e-7)
        if name=='feather':assert np.array_equal(v,v0)
    print('neck length (mm)',1000*lengths(a).sum(),1000*lengths(b).sum())


def main():
    pairs=[]
    for name in sl.NAMES:
        old=Model(br.OUT/name)
        m=Model(br.OUT/name)
        fit(m)
        m.save(OUT/name)
        saved=Model(OUT/name)
        verify(old,saved)
        pairs.append((old,saved))

    w,h=1080,846
    board=Image.new('RGB',(2*w+6,h+96+550),'white')
    d=ImageDraw.Draw(board)
    font=ImageFont.truetype('msyhbd.ttc',37)
    for i in range(2):
        x=i*(w+6)
        d.rectangle((x,0,x+w-1,89),fill=['#193742','#075563'][i])
        d.text((x+36,44),['调整前','颈部缩短 50%'][i],fill='white',font=font,anchor='lm')
        board.paste(ps.tile(pairs[0][i],w,h,direction=(-1,.046,-.31),span=.196),(x,90))
        m=pairs[1][i]
        tile=sl.render(m,True,w,550,shader=ns.shader(m),direction=(-1,.095,.39),
                       center=np.array([0.,.009,.026]),span=.127,mats=ps.matrices(m))
        board.paste(tile,(x,h+96))
    board.save(OUT/'compare.png')
    board.resize((1300,896),Image.Resampling.LANCZOS).save(REF/'half-neck-check.png')


if __name__=='__main__':
    main()
