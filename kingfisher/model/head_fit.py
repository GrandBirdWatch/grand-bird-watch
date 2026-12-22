"""Anatomical corrections in bind space for the perched glTF study."""
from copy import copy
from PIL import Image,ImageDraw,ImageFont
from scipy.ndimage import gaussian_filter
import numpy as np
import perch_study as ps
import neck_sheen as ns
from rig import R, Model, skin, pose, global_pose
from sculpt import smooth, uv_surface, lerp, rgba, TEX_IDS

sl=ps.sl
OUT=sl.SRC/'full-brow'
REF=sl.ROOT/'build/kingfisher-ref'

def source(name):
    m=Model(ns.OUT/name)
    ps.perch(m,gaze=11.5)
    return m


def shape(xyz):
    x,y,z=xyz.T
    r=np.abs(x)
    # Common transform for eye, lid, jaw, tongue and skull, in mm.
    face=smooth(-1,13,y)*smooth(21,16,r)
    back=smooth(28,6,z)*smooth(-18,0,z)*smooth(1,23,y)
    eye=smooth(11,5.5,np.hypot(y-24,z-36))*smooth(5,9,r)
    dome=smooth(23,35,y)*smooth(-6,12,z)*smooth(50,37,z)
    brow=smooth(24,31,y)*smooth(28,43,z)*smooth(54,46,z)
    dz=3.7*back-1.45*eye-.08*(z-36)*eye
    dy=-1.82*dome-.95*brow-.42*eye+.045*(y-24)*eye
    # Thin the ventral edge at the base and straighten the distal ridge.
    dy+=1.04*np.exp(-((z-49)/8)**2)*smooth(20,14,y)
    dy+=.86*np.exp(-((z-49)/8)**2)*smooth(17,20,y)*smooth(26,22,y)
    dy-=.72*np.exp(-((z-73)/9)**2)*smooth(17,21,y)
    dy-=.61*np.exp(-((z-87)/4)**2)*smooth(15.4,17.5,y)
    dy+=.30*np.exp(-((z-87)/4)**2)*smooth(15.6,14.9,y)
    dz+=.95*smooth(80,90,z)
    # Lift the bill from the gape. Both mandibles and the tongue share the field.
    dy+=.084*(z-42)*smooth(36,49,z)
    dy+=1.08*np.exp(-((z-43.5)/2.35)**2-((y-8.2)/2.4)**2)
    dz+=.72*np.exp(-((z-41)/3)**2-((y-5)/2.4)**2)
    dy-=.25*np.exp(-((z-29)/7)**2)*smooth(25,34,y)
    # Feather volume above the bill base. Preserve the socket, culmen and tip.
    forehead=smooth(24.2,29.5,y)*smooth(26,40,z)*smooth(54,48,z)*smooth(14,6,r)
    dy+=2.85*forehead+.68*dome
    dz+=2.15*forehead
    return np.stack((x*(1-.04*back*face),y+face*dy,z+face*dz),axis=1)


def resculpt(m):
    for name,a,_ in m.parts():
        if name=='feather':continue
        pos=m.view(a['POSITION'])
        n=m.view(a['NORMAL'])
        original=pos.astype('f8')*1000
        j=np.stack([(shape(original+d)-shape(original-d))/.002 for d in np.eye(3)*.001],axis=1)
        assert np.min(np.linalg.det(j))>.2
        nn=np.linalg.solve(j,n[...,None])[...,0]
        n[:]=nn/np.linalg.norm(nn,axis=1,keepdims=True)
        pos[:]=shape(original)*.001
        assert np.array_equal(pos[original[:,1]<-1],(original*.001).astype('f4')[original[:,1]<-1])
        m.g['accessors'][a['POSITION']].update(min=pos.min(0).tolist(),max=pos.max(0).tolist())

