"""A sign painter's single-stroke alphabet on a four by six grid. Each
pair of digits gives a bend in a stroke, and a space lifts the brush.
The same drawing can become narrow neon tubing or heavy road paint.
"""
import numpy as np
from PIL import Image, ImageDraw

STROKES = {
    'A':'0602204246 0343', 'B':'06003041422303 2344453606',
    'C':'4130100105163645', 'D':'06002041452606', 'E':'40000646 0333',
    'F':'060040 0333', 'G':'41301001051636454323', 'H':'0006 0343 4046',
    'I':'0040 2026 0646', 'J':'10404536160504', 'K':'0006 400346',
    'L':'000646', 'M':'0600234046', 'N':'06004640', 'O':'103041453616050110',
    'P':'06003041423303', 'Q':'103041453616050110 2446', 'R':'06003041423303 2346',
    'S':'413010010213334445361605', 'T':'0040 2026', 'U':'000516364540',
    'V':'0004264440', 'W':'0006234640', 'X':'0046 4006', 'Y':'002340 2326',
    'Z':'00400646', ' ':'', '0':'103041453616050110 0541', '1':'022026 0646',
    '2':'01103041420646', '3':'004023334445361605', '4':'36300444',
    '5':'40000313334445361605', '6':'413010010516364544331303',
    '7':'004016', '8':'103041423313020110 1304051636454433', '9':'0516364541100102133342',
    '-':'0343', '.':'2526', '/':'0640',
}


# Keep the centres of the strokes inside the requested rectangle. Vary
# the baseline and slant by letter only on boards painted by hand.
def lettering(text, box, weight=3, lean=0, hand=False):
    x0, y0, x1, y1 = box
    mask = Image.new('L', (128, 128))
    pen = ImageDraw.Draw(mask)
    rng = np.random.default_rng(21)
    step = (x1-x0-lean-weight)/(len(text)*6-2)
    height = y1-y0-weight
    for i, char in enumerate(text):
        dx, dy, tilt = rng.uniform(-1, 1, 3) if hand else (0, 0, 0)
        for stroke in STROKES[char].split():
            points = []
            for a, b in zip(stroke[::2], stroke[1::2]):
                v = int(b)/6
                x = x0 + step*(i*6+int(a)) + (lean+tilt*2)*(1-v) + dx
                y = y0 + v*height + dy*2
                points.append((round(x+weight/2), round(y+weight/2)))
            pen.line(points, 255, weight, joint='curve')
    return np.asarray(mask) != 0
