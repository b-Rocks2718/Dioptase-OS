"""Make HADAL's native-pixel cabinet plates. Only art regeneration needs Pillow."""
import math
from pathlib import Path
import re
import struct
from PIL import Image, ImageDraw, ImageOps
import plate_codec

ROOT = Path(__file__).resolve().parents[1]
W, H = 320, 236
INK, DARK, TEAL = "#051b24", "#102e37", "#22797a"
MINT, IVORY, BRASS, GOLD, RED = "#88d7bb", "#ffebbb", "#ac8151", "#ffb657", "#db532d"
SOURCE = Image.open(ROOT / "tools/leviathan.png").convert("RGB")


def read_type():
    """Read the very same punched glyph columns as the guest's instrument lettering."""
    result = {}
    for row in (ROOT/"alphabet.inc").read_text().splitlines():
        glyph = re.fullmatch(r"\{([0-9,]+)\}, /\* (.) \*/", row)
        if glyph:
            result[glyph[2]] = tuple(map(int, glyph[1].split(",")))
    return result


TYPE = read_type()
PRINTS = [SOURCE, Image.open(ROOT/"tools/meridian.png").convert("RGB"),
          Image.open(ROOT/"tools/fumarole.png").convert("RGB"),
          Image.open(ROOT/"tools/observatory.png").convert("RGB")]
NAMES = ["SONAR SHELF", "MERIDIAN WRECK", "GLASS GARDEN", "BLACKWATER"]


def label(im, xy, text, color=IVORY, spacing=0):
    """Strike opaque dots directly on the final pixel grid. Each capital is five by seven."""
    x,y = xy
    end = x + len(text)*(6+spacing) - 1-spacing
    if x<0 or y<0 or end>im.width or y+7>im.height:
        raise ValueError(f"{text!r} at {xy} extends beyond the {im.size} plate")
    d = ImageDraw.Draw(im)
    for c in text:
        if c != " ":
            for col, bits in enumerate(TYPE[c]):
                for row in range(7):
                    if bits & (1<<row):
                        d.point((x+col,y+row),fill=color)
        x += 6+spacing


def plaque(im, cx, y, text, color=IVORY):
    """An opaque enamel surround keeps field labels legible over the illustration."""
    left = cx - (len(text)*6-1)//2
    right = left + len(text)*6-2
    d=ImageDraw.Draw(im)
    d.rectangle((left-3,y-2,right+3,y+8),fill=INK)
    d.line((left-2,y+8,right+2,y+8),fill=BRASS)
    label(im,(left,y),text,color)