def frame(m):
    mats=ps.matrices(m).copy()
    parts=list(m.parts())
    eyes=skin(m,parts[2][1],mats)[0]
    eye=eyes[m.view(parts[2][1]['POSITION'])[:,0]<-.005].mean(0)
    body=skin(m,parts[0][1],mats)[0]
    tip=body[body[:,2].argmax()]
    d=tip-eye
    angle=np.arctan2(d[1],d[2])+np.arctan2(29,247)
    rot=R.from_euler('x',angle).as_matrix()
    scale=np.hypot(247,29)/np.hypot(d[1],d[2])
    mats[:,:3,3]-=eye
    mats[:,:3,:]=rot@mats[:,:3,:]
    center=np.array([0.,-8.,66.])/scale
    return mats,center,scale
def align(m,w=1230,h=510):
    mats,center,scale=frame(m)
    return sl.render(m,True,w,h,shader=ns.shader(m),direction=(-1.,0.,0.),center=center,span=410/scale,mats=mats)

def refine(m,forehead_only=False):
    """Split shared edges only on the crown and eyes, keeping skin weights."""
    updates={}
    for name,a,tri in m.parts():
        if name=='feather':continue
        attrs={k:m.view(idx).copy() for k,idx in a.items()}
        pos=attrs['POSITION']
        norm=attrs['NORMAL']
        i,j=np.unique(np.sort(np.vstack([tri[:,[0,1]],tri[:,[1,2]],tri[:,[2,0]]]),axis=1),axis=0).T
        mid=(pos[i]+pos[j])*.5
        x,y,z=(mid*1000).T
        sel=(y>16)&(z<46)&(z>-5)
        if forehead_only:sel=(y>24)&(z>41)&(z<56.4)&(abs(x)<10)
        i,j=i[sel],j[sel]
        mid=mid[sel]
        lut={(int(u),int(v)):k+len(pos) for k,(u,v) in enumerate(zip(i,j))}
        faces=[]
        for tri0 in tri.tolist():
            pieces=[tri0]
            for u,v in zip(tri0,tri0[1:]+tri0[:1]):
                k=lut.get((min(u,v),max(u,v)))
                if k is None:continue
                tr=next(t for t in pieces if u in t and v in t)
                third=next(pt for pt in tr if pt!=u and pt!=v)
                pieces.remove(tr)
                pieces.extend([[u,k,third],[k,v,third]])
            faces.extend(pieces)
        idx=next(pr['indices'] for mesh in m.g['meshes'] for pr in mesh['primitives'] if pr['attributes']==a)
        updates[idx]=np.array(faces,tri.dtype).reshape(-1,1)
        # Hermite midpoint from the two tangent planes. Weld coincident UV seams.
        d=pos[j]-pos[i]
        dot=lambda u,v:np.sum(u*v,axis=1,keepdims=True)
        shift=(norm[j]*dot(d,norm[j])-norm[i]*dot(d,norm[i]))/8
        shift*=smooth(17,27,y[sel,None])*smooth(45,35,z[sel,None])
        shift=np.clip(shift,-.00052,.00052)
        _,weld=np.unique(np.round(mid,6),axis=0,return_inverse=True)
        delta=np.stack([np.bincount(weld,weights=k)/np.bincount(weld) for k in shift.T],axis=1)[weld]
        avg=norm[i]+norm[j]
        avg/=np.maximum(1.e-7,np.linalg.norm(avg,axis=1,keepdims=True))
        data=dict(POSITION=mid+delta,NORMAL=avg,TEXCOORD_0=.5*(attrs['TEXCOORD_0'][i]+attrs['TEXCOORD_0'][j]))
        channels=['0','1'] if 'JOINTS_1' in a else ['0']
        ids=np.hstack([attrs['JOINTS_'+s] for s in channels])
        wt=np.hstack([attrs['WEIGHTS_'+s] for s in channels])
        joints=np.zeros_like(ids[i])
        weights=np.zeros_like(wt[i])
        for k,(u,v) in enumerate(zip(i,j)):
            blend=np.bincount(np.r_[ids[u],ids[v]],weights=np.r_[wt[u],wt[v]],minlength=126)
            pick=np.argsort(-blend)[:joints.shape[1]]
            val=np.rint(255*blend[pick]/blend[pick].sum()).astype(int)
            val[0]+=255-val.sum()
            joints[k]=np.where(val,pick,0)
            weights[k]=val
        for k,s in enumerate(channels):
            data['JOINTS_'+s]=joints[:,4*k:4*k+4]
            data['WEIGHTS_'+s]=weights[:,4*k:4*k+4]
        for key,idx in a.items():
            updates[idx]=np.vstack([attrs[key],data[key]]).astype(attrs[key].dtype)
    chunks={}
    for idx,values in updates.items():
        acc=m.g['accessors'][idx]
        acc['count']=len(values)
        if 'min' in acc:acc.update(min=values.min(0).tolist(),max=values.max(0).tolist())
        chunks[acc['bufferView']]=values.tobytes()
    buf=bytearray()
    for i,view in enumerate(m.g['bufferViews']):
        start=view.get('byteOffset',0)
        blob=chunks.get(i,m.bin[start:start+view['byteLength']])
        buf.extend(bytes(-len(buf)%4))
        view.update(byteOffset=len(buf),byteLength=len(blob))
        buf.extend(blob)
    m.bin=buf

