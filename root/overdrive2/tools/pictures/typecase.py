"""A five-column amber dot matrix, the driver's felt-tip pen and the
heavy italic printing on the dash. Widths include the following space.
One byte of the drawing is one column, the low bit at the top.
"""
from PIL import Image, ImageDraw, ImageFilter, ImageColor
from .letters import STROKES

AMBER = '#ffbb44'
CREAM = '#ffeecc'
INK = '#111122'
PEN = '#334466'
RED = '#cc4433'
CLEAR = (0,0,0,0)

# Printable ASCII, eight cells per line apart from the final seven.
DOTS = """
0000000000 00005f0000 0007000700 147f147f14 242a7f2a12 2313086462 3649552250 0000030000
001c224100 0041221c00 14083e0814 08083e0808 0050300000 0808080808 0060600000 2010080402
3e5149453e 00427f4000 4261514946 2141454b31 1814127f10 2745454539 3c4a494930 0161090503
3649494936 064949291e 0036360000 0056360000 0814224100 1414141414 0041221408 0201510906
324979413e 7e1111117e 7f49494936 3e41414122 7f4141221c 7f49494941 7f09090901 3e4141497a
7f0808087f 00417f4100 2040413f01 7f08142241 7f40404040 7f020c027f 7f0408107f 3e4141413e
7f09090906 3e4151215e 7f09192946 2649494932 01017f0101 3f4040403f 1f2040201f 3f4038403f
6314081463 0304780403 6151494543 007f414100 0204081020 0041417f00 0402010204 4040404040
0001020400 2054545478 7f48444438 3844444420 384444487f 3854545418 087e090102 0c5252523e
7f08040478 00447d4000 2040443d00 7f10284400 00417f4000 7c04180478 7c08040478 3844444438
7c14141408 081414187c 7c08040408 4854545420 043f444020 3c4040207c 1c2040201c 3c4030403c
4428102844 0c5050503c 4464544c44 0008364100 00007f0000 0041360800 0804081008
""".split()


# The narrow leading edge on the radio keeps exactly 45 characters
# clear of the speaker mark in a full-width display.
def dots(ch, colour=AMBER):
    im = Image.new('RGBA',(6,9))
    for x,bits in enumerate(bytes.fromhex(DOTS[ord(ch)-32])):
        for y in range(7):
            if bits & (1<<y):
                im.putpixel((x,y+1), ImageColor.getcolor(colour,'RGBA'))
    return im


# Trim side bearings and give every glyph its own advance.
def trim(im, space):
    box = im.getbbox()
    if not box:
        return Image.new('RGBA',(space,im.height))
    return im.crop((box[0],0,box[2]+1,im.height))


# Uppercase marker strokes take an occasional extra pixel of ink at
# turns. The lower case has a short x-height and room for descenders.
def hand(ch, colour=PEN):
    im = Image.new('RGBA',(9,9))
    d = ImageDraw.Draw(im)
    if ch in STROKES and ch not in '09.':
        for stroke in STROKES[ch].split():
            points = [(int(x)+(6-int(y)+ord(ch)%3)//4,1+int(y))
                      for x,y in zip(stroke[::2],stroke[1::2])]
            d.line(points, colour)
    else:
        a = dots(ch,colour)
        for y in range(1,8):
            dx = (8-y)//4
            im.paste(a.crop((0,y,6,y+1)),(dx,y))
    return trim(im,3)


# A heavier, sheared cut of the radio alphabet for white menu type.
def menu(ch):
    im = Image.new('RGBA',(13,11))
    a = dots(ch,'white').crop((0,1,5,8)).resize((6,10),Image.Resampling.NEAREST)
    for y in range(10):
        for x in range(6):
            if a.getpixel((x,y))[3]:
                u = x+(10-y)//4
                ImageDraw.Draw(im).rectangle((u,y,u+1,y),'white')
    return trim(im,4)


# Join proportional letters without expanding the bounding box for an
# outline. The caller provides any margin needed for a rim.
def write(text, glyph=hand, gap=0):
    letters = [glyph(c) for c in text]
    im = Image.new('RGBA',(sum(c.width+gap for c in letters)-gap,letters[0].height))
    x = 0
    for a in letters:
        im.alpha_composite(a,(x,0))
        x += a.width+gap
    return im


# Colour all strokes with the same ink while preserving cut-outs.
def tint(im, colour):
    a = Image.new('RGBA',im.size,colour)
    a.putalpha(im.getchannel('A'))
    return a


# Keep a dark keyline on both very bright and very dark backgrounds.
def rim(im, colour=INK):
    a = Image.new('RGBA',im.size,colour)
    a.putalpha(im.getchannel('A').filter(ImageFilter.MaxFilter(3)))
    a.alpha_composite(im)
    return a
