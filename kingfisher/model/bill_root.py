"""Fit the forehead, gape and lore of the GLB to the supplied female profile."""
import numpy as np
from PIL import Image,ImageDraw,ImageFont
from copy import copy
from scipy.ndimage import gaussian_filter
import head_fit as hf
from head_fit import sl,ps,ns,Model,R,skin,smooth,lerp,uv_surface,TEX_IDS,rgba

OUT=sl.SRC/'bill-root'
REF=hf.REF

def camera(m,view=(1,.115,-.25)):
    mats=ps.matrices(m).copy()
    a,_,e=[a for _,a,_ in m.parts()]
    eyes=skin(m,e,mats)[0]
    eye=eyes[m.view(e['POSITION'])[:,0]>.005].mean(0)
    body=skin(m,a,mats)[0]
    tip=body[body[:,2].argmax()]
    front=sl.c.unit(view)
    right=sl.c.unit(np.cross([0,1,0],front))
    down=np.cross(right,front)
    basis=np.stack([right,down,front])
    delta=basis@(tip-eye)
    angle=np.arctan2(184,-594)-np.arctan2(delta[1],delta[0])
    turn=R.from_euler('z',angle).as_matrix()@basis
    axes=np.array([[0.,0.,-1.],[0.,-1.,0.],[1.,0.,0.]])
    scale=np.hypot(594,184)/np.linalg.norm(delta[:2])
    mats[:,:3,3]-=eye
    mats[:,:3,:]=axes.T@turn@mats[:,:3,:]
    center=axes.T@np.array([-18.,92.,0.])/scale
    return mats,center,scale

def aligned(m,view=(1,.115,-.25),w=1176,h=756):
    mats,center,scale=camera(m,view)
    return sl.render(m,True,w,h,shader=ns.shader(m),direction=(1,0,0),center=center,span=1176/scale,mats=mats)

def fit(xyz):
    x,y,z=xyz.T
    r=abs(x)
    # Raise the culmen locally to meet the short, nearly vertical forehead.
    upper=smooth(20,26,y)*smooth(14,6,r)
    forehead=upper*smooth(36,52,z)*smooth(68,56,z)
    cap=smooth(25,34,y)*smooth(0,15,z)*smooth(56,48,z)
    dy=-1.49*cap-.46*upper*np.exp(-((z-56.)/4.)**2)
    dz=-3.12*forehead-.68*cap+.53*cap*np.exp(-((z-46)/4)**2)
    # Curved cheek surface right above the mouth. Follow the eye and lid together.
    roll=smooth(11,5,np.hypot(y-23.6,z-35))*smooth(5,9,r)
    dy+=.18*(35-z)*roll
    dz+=.12*(y-23.6)*roll+.115*(z-35)*roll
    bulk=smooth(22,25,y)*smooth(32,27,y)*smooth(41,48,z)*smooth(55,50,z)
    # Fill out the pale throat at the lower hinge.
    throat=smooth(1,10,y)*smooth(16,12,y)*smooth(36,43,z)*smooth(53,46,z)*smooth(11,6,r)
    dz+=2.36*throat
    dy-=.38*throat
    dy-=.28*np.exp(-((z-52.4)/1.3)**2-((y-29.55)/1.2)**2)*upper
    dy-=.44*np.exp(-((z-54)/1.4)**2-((y-28.5)/1.6)**2)*upper
    dz+=.31*np.exp(-((z-55)/1.1)**2-((y-26.8)/1.5)**2)*upper
    dy+=.19*np.exp(-((z-54)/3)**2-((y-16)/2)**2)
    dz+=.75*np.exp(-((z-41)/2.5)**2-((y-5.5)/2)**2)*smooth(10,4,r)
    return np.stack([x*(1+.11*bulk),y+dy,z+dz],axis=1)

