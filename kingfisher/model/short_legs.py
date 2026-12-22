"""Build a shorter-legged, rigged alternative from the two head studies."""
from pathlib import Path
import sys
ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT/'kingfisher/motion')]
from rig import Model, pose, global_pose, inverse_bind, skin, np, project, sample, R
from sculpt import BIRD, FEMALE_PREVIEW
import bird_raster as c
from PIL import Image, ImageDraw, ImageFont

SRC = c.OUT/'profile-study'
OUT = SRC/'short-legs'
DROP = .0148
NAMES = [BIRD+'.glb', FEMALE_PREVIEW]
UP = np.array([0., DROP, 0.])


def shorten(m):
    # Lower the mass of the bird; retain foot and toe bind locations, including
    # the location of the hind toe. Solve the new tarsus in the shin's local frame.
    bones=m.g['nodes']
    xyz, q = pose(m)
    before=global_pose(m, q[None])[0]
    assert bones[0]['name']=='SKEL_ROOT'
    bones[0]['translation']=(xyz[0]-UP).tolist()
    for leg,foot in [(6,7),(21,22)]:
        assert bones[leg]['name'].endswith('_Calf') and bones[foot]['name'].endswith('_Foot')
        bones[foot]['translation']=(xyz[foot]+before[leg,:3,:3].T@UP).tolist()
    after=global_pose(m, q[None])[0]
    assert np.allclose(before[np.r_[7:20,22:35]],after[np.r_[7:20,22:35]],atol=1.e-8)
    print('tarsus (mm)',round(1000*np.linalg.norm(xyz[7]),2),round(1000*np.linalg.norm(bones[7]['translation']),2))
    joints=m.g['skins'][0]['joints']
    inverse_bind(m)[:] = np.linalg.inv(after[joints])
    for name,a,tri in m.parts():
        pos=m.view(a['POSITION'])
        n=m.view(a['NORMAL'])
        raw=pos.astype('f8')
        y=raw[:,1]
        # Linear central zone and tapered ends avoid a pinch above the toes.
        if name=='body':
            start,finish,ramp=-.057,-.034,.003
            length=finish-start-ramp
            t=y-start
            def cap(t):
                return np.where(t<=0,0,np.where(t<ramp,t*t/(2*ramp),t-.5*ramp))
            alpha=np.clip((cap(t)-cap(t-length))/length,0,1)
            slope=(np.clip(t/ramp,0,1)-np.clip((t-length)/ramp,0,1))/length
            n[:,1]/=1-DROP*slope
            n[:]/=np.linalg.norm(n,axis=1,keepdims=True)
            pos[:,1]=y-DROP*alpha
            assert np.array_equal(raw[y<=start],pos[y<=start])
        else:
            pos[:,1]-=DROP
        m.g['accessors'][a['POSITION']].update(min=pos.min(0).tolist(),max=pos.max(0).tolist())
        xyz_test,_=skin(m,a,after[joints]@inverse_bind(m))
        assert np.max(abs(xyz_test-pos))<1.e-6 and np.all(np.isfinite(n))


def perch_rotations(m,reference=None):
    source=Model(next((ROOT/'build/kingfisher-fish/perch').rglob('*.glb')))
    t=np.array([0.])
    qs=project(m,sample(source,t,[89,176]),t)
    # Re-solve both legs to the original world-space grip. The right and left
    # legs rotate differently in the perch clip, so a common offset won't work.
    if reference is None:reference=Model(SRC/FEMALE_PREVIEW)
    goal=global_pose(reference,qs)[0]
    return grip(m,qs,goal)


def grip(m,qs,goal,*,pole_pose=None):
    bones=global_pose(m,qs)[0]
    def align(start,end):
        a,b=c.unit(start),c.unit(end)
        return R.from_quat(np.r_[np.cross(a,b),1+np.dot(a,b)]).as_matrix()
    for i in (5,20):
        hip,joint,ankle=bones[i:i+3,:3,3]
        target=goal[i+2,:3,3]
        a,b=np.linalg.norm(joint-hip),np.linalg.norm(ankle-joint)
        d=np.linalg.norm(target-hip)
        assert abs(a-b)<d<a+b
        axis=(target-hip)/d
        ref=joint-hip if pole_pose is None else pole_pose[i+1,:3,3]-pole_pose[i,:3,3]
        pole=c.unit(ref-axis*np.dot(ref,axis))
        run=(a*a-b*b+d*d)/(2*d)
        hinge=hip+axis*run+pole*np.sqrt(max(0,a*a-run*run))
        upper=align(joint-hip,hinge-hip)@bones[i,:3,:3]
        lower=align(ankle-joint,target-hinge)@bones[i+1,:3,:3]
        qs[0,i:i+3]=R.from_matrix(np.stack([
            bones[4,:3,:3].T@upper,upper.T@lower,lower.T@goal[i+2,:3,:3]])).as_quat()
    bones=global_pose(m,qs)[0]
    feet=np.r_[7:20,22:35]
    assert np.allclose(bones[feet],goal[feet],atol=1.e-7)
    return qs