def plumage(m):
    def part(i):
        one=copy(m)
        one.g=dict(m.g,meshes=[m.g['meshes'][i]])
        return one
    size=1024
    xyz,inlay,jaw=uv_surface([part(0),part(2)],size)
    x,y,z=np.moveaxis(xyz,-1,0)
    x=abs(x)
    atlas=np.array(Image.fromarray(ns.texture(m,0)).resize((size,size),Image.Resampling.LANCZOS))
    rgb=atlas[:,:,:3].astype('f4')
    # Vary the direction and spacing of the feather tips over the crown.
    rng=np.random.default_rng(38)
    fuzz=gaussian_filter(rng.standard_normal(x.shape,dtype='f4'),.68)
    fibre=np.sin(7.7*y-1.6*z+.62*np.sin(x*2+y)+.72*fuzz)
    noise=.42*fuzz+.19*fibre
    Y=y+noise
    Z=z+.46*fuzz
    head=smooth(6,14,y)*smooth(-4,11,z)*smooth(51,44,z)*(~inlay)
    cap=smooth(17,27,y)
    row=2.62*z+.87*y+.018*x*x+.55*np.sin(1.7*y+.51*x)+.72*fuzz
    speck=smooth(-.1,.84,np.cos(row))*(.09+.91*smooth(-.52,.75,np.sin(1.65*x-1.68*y+.44*z+.9*np.sin(.8*z)+.6*fuzz)))
    feathers=lerp([14,81,106],[12,46,66],cap)
    feathers=lerp(feathers,[99,198,211],speck*(.19+.59*cap))
    def oval(cx,cy,rx,ry,slope=0):
        return smooth(1.34,.69,((Z-cx)/rx)**2+((Y-cy-slope*(Z-cx))/ry)**2)
    # Separate the white neck flash and ear patch from the dark orbital mask.
    patch=oval(16.1,13.1,9.3,2.25,.36)
    ear=oval(26.8,19.6,8.3,3.1,.12)
    feathers=lerp(feathers,[243,239,222],patch)
    feathers=lerp(feathers,[212,122,53],ear)
    eye=np.hypot(Z-36.2,Y-23.9)
    mask=np.maximum(smooth(6.2,3.25,eye),oval(40,23.1,11,3.45,-.12))
    feathers=lerp(feathers,[16,25,32],mask)
    feathers=lerp(feathers,[64,68,66],.65*np.exp(-((eye-3.32)/.38)**2))
    feathers=lerp(feathers,[199,128,58],oval(44.3,24.5,3.28,1.75,-.10))
    feathers=lerp(feathers,[18,31,43],smooth(37,49,Z)*smooth(2.15,.45,abs(Y-19.6+.035*(Z-40))))
    feathers=lerp(feathers,[227,220,199],smooth(35,43,z)*smooth(15,10,y)*smooth(12,8,x))
    feathers*=np.clip(1+.15*fuzz+.067*fibre,.56,1.41)[...,None]
    out=lerp(rgb,feathers,head)
    # Taper plumage into the commissure. Retain the sex-specific lower bill.
    edge=smooth(37.5,53,z)*smooth(2.5,.38,abs(y-19.5+.087*(z-42)))*smooth(11,6,x)
    out=lerp(out,[72,55,47],edge*(~inlay)*.78)
    ridge=smooth(49,59,z)*smooth(88,82,z)*smooth(18,21,y+.13*(z-55))*(~inlay)
    out=lerp(out,[60,68,81],ridge*.51*(1-jaw))
    iris=inlay & (x>5)
    out[iris]=rgb[iris]*[.54,.75,.88]+[2,4,8]
    TEX_IDS[m.g['images'][0]['name']]='body'
    m.set_materials({'body':rgba(out,atlas)})


