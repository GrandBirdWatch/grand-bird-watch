"""Render a continuous hunt and meal from the same poses as the native clips."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import cv2
import imageio_ffmpeg
import numpy as np
from PIL import Image

import feed
from dive import tiger_shark, TIME, R, smooth
from render import W, H, Shot, label, overlay, raster, video
from rig import skin


def twig():
    """Textured cylindrical contact surface, in the perch's local coordinates."""
    rng = np.random.default_rng(408)
    n, k = 260, 40
    x, theta = np.meshgrid(np.linspace(-.53,.53,n),np.linspace(0,2*np.pi,k),indexing='ij')
    end = np.maximum(0,abs(x)-.095)
    radius = feed.RADIUS + end*.016 + rng.normal(0,.00019,x.shape)
    normals = np.stack((x*0,np.cos(theta),np.sin(theta)),axis=-1)
    pos = normals*radius[:,:,None]
    pos[:,:,0] += x
    pos[:,:,1] += -feed.RADIUS + end*(.024*np.cos(20*x)-.041)
    pos[:,:,2] += 6 + end*.016*np.sin(17*x)
    idx = np.arange(n*k).reshape(n,k)[:-1,:-1].ravel()
    tri = np.vstack([(idx[:,None]+o) for o in ([0,1,k],[1,k+1,k])])
    uv = np.stack((x*3,theta/(2*np.pi)),axis=-1)
    noise = rng.normal(size=(320,1400))
    grain = cv2.GaussianBlur(noise,(0,0),13,sigmaY=1.4)
    grain = np.clip(1+.32*grain/grain.std()+.12*noise,.35,1.64)
    bark = np.uint8(grain[:,:,None]*[123,93,61])
    return pos.reshape(-1,3),normals.reshape(-1,3),tri,uv.reshape(-1,2),bark


class Perched(Shot):
    def __init__(self):
        super().__init__()
        _,self.body,self.perched,self.prey,self.facing = feed.feed(self.m)
        self.twig = twig()
        self.titles = [label(text,23,'#edfffc') for text in
                       ('衔鱼返枝','收翼落稳','甩头敲鱼','猎物停止挣扎','鱼头转向喉咙',
                        '仰头吞咽','枝头休息')]
        self.events = [feed.LAND,feed.HITS[0]-17,feed.STUN,feed.TURN-12,
                       feed.SWALLOW-28,feed.REST]

    def view(self,i):
        x,y,z = self.body[i]
        settle = smooth(feed.LAND-23,feed.LAND+22,i)
        close = smooth(feed.LAND-9,feed.LAND+32,i)
        angle = .175+.52*smooth(30,feed.LAND+31,i)-.29*smooth(feed.STUN,feed.TURN+18,i)
        pitch = .13*settle
        axes = np.array([[np.sin(angle),0,np.cos(angle)],[0,-1,0],
                         [-np.cos(angle),0,np.sin(angle)]])
        axes = R.from_euler('x',pitch).as_matrix()@axes
        lift = smooth(feed.TURN+4,feed.SWALLOW-24,i)*(1-smooth(feed.SWALLOW-2,feed.SWALLOW+27,i))
        swing = smooth(feed.LAND,feed.HITS[0]-20,i)*(1-smooth(feed.STUN+4,feed.TURN,i))
        center = np.array([x,y+.032,z+.041])*(1-settle)+np.array([0,.046+.018*lift+.009*swing,6.003])*settle
        scale = 2560-480*smooth(0,16,i)+2140*close-770*lift-560*swing
        def project(v):
            return ((v-center)@axes.T)*scale + [W/2,H/2+25*settle,0]
        back = cv2.getRectSubPix(self.sky,(570,322),
                                  (float(1116+z*159),float(np.clip(219-y*83,163,357))))
        img = cv2.resize(back,(W,H))
        depth = np.full((H,W),-np.inf)
        p,col,faces = tiger_shark()
        if z>5.0:
            v,n,tri,uv,bark = self.twig
            raster(img,depth,project(v),n@axes.T,tri,uv,bark,0,col)
        if i<feed.SWALLOW:
            verts = R.from_quat(self.facing[i]).apply(p)+self.prey[i]
            raster(img,depth,project(verts),p,faces,col,self.parts[0][3],3,col)
        for a,tri,uv,tex,mask in self.parts:
            v,n = skin(self.m,a,self.perched[i])
            raster(img,depth,project(v),n@axes.T,tri,uv,tex,mask,col)
        img[:72] = img[:72]*.19+[8,33,37]
        overlay(img,self.top,30,19)
        title = self.titles[np.searchsorted(self.events,i,side='right')]
        overlay(img,title,(W-title.shape[1])//2,19)
        overlay(img,self.normal,1071,21)
        return img

    def frames(self):
        for i in range(0,len(TIME)-1,3):
            yield self.decorate(self.frame(i),i,True)
        for i in range(len(self.body)):
            yield self.view(i)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out',type=Path,required=True)
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    shot=Perched()
    if args.check:
        samples=[0,45,feed.LAND,feed.HITS[0]-7,*feed.HITS,feed.TURN,
                 feed.SWALLOW-13,feed.SWALLOW,feed.SWALLOW+8,feed.SWALLOW+16,feed.REST,len(shot.body)-1]
        tiles=[cv2.resize(shot.view(i),(480,270),interpolation=cv2.INTER_AREA) for i in samples]
        Image.fromarray(np.vstack([np.hstack(tiles[i:i+3]) for i in range(0,len(tiles),3)])).save(
            args.out/'feeding-check.jpg',quality=95)
        return
    with TemporaryDirectory(dir=args.out) as tmp:
        movie = Path(tmp)/'motion.mp4'
        with video(movie,60) as writer:
            total = (len(TIME)-1)//3+len(shot.body)
            for i,img in enumerate(shot.frames()):
                img[-5:] = [9,38,40]
                img[-5:,:round(W*(i+1)/total)] = [252,146,76]
                writer.send(img)
        sound=Path(__file__).resolve().parents[2]/'assets/audio/kingfisher/XC758306.wav'
        subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(),'-loglevel','error','-y',
                        '-i',str(movie),'-i',str(sound),'-c:v','copy','-c:a','aac','-b:a','160k',
                        '-af','volume=0.48,apad','-t',str(total/60),'-movflags','+faststart',
                        '-metadata','comment=Filtered call excerpt: Jairam Vijayan, https://xeno-canto.org/758306, CC BY-SA 4.0 https://creativecommons.org/licenses/by-sa/4.0/',
                        str(args.out/'hunt-and-feed.mp4')],check=True)


if __name__=='__main__':
    main()