def adjust(m):
    for part,a,_ in m.parts():
        if part=='feather':continue
        pos=m.view(a['POSITION'])
        raw=pos.astype('f8')*1000.
        n=m.view(a['NORMAL'])
        jac=np.stack([(fit(raw+d)-fit(raw-d))/.002 for d in np.eye(3)*.001],axis=1)
        assert np.min(np.linalg.det(jac))>.17
        nn=np.linalg.solve(jac,n[...,None])[...,0]
        n[:]=nn/np.linalg.norm(nn,axis=1,keepdims=True)
        pos[:]=fit(raw)*.001
        m.g['accessors'][a['POSITION']].update(min=pos.min(0).tolist(),max=pos.max(0).tolist())

def pigment(m):
    def sub(model,i):
        obj=copy(model)
        obj.g=dict(model.g,meshes=[model.g['meshes'][i]])
        return obj
    xyz,inlay,jaw=uv_surface([sub(m,0),sub(m,2)],1024)
    x,y,z=np.moveaxis(xyz,-1,0)
    x=abs(x)
    # Project the two symmetric sides to the same profile for pigment landmarks.
    # The finished maps are ordinary UV textures and follow the head in 3D.
    mats,_,scale=camera(m)
    sample=copy(m)
    sample.bin=bytearray(m.bin)
    for part,a,_ in sample.parts():
        if part=='feather':continue
        pts=sample.view(a['POSITION'])
        pts[:,0]=abs(pts[:,0])
        pts[:]=skin(sample,a,mats)[0]
    surface,_,_=uv_surface([sub(sample,0),sub(sample,2)],1024)
    U=606-surface[:,:,2]*(scale*.001)
    V=286-surface[:,:,1]*(scale*.001)
    src=ns.texture(m,0)
    rgb=src[:,:,:3].astype('f4')
    rng=np.random.default_rng(12)
    f=gaussian_filter(rng.standard_normal(x.shape,dtype='f4'),.63)
    barb=np.sin(7.25*z-2.9*y+.6*np.sin(y)+f)
    noise=.25*f+.11*barb
    u=z+noise
    v=y+.27*f
    def oval(cz,cy,rz,ry,slope=0.):
        return smooth(1.22,.71,((u-cz)/rz)**2+((v-cy-slope*(u-cz))/ry)**2)
    fiber=np.clip(1+.23*f+.15*barb,.58,1.45)
    def tint(c,w):
        nonlocal rgb
        rgb=lerp(rgb,c,w*(~inlay))
    # Black lores with a grey-blue patch in front of the orbital rim.
    tint([20,23,39],oval(44.3,23.3,9.4,3.62,.08))
    A=U+2*f+1.7*barb
    B=V+3*f
    def patch(cx,cy,rx,ry,skew=0):
        return smooth(1.53,.5,((A-cx)/rx)**2+((B-cy-skew*(A-cx))/ry)**2)
    tint([45,52,72],patch(545,299,28,19)*.8)
    tint([109,139,167],patch(540,301,17,10,.22)*fiber*.59)
    tint([10,20,31],patch(583,253,58,5,-.44)*.9)
    front=smooth(566,493,A)*smooth(405,435,A)*smooth(329,312,B)*smooth(210,258,B)*smooth(1,4,x)
    spots=.5+.5*np.sin(2.3*z+.8*y+.7*f)
    tint(lerp([21,24,42],[62,93,130],spots*fiber),front*.92)
    gold=patch(474,300,33,17,-.16)*smooth(2,4,x)
    tint(np.array([207,130,58])*fiber[...,None],gold)
    tint([130,56,34],patch(419,330,24,5,-.09)*smooth(1,3,x))
    tint([54,20,22],patch(418,329,21,3,-.09)*smooth(1,3,x))
    # Slim keratin ridge and tapered mouth seam, reaching beneath the eye.
    top=smooth(48,55,z)*smooth(90,84,z)*(1-jaw)
    ridge=y+.145*(z-55)
    tint([86,101,138],top*smooth(20.3,24.6,ridge)*.8)
    tint([111,127,164],top*np.exp(-((ridge-23.45)/.37)**2)*.63)
    gap=V-(344+.114*(600-U)+.00019*(600-U)**2)
    side=smooth(2,5,x)
    base=smooth(626,590,A)*smooth(418,552,U)*side*.9
    tint([36,29,43],base*smooth(19,5,abs(gap)))
    tint([189,80,37],base*np.exp(-(gap/5.3)**2))
    tint([248,158,80],base*np.exp(-((gap+1.3)/2.8)**2))
    tint([228,237,247],smooth(35,44,z)*smooth(57,50,z)*smooth(18,13,v)*smooth(13,9,x)*smooth(2,8,y))
    # Tight dark feather edge along the bill and a narrow cool eyelid.
    lower=smooth(398,432,A)*smooth(555,495,A)*smooth(334,320,B)
    tint([30,28,42],lower*smooth(312,325,B)*.86)
    tint([20,25,44],patch(504,337,53,6,.048)*.81)
    tint([115,120,134],np.exp(-((np.hypot((U-611)*.91,(V-286))-32)/2.4)**2)*.48)
    tint([237,158,76],patch(463,305,18,12,-.29)*fiber*.47)
    tint([98,51,40],patch(418,331,20,3.7,-.08)*.82)
    # Deep blue-black globe, with a cooler sky reflection in the upper hemisphere.
    iris=inlay&(x>5)
    rgb[iris]=lerp(rgb[iris]*.79+[2,5,11],[69,105,162],smooth(23.7,26.2,y[iris])*.86)
    m.g['materials'][2]['pbrMetallicRoughness']['roughnessFactor']=.24
    TEX_IDS[m.g['images'][0]['name']]='body'
    m.set_materials({'body':rgba(rgb,src)})

