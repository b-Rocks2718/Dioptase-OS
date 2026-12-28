"""Relief and survey views of the assembled layers, or a contact sheet from the
game's own viewer. Coordinates on every map run east and north, with north up.
"""
import argparse
import subprocess
import tempfile
from PIL import ImageFont
from layers import assemble,WORK
from build_land import *


def shaded(w, heights=False):
    """Simulate low eastern light, with shallow water and optional 20 m contours."""
    z = w.height+w.water
    dy,dx = np.gradient(z,CELL)
    light = np.clip(.58+.56*(.52-dx+.48*dy)/np.sqrt(1+dx**2+dy**2),.35,1.22)
    colours = np.array([[(c>>16)&255,(c>>8)&255,c&255] for c in PALETTE[COVER_FIRST:]],'f')
    rgb = colours[w.cover]
    if heights:
        for i,scale in enumerate((.24,.18,-.05)):
            rgb[:,:,i] = 118+(z-260)*scale
        light[np.floor(z/20)!=np.floor(np.roll(z,1,0)/20)] *= .72
    wet = w.water>0
    depth = smooth(0,32,w.water[wet])[:,None]
    rgb[wet] = mix(np.array([80,199,193]),np.array([16,64,112]),depth)
    return Image.fromarray(np.clip(rgb[::-1]*light[::-1,:,None],0,255).astype('u1'))


def survey(w,bounds,size,heights=False,grid=1000,labels=True):
    """Draw a metrically scaled, cropped plan with stamp colours."""
    p = w.window(*bounds)
    a,b,c,d = p.bounds
    scale = size/max(c-a,d-b)
    out = shaded(p,heights).resize((round((c-a)*scale),round((d-b)*scale)),Image.Resampling.BICUBIC)

    def xy(x,y):
        """Convert world positions to north-up pixels."""
        return round((x-a)*scale),round((d-y)*scale)

    table = np.array([[(c>>16)&255,(c>>8)&255,c&255] for c in PALETTE],'u1')
    for x,y,img,turn,flags in w.stamps:
        if x>=c or y>=d or x+128<=a or y+128<=b:
            continue
        z,index,_ = np.rot90(img,-turn,axes=(1,2))
        h,q = z.shape
        dims = max(1,round(q*scale)),max(1,round(h*scale))
        stamp = Image.fromarray(table[index[::-1]]).resize(dims,Image.Resampling.NEAREST)
        mask = Image.fromarray((z[::-1]!=255).astype('u1')*255).resize(dims,Image.Resampling.NEAREST)
        out.paste(stamp,xy(x,y+h),mask)
    draw = ImageDraw.Draw(out,'RGBA')
    font = ImageFont.load_default(size=15)
    if grid:
        for i in range(grid,SIZE,grid):
            draw.line((xy(i,b),xy(i,d)),fill=(255,255,255,85))
            draw.line((xy(a,i),xy(c,i)),fill=(255,255,255,85))
            for pt in [xy(i,d),xy(a,i)]:
                draw.text(pt,str(i),'white',font=font,stroke_width=1,stroke_fill='#334553')
    if not labels:
        return out
    for kind,name,x,y,z,yaw,flags,*params in w.things:
        u,v = xy(x,y)
        col = {THING_FLAG:'#fa513c',THING_SPRING:'#6bffff',THING_VILLAGE:'#ffc532'}.get(kind,'#ffedba')
        draw.ellipse((u-3,v-3,u+3,v+3),col,'#303544')
    occupied = []
    for name,region,x,y,reach,weight in sorted(w.places,key=lambda row: -row[5]):
        u,v = xy(x,y)
        if not (a<=x<c and b<=y<d):
            continue
        half = int(font.getlength(name)/2)+3
        u = min(max(half,u),out.width-half)
        for dy in (9,-24,31,-46,54):
            t = v+dy
            if 0<=t<=out.height-17 and not any(abs(t-y0)<20 and abs(u-x0)<half+r for x0,y0,r in occupied):
                occupied.append((u,t,half))
                draw.text((u,t),name,anchor='mt',fill='white',font=font,stroke_width=2,stroke_fill='#363239')
                break
    return out


def sheet(args):
    """Sample an evenly spaced flight line from the installed file at game resolution."""
    start,end = args.line[:2],args.line[2:]
    yaw = args.yaw
    if yaw is None:
        yaw = math.degrees(math.atan2(end[1]-start[1],end[0]-start[0]))
    WORK.mkdir(exist_ok=True,parents=True)
    with tempfile.TemporaryDirectory(dir=WORK) as temp:
        for i,(x,y) in enumerate(np.linspace(start,end,args.count)):
            path = Path(temp)/f'view{i}.png'
            pose = (x,y,args.above,yaw,args.pitch,0,*args.sun)
            subprocess.run([args.view,'-root',GAME,path,*[str(round(v)) for v in pose]],check=True)
            with Image.open(path) as pic:
                if i == 0:
                    out = Image.new('RGB',(pic.width*2,pic.height*((args.count+1)//2)))
                out.paste(pic,(i%2*pic.width,i//2*pic.height))
    return out


def main():
    """Write only to the named destination, from layers or from the installed land."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out',type=Path)
    parser.add_argument('--bounds',type=int,nargs=4,default=(0,0,SIZE,SIZE))
    parser.add_argument('--grid',type=int,default=1000)
    parser.add_argument('--size',type=int,default=1600)
    parser.add_argument('--heights',action='store_true')
    parser.add_argument('--bare',action='store_true')
    parser.add_argument('--line',type=int,nargs=4)
    parser.add_argument('--count',type=int,default=6)
    parser.add_argument('--above',type=int,default=125)
    parser.add_argument('--yaw',type=int)
    parser.add_argument('--pitch',type=int,default=-16)
    parser.add_argument('--sun',type=int,nargs=2,default=(-25,23))
    parser.add_argument('--view',type=Path,default=GAME/'build/host/view')
    args = parser.parse_args()
    if args.line:
        out = sheet(args)
    else:
        out = survey(assemble(),args.bounds,args.size,args.heights,args.grid,not args.bare)
    out.save(args.out)


if __name__ == '__main__':
    main()