def round_crown(m):
    # Same height correction across each section of the forehead, fading out
    # before the eye socket. Keep the last point on the upper bill fixed.
    from scipy.interpolate import PchipInterpolator
    z0=[6.2,10.8,17.2,21.,25.,29.,32.9,36.8,40.1,43.5,50.8,56.4,60.4]
    h0=[25.3,30.1,33.,33.8,34.,34.2,34.7,34.7,34.1,33.5,31.3,25.6,24.8]
    arc=PchipInterpolator([6.2,12,18,24,29,34,39,44,49,53,56.4,60.4],
                          [25.3,31.1,33.95,35.08,35.53,35.39,34.76,33.56,31.66,29.3,25.6,24.8])
    def bend(raw):
        x,y,z=raw.T
        w=smooth(6,15,z)*smooth(56.45,55,z)*smooth(15,6,abs(x))*smooth(23.5,28.5,y)
        r=raw.copy()
        r[:,1]+=w*(arc(np.clip(z,6.2,60.4))-np.interp(z,z0,h0))
        return r
    _,a,_=next(m.parts())
    pos=m.view(a['POSITION'])
    n=m.view(a['NORMAL'])
    raw=pos.astype('f8')*1000
    jac=np.stack([(bend(raw+d)-bend(raw-d))/.002 for d in np.eye(3)*.001],axis=1)
    assert np.min(np.linalg.det(jac))>.3
    nn=np.linalg.solve(jac,n[...,None])[...,0]
    n[:]=nn/np.linalg.norm(nn,axis=1,keepdims=True)
    pos[:]=bend(raw)*.001
    m.g['accessors'][a['POSITION']].update(min=pos.min(0).tolist(),max=pos.max(0).tolist())

def finish(m):
    refine(m)
    refine(m,forehead_only=True)
    refine(m,forehead_only=True)
    round_crown(m)

def validate(old,m):
    before,after=[global_pose(obj,pose(obj)[1][None])[0] for obj in (old,m)]
    fixed=np.r_[0:64,74:124]
    assert np.allclose(before[fixed],after[fixed],atol=1.e-8)
    assert np.allclose(np.linalg.inv(before[71])@before[125],np.linalg.inv(after[71])@after[125])
    for name,a,tri in m.parts():
        pos,n=skin(m,a,ps.matrices(m))
        assert np.isfinite(pos).all() and np.isfinite(n).all() and tri.max()<len(pos)
        weights=sum(m.view(v).sum(axis=1) for k,v in a.items() if k.startswith('WEIGHTS_'))
        assert np.all(weights==255)
        if name=='body':
            tip=pos[pos[:,2].argmax()]
        if name=='teeth':
            eye=pos[m.view(a['POSITION'])[:,0]<-.005].mean(0)
    print('tip height relative to near eye (mm)',(tip-eye)[1]*1000)
    assert abs((tip-eye)[1])<.003