def render_pair(pairs):
    # The roll in the reference camera is for comparison only.
    w,h=1176,756
    board=Image.new('RGB',(2*w+6,h+92),'white')
    d=ImageDraw.Draw(board)
    font=ImageFont.truetype('msyhbd.ttc',37)
    for i,obj in enumerate(pairs[1]):
        x=(w+6)*i
        d.rectangle((x,0,x+w-1,91),fill=['#193742','#075563'][i])
        d.text((x+36,44),['调整前','调整后'][i],fill='white',font=font,anchor='lm')
        img=aligned(obj)
        board.paste(img,(x,92))
        if i:img.save(OUT/'female.png')
    board.save(OUT/'compare.png')
    board.resize((1450,521),Image.Resampling.LANCZOS).save(REF/'hinge-check.png')
    w,h=1060,828
    sides=Image.new('RGB',(2*w+6,h),'white')
    for i,(_,obj) in enumerate(pairs):
        view=ps.tile(obj,w,h,direction=(-1,.046,-.31),span=.196)
        sides.paste(view,((w+6)*i,0))
    sides.save(OUT/'perch.png')
    sides.resize((1160,452),Image.Resampling.LANCZOS).save(REF/'sides-check.png')


def check(old,m):
    assert old.g['nodes']==m.g['nodes']
    assert np.array_equal(ps.matrices(old),ps.matrices(m))
    for (part,a,t),(_,prev,pt) in zip(m.parts(),old.parts()):
        assert np.array_equal(t,pt)
        pos,n=skin(m,a,ps.matrices(m))
        before,_=skin(old,prev,ps.matrices(old))
        raw=old.view(prev['POSITION'])
        fixed=(raw[:,2]>.07)|(raw[:,1]<0)
        assert np.isfinite(pos).all() and np.isfinite(n).all()
        assert np.allclose(pos[fixed],before[fixed],atol=1e-8)
        if part=='feather':assert np.array_equal(pos,before)
    mats,_,scale=camera(m)
    _,a,_=next(m.parts())
    root=skin(m,a,mats)[0][187]
    print('Upper beak base in reference frame:',np.round([606-scale*root[2],286-scale*root[1]],1))


if __name__=='__main__':
    pairs=[]
    for name in sl.NAMES:
        old=Model(hf.OUT/name)
        obj=Model(hf.OUT/name)
        adjust(obj)
        pigment(obj)
        obj.save(OUT/name)
        saved=Model(OUT/name)
        check(old,saved)
        pairs.append((old,saved))
    assert not np.array_equal(ns.texture(pairs[0][1],0),ns.texture(pairs[1][1],0))
    render_pair(pairs)
