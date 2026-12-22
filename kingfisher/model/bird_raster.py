"""Shared CPU renderer for model and pose validation."""
from pathlib import Path
from sculpt import np,Image,BytesIO
from numba import njit
from math import hypot
OUT=Path(__file__).resolve().parents[2]/'dist/Kingfisher-Bills/preview'

def unit(x):
    return np.array(x)/np.linalg.norm(x)
def parts(m):
    for mesh in m.g['meshes']:
        for p in mesh['primitives']:
            a=p['attributes']
            mat=m.g['materials'][p['material']]
            idx=mat['pbrMetallicRoughness']['baseColorTexture']['index']
            im=m.g['images'][m.g['textures'][idx]['source']]
            bv=m.g['bufferViews'][im['bufferView']]
            off=bv.get('byteOffset',0)
            tex=np.array(Image.open(BytesIO(m.bin[off:off+bv['byteLength']])).convert('RGBA'))
            yield mesh['name'], m.view(a['POSITION']).astype('f8'),m.view(a['NORMAL']).astype('f8'),m.view(a['TEXCOORD_0']).astype('f8'), m.view(p['indices']).reshape(-1,3).astype('i4'),tex

@njit(cache=True)
def draw(img,depth,v,normals,uv,tris,tex,mask,eye,wire):
    H,W=depth.shape
    for ia,ib,ic in tris:
        x,y,z=v[ia]
        dx,dy,dz=v[ib,0]-x,v[ib,1]-y,v[ib,2]-z
        ex,ey,ez=v[ic,0]-x,v[ic,1]-y,v[ic,2]-z
        det=dx*ey-ex*dy
        if abs(det)<.00001: continue
        l=max(0,int(np.ceil(x+min(0.,dx,ex))))
        r=min(W,int(x+max(0.,dx,ex))+1)
        u=max(0,int(np.ceil(y+min(0.,dy,ey))))
        d=min(H,int(y+max(0.,dy,ey))+1)
        da=abs(det)/max(.0001,hypot(dx-ex,dy-ey))
        db=abs(det)/max(.0001,hypot(ex,ey))
        dc=abs(det)/max(.0001,hypot(dx,dy))
        for row in range(u,d):
            for col in range(l,r):
                b=((col-x)*ey-(row-y)*ex)/det
                c=(dx*(row-y)-dy*(col-x))/det
                a=1-b-c
                if a<0 or b<0 or c<0 or depth[row,col]>=z+b*dz+c*ez:continue
                h,w=tex.shape[:2]
                s=((a*uv[ia,0]+b*uv[ib,0]+c*uv[ic,0])%1)*w-.5
                t=((a*uv[ia,1]+b*uv[ib,1]+c*uv[ic,1])%1)*h-.5
                if mask and tex[round(t)%h,round(s)%w,3]<107:continue
                nx=a*normals[ia,0]+b*normals[ib,0]+c*normals[ic,0]
                ny=a*normals[ia,1]+b*normals[ib,1]+c*normals[ic,1]
                nz=a*normals[ia,2]+b*normals[ib,2]+c*normals[ic,2]
                sign=(1 if nz>=0 else -1)/max(1e-7,np.sqrt(nx*nx+ny*ny+nz*nz))
                light=max(0.,(.322*nx-.786*ny+.527*nz)*sign)
                glow=min(1.,max(0.,(.184*nx-.45*ny+.874*nz)*sign))
                spec=14*(1-sign*nz)**4+(186*glow**108 if eye else 13*glow**45)
                ix,iy=int(np.floor(s)),int(np.floor(t))
                fx,fy=s-ix,t-iy
                edge=min(1,max(0,1.56-min(a*da,b*db,c*dc))) if wire else 0.
                for k in range(3):
                    val=((1-fx)*tex[iy%h,ix%w,k]+fx*tex[iy%h,(ix+1)%w,k])*(1-fy)
                    val+=((1-fx)*tex[(iy+1)%h,ix%w,k]+fx*tex[(iy+1)%h,(ix+1)%w,k])*fy
                    base=val*(.73+.46*light)+spec
                    if wire:
                        base=(122+light*66+k*10)*(1-edge)+(13+k*13)*edge
                    img[row,col,k]=min(255.,base)
                depth[row,col]=z+b*dz+c*ez
