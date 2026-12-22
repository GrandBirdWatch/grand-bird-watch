"""Render the hunt once for real-time and slow-motion video and a looping GIF."""
import argparse
from contextlib import contextmanager
from pathlib import Path
import subprocess

import cv2
import imageio_ffmpeg
from numba import njit
from PIL import Image, ImageDraw, ImageFont
from dive import OUT, TIME, LAUNCH, GRAB, FPS, Model, FEMALE_PREVIEW, BIRD, R, dive, np, tiger_shark
from rig import skin
from sculpt import TEX_IDS, smooth

W,H = 1280,720
SCALE = 2560
TEX_IDS.update({BIRD+'_'+p+'_albedo':p for p in ('body','feather')})


@njit(cache=True)
def raster(img, depth, v, normals, tris, uv, tex, mask, colors):
    for tri in tris:
        ia,ib,ic = tri
        x,y,z = v[ia]
        dx,dy,dz = v[ib,0]-x,v[ib,1]-y,v[ib,2]-z
        ex,ey,ez = v[ic,0]-x,v[ic,1]-y,v[ic,2]-z
        det = dx*ey-ex*dy
        if abs(det)<1e-7:
            continue
        l = max(0,int(np.ceil(x+min(0.,dx,ex))))
        r = min(W,int(x+max(0.,dx,ex))+1)
        u = max(0,int(np.ceil(y+min(0.,dy,ey))))
        d = min(H,int(y+max(0.,dy,ey))+1)
        for row in range(u,d):
            for col in range(l,r):
                b = ((col-x)*ey-(row-y)*ex)/det
                c = (dx*(row-y)-dy*(col-x))/det
                a = 1-b-c
                if a<0 or b<0 or c<0 or depth[row,col]>=z+b*dz+c*ez:
                    continue
                if mask == 3:
                    for k in range(3):
                        img[row,col,k] = 255*(a*colors[ia,k]+b*colors[ib,k]+c*colors[ic,k])
                else:
                    s = ((a*uv[ia,0]+b*uv[ib,0]+c*uv[ic,0])%1)*tex.shape[1]-.5
                    t = ((a*uv[ia,1]+b*uv[ib,1]+c*uv[ic,1])%1)*tex.shape[0]-.5
                    if mask==1 and tex[round(t)%tex.shape[0],round(s)%tex.shape[1],3]<107:
                        continue
                    nx = a*normals[ia,0]+b*normals[ib,0]+c*normals[ic,0]
                    ny = a*normals[ia,1]+b*normals[ib,1]+c*normals[ic,1]
                    nz = a*normals[ia,2]+b*normals[ib,2]+c*normals[ic,2]
                    sign = (1 if nz>=0 else -1)/max(1e-7,np.sqrt(nx*nx+ny*ny+nz*nz))
                    lambert = max(0.,(.34*nx-.734*ny+.588*nz)*sign)
                    glow = min(1.,max(0.,(.19*nx-.412*ny+.891*nz)*sign))
                    spec = 23*(1-sign*nz)**4+(185*glow**96 if mask==2 else 13*glow**45)
                    ix,iy = int(np.floor(s)),int(np.floor(t))
                    h,w = tex.shape[:2]
                    fx,fy = s-ix,t-iy
                    for k in range(3):
                        val = ((1-fx)*tex[iy%h,ix%w,k]+fx*tex[iy%h,(ix+1)%w,k])*(1-fy)
                        val += ((1-fx)*tex[(iy+1)%h,ix%w,k]+fx*tex[(iy+1)%h,(ix+1)%w,k])*fy
                        img[row,col,k] = min(255.,val*(.72+.49*lambert)+spec)
                depth[row,col] = z+b*dz+c*ez


def label(text, size, color):
    font = ImageFont.truetype('msyhbd.ttc',size)
    image = Image.new('RGBA',(int(font.getlength(text))+8,size+12))
    ImageDraw.Draw(image).text((2,4),text,fill=color,font=font,anchor='lt')
    return np.asarray(image)


def overlay(frame, sprite, x, y):
    patch = frame[y:y+sprite.shape[0],x:x+sprite.shape[1]]
    alpha = sprite[:,:,3:]/255.
    patch[:] = patch*(1-alpha)+sprite[:,:,:3]*alpha


