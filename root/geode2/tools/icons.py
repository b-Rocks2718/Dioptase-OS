"""Overlay art on the TEX2 palette. Index zero is transparent here. The
alphabet is cut from short straight strokes with a common bevel, leaving
enough room for a one-pixel ink edge against bright backgrounds.
"""
import argparse
import struct
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
PALETTE = np.fromfile(ROOT/"data/textures.dat","<u2",256,offset=8)
RGB = ((PALETTE[:,None] >> np.array([0,4,8]))&15).astype(int)

# HUD ink is independent of the world's current crystal and lamp state.
def ink(hexcode):
    target = [int(c,16) for c in hexcode]
    return int(np.argmin(((RGB[1:208]-target)**2).sum(axis=1)))+1

DARK,CREAM,GOLD,MINT = map(ink,("112","ffe","fd7","bfe"))
LETTERS = {
    "a":"070220406267 0464", "b":"07004051524303 4364665707",
    "c":"601001061767", "d":"07004062654707", "e":"60000767 0353",
    "f":"600007 0353", "g":"601001061757666343", "h":"0007 6067 0363",
    "i":"0040 2027 0747", "j":"20606657170605", "k":"0007 6004 2367",
    "l":"000767", "m":"0700346067", "n":"07006760", "o":"100106175766615010",
    "p":"07005061625303", "q":"100105165665615010 3367", "r":"07005061625303 3367",
    "s":"60100102135364665707", "t":"0060 3037", "u":"000617576660",
    "v":"0003376360", "w":"0007346760", "x":"0067 6007", "y":"003460 3437",
    "z":"00600767", "0":"100106175766615010 253443", "1":"022027 0747",
    "2":"011050616253040767", "3":"005061625343 335364665707", "4":"4047 400464",
    "5":"6000035364665707", "6":"50100106175766645303", "7":"006027",
    "8":"100102135362615010 1304061757666453", "9":"07576661501001031464",
    "dash":"0343", "dot":"0707", "comma":"1708", "apostrophe":"1002",
}

# Each pair of digits locates a corner on the six by seven stroke grid.
def glyph(paths):
    mask = Image.new("L",(12,13))
    pen = ImageDraw.Draw(mask)
    for path in paths.split():
        points = [(int(a)+1,int(b)+2) for a,b in zip(path[::2],path[1::2])]
        for dx in range(2):
            for dy in range(2):
                pen.line([(x+dx,y+dy) for x,y in points],CREAM)
    return mask.crop((0,0,mask.getbbox()[2]+1,13))

# Outline every exposed contour, including the counters of letters.
def rim(image):
    mask = image.filter(ImageFilter.MaxFilter(3))
    return Image.fromarray(np.where(np.array(image)>0,image,np.where(np.array(mask),DARK,0)).astype("u1"))

# A wrapped haft, a chased ferrule and a split crystal progressively change
# the silhouette of the three tools, even when the colours are hard to see.
def pick(level):
    im = Image.new("L",(24,24))
    p = ImageDraw.Draw(im)
    shaft = ink(("975","b85","699")[level])
    p.polygon([(2,19),(16,5),(18,7),(5,22),(2,22)],shaft)
    p.line((4,19,15,8),ink("edb"))
    p.line((4,17,7,20),DARK,2)
    head = ink(("99a","da6","4a8")[level])
    p.polygon([(3,3),(9,2),(15,4),(20,10),(21,16),(20,20),(17,13),(12,8),(6,5)],head)
    p.line([(4,3),(10,3),(15,5),(19,10)],CREAM)
    if level:
        p.polygon([(2,3),(10,1),(13,4),(7,6),(3,7)],GOLD)
        p.polygon([(11,7),(15,3),(18,6),(14,10)],ink("863"))
        p.rectangle((14,5,15,7),MINT)
    if level==2:
        p.polygon([(16,11),(20,8),(22,12),(20,22),(18,15)],MINT)
        p.polygon([(20,9),(20,20),(17,12)],ink("39b"))
        p.line((21,12,20,20),CREAM)
    return im

