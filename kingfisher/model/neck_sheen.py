"""Compact neck and blue dorsal sheen, derived from the short-leg preview rig."""
from copy import copy
from io import BytesIO
from PIL import Image,ImageDraw,ImageFont
from scipy.ndimage import gaussian_filter
from numba import njit
import numpy as np
import short_legs as sl
from sculpt import smooth,uv_surface,Model
from rig import global_pose,pose,inverse_bind,skin

SRC=sl.OUT
OUT=sl.SRC/'compact'
DROP=.0115
BACK=.0042


def tuck(points):
    x,y,z=points.T
    # Move skull, jaw and eyes as one unit. Blend the displacement through
    # the nape and breast before the shoulder joints, without dragging the wings.
    mask=smooth(-.012,.022,y)*smooth(.035,.019,abs(x))*smooth(-.017,.001,z)
    breast=smooth(.012,.037,z)*np.exp(-((y+.007)/.016)**2)*smooth(.019,.002,y)*smooth(-.041,-.026,y)
    r=points.copy()
    r[:,0]*=1+.065*breast
    r[:,1]-=DROP*mask
    r[:,2]+=-BACK*mask+.0006*breast+.0015*smooth(.013,.035,z)*np.exp(-((y-.008)/.008)**2)*smooth(.022,.012,y)*smooth(-.036,-.022,y)
    return r


def fit(m):
    xyz,q=pose(m)
    old=global_pose(m,q[None])[0]
    target=old[:,:3,3].copy()
    shift=np.array([0,-DROP,-BACK])
    chain=[64,65,68,69,71]
    # Spread flexion among the cervical joints. The local skull, mouth and
    # eye offsets remain rigid while the head pivot follows the new silhouette.
    for i,f in zip(chain,[.11,.26,.53,.83,1.]):
        target[i]+=shift*f
    parents={j:i for i,n in enumerate(m.g['nodes']) for j in n.get('children',[])}
    for i in chain:
        parent=parents[i]
        m.g['nodes'][i]['translation']=(old[parent,:3,:3].T@(target[i]-target[parent])).tolist()
    now=global_pose(m,q[None])[0]
    assert np.allclose(now[[71,125],:3,3],old[[71,125],:3,3]+shift)
    assert np.allclose(now[5:35],old[5:35])
    joints=m.g['skins'][0]['joints']
    inverse_bind(m)[:]=np.linalg.inv(now[joints])
    for piece,a,tr in m.parts():
        pos=m.view(a['POSITION'])
        normals=m.view(a['NORMAL'])
        raw=pos.astype('f8')
        if piece!='feather':
            jac=np.stack([(tuck(raw+d)-tuck(raw-d))/2e-6 for d in np.eye(3)*1e-6],axis=1)
            assert np.min(np.linalg.det(jac))>.24
            n=np.linalg.solve(jac,normals[...,None])[...,0]
            normals[:]=n/np.linalg.norm(n,axis=1,keepdims=True)
            pos[:]=tuck(raw)
            assert np.array_equal(pos[raw[:,1]<-.042],raw[raw[:,1]<-.042])
            assert np.allclose(pos[raw[:,2]>.05],raw[raw[:,2]>.05]+shift,atol=1.e-7)
            m.g['accessors'][a['POSITION']].update(min=pos.min(0).tolist(),max=pos.max(0).tolist())
        check,_=skin(m,a,now[joints]@inverse_bind(m))
        assert np.allclose(check,pos,atol=1.e-6)


def add_map(m,arr,name):
    stream=BytesIO()
    Image.fromarray(arr).save(stream,'PNG')
    pad=-len(m.bin)%4
    m.bin.extend(bytes(pad))
    g=m.g
    g['bufferViews'].append(dict(buffer=0,byteOffset=len(m.bin),byteLength=stream.tell()))
    m.bin.extend(stream.getvalue())
    g['images'].append(dict(name=name,mimeType='image/png',bufferView=len(g['bufferViews'])-1))
    g['textures'].append(dict(sampler=0,source=len(g['images'])-1))
    return dict(index=len(g['textures'])-1)


