"""Store an upright resting pose in the preview GLBs without rebinding the mesh."""
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import neck_sheen as ns
from rig import R, Model, pose, global_pose, inverse_bind, skin

sl=ns.sl
OUT=sl.SRC/'perch'
WATCH=sl.SRC/'perch-gaze'


def fold_tail(m):
    # Draw the exposed tail fan in toward the central shaft at the rump.
    rest=np.linalg.inv(inverse_bind(m))
    root=rest[103,:3,3]
    axis=sl.c.unit(rest[104,:3,3]-root)
    for part,a,tris in m.parts():
        if part!='feather':
            continue
        xyz=m.view(a['POSITION'])
        tail=np.isin(m.view(a['JOINTS_0']),np.arange(98,105)).any(1)
        assert np.all(tail[tris].any(1)==tail[tris].all(1))
        dist=(xyz-root)@axis
        mask=tail & (dist>0)
        scale=.42*ns.smooth(-.006,.023,dist[mask])
        delta=xyz[mask]-root
        longitudinal=dist[mask,None]*axis
        xyz[mask]-=.42*longitudinal+scale[:,None]*(delta-longitudinal)
        # Adjust normals for narrowing and shortening of the fan.
        n=m.view(a['NORMAL'])
        u=np.clip((dist[mask]+.006)/.029,0,1)
        slope=.42*6*u*(1-u)/.029
        along=(n[mask]@axis)[:,None]*axis
        lateral=(n[mask]-along)/(1-scale[:,None])
        correction=slope*np.sum(lateral*delta,axis=1)
        n[mask]=lateral+(along+correction[:,None]*axis)/.58
        n[mask]/=np.linalg.norm(n[mask],axis=1,keepdims=True)
        m.g['accessors'][a['POSITION']].update(min=xyz.min(0).tolist(),max=xyz.max(0).tolist())


def perch(m, tilt=23, gaze=8, drop=5, forward=1, fan=2, flex=17, reference=None):
    fold_tail(m)
    nodes=m.g['nodes']
    qs=sl.perch_rotations(m,reference)
    original=global_pose(m,qs)[0]
    parents={j:i for i,n in enumerate(nodes) for j in n.get('children',[])}

    def pitch(i,angle):
        g=global_pose(m,qs)[0]
        rot=R.from_euler('x',-angle,degrees=True).as_matrix()
        qs[0,i]=R.from_matrix(g[parents[i],:3,:3].T@rot@g[i,:3,:3]).as_quat()

    # Pitch the whole folded body around the midpoint of the two hips.
    pitch(3,tilt)
    hips=[5,20]
    shift=(original-global_pose(m,qs)[0])[hips,:3,3].mean(0)
    nodes[0]['translation']=(pose(m)[0][0]+shift+np.array([0,-drop,forward])*.001).tolist()
    # Keep the gaze independent of trunk pitch, distributing neck flexion.
    for i,weight in [(64,.24),(65,.24),(68,.23),(69,.18),(71,.11)]:
        pitch(i,(gaze-tilt)*weight)
    pitch(64,-flex)
    pitch(69,flex)
    pitch(98,fan)
    qs=sl.grip(m,qs,original,pole_pose=original)
    for i in m.g['skins'][0]['joints']:
        nodes[i]['rotation']=qs[0,i].tolist()
    return original


def matrices(m):
    g=global_pose(m,pose(m)[1][None])[0]
    return g[m.g['skins'][0]['joints']]@inverse_bind(m)


def tile(m,w,h,old=False,direction=(-1,.045,.27),span=.205):
    return sl.render(m,True,w,h,shader=ns.shader(m),direction=direction,
                     center=np.array([0.,-.022,.002]),span=span,
                     mats=sl.get_pose(m) if old else matrices(m))


