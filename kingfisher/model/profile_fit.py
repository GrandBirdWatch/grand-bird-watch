"""Kingfisher profile and plumage field on the initial donor grid."""
import sculpt as bird
from sculpt import np,smooth,BIRD

def profile(xyz):
    x,y,z = xyz.T
    # The posterior head extends continuously into the nape.
    skull=smooth(12,46,y)*smooth(-16,10,z)
    rear=skull*smooth(39,12,z)
    dz=-8.0*rear+1.0*skull
    dy=skull*(-.75*smooth(49,62,y)+1.05*smooth(32,21,z)-.61*np.exp(-((z-27)/4.0)**2)*smooth(53,62,y))
    # Preserve both sides of the mouth seam. Keep the eye socket and globe together.
    eye=np.exp(-((y-50)/6)**2-((z-39.5)/6)**2)*smooth(5,9,abs(x))
    dz+=.26*eye*(z-39.5)
    dy+=.26*eye*(y-50)
    face=smooth(31.,38.,y+.22*np.maximum(0,z-50))*smooth(36.,49.,z)
    dz+=face*(1.6+.19*(z-47.))
    dy+=face*(.213*(z-43.)+.38)
    # Flatten the upper ridge without blunting the point.
    line=43.4-.303*(z-49.)
    dy-=face*smooth(49,56,z)*smooth(84,68,z)*.1*(y-line)
    return np.stack((x*(1+.16*rear+.08*skull+.08*face),y+dy,z+dz),axis=1)
def plumage(m):
    # The eye and tongue occupy separate UV islands on the body atlas.
    from copy import copy
    def part(i):
        single=copy(m);single.g=dict(m.g,meshes=[m.g['meshes'][i]])
        return single
    names=[item['name'] for item in m.g['meshes']]
    xyz,inlay,jaw=bird.uv_surface([part(next(i for i,n in enumerate(names) if '_'+p+'_00' in n)) for p in ('body','teeth')],512)
    x,y,z=np.moveaxis(xyz,-1,0);x=abs(x)
    bird.TEX_IDS[BIRD+'_body_albedo']='body'
    tex=m.original_texture('body')
    src=tex[:,:,:3].astype('f4')
    br=src.mean(-1)
    detail=br-bird.gaussian_filter(br,2.0)
    feather=np.clip(1+.012*detail,.63,1.34)
    def mix(base,tint,weight):
        return base+(np.asarray(tint)-base)*weight[:,:,None]
    head=smooth(24,33,y)*smooth(5,15,z)*smooth(50,46,z)*(~inlay)
    out=src.copy()
    rhythm=2.05*z+.74*y+.2*x+detail*.014
    spots=smooth(.3,.97,np.cos(rhythm))*smooth(-.52,.78,np.cos(1.98*x-.74*y+.42*z))
    crown=mix(np.array([14,52,76]),[70,186,213],spots)
    out=mix(out,crown*feather[:,:,None],head*smooth(43,52,y)*.82)
    out=mix(out,np.array([12,26,36])*feather[:,:,None],smooth(1.2,.38,((z-40)/10.)**2+((y-49.9+.18*(z-40))/4.5)**2)*(~inlay))
    band=smooth(26,33,y)*smooth(49,45,y)*smooth(7,17,z)*smooth(44,36,z+.95*(32-y))
    chin=mix(np.array([11,79,99]),[26,152,167],.26*spots)
    out=mix(out,chin*feather[:,:,None],head*band)
    bib=smooth(1.16,.73,((z-23)/9.2)**2+((y-39.5-.46*(z-23))/2.18)**2)
    ear=smooth(1.18,.73,((z-31.5)/7.4)**2+((y-46-.19*(z-31.5))/3.7)**2)
    out=mix(out,np.array([244,241,225])*feather[:,:,None],head*bib)
    out=mix(out,np.array([215,121,50])*feather[:,:,None],head*ear)
    lore=smooth(1.2,.3,((z-47.5)/3.7)**2+((y-50.2+.28*(z-47.5))/2.1)**2)
    out=mix(out,np.array([188,115,52])*feather[:,:,None],lore*(~inlay))
    out=mix(out,src*[.69,.73,.84],inlay*(x>5))
    m.set_materials({'body':bird.rgba(out,tex)})