def feathers(m):
    def part(i):
        single=copy(m)
        single.g=dict(m.g,meshes=[m.g['meshes'][i]])
        return single
    xyz,inlay,_=uv_surface([part(0),part(2)],512)
    x,y,z=np.moveaxis(xyz,-1,0)
    atlases=[part[-1] for part in sl.c.parts(m)]
    for idx in (0,1):
        tex=atlases[idx].astype(float)
        r,g,b,a=np.moveaxis(tex,-1,0)
        # Only the blue feathers get a coloured, view-dependent lobe.
        blue=smooth(16,70,b-r)*smooth(12,55,g-r)
        if idx==0:
            back=smooth(-10,4,y-.55*z+9)*smooth(20,6,z)
            shoulder=smooth(15,26,abs(x))*smooth(-28,-9,y)*smooth(25,18,z)
            panel=smooth(19,5,abs(x))*smooth(13,-5,z)
            weight=blue*np.maximum(back*(.72+.28*panel),shoulder*.73)*(~inlay)
        else:
            weight=.52*blue*smooth(56,145,a)
        luma=.62*g+.38*b
        fibre=luma-gaussian_filter(luma,1.35)
        fleck=np.clip(1+.019*fibre+.003*(luma-gaussian_filter(luma,7)),.56,1.31)
        metal=np.clip(.45*weight*fleck,0,.54)
        rough=.8-weight*(.398+.06*fleck)
        rough=np.clip(rough,.32,.8)
        # Red is the KHR_materials_iridescence strength mask, G/B are
        # glTF's standard perceptual roughness and metallic channels.
        mr=np.rint(np.stack((weight,rough,metal),axis=2)*255).astype('u1')
        mat=m.g['materials'][idx]
        name='Mantle' if idx==0 else 'Flight feathers'
        mat['name']=name
        lut=add_map(m,mr,name+' sheen')
        mat['pbrMetallicRoughness'].update(metallicFactor=1.,roughnessFactor=1.,metallicRoughnessTexture=lut)
        mat.setdefault('extensions',{})['KHR_materials_iridescence']=dict(
            iridescenceFactor=.14,iridescenceTexture=lut,iridescenceIor=1.34,
            iridescenceThicknessMinimum=310.,iridescenceThicknessMaximum=310.)
    m.g['extensionsUsed']=sorted(set(m.g.get('extensionsUsed',[]))|{'KHR_materials_iridescence'})


def texture(m,tid):
    im=m.g['images'][m.g['textures'][tid]['source']]
    v=m.g['bufferViews'][im['bufferView']]
    off=v.get('byteOffset',0)
    return np.array(Image.open(BytesIO(m.bin[off:off+v['byteLength']])))


@njit(cache=True)
def surface(img,depth,v,n,uv,tri,tex,mr,mask,light,half,fill):
    H,W=depth.shape
    th,tw=tex.shape[:2]
    for i,j,k in tri:
        x,y,z=v[i]
        dx,dy,dz=v[j,0]-x,v[j,1]-y,v[j,2]-z
        ex,ey,ez=v[k,0]-x,v[k,1]-y,v[k,2]-z
        det=dx*ey-dy*ex
        if abs(det)<1e-7:continue
        x0=max(0,int(np.ceil(x+min(0.,dx,ex))))
        x1=min(W,int(np.floor(x+max(0.,dx,ex)))+1)
        y0=max(0,int(np.ceil(y+min(0.,dy,ey))))
        y1=min(H,int(np.floor(y+max(0.,dy,ey)))+1)
        for py in range(y0,y1):
            for px in range(x0,x1):
                b=((px-x)*ey-(py-y)*ex)/det
                c=(dx*(py-y)-dy*(px-x))/det
                a=1-b-c
                if min(a,b,c)<0 or depth[py,px]>=z+b*dz+c*ez:continue
                u=((a*uv[i,0]+b*uv[j,0]+c*uv[k,0])%1)*tw-.5
                t=((a*uv[i,1]+b*uv[j,1]+c*uv[k,1])%1)*th-.5
                r,s=round(t)%th,round(u)%tw
                if mask and tex[r,s,3]<107:continue
                depth[py,px]=z+b*dz+c*ez
                nx=a*n[i,0]+b*n[j,0]+c*n[k,0]
                ny=a*n[i,1]+b*n[j,1]+c*n[k,1]
                nz=a*n[i,2]+b*n[j,2]+c*n[k,2]
                gain=(1. if nz>=0 else -1.)/max(np.sqrt(nx*nx+ny*ny+nz*nz),1e-8)
                nx*=gain
                ny*=gain
                nz*=gain
                diffuse=max(0.,nx*light[0]+ny*light[1]+nz*light[2])
                hdot=min(1.,max(0.,nx*half[0]+ny*half[1]+nz*half[2]))
                fdot=min(1.,max(0.,nx*fill[0]+ny*fill[1]+nz*fill[2]))
                # The head study uses a higher-resolution colour atlas than its PBR maps.
                my=int((t+.5)*mr.shape[0]/th)%mr.shape[0]
                mx=int((u+.5)*mr.shape[1]/tw)%mr.shape[1]
                strength=mr[my,mx,0]/255.
                rough=mr[my,mx,1]/255.
                metal=mr[my,mx,2]/255.
                # Two broad studio sources. Coloured sheen tracks surface normal
                # and view. The roughness map breaks up the glints at feather edges.
                alpha2=(rough*rough+.065)**2
                lobe=(alpha2/(1.+(alpha2-1.)*hdot**2))**2
                edge=(1.-nz)**3
                shine=metal*(.12+1.55*lobe+.58*fdot**20+.32*edge)
                for ch in range(3):
                    u0,t0=int(np.floor(u)),int(np.floor(t))
                    du,dt=u-u0,t-t0
                    p=((1-du)*tex[t0%th,u0%tw,ch]+du*tex[t0%th,(u0+1)%tw,ch])*(1-dt)
                    p+=((1-du)*tex[(t0+1)%th,u0%tw,ch]+du*tex[(t0+1)%th,(u0+1)%tw,ch])*dt
                    val=p*(.73+.46*diffuse)*(1-metal*.43)
                    val+=14*edge+13*hdot**45
                    val+=shine*(124.,189.,219.)[ch]
                    val+=strength*(1-nz)*(2.,14.,36.)[ch]
                    if val>226:val=226+29*(1-np.exp((226-val)/29))
                    img[py,px,ch]=min(val,255.)