# The clear 18-pixel slot opening leaves a two-pixel border for rim and trim.
def basic():
    icons = {}
    for i in range(3):
        icons["pick"+str(i+1)] = rim(pick(i))
    for name,colour in (("slot",ink("789")),("slot_on",GOLD)):
        im = Image.new("L",(22,22))
        p = ImageDraw.Draw(im)
        p.rounded_rectangle((0,0,21,21),2,outline=DARK)
        p.rectangle((1,1,20,20),outline=colour)
        if name=="slot_on":
            for x in (1,20):
                for y in (1,20):
                    p.point((x,y),CREAM)
        icons[name] = im
    for name,n in (("aim",9),("aim_use",13),("aim_no",9)):
        im = Image.new("L",(n,n))
        p = ImageDraw.Draw(im)
        k = n//2
        if name=="aim":
            p.rectangle((k-1,k,k+1,k),CREAM)
            p.rectangle((k,k-1,k,k+1),CREAM)
        elif name=="aim_use":
            p.line([(6,1),(11,6),(6,11),(1,6),(6,1)],GOLD)
            p.point((6,6),CREAM)
        else:
            p.ellipse((1,1,7,7),outline=ink("f86"))
            p.line((2,6,6,2),CREAM)
        icons[name] = rim(im)
    for name,paths in LETTERS.items():
        icons["font_"+name] = rim(glyph(paths))
    return icons

# Each outline is local to a 36 by 48 slab. The O is an independent
# octagonal setting, with a narrow void through its middle.
def title():
    im = Image.new("L",(260,56))
    outlines = {
        "G":[(35,0),(9,0),(0,9),(0,38),(9,47),(35,47),(35,21),(19,21),(19,29),(25,29),(25,38),(14,38),(10,34),(10,13),(14,9),(30,9)],
        "E":[(35,0),(0,0),(0,47),(35,47),(30,38),(10,38),(10,28),(26,28),(30,19),(10,19),(10,9),(30,9)],
        "O":[(18,0),(35,10),(35,37),(18,47),(0,37),(0,10)],
        "D":[(0,0),(23,0),(35,12),(35,35),(23,47),(0,47)],
        "2":[(0,9),(9,0),(27,0),(35,8),(35,20),(11,38),(35,38),(35,47),(0,47),(0,34),(25,16),(25,12),(22,9),(13,9),(9,13),(0,13)],
    }
    counters = {"O":[(18,11),(25,16),(25,31),(18,36),(10,31),(10,16)],
                "D":[(10,9),(19,9),(25,15),(25,32),(19,38),(10,38)]}
    y,x = np.indices((48,36))
    for i,char in enumerate("GEODE2"):
        mask = Image.new("L",(36,48))
        p = ImageDraw.Draw(mask)
        p.polygon(outlines[char],255)
        if char in counters:
            p.polygon(counters[char],0)
        cut = np.array(mask)>0
        # Vary the angle of the fracture through each letter while carrying
        # the same pale crest and dark blue foot across the entire word.
        join = (x+y+i*9)%31
        plane = np.select([y+.23*x<12,y+(.6*x)<27,join<8,y<35],[4,3,1,2],1)
        if char=="O":
            plane = np.select([y<abs(x-18)*.59+10,x<9,x>26,y>35],[4,2,1,3],2)
        tones = "246 277 4a8 7cc bfe fff" if char!="2" else "642 b84 eb5 fd7 fea fff"
        ramp = np.array([ink(c) for c in tones.split()])
        # The inset ridge follows both the outer edge and the counter.
        inside = np.pad(cut,1)
        left = inside[1:-1,:-2]
        above = inside[:-2,1:-1]
        value = np.where(~left|~above,5,np.where(~inside[2:,1:-1]|~inside[1:-1,2:],0,plane))
        slab = Image.fromarray(np.where(cut,ramp[value],0).astype("u1"))
        im.paste(slab,(4+41*i+11*(i==5),4))
    pen = ImageDraw.Draw(im)
    for x,y in [(13,6),(104,26),(198,42),(244,6)]:
        pen.polygon([(x,y-5),(x+1,y-1),(x+5,y),(x+1,y+1),(x,y+5),(x-1,y+1),(x-5,y),(x-1,y-1)],CREAM)
    return rim(im)