def sheet(pairs):
    w,h=1080,824
    board=Image.new('RGB',(2*w+6,90+h+6+512),'white')
    d=ImageDraw.Draw(board)
    font=ImageFont.truetype('msyhbd.ttc',38)
    for col,title in enumerate(['调整前','调整后']):
        x=col*(w+6)
        d.rectangle((x,0,x+w-1,89),fill=['#193742','#075563'][col])
        d.text((x+37,43),title,fill='white',font=font,anchor='lm')
        board.paste(ps.tile(pairs[0][col],w,h,direction=(-1,.046,-.31),span=.196),(x,90))
        obj=pairs[1][col]
        view=sl.render(obj,True,w,512,shader=ns.shader(obj),direction=(-1,0,-.07),
                       center=np.array([0.,.018,.032]),span=.117,mats=ps.matrices(obj))
        board.paste(view,(x,96+h))
    board.save(OUT/'compare.png')
    board.resize((1300,860),Image.Resampling.LANCZOS).save(REF/'new-head.png')

    # Contour measured on the female side profile sg6.webp. Align render cameras
    # using only two landmarks, the eye centre and the tip, without stretching.
    edge=[(384,288),(392,260),(400,249),(416,233),(440,217),(464,210),(480,208),
          (496,208),(512,211),(536,217),(560,226),(576,234),(584,240),(608,244),
          (640,248),(672,253),(704,260),(736,267),(757,276),(736,280),(704,281),
          (672,283),(640,284),(600,283),(576,286),(552,296),(544,302)]
    diagram=Image.new('RGB',(2468,620),'white')
    for i,obj in enumerate(pairs[1]):
        x=i*1238
        diagram.paste(align(obj),(x,110))
        draw=ImageDraw.Draw(diagram)
        draw.rectangle((x,0,x+1229,109),fill='#193742')
        draw.text((x+36,53),['调整前','调整后'][i],font=font,fill='white',anchor='lm')
        draw.text((x+1186,53),'黄线为实拍轮廓',font=font,fill='#ffda71',anchor='rm')
        line=[(x+417+3*(u-510),110+231+3*(v-247)) for u,v in edge]
        draw.line(line,fill='#433b24',width=7,joint='curve')
        draw.line(line,fill='#ffda71',width=4,joint='curve')
    diagram.save(OUT/'contour.png')
    diagram.resize((1481,372),Image.Resampling.LANCZOS).save(REF/'contour-check.png')


if __name__=='__main__':
    pairs=[]
    details=[]
    for name in sl.NAMES:
        old=Model(ps.WATCH/name)
        m=source(name)
        plumage(m)
        resculpt(m)
        finish(m)
        m.save(OUT/name)
        saved=Model(OUT/name)
        validate(old,saved)
        pairs.append((old,saved))
        flat=Model(sl.SRC/'head-fit'/name)
        for obj in [flat,saved]:
            _,a,_=next(obj.parts())
            v,_=skin(obj,a,ps.matrices(obj))
            tip=v[v[:,2].argmax()]
            if obj is flat:target=tip
            else:assert np.allclose(target,tip,atol=1.e-7)
        details.append((flat,saved))
    sheet(pairs)

    w,h=1200,554
    head=Image.new('RGB',(2*w+6,h+92),'white')
    draw=ImageDraw.Draw(head)
    font=ImageFont.truetype('msyhbd.ttc',37)
    for col,obj in enumerate(details[1]):
        x=col*(w+6)
        draw.rectangle((x,0,x+w-1,91),fill=['#193742','#075563'][col])
        draw.text((x+36,44),['补圆前','补圆后'][col],font=font,fill='white',anchor='lm')
        view=sl.render(obj,True,w,h,shader=ns.shader(obj),direction=(-1,0,-.07),
                       center=np.array([0.,.018,.032]),span=.117,mats=ps.matrices(obj))
        head.paste(view,(x,92))
    head.save(OUT/'brow.png')
    head.resize((1444,388),Image.Resampling.LANCZOS).save(REF/'brow-check.png')