def nameplate(im, x, y, w, h, shadow=True):
    """Five hand-cut, raked capitals form the cabinet maker's enamel wordmark."""
    mask = Image.new("L", (185, 56))
    dr = ImageDraw.Draw(mask)
    paths = {
        'H': [[(1,1),(10,1),(10,20),(21,20),(21,1),(30,1),(30,48),(21,48),(21,28),(10,28),(10,48),(1,48)]],
        'A': [[(0,48),(11,1),(24,1),(33,48),(23,48),(21,37),(12,37),(10,48)],
              [(14,29),(20,29),(17,11)]],
        'D': [[(1,1),(21,1),(31,9),(31,39),(21,48),(1,48)],
              [(11,9),(18,9),(22,13),(22,36),(18,40),(11,40)]],
        'L': [[(1,1),(11,1),(11,39),(29,39),(29,48),(1,48)]]
    }
    pos = 0
    for c in "HADAL":
        for k, poly in enumerate(paths[c]):
            dr.polygon([(pos+xx+(48-yy)//7, yy) for xx, yy in poly], fill=255 if k==0 else 0)
        pos += 35
    mask = mask.crop(mask.getbbox()).resize((w,h), Image.Resampling.NEAREST)
    if shadow:
        im.paste(INK, (x+3,y+3,x+w+3,y+h+3), mask)
        im.paste(RED, (x+1,y+2,x+w+1,y+h+2), mask)
    im.paste(IVORY, (x,y,x+w,y+h), mask)


def rivet(d, x, y):
    """Give the exposed screw a shadow, metal rim and a cut slot."""
    d.ellipse((x-2,y-1,x+2,y+3), fill=INK)
    d.ellipse((x-2,y-2,x+2,y+2), fill=BRASS)
    d.line((x-1,y,x+1,y-1), fill=DARK)
    d.point((x-1,y-1), fill=IVORY)


def cover():
    """Compose the signed backglass with a readable left-hand marquee and control strip."""
    im = Image.new("RGB", (W,H), INK)
    image = ImageOps.fit(SOURCE,(W,179),centering=(.53,.58))
    px=image.load()
    for yy in range(179):
        for xx in range(W):
            weight = max(0, min(.77, (168-xx)/92)) * (.80 if yy < 139 else .52)
            r,g,b = px[xx,yy]
            px[xx,yy] = (int(r*(1-weight)+4*weight),int(g*(1-weight)+24*weight),int(b*(1-weight)+32*weight))
    im.paste(image)
    d=ImageDraw.Draw(im)
    d.line((8,9,311,9), fill=BRASS)
    d.line((8,171,311,171), fill=BRASS)
    d.line((8,10,8,16),fill=GOLD)
    d.line((311,10,311,16),fill=GOLD)
    label(im,(13,20),"PELAGIC",MINT,spacing=3)
    label(im,(13,33),"INSTRUMENT COMPANY")
    label(im,(13,61),"DEEP-SEA PINBALL",GOLD,spacing=1)
    nameplate(im,10,76,153,40)
    label(im,(13,129),"BRING BACK THE",IVORY)
    label(im,(13,141),"BLACK PEARL.",IVORY)
    d.rectangle((0,177,319,235),fill="#132e35")
    d.rectangle((0,179,319,181),fill="#29474a")
    d.rectangle((10,186,133,206),fill="#00151c")
    d.rectangle((10,184,133,204),fill=IVORY)
    d.polygon(((17,190),(17,198),(23,194)),fill=DARK)
    label(im,(27,191),"START DIVE",INK)
    label(im,(97,191),"ENTER","#69402d")
    label(im,(146,187),"D",GOLD)
    label(im,(157,187),"WATCH",IVORY)
    label(im,(225,187),"C",GOLD)
    label(im,(236,187),"CHART ROOM",IVORY)
    label(im,(146,201),"H",GOLD)
    label(im,(157,201),"GUIDE",MINT)
    label(im,(225,201),"L",GOLD)
    label(im,(236,201),"DIVE LOG",MINT)
    d.line((10,215,309,215),fill="#546158")
    label(im,(11,222),"ESC  LEAVE",MINT)
    label(im,(144,222),"GPT-6.2-ASTRA / OPENAI CODEX",IVORY)
    return im


def geometry(file):
    """Read the same literal initializer rows that bcc compiles for contact detection."""
    return [line.strip().strip("{},").split(",") for line in (ROOT/file).read_text().splitlines()
            if line.startswith("{")]


def capsule(d, ax,ay,bx,by,r,color):
    """Rounded caps keep a printed wire continuous even at a change in slope."""
    d.line((ax,ay,bx,by),fill=color,width=r*2+1)
    for x,y in ((ax,ay),(bx,by)):
        d.ellipse((x-r,y-r,x+r,y+r),fill=color)


def cap(im,x,y,r):
    """Turn a pop bumper from concentric enamel, cracked red rubber, and a brass bell."""
    d=ImageDraw.Draw(im)
    for ox,oy,rad,col in ((1,3,r+2,INK),(0,0,r+2,BRASS),(0,0,r+1,"#321e24"),
                           (0,0,r,"#9c322a"),(-1,-1,r-2,"#ef7745"),(-1,-2,r-3,"#235961"),
                           (-1,-2,r-4,MINT),(-1,-1,r-5,"#88633e"),(-2,-2,r-6,GOLD)):
        d.ellipse((x+ox-rad,y+oy-rad,x+ox+rad,y+oy+rad),fill=col)
    d.arc((x-r,y-r,x+r,y+r),193,281,fill=IVORY)
    d.polygon(((x-2,y-5),(x+1,y-2),(x+1,y),(x+3,y+1),(x-5,y+1),(x-3,y-1)),fill=INK)
    d.point((x-1,y+3),fill=IVORY)


def manometer(d):
    """Engrave a brass pressure gauge. Its needle is driven by the guest."""
    x,y,r=233,108,23
    for off,rad,col in ((2,r+2,INK),(0,r+2,BRASS),(0,r+1,IVORY),(0,r,"#664c37"),
                         (0,r-2,"#d6c99f"),(0,r-4,"#e4dab2")):
        d.ellipse((x-rad,y+off-rad,x+rad,y+off+rad),fill=col)
    for i in range(25):
        a=math.radians(145+250*i/24)
        c,s=math.cos(a),math.sin(a)
        end=19 if i%3 else 20
        start=16 if i%3 else 14
        d.line((x+c*start,y+s*start,x+c*end,y+s*end),fill=RED if i>=20 else DARK)


def chimney_inlays(im):
    """Print dark glass channels under the live current arrows, using the physical gates."""
    dims={name:int(value) for name,value in
          re.findall(r"^#define (\w+) (\d+)$",(ROOT/"hadal.h").read_text(),re.M)}
    low,high=dims["ROOT_Y"],dims["CROWN_Y"]
    d=ImageDraw.Draw(im)
    for side in (0,1):
        root,crown=dims["LEFT_ROOT_X"],dims["LEFT_CROWN_X"]
        if side:
            root,crown=dims["FIELD_MIRROR_X"]-root,dims["FIELD_MIRROR_X"]-crown
        for y in range(high,low+1):
            x=crown+(root-crown)*(y-high)//(low-high)
            for xx in range(x-5,x+6):
                r,g,b=im.getpixel((xx,y))
                im.putpixel((xx,y),(r//4,22+g//4,25+b//4))
        for offset in (-6,6):
            d.line((root+offset,low,crown+offset,high),fill="#50967c")
        for y,center,width in ((low,root,dims["ROOT_WIDTH"]),(high,crown,dims["CROWN_WIDTH"])):
            for tip in (center-width,center+width):
                d.ellipse((tip-2,y-2,tip+2,y+2),fill=GOLD,outline=INK)
        plaque(im,root,low+7,"ROOT",MINT)


def field(deck):
    """Print the field, apron and console. Contact surfaces come from the physics layout."""
    im=Image.new("RGB",(W,H),INK)
    d=ImageDraw.Draw(im)
    deep=deck==3
    source=PRINTS[deck]
    art=ImageOps.fit(source,(199,225)) if deck else ImageOps.fit(SOURCE,(207,167),centering=(.75,.50))
    for yy in range(222):
        for xx in range(199):
            # Printed inks darken near the edges. The coil lamps are the brightest objects.
            if deck:
                r,g,b=art.getpixel((xx,yy))
                if deep:
                    im.putpixel((xx,yy),(8+int(r*.55),12+int(g*.60),29+int(b*.68)))
                else:
                    im.putpixel((xx,yy),(5+int(r*.74),10+int(g*.70),12+int(b*.69)))
            else:
                r,g,b=art.getpixel((min(206,xx+7),max(0,min(166,yy-29))))
                amt=max(0,min(.73,(yy-22)/47,(214-yy)/34,(xx+6)/18,(202-xx)/20))
                im.putpixel((xx,yy),(int(8+r*amt*.8),int(30+g*amt*.75),int(39+b*amt*.70)))
    if deep:
        # An engraved astronomical dial underlies the real moving lock arms.
        for rr,col in ((33,"#635980"),(31,"#494c77"),(25,"#667298"),(16,"#877391")):
            d.ellipse((92-rr,72-rr,92+rr,72+rr),outline=col)
        for i in range(36):
            a=math.radians(i*10)
            c,v=math.cos(a),math.sin(a)
            start=27 if i%3==0 else 30
            d.line((92+c*start,72+v*start,92+c*33,72+v*33),fill="#a4a2ae")
        plaque(im,92,110,"PEARL VAULT")
    elif deck==1:
        for r,col in ((16,BRASS),(14,INK),(11,"#794925"),(9,"#302821")):
            d.ellipse((92-r,58-r,92+r,58+r), fill=col)
        d.polygon(((85,62),(87,59),(88,54),(91,52),(95,54),(97,60),(99,62)),fill=GOLD)
        d.ellipse((90,62,94,65),fill=IVORY)
    elif deck==2:
        chimney_inlays(im)
    else:
        for gx in range(13,180,12):
            for gy in range(12,101,10):
                d.point((gx,gy),fill="#306068")
        for r in (20,31,47,64): d.arc((90-r,49-r,90+r,49+r),190,350,fill="#396b6b")
        for rr,col in ((12,INK),(11,BRASS),(10,"#67948c"),(9,"#173d48"),(7,"#021820")):
            d.ellipse((90-rr,49-rr,90+rr,49+rr),fill=col)
        d.arc((84,43,96,55),40,164,fill=TEAL)
        for dx,dy in ((-8,-7),(8,-7),(-8,7),(8,7)):
            d.point((90+dx,49+dy),fill=IVORY)
        plaque(im,90,64,"MOON POOL")
    for x in (48,90,133):
        d.polygon(((x,21),(x+4,26),(x,32),(x-4,26)),fill=BRASS,outline=INK)
        d.polygon(((x,23),(x+2,26),(x,29),(x-2,26)),fill="#234c52")
    for xx,yy,r in geometry(("pops.inc","wreck_pops.inc","garden_pops.inc","deep_pops.inc")[deck]):
        x,y,r=int(xx),int(yy),int(r)
        cap(im,x,y,r)
        if deep:
            for rr,col in ((r-1,"#664883"),(r-2,"#d29acf"),(r-4,"#426890"),(r-5,"#8fe1d6")):
                d.ellipse((x-rr,y-rr-1,x+rr,y+rr-1),fill=col)
            d.line((x-3,y,x,y-4,x+3,y,x,y+3,x-3,y),fill="#2c3e69")
    # Colored slings and return aprons give the lower field a clear silhouette.
    for side in (0,1):
        def sx(x):
            """Reflect the artwork about the center drain."""
            return 184-x if side else x
        d.polygon([(sx(20),147),(sx(48),186),(sx(23),172)],fill="#a34227")
        d.polygon([(sx(24),157),(sx(40),178),(sx(26),171)],fill=BRASS)
        d.line((sx(26),163,sx(34),175),fill=IVORY,width=2)
        d.polygon([(sx(5),171),(sx(23),190),(sx(54),205),(sx(77),225),
                   (sx(67),232),(sx(5),232)],fill="#23535a",outline=BRASS)
        for y in range(196,226,4):
            d.line((sx(9),y,sx(16+(y-196)),y),fill="#163b46")
    extra=("shelf_rails.inc","wreck_rails.inc","garden_rails.inc","shelf_rails.inc")[deck]
    for row in geometry("rails.inc")+geometry(extra):
        kind=row[0].strip()
        ax,ay,bx,by=map(int,row[1:])
        if kind in ("PORT","STARBOARD"):
            capsule(d,ax+1,ay+1,bx+1,by+1,3,INK)
            capsule(d,ax,ay,bx,by,2,"#a84727")
            d.line((ax,ay-1,bx,by-1),fill=GOLD,width=2)
        elif kind.startswith("DOG_"):
            capsule(d,ax,ay,bx,by,3,BRASS)
            capsule(d,ax,ay,bx,by,2,INK)
        elif kind.startswith("RETURN_"):
            if kind=="RETURN_RIGHT": ax,ay,bx,by=bx,by,ax,ay
            for t in range(33):
                x=ax+round((bx-ax)*t/32)
                y=ay+round((by-ay)*t/32)
                rr=3-round(2*t/32)
                d.ellipse((x-rr,y-rr,x+rr,y+rr),fill="#8e9b8c")
            d.line((ax,ay-2,bx,by-1),fill=IVORY)
        else:
            capsule(d,ax+1,ay+2,bx+1,by+2,2,INK)
            capsule(d,ax,ay,bx,by,1,"#7a8c81" if kind!="SLING" else "#d95c3e")
            d.line((ax,ay-1,bx,by-1),fill=IVORY if kind=="STEEL" else "#e9ad80")
    # Spring and return trough sit below the active travel of the shooter.
    for y in range(69,205,12):
        d.line((190,y,192,y),fill="#59817f")
    d.rectangle((179,220,194,231),fill="#413d36",outline=BRASS)
    for y in range(222,230,3): d.line((181,y,192,y+1),fill=IVORY)
    d.rectangle((0,232,197,235),fill=BRASS)
    rivet(d,12,226)
    rivet(d,169,226)
    if deck:
        plaque(im,92,169,NAMES[deck])
    else:
        nameplate(im,61,151,62,14)
        plaque(im,92,170,"PEARL FISHERY")
    # High contrast backbox: lamp reels, pressure meter, telegraph and operator keys.
    d.rectangle((197,0,319,235),fill="#153137")
    d.rectangle((199,0,201,235),fill=BRASS)
    d.line((202,0,202,235),fill="#5f543d")
    top=ImageOps.fit(SOURCE.crop((150,0,SOURCE.width,SOURCE.height)),(113,38),centering=(.8,.48))
    if deck: top=ImageOps.fit(source,(113,38),centering=(.65,.68))
    im.paste(top,(205,3))
    nameplate(im,209,8,63,18)
    d.rectangle((205,29,317,39),fill=INK)
    label(im,(210,31),NAMES[deck])
    d.rectangle((207,44,315,78),fill=INK,outline=BRASS)
    label(im,(211,48),"SCORE",MINT)
    d.rectangle((210,58,312,75),fill="#311f20")
    manometer(d)
    label(im,(228,117),"KM",DARK)
    label(im,(264,91),"DEPTH",MINT)
    label(im,(264,117),"METERS",IVORY)
    d.line((262,127,311,127),fill=BRASS)
    d.rectangle((207,137,315,174),fill="#082327",outline=BRASS)
    d.rectangle((208,138,314,147),fill="#285056")
    label(im,(212,139),"DIVE ORDER",IVORY)
    d.rectangle((207,178,315,204),fill="#0b1d25",outline="#64736b")
    # Leave a dark strip for the live lamp legend above the two printed control lines.
    d.rectangle((207,206,315,216),fill=INK)
    label(im,(209,218),"HOLD Z/M TO CATCH",IVORY)
    label(im,(209,227),"SPACE SERVE",MINT)
    label(im,(280,227),"H HELP",MINT)
    return im


def emit(image, name, packed=False):
    """Store native ink, losslessly packing full glass plates into the guest address range."""
    native=bytearray()
    for r,g,b in struct.iter_unpack("BBB",image.tobytes()):
        native.extend(struct.pack("<H",(r>>4)|((g>>4)<<4)|((b>>4)<<8)))
    data=plate_codec.pack(native) if packed else native
    if packed and plate_codec.unpack(data,image.width*image.height)!=native:
        raise ValueError(f"{name}: plate decoder changed the native ink")
    (ROOT/"art"/(name+".rom")).write_bytes(data)
    checksum=2166136261
    for pixel, in struct.iter_unpack("<H",native):
        checksum=((checksum^pixel)*16777619)&0xffffffff
    return len(data)//2, checksum


def flipper_rom():
    """Cache a tapered bat pose as opaque row spans; the right bat mirrors the same print."""
    table=(ROOT/"table.c").read_text()
    offsets=[]
    for axis in ("x","y"):
        data=re.search(r"flip_d"+axis+r"\[FLIP_POSES\] = \{(.*?)\}",table).group(1)
        offsets.append([int(n) for n in data.split(",")])
    dxs,dys=offsets
    words=[0]*len(dxs)
    for i,(dx,dy) in enumerate(zip(dxs,dys)):
        words[i]=len(words)
        stamp=Image.new("RGBA",(44,44))
        draw=ImageDraw.Draw(stamp)
        for ox,oy,extra,color in ((1,2,1,INK),(0,0,1,"#713c38"),(0,0,0,"#ea6442"),(0,-1,-1,IVORY)):
            for t in range(33):
                cx=6+round(dx*t/32)+ox
                cy=21+round(dy*t/32)+oy
                r=round(4-t/32)+extra
                draw.ellipse((cx-r,cy-r,cx+r,cy+r),fill=color)
        draw.line((6+dx*.26,20+dy*.26,6+dx*.85,20+dy*.85),fill=BRASS)
        draw.ellipse((3,18,9,24),fill="#454b4d")
        draw.ellipse((4,19,8,23),fill="#c7b98a")
        draw.line((5,22,7,20),fill=DARK)
        for y in range(44):
            span=stamp.crop((0,y,44,y+1)).getbbox()
            if not span:
                words.extend((0,0))
                continue
            start,_,end,_=span
            words.extend((start,end-start))
            for x in range(start,end):
                r,g,b,a=stamp.getpixel((x,y))
                if not a: r,g,b=5,27,36  # A continuous dark contact shadow under the rubber.
                words.append((r>>4)|((g>>4)<<4)|((b>>4)<<8))
    (ROOT/"art/flippers.rom").write_bytes(struct.pack("<"+"H"*len(words),*words))
    (ROOT/"bats.h").write_text("/* Generated row spans for the 13 mechanical flipper poses. */\n#define BAT_WORDS "+str(len(words))+"\n")


if __name__=="__main__":
    sizes={"backglass":emit(cover(),"backglass",packed=True)}
    for deck,name in enumerate(("playfield","meridian","garden","vault")):
        sizes[name]=emit(field(deck),name,packed=True)
    lines=["/* Engraved plate lengths in 16-bit words, including pixel-copy packets. */"]
    for name,(size,checksum) in sizes.items():
        lines.extend((f"#define {name.upper()}_WORDS {size}",f"#define {name.upper()}_INK 0x{checksum:08x}u"))
    (ROOT/"plates.h").write_text("\n".join(lines)+"\n")
    # These prints contain only the illustration. All chart captions are struck
    # separately at their final resolution, including the two-choice route cards.
    cards=Image.new("RGB",(124,52*len(PRINTS)))
    for i,source in enumerate(PRINTS):
        cards.paste(ImageOps.fit(source,(124,52),centering=(.65,.60)),(0,i*52))
    emit(cards,"postcards")
    flipper_rom()
