"""The hanging signs of Signal Street. Silhouettes come first, followed
by a trade mark or a name big enough for the narrow view up a street.
Raised tubes and saturated enamel share a small set of spot colours.
"""
import numpy as np
from PIL import Image, ImageDraw
from .letters import lettering

CLEAR, INK, PLUM, RED, BLUE, PINK, CYAN, GOLD, MINT, MILK = range(10)
SWATCH = np.array([[0,0,0], [28,21,52], [88,28,79], [190,32,56], [37,57,121],
                   [246,45,115], [36,181,239], [248,159,39], [53,233,113], [248,222,174]])
FLOOR = np.array([0,0,8,12,8,24,20,20,20,16])


# Keep the pen's raw indices through to the final conversion so that a
# stroke over paint also replaces its light floor, including the holes.
class Poster:
    # Blank signs are open to the sky. Paper advertisements have a ground.
    def __init__(self, paper=CLEAR):
        self.image = Image.new('L', (128,128), paper)
        self.pen = ImageDraw.Draw(self.image)

    # Use the same single-stroke lettering as the roadside sign painters.
    def text(self, words, box, ink, thick=4, lean=0):
        mask = lettering(words, box, thick, lean)
        self.image.paste(ink, (0,0,128,128), Image.fromarray(mask))

    # A hanging blade is legible in the direction of traffic.
    def stack(self, words, box, ink, thick=5):
        x, y, u, v = box
        step = (v-y)/len(words)
        for i, char in enumerate(words):
            self.text(char, (x,y+i*step,u,y+(i+1)*step-4), ink, thick)

    # Printed billboards borrow their colour from light on the paper.
    def finish(self, name, print_only=False):
        a = np.asarray(self.image)
        return name, SWATCH[a], np.zeros_like(a) if print_only else FLOOR[a], a == CLEAR


# Six projecting marquees, each with a different outer contour.
def wide():
    p = Poster()
    d = p.pen
    d.polygon([(1,38),(104,5),(126,20),(116,93),(8,120)], INK)
    for y in range(9,37,9):
        d.line((12,y+28,105,y), PINK, 4)
    d.line((9,109,113,84), CYAN, 5)
    p.text('VEX', (13,42,113,89), MILK, 7, 12)
    yield p.finish('sign_a')

    p = Poster()
    d = p.pen
    d.ellipse((2,5,125,122), INK, CYAN, 5)
    d.ellipse((43,18,85,70), GOLD)
    for y in range(42,70,8):
        d.line((39,y,89,y), INK, 4)
    d.polygon([(5,62),(122,62),(113,98),(14,98)], BLUE)
    p.text('CALA', (16,65,110,94), MILK, 5)
    yield p.finish('sign_b')

    p = Poster()
    d = p.pen
    d.rounded_rectangle((2,17,126,111), 13, INK, GOLD, 4)
    for x in range(12,120,13):
        for y in (29,99):
            d.ellipse((x-3,y-3,x+3,y+3), MILK)
    p.text('ZAZA', (12,40,116,87), PINK, 5, 6)
    yield p.finish('sign_c')

    p = Poster()
    d = p.pen
    d.polygon([(4,20),(81,20),(81,3),(125,64),(81,124),(81,106),(4,106)], INK)
    d.line([(84,13),(118,64),(84,114)], CYAN, 7)
    d.line([(77,29),(99,64),(77,99)], PINK, 5)
    p.text('RY', (11,36,73,89), MILK, 6)
    yield p.finish('sign_d')

    p = Poster()
    d = p.pen
    for x,y,r in [(61,41,36),(28,62,27),(98,56,27),(77,79,33),(44,87,24)]:
        d.ellipse((x-r,y-r,x+r,y+r), PLUM)
    d.line([(23,39),(51,39),(61,18),(71,39),(101,39)], GOLD, 4)
    p.text('PUFF', (12,48,115,86), PINK, 5)
    yield p.finish('sign_e')

    p = Poster()
    d = p.pen
    d.polygon([(17,16),(64,3),(110,16),(120,88),(64,124),(7,88)], BLUE)
    d.line([(19,86),(64,112),(108,86)], CYAN, 5)
    d.line([(24,26),(64,14),(103,26)], CYAN, 5)
    p.text('OAR', (20,37,107,81), GOLD, 6)
    yield p.finish('sign_f')