def main():
    models=[]
    for name in sl.NAMES:
        m=Model(ns.OUT/name)
        goal=perch(m)
        m.save(OUT/name)
        saved=Model(OUT/name)
        current=global_pose(saved,pose(saved)[1][None])[0]
        feet=np.r_[7:20,22:35]
        err=np.max(abs(current[feet]-goal[feet]))
        assert err<1.e-7
        assert np.allclose(current[71,:3,:3].T@current[125,:3,:3],
                           goal[71,:3,:3].T@goal[125,:3,:3])
        mats=matrices(saved)
        for _,a,_ in saved.parts():
            xyz,n=skin(saved,a,mats)
            assert np.isfinite(xyz).all() and np.isfinite(n).all()
        print(name,'foot transform error',err)
        models.append(saved)

    w,h=1100,852
    canvas=Image.new('RGB',(2*w+6,h+90),'white')
    font=ImageFont.truetype('msyhbd.ttc',38)
    d=ImageDraw.Draw(canvas)
    for i,m in enumerate((Model(ns.OUT/sl.NAMES[0]),models[0])):
        x=i*(w+6)
        d.rectangle((x,0,x+w-1,89),fill=['#193742','#075563'][i])
        d.text((x+37,43),['调整前','调整后'][i],fill='white',font=font,anchor='lm')
        canvas.paste(tile(m,w,h,old=i==0,direction=(-1,.046,-.31),span=.196),(x,90))
    canvas.save(OUT/'compare.png')
    canvas.resize((1326,566),Image.Resampling.LANCZOS).save(sl.ROOT/'build/kingfisher-ref/perch-check.png')
    views=Image.new('RGB',(2*w+6,980),'white')
    for i,direction in enumerate(((-1,.19,.66),(-.9,.48,-.91))):
        views.paste(tile(models[1],w,980,direction=direction,span=.173),(i*(w+6),0))
    views.save(OUT/'female.png')
    views.resize((1103,490),Image.Resampling.LANCZOS).save(sl.ROOT/'build/kingfisher-ref/angles-check.png')


def watch():
    # Compare the same upright perch with and without a downward gaze.
    w,h=1080,810
    board=Image.new('RGB',(2*w+6,90+h+6+530),'white')
    d=ImageDraw.Draw(board)
    font=ImageFont.truetype('msyhbd.ttc',38)
    for col,title in enumerate(['调整前','调整后']):
        x=col*(w+6)
        d.rectangle((x,0,x+w-1,89),fill=['#193742','#075563'][col])
        d.text((x+37,43),title,fill='white',font=font,anchor='lm')
    for row,name in enumerate(sl.NAMES):
        prev=Model(OUT/name)
        m=Model(ns.OUT/name)
        perch(m,gaze=-1)
        m.save(WATCH/name)
        revised=Model(WATCH/name)
        a,b=[global_pose(obj,pose(obj)[1][None])[0] for obj in (prev,revised)]
        fixed=np.r_[0:64,74:124]
        assert np.allclose(a[fixed],b[fixed],atol=1e-8)
        assert np.allclose(b[71,:3,:3]@a[71,:3,:3].T,R.from_euler('x',9,degrees=True).as_matrix())
        assert np.allclose(np.linalg.inv(a[71])@a[125],np.linalg.inv(b[71])@b[125])
        assert prev.bin==revised.bin
        print(name,'head pitch, jaw alignment, body, feet, geometry and textures checked')
        for col,obj in enumerate((prev,revised)):
            if row==0:
                view=tile(obj,w,h,direction=(-1,.046,-.31),span=.196)
            else:
                view=sl.render(obj,True,w,530,shader=ns.shader(obj),direction=(-1,0,-.07),
                               center=np.array([0.,.017,.029]),span=.116,mats=matrices(obj))
            board.paste(view,(col*(w+6),90+row*(h+6)))
    board.save(WATCH/'compare.png')
    board.resize((1300,862),Image.Resampling.LANCZOS).save(sl.ROOT/'build/kingfisher-ref/watch-check.png')


if __name__=='__main__':
    main()
    watch()