def scenery():
    rng = np.random.default_rng(214)
    sky = np.empty((520,2600,3),np.uint8)
    sky[:] = np.linspace([157,198,196],[243,235,194],520)[:,None,:]
    for _ in range(840):
        x,y = rng.integers(0,2600),rng.integers(135,650)
        cv2.circle(sky,(x,y),int(rng.uniform(11,71)),(np.array([76,130,105])*rng.uniform(.55,1.48)).tolist(),-1)
    for _ in range(130):
        x,y = rng.integers(0,2600),rng.integers(30,520)
        cv2.circle(sky,(x,y),int(rng.uniform(4,17)),(246,255,212),-1)
    return cv2.GaussianBlur(sky,(0,0),16)


class Shot:
    def __init__(self):
        self.m = Model(OUT/FEMALE_PREVIEW)
        _, self.root, self.mats, self.fish, self.fq, tip, self.cross = dive(self.m)
        self.splashes = [(TIME[i],tip[i,2]) for i in self.cross]
        self.sky = scenery()
        self.labels = [label(s,23,'#edfffc') for s in ['定点悬停','压低身体','接近水面','收翼俯冲','喙先入水','衔鱼转向','出水展翼','飞离水面']]
        self.transitions = [LAUNCH-24, LAUNCH, LAUNCH+39, self.cross[0], GRAB, self.cross[1], LAUNCH+141]
        self.top = label('普通翠鸟   /   雌鸟',23,'#f3fffb')
        self.speed = label('1/6 ×    动作预览',20,'#c6faf6')
        self.normal = label('1 ×    原速预览',20,'#c6faf6')
        rng = np.random.default_rng(883)
        self.drops = rng.uniform([0,-.7,.35,1.2],[.074,.7,1.5,4.5],(80,4))
        self.parts = []
        for name,a,tri in self.m.parts():
            atlas = self.m.original_texture('feather' if name=='feather' else 'body')
            self.parts.append((a,tri,self.m.view(a['TEXCOORD_0'])%1,atlas,['body','feather','teeth'].index(name)))

    def frame(self,i):
        t = TIME[i]
        relative = t-TIME[LAUNCH]
        follow = smooth(-.12, .075, relative)
        _,cy,cz = self.root[i]
        cz = -.37 + follow*(cz+.041+.37)
        cy = .021 + .014*smooth(.76,.9,relative) + .79*cy + .21*max(-.014,cy-.045)
        cy = .658 + follow*(cy-.658)
        scale = 2190 + follow*(SCALE-2190)
        cx = (cz+.75)*345
        sy = 160-np.clip(cy*260,0,160)
        sky = cv2.getRectSubPix(self.sky,(570,322),(cx+285,sy+161))
        img = cv2.resize(sky,(W,H))
        water = round(H/2+cy*scale)
        y0 = np.clip(water,0,H)
        rows = np.arange(y0,H)-water
        x = np.arange(W)/scale+cz
        img[y0:] = np.clip(np.array([21,83,93])+np.exp(-rows[:,None,None]/475)*(
            np.array([70,109,91])+8*np.sin(x[None,:,None]*53+rows[:,None,None]*.004+t*2)
            +3*np.sin(x[None,:,None]*116-rows[:,None,None]*.01)),0,255)
        if 0 < water < H:
            cv2.line(img,(0,water),(W,water),(190,241,224),5)
        for moment, z in self.splashes:
            age = t-moment
            if not 0<age<.5:
                continue
            # The camera has settled at 0.175 radians by water entry.
            center = round((z-cz)*np.cos(.175)*SCALE+W/2)
            for j in range(3):
                radius = int((age-j*.032)**.7*780) if age>j*.032 else 0
                if radius:
                    cv2.ellipse(img,(center,water),(radius,round(radius*.083)),0,0,360,(165,226,214),2,cv2.LINE_AA)
            for delay,vx,vy,s in self.drops:
                u = age-delay
                height = u*(vy-4.905*u)
                if u>0 and height>0:
                    pt = (int(center+(vx*u+delay*.34)*SCALE),round(water-height*SCALE))
                    cv2.circle(img,pt,int(s),(207,247,238),-1,cv2.LINE_AA)
                    cv2.circle(img,pt,1,(249,255,252),-1,cv2.LINE_AA)
        depth = np.full((H,W),-np.inf)
        angle = .175+.245*(1-smooth(-.25,.18,relative))
        axes = np.array([[np.sin(angle),0,np.cos(angle)],[0,-1,0],[-np.cos(angle),0,np.sin(angle)]])
        def project(p):
            return ((p-[0,cy,cz])@axes.T)*scale + [W/2,H/2,0]
        p,col,tri = tiger_shark()
        verts = R.from_quat(self.fq[i]).apply(p)+self.fish[i]
        raster(img,depth,project(verts),p,tri,col,self.parts[0][3],3,col)
        for a,tri,uv,tex,mask in self.parts:
            v,n = skin(self.m,a,self.mats[i])
            raster(img,depth,project(v),n@axes.T,tri,uv,tex,mask,col)
        wet = depth[y0:]>-np.inf
        img[y0:][wet] = np.minimum(255,img[y0:][wet]*[.69,.85,.88]+[9.,30.,35.])
        if 0<water<H:
            img[water:water+3] = np.minimum(255,img[water:water+3]*.52 + [102.,120.,117.])
        return img

    def decorate(self,img,i,normal=False):
        img = img.copy()
        img[:72] = img[:72]*.19+[8,33,37]
        overlay(img,self.top,30,19)
        overlay(img,self.labels[np.searchsorted(self.transitions,i,side='right')],593,19)
        overlay(img,self.normal if normal else self.speed,1071,21)
        img[-5:,:round(W*i/(len(TIME)-1))] = [252,146,76]
        return img