# Space the subtitle by optical centres rather than by the individual advances.
def subtitle():
    im = Image.new("L",(150,16))
    for char,x in zip("theninth",(7,25,43,69,87,105,123,141)):
        letter = glyph(LETTERS[char])
        im.paste(letter,(x-letter.width//2,1))
    return rim(im)

# Large silhouettes leave open space between the tool and its crystal frame.
# The shapes still work when the entire sign is drawn in a single colour.
def sign(i):
    im = Image.new("L",(32,32))
    p = ImageDraw.Draw(im)
    c = ink("8da 6de eff fd7 cbe f86 fbc 99a".split()[i])
    p.line([(16,2),(28,8),(28,23),(16,29),(3,23),(3,8),(16,2)],c,2)
    if i==0:
        p.rectangle((12,13,20,21),CREAM)
        p.line([(12,18),(7,12),(9,12)],CREAM,2)
        p.arc((12,8,20,17),180,360,fill=CREAM,width=2)
        p.arc((16,13,24,20),270,90,fill=CREAM,width=2)
    elif i==1:
        p.line((10,22,22,10),CREAM,2)
        p.polygon([(8,20),(13,15),(16,15),(16,18),(11,23)],CREAM)
        p.line((20,8,24,12),CREAM,2)
    elif i==2:
        p.polygon([(16,7),(23,12),(16,20),(9,12)],CREAM)
        p.line((16,20,14,22,17,24),CREAM,2)
        p.line((16,10,16,15),0)
    elif i==3:
        p.rectangle((12,10,19,15),outline=CREAM,width=2)
        p.rectangle((8,14,23,21),CREAM)
        p.line((8,17,23,17),0)
        p.rectangle((15,16,16,18),CREAM)
    elif i==4:
        p.polygon([(9,20),(12,16),(12,12),(16,9),(20,12),(20,16),(23,20)],CREAM)
        p.rectangle((15,22,17,23),CREAM)
    elif i==5:
        p.polygon([(8,17),(23,17),(19,21),(12,21)],CREAM)
        p.polygon([(12,15),(16,7),(16,12),(20,10),(19,15)],CREAM)
    elif i==6:
        p.polygon([(8,12),(17,9),(23,18),(14,22)],CREAM)
        p.line((12,12,17,19),0,2)
        for x in (15,18,21):
            p.line((x,20-(x-15)//3,x+1,22-(x-15)//3),CREAM)
    else:
        for x in (11,20):
            p.rectangle((x,9,x+1,22),CREAM)
        for y in (10,15,20):
            p.rectangle((12,y,20,y+1),CREAM)
    return rim(im)

# Small inventory silhouettes share the slot's one-pixel margin.
def token(name):
    im = Image.new("L",(16,16))
    p = ImageDraw.Draw(im)
    if name=="seed":
        p.ellipse((4,6,11,13),ink("ba8"))
        p.line((7,11,8,5),ink("574"),2)
        p.polygon([(8,7),(9,3),(14,2),(12,6)],ink("bc6"))
        p.polygon([(7,6),(3,6),(1,2),(6,3)],MINT)
    elif name=="mote":
        p.polygon([(8,1),(10,6),(14,8),(10,10),(8,14),(6,10),(1,8),(6,6)],GOLD)
        p.rectangle((7,6,9,9),CREAM)
    else:
        for x,y in ((8,3),(3,7),(12,7),(5,12),(10,12)):
            p.ellipse((x-2,y-2,x+2,y+2),CREAM)
        p.ellipse((6,6,10,10),GOLD)
    return rim(im)

# Cap legends use the display alphabet reduced to its single-pixel skeleton.
def keycap(word):
    w = max(13,8*len(word)+4)
    im = Image.new("L",(w,13))
    p = ImageDraw.Draw(im)
    p.rounded_rectangle((1,1,w-2,11),2,fill=ink("345"),outline=CREAM)
    for i,c in enumerate(word):
        for path in LETTERS[c].split():
            p.line([(3+8*i+int(a),3+round(int(b)*6/7)) for a,b in zip(path[::2],path[1::2])],CREAM)
    return rim(im)

# Illuminate the moving part while leaving the body outline unchanged.
def mouse(part):
    im = Image.new("L",(15,21))
    p = ImageDraw.Draw(im)
    p.rounded_rectangle((1,1,13,19),6,fill=ink("345"),outline=CREAM)
    if part in ("left","right"):
        x = 3 if part=="left" else 9
        p.rectangle((x,4,x+2,9),GOLD)
    p.line((1,10,13,10),CREAM)
    p.line((7,1,7,10),CREAM)
    p.rectangle((6,4,8,8),GOLD if part=="wheel" else ink("789"))
    return rim(im)

# The menu crystal carries the jade and pale facets of the title.
def heart():
    im = Image.new("L",(16,16))
    p = ImageDraw.Draw(im)
    p.polygon([(8,1),(14,5),(13,10),(7,14),(2,10),(1,5)],ink("287"))
    p.polygon([(8,1),(14,5),(8,7),(1,5)],MINT)
    p.polygon([(8,7),(14,5),(7,14)],ink("4a8"))
    p.line([(2,5),(8,7),(7,13)],CREAM)
    return rim(im)

# Use distinct silhouettes at pocket scale. Rising bubbles stand for breath
# underwater, with a gold glint shared by all three gifts.
def gift(name):
    im = Image.new("L",(24,24))
    p = ImageDraw.Draw(im)
    if name=="kite":
        p.line([(12,15),(11,20),(6,21),(3,18)],CREAM)
        p.polygon([(7,18),(11,22),(6,22)],GOLD)
        p.polygon([(2,7),(14,1),(22,10),(10,18)],ink("98c"))
        p.polygon([(2,7),(14,1),(12,8)],CREAM)
        p.polygon([(12,8),(22,10),(10,18)],ink("748"))
        p.line([(2,7),(22,10)],GOLD)
        p.line([(14,1),(10,18)],CREAM)
    elif name=="breath":
        for x,y,r in ((16,5,4),(6,6,2),(9,15,6)):
            box = (x-r,y-r,x+r,y+r)
            p.ellipse(box,fill=ink("268"),outline=MINT)
            p.arc(box,20,140,fill=ink("6de"),width=2)
            p.arc((x-r+2,y-r+2,x+r-2,y+r-2),180,270,fill=CREAM,width=2)
        p.line((18,14,22,14),GOLD)
        p.line((20,12,20,16),GOLD)
    elif name=="bell":
        p.ellipse((9,1,14,6),outline=GOLD,width=2)
        p.ellipse((9,16,14,22),fill=GOLD)
        p.polygon([(2,18),(5,13),(6,8),(9,5),(14,5),(17,8),(18,13),(21,18)],ink("b84"))
        p.polygon([(6,15),(8,8),(11,6),(14,6),(14,15)],GOLD)
        p.line([(9,13),(10,9),(12,7)],CREAM,2)
        p.line((4,15,19,15),ink("863"))
        p.line((2,17,21,17),CREAM)
    else:
        raise ValueError(f"Unknown gift icon {name}")
    return rim(im)

# Keep the existing tool, type and title numbers while appending small art.
def extras(icons):
    for name in ("seed","mote","flower"):
        icons[name] = token(name)
    for i,hue in enumerate("green blue white yellow violet red opal black".split()):
        icons["sign_"+hue] = sign(i)
    for word in [*"wasdefqr","space","shift","tab"]:
        icons["key_"+word] = keycap(word)
    for part in ("","left","right","wheel"):
        icons["mouse_"+part if part else "mouse"] = mouse(part)
    icons["heart"] = heart()
    for name in ("kite","breath","bell"):
        icons[name] = gift(name)
    icons["key_c"] = keycap("c")

# Keep offsets absolute and packed rows unpadded, including odd-width glyphs.
def write(icons):
    header = bytearray(struct.pack("<II",0x324E4349,len(icons)))
    data = bytearray()
    defines = ["/* Indices into icons.dat, generated by tools/icons.py. */"]
    for i,(name,im) in enumerate(icons.items()):
        w,h = im.size
        hot = (w//2,h//2) if name.startswith("aim") else (0,0)
        header += struct.pack("<HHIHH",w,h,8+12*len(icons)+len(data),*hot)
        data += im.tobytes()
        defines.append(f"#define ICON_{name.upper()} {i}")
    defines.append(f"#define ICON_COUNT {len(icons)}")
    (ROOT/"data/icons.dat").write_bytes(header+data)
    (ROOT/"icons.h").write_text("\n".join(defines)+"\n")

# Inspect actual-size overlays against dark rock and pale daylight.
def sheet(icons,path):
    page = Image.new("RGB",(640,480))
    for side,bg in enumerate(("#141325","#b9c9b9")):
        page.paste(bg,(320*side,0,320*(side+1),480))
        x,y,h = 12,12,0
        for name,im in icons.items():
            if x+im.width>308 or name in ("font_a","title","title_ninth","seed","sign_green","key_w","mouse"):
                x,y,h = 12,y+h+6,0
            rgb = Image.fromarray((RGB[np.array(im)]*17).astype("u1"))
            page.paste(rgb,(320*side+x,y),im.point(lambda i:255 if i else 0))
            x += im.width+2
            h = max(h,im.height)
    page.crop((0,0,640,y+h+12)).save(path)

# Header and data must always come from the same insertion order.
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sheet")
    args = parser.parse_args()
    icons = basic()
    icons.update(title=title(),title_ninth=subtitle())
    extras(icons)
    write(icons)
    if args.sheet:
        sheet(icons,args.sheet)

if __name__=="__main__":
    main()