def shader(m):
    maps=[]
    for mat in m.g['materials']:
        p=mat['pbrMetallicRoughness']
        mr=p.get('metallicRoughnessTexture')
        if mr:
            maps.append(texture(m,mr['index']))
        else:
            blank=np.zeros((512,512,3),'u1')
            blank[:,:,1]=204
            maps.append(blank)
    def render(i,img,dep,v,n,uv,tri,tex,axes):
        if i==2:
            sl.c.draw(img,dep,v,n,uv,tri,tex,False,True,False)
            return
        key=axes@sl.c.unit([-.38,.85,-.42])
        half=sl.c.unit(key+[0.,0.,1.])
        fill=sl.c.unit(axes@sl.c.unit([.68,.58,-.35])+[0.,0.,1.])
        surface(img,dep,v,n,uv,tri,tex,maps[i],i==1,key,half,fill)
    return render


def sheet():
    w,h=1136,750
    canvas=Image.new('RGB',(2*w+6,2*h+106),'white')
    d=ImageDraw.Draw(canvas)
    title=ImageFont.truetype('msyhbd.ttc',41)
    label=ImageFont.truetype('msyhbd.ttc',29)
    for col,folder in enumerate((SRC,OUT)):
        x=col*(w+6)
        d.rectangle((x,0,x+w-1,99),fill=['#193742','#075563'][col])
        d.text((x+39,47),['调整前','收短颈部  ·  蓝羽微光'][col],fill='white',font=title,anchor='lm')
        for j,f in enumerate(sl.NAMES):
            m=Model(folder/f)
            y=100+(h+6)*j
            opts=dict(direction=[-1.,.075,.19],center=np.array([0.,-.013,.003]),span=.208) if j==0 else dict(
                direction=[-.91,.76,-.57],center=np.array([0.,-.013,-.003]),span=.239)
            tile=sl.render(m,True,w,h,shader=shader(m),**opts)
            canvas.paste(tile,(x,y))
            d.text((x+33,y+38),['雄鸟  /  侧面','雌鸟  /  斜后方'][j],fill='#405f69',font=label,anchor='lm')
    canvas.save(OUT/'compare.png')
    canvas.resize((1367,964),Image.Resampling.LANCZOS).save(sl.ROOT/'build/kingfisher-ref/compact-check.png')
    detail=Image.new('RGB',(1888,780),'white')
    for i,folder in enumerate((SRC,OUT)):
        m=Model(folder/sl.NAMES[0])
        tile=sl.render(m,True,940,780,shader=shader(m),direction=[-.48,1.,-.78],
                       center=np.array([0.,-.013,-.021]),span=.097)
        detail.paste(tile,(948*i,0))
    detail.save(OUT/'mantle.png')


if __name__=='__main__':
    OUT.mkdir(exist_ok=True)
    for f in sl.NAMES:
        m=Model(SRC/f)
        feathers(m)
        fit(m)
        m.save(OUT/f)
    sheet()