def get_pose(m):
    bones=global_pose(m,perch_rotations(m))[0]
    return bones[m.g['skins'][0]['joints']]@inverse_bind(m)


def render(m,perched,w,h, *, direction=None, center=None, span=.207, shader=None, mats=None):
    W,H=2*w,2*h
    if direction is None:
        direction=[-1.,.045,.24] if perched else [-1.,.027,.039]
    view=c.unit(direction)
    right=c.unit(np.cross([0,1,0],view))
    axes=np.stack([right,-np.cross(view,right),view])
    if center is None:
        center=np.array([0.,-.008, .003])
    zoom=W/span
    img=np.empty((H,W,3),'u1')
    img[:]=np.linspace([224,236,237],[248,247,240],H)[:,None,:]
    dep=np.full((H,W),-np.inf)
    def screen(verts):
        pts=(verts-center)@axes.T
        pts[:,:2]=pts[:,:2]*zoom+[W/2,H/2]
        return pts
    if perched:
        if mats is None:
            mats=get_pose(m)
        # A cylinder through the curled toes. Render its true depth with the foot mesh.
        angle=np.linspace(0,2*np.pi,88)
        sweep=np.linspace(-.65,.65,480)
        a,x=np.meshgrid(angle,sweep)
        radius=.0071+.00018*np.sin(9*a+38*x)+.00013*np.cos(14*a-80*x)
        n=np.stack([a*0,np.cos(a),np.sin(a)],axis=-1).reshape(-1,3)
        points=np.stack([x,-.0644+radius*np.cos(a),-.0057+radius*np.sin(a)],axis=-1).reshape(-1,3)
        base=(np.arange(len(sweep)-1)[:,None]*len(angle)+np.arange(len(angle)-1)).reshape(-1,1)
        tris=(base+[0,88,89,0,89,1]).reshape(-1,3).astype('i4')
        uv=np.stack([x/.13,a/(2*np.pi)],axis=2).reshape(-1,2)
        from scipy.ndimage import gaussian_filter
        rng=np.random.default_rng(314)
        noise=rng.normal(size=(256,1024))
        rgb=np.array([124,100,75])+(7*noise+162*gaussian_filter(noise,(1,9)) + 390*gaussian_filter(noise,(4,19)))[:,:,None]
        atlas=np.empty((256,1024,4),'u1');atlas[:,:,:3]=np.clip(rgb,0,255);atlas[:,:,3]=255
        c.draw(img,dep,screen(points),n@axes.T,uv,tris,atlas,False,False,False)
    for i,((name,v,n,uv,tris,tex),(_,a,_)) in enumerate(zip(c.parts(m),m.parts())):
        if perched:
            v,n=skin(m,a,mats)
        if shader is None:
            c.draw(img,dep,screen(v),n@axes.T,uv,tris,tex,'_feather_' in name,'_teeth_' in name,False)
        else:
            shader(i,img,dep,screen(v),n@axes.T,uv,tris,tex,axes)
    return Image.fromarray(img).resize((w,h),Image.Resampling.LANCZOS)


def main():
    OUT.mkdir(exist_ok=True)
    for f in NAMES:
        m=Model(SRC/f)
        shorten(m)
        m.save(OUT/f)
    w,h=1100,808
    canvas=Image.new('RGB',(2*w+6,2*h+106),'white')
    d=ImageDraw.Draw(canvas)
    title=ImageFont.truetype('msyhbd.ttc',42)
    label=ImageFont.truetype('msyhbd.ttc',29)
    for i,folder in enumerate((SRC,OUT)):
        x=i*(w+6)
        d.rectangle((x,0,x+w-1,99),fill=['#193742','#075563'][i])
        d.text((x+40,48),['调整前','短腿版'][i],fill='white',font=title,anchor='lm')
        for j,f in enumerate(NAMES):
            y=100+j*(h+6)
            canvas.paste(render(Model(folder/f),bool(j),w,h),(x,y))
            d.text((x+35,y+42),['雄鸟  /  侧面','雌鸟  /  栖枝'][j],fill='#405f69',font=label,anchor='lm')
    canvas.save(OUT/'legs.png')
    canvas.resize((1236,965),Image.Resampling.LANCZOS).save(ROOT/'build/kingfisher-ref/short-proof.png')

if __name__=='__main__':
    main()