# Six vertical blades, with long shapes and stacked initials. The last
# is the one green tube in the city, a four-leaf sprig for the tea shop.
def tall():
    p = Poster()
    d = p.pen
    d.rounded_rectangle((18,1,111,126), 20, PLUM, PINK, 6)
    d.line((32,20,32,109), MILK, 3)
    d.line((96,20,96,109), MILK, 3)
    p.stack('LUX', (43,13,85,118), MILK)
    yield p.finish('sign_g')

    p = Poster()
    d = p.pen
    for i in range(3):
        d.ellipse((10,1+i*42,116,42+i*42), INK, CYAN, 4)
    p.stack('KEL', (39,10,87,122), PINK)
    yield p.finish('sign_h')

    p = Poster()
    d = p.pen
    d.polygon([(5,40),(62,0),(122,40),(94,40),(94,124),(33,124),(33,40)], RED)
    d.line([(20,36),(62,9),(107,36)], GOLD, 5)
    p.stack('UP', (43,35,84,120), MILK, 7)
    yield p.finish('sign_i')

    p = Poster()
    d = p.pen
    d.rounded_rectangle((15,3,111,124), 9, BLUE)
    for x in (24,101):
        d.line((x,6,x,120), CYAN, 5)
    p.stack('PIER', (42,9,84,124), MILK, 4)
    yield p.finish('sign_j')

    p = Poster()
    d = p.pen
    d.polygon([(3,3),(123,3),(102,106),(65,125),(25,106)], INK)
    for x in range(13,116,15):
        d.ellipse((x-3,10,x+3,16), PINK)
    p.stack('KOI', (42,20,87,110), GOLD)
    d.line([(36,104),(65,118),(94,104)], PINK, 4)
    yield p.finish('sign_k')

    p = Poster()
    d = p.pen
    d.rounded_rectangle((23,31,104,126), 17, INK, MINT, 4)
    for x,y in [(33,14),(93,14),(40,34),(86,34)]:
        d.ellipse((x-25,y-11,x+25,y+11), MINT)
    d.line((63,20,63,54), MINT, 6)
    p.stack('TE', (42,59,86,121), MILK)
    yield p.finish('sign_l')


# Big flat images made to read as posters on long walls. Air travel, a
# radio dial, a fish and a seaside holiday use the same four printing inks.
def billboards():
    p = Poster(BLUE)
    d = p.pen
    for y in range(45,126,12):
        d.line((0,y,127,y-34), CYAN, 5)
    d.polygon([(4,95),(35,91),(108,25),(124,25),(84,73),(110,114),
               (96,114),(67,91),(42,112),(19,117)], MILK)
    d.polygon([(63,67),(22,42),(39,40),(84,50)], MILK)
    p.text('AVIO', (4,5,77,32), GOLD, 4, 6)
    yield p.finish('billboard_a', True)

    p = Poster(PINK)
    d = p.pen
    for i, ink in enumerate([INK,GOLD,INK,RED,INK,MILK]):
        r = 60-i*10
        d.ellipse((25-r,62-r,25+r,62+r), ink)
    d.rectangle((54,0,127,127), INK)
    p.text('FM', (61,12,121,44), CYAN, 6)
    p.text('104', (61,52,121,83), MILK, 4)
    p.text('.5', (63,89,119,119), GOLD, 5)
    yield p.finish('billboard_b', True)

    p = Poster(MILK)
    d = p.pen
    for y in (83,97,111):
        d.line((0,y,127,y), BLUE, 6)
    d.polygon([(9,44),(38,11),(77,14),(94,36),(118,14),(115,74),
               (93,53),(68,74),(34,66)], RED)
    d.ellipse((30,27,45,50), INK)
    d.rectangle((26,84,101,127), MILK)
    p.text('KOI', (32,88,95,120), INK, 5)
    yield p.finish('billboard_c', True)

    p = Poster(GOLD)
    d = p.pen
    d.ellipse((68,7,119,77), RED)
    d.polygon([(0,23),(38,49),(58,83),(0,101)], PLUM)
    d.polygon([(127,47),(94,61),(70,87),(127,97)], INK)
    d.polygon([(0,67),(51,79),(127,70),(127,127),(0,127)], CYAN)
    d.polygon([(58,36),(58,77),(35,77)], MILK)
    d.polygon([(62,53),(76,77),(62,77)], MILK)
    d.polygon([(31,80),(80,80),(73,87),(44,87)], INK)
    p.text('CALA', (15,94,112,123), INK, 5, 6)
    yield p.finish('billboard_d', True)


# All neon has holes and its own light. Billboards are opaque paper.
def paintings():
    yield from wide()
    yield from tall()
    yield from billboards()