@contextmanager
def video(path, fps):
    writer = imageio_ffmpeg.write_frames(
        str(path), (W,H), fps=fps, codec='libx264', quality=None,
        output_params=['-crf','15','-movflags','+faststart','-threads','4'])
    writer.send(None)
    try:
        yield writer
    finally:
        writer.close()


def write_gif(path, frames):
    subprocess.run([
        imageio_ffmpeg.get_ffmpeg_exe(), '-loglevel', 'error', '-y', '-f', 'rawvideo',
        '-pix_fmt', 'rgb24', '-s', '576x360', '-r', '20', '-i', '-', '-filter_complex',
        'split[a][b];[a]palettegen=stats_mode=full[p];[b][p]paletteuse=dither=bayer:bayer_scale=3',
        '-loop', '0', '-final_delay', '35', str(path)
    ], input=b''.join(frame.tobytes() for frame in frames), check=True)


def render(shot, out):
    gif = []
    with video(out/'hunt-1x.mp4', FPS//3) as normal, video(out/'hunt-slow.mp4', FPS//6) as slow:
        frames = (shot.frame(i) for i in range(len(TIME)))
        prev = None
        current = next(frames)
        for i in range(len(TIME)):
            following = next(frames, None)
            slow.send(shot.decorate(current, i))
            if i % 3 == 0:
                gif.append(cv2.resize(current[75:695,144:1136], (576,360), interpolation=cv2.INTER_AREA))
                # A short exposure keeps fast wingbeats readable at 60 Hz.
                frame = current
                if prev is not None and following is not None:
                    sides = cv2.addWeighted(prev, .5, following, .5, 0)
                    frame = cv2.addWeighted(current, .6, sides, .4, 0)
                normal.send(shot.decorate(frame, i, normal=True))
            prev, current = current, following
    write_gif(out/'hunt.gif', gif)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=OUT)
    parser.add_argument('--check', action='store_true', help='Only render a contact sheet')
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    s = Shot()
    if args.check:
        sheet = np.vstack([np.hstack([cv2.resize(s.decorate(s.frame(i),i),(512,288)) for i in line])
                           for line in [(0,3,6),(9,12,15),(170,189,198),(201,220,254),
                                        (s.cross[0],GRAB,s.cross[1]),(LAUNCH+120,LAUNCH+170,len(TIME)-1)]])
        Image.fromarray(sheet).save(args.out/'dive-check.jpg',quality=94)
    else:
        render(s, args.out)
