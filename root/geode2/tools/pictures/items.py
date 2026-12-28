"""Miniatures for the belt and pack. Each drawing leaves a pixel for the
outline, even at the tip of a spear. Letters are fixed pigments, and the
digits go from shadow to glint in the material of the blade, stone or cloth.
The same cut and glint carry from an ingot to a weapon made from it.
"""
import numpy as np
from PIL import Image, ImageFilter
from .paint import inks

# The ordinary inks of the block palette, so a glint stays lit on the HUD
# regardless of which lights the player has turned on.
FIXED = {
    "#": "112", "d": "334", "s": "789", "n": "c86", "N": "743", "w": "ffe",
    "g": "fd7", "G": "963", "y": "fea", "Y": "b84", "b": "8cd", "B": "268",
    "r": "e54", "R": "923", "o": "f83", "O": "b32", "p": "fbc", "P": "b56",
    "l": "bc6", "L": "574", "t": "8da", "T": "287", "v": "cbe", "V": "547",
    "m": "dcc", "M": "978", "c": "bfe", "a": "edb", "A": "865",
}
GRADES = ("wood", "stone", "copper", "iron", "star")
MATERIAL = {
    "wood": "532 743 a64 c86 edb", "stone": "223 345 567 789 abc",
    "copper": "721 b32 d52 f83 fb5", "iron": "345 789 9ab def fff",
    "star": "325 248 39b 6de bfe", "hide": "422 743 a64 c86 fda",
}
GEM = {
    "green": "132 154 287 4a8 8da", "blue": "125 248 46b 79e adf",
    "white": "567 89b bcd cdf eff", "yellow": "953 c83 ea4 fd7 ffc",
    "violet": "214 426 748 a6c eaf", "red": "512 923 c33 e54 f86",
    "opal": "524 a67 d9a fbc fde", "black": "112 223 334 558 98c",
}


# Centre the drawing before inking around the silhouette and inside holes.
def miniature(pattern, ramp=""):
    rows = pattern.split()
    width = max(map(len, rows))
    left, top = (16-width)//2, (16-len(rows))//2
    assert left >= 1 and top >= 1, f"Icon needs a pixel for its rim: {pattern}"
    palette = dict(FIXED)
    palette.update(zip("01234", ramp.split()))
    codes = {mark: i for i, mark in enumerate(palette, 1)}
    pixels = np.zeros((16, 16), "u1")
    for y, row in enumerate(rows, top):
        for x, mark in enumerate(row, left):
            if mark != ".":
                pixels[y, x] = codes[mark]
    edge = Image.fromarray(pixels).filter(ImageFilter.MaxFilter(3))
    pixels[(pixels == 0) & (np.asarray(edge) > 0)] = codes["#"]
    rgb = inks("000 " + " ".join(palette.values()))[pixels]/15
    return np.dstack((rgb, pixels != 0))


# The blade, the working face of the hammer and the horns of the bow all
# take light on the left. The haft and its binding stay the same at each grade.
GEAR = {
    "sword": """
        ...........444
        ..........4432
        .........44322
        ........443221
        .......443221
        ......443221
        ..g..443221
        ..yg443221
        ...yg3221
        ...Nygg1
        ..nN.yyg
        .nN....g
        gn
        Yg
    """,
    "hammer": """
        .....44
        ....4433
        ...443322
        ..44332221
        ...33222114
        ....22111443
        .....11Y44332
        .....nNY4332
        ....nN..332
        ...nN....2
        ..nN
        .nN
        gn
        Y
    """,
    "spear": """
        ............44
        ..........4432
        .........44321
        ........44321
        ........43221
        .......g3211
        ......nNg
        .....nN
        ....nN
        ...nN
        ..nN
        .nN
        gn
        Y
    """,
    "bow": """
        44
        s4333
        s.43222
        s...4321
        s....4321
        s.....gnN
        s.....ynN
        s.....ynN
        s.....gnN
        s....4321
        s...4321
        s.43221
        s4321
        42
    """,
    "tools": """
        ..44444
        .43233344
        41...3224g
        .......gY32
        ......nNg322
        .....nN...321
        ....nN.....21
        ...nN......21
        ..nN........1
        .nN.........1
        gn
        Y
    """,
    "coat": """
        ..443....332
        .44334..33221
        44323344322211
        432223gg222211
        321432YY222111
        ...33222221
        ...332gg221
        ...332YY221
        ...33222221
        ..NYYYggYYY0
        ..3222222111
        ..21111.1111
    """,
    "bar": """
        .....44444444
        ....433333341
        ...4333333411
        ..43333334121
        .444444441221
        432222221221
        32222222121
        2111111111
    """,
    "arrow": """
        ..........4444
        ...........432
        ..........n.32
        .........n...1
        ........n
        .......n
        ......n
        .....n
        .4..n
        .43n
        .4322
        4n.322
        n
    """,
    "lantern": """
        ....yyy
        ...y...G
        ...y...G
        ..yygggGG
        .YGGGGGGGG
        .G3334332G
        .G3444432G
        .G3444432G
        .G3444432G
        .G3344332G
        .G2222221G
        .yGGGGGGGG
        ..YYYYYGG
    """,
}

SHARD = """
    .......44
    ......4433
    .....44332
    ....443321
    ...4433221
    ...433221
    ..4433221
    ..432221
    .4322111
    .432211
    432210
    32210
    110
"""

HEART = """
    ..4444..4333
    .4ww334432222
    44w43333222221
    43333332222221
    43222232221111
    .322223221111
    ..3222321111
    ...32232111
    ....323211
    .....2321
    ......21
"""

# The unfilled half stays in its setting, showing the missing point in blue-grey.
HEALTH = """
    ...44
    ..4w32
    .4w3321
    .433221
    .432211
    .322211
    ..3211
    ...21
"""

BADGE = """
    ..44444444
    .4333333332
    433222222221
    432000000021
    432000000021
    432000000021
    432000000021
    432000000021
    432000000021
    .3222222221
    ..21111111
"""

NUMERALS = ("..w.. .ww.. ..w.. ..w.. .www.", ".www. ...w. .www. .w... .www.",
            ".www. ...w. ..ww. ...w. .www.", ".w.w. .w.w. .www. ...w. ...w.",
            ".www. .w... .www. ...w. .www.")


# A numeral inside the metal rim keeps the grades legible without colour.
def grade(which):
    rows = BADGE.split()
    for y, row in enumerate(NUMERALS[which].split(), 3):
        line = list(rows[y])
        for x, mark in enumerate(row, 3):
            if mark == "w":
                line[x] = mark
        rows[y] = "".join(line)
    return miniature(" ".join(rows), MATERIAL[GRADES[which]])


# Fill a health crystal from left to right, keeping its pale top edge.
def health(state):
    rows = HEALTH.split()
    cut = {"empty": 0, "half": 4, "full": 8}[state]
    for y, row in enumerate(rows):
        rows[y] = row[:cut]+row[cut:].translate(str.maketrans("w4321", "mssdd"))
    return miniature(" ".join(rows), GEM["red"])


# A cut of meat and a fish keep their outlines in the kiln, trading the
# cold highlights for grill marks.
PACK = {
    "stick": """
        ...........aN
        ..........anN
        .......n.anN
        .......nanN
        .......nnN
        ......anN
        .....anN
        ....anN
        ...anN
        ..anN
        .anN
        anN
        nN
    """,
    "coal": """
        .....msss
        ...ssdddddd
        ..sddddddd##
        .ssdd##ddd##
        sddd###dd####
        ddd###ssd####
        dd###ddd###d
        .###ddd####
        ..########
    """,
    "lumen": """
        .........c
        ..b.....cwc
        .cwc.....b
        ..b..cc
        ....cwcb
        .....bb...c
        ....bccb.cwb
        ...bcwcbb.b
        .c.cwccbBb
        cwcccbbbbbBb
        bbbbbbBBBBBB
    """,
    "fibre": """
        ......l...l
        ..l...l..lL
        ..ll.lL.lL..l
        ..Ll.lLll..lL
        ...LllLL.llL
        ....llLllL
        ...yygggG
        ...gGGGGN
        ...LlLLL
        ..lLLlLL
        .lL.lL.LL
        lL..L...L
    """,
    "hide": """
        aa.......nn
        annn...nnnN
        .annnnnnnN
        ..annnnnnN
        ..nnnnnnnN
        ..nnnnnnNN
        .annnnnnnNN
        annnnnnnnnNN
        nnNNnnnnNNNN
        NN..nnnNN.NN
        .....NNN
    """,
    "silk": """
        ....aaaaaa
        ...nYYYYYYN
        ....mmmmmM
        ...wwwmmMM
        ...wwmmmMm
        ...wmmmwww
        ...mmwwwwM
        ...wwmmmMM
        ...mmmMMMm..m
        ....mmmMM.m.m
        ...nYYYYYN.mm
        ....GGGGG
    """,
    "feather": """
        .........wwww
        .......wwwwmm
        ......wmwwmmM
        ......wwwmmM
        ....wwwwmMm
        ...wwwwmM
        ..mwwwmMmm
        ..wwwmMmm
        ..mwmMmm
        ...mMM
        ..m
        .m
        M
    """,
    "plate": """
        ....ccccc
        ..ccttttttb
        .ctttTTTTTtb
        cttTTttttTTtB
        ctTttTTTTttTB
        ctTtTTttTTtTB
        .tTtTtbbTtTB
        ..TTTtbTTTB
        ...TTtbTTB
        .....TtB
        ......B
    """,
    "gloom": """
        .........v
        ....v...vV
        ....V..vV..v
        ...vV.VV..V
        ..vVVVVVVV
        .vVVdddddV
        vVVdd####dV
        vVddp####pd
        VVddp####pd
        .Vdd#####d
        ..Vdd###d
        ....ddd
    """,
    "spore": """
        .......pv
        ......ppvv
        ...w...vV
        ..pwv
        ..vvV...ppv
        ...V...pwwvv
        .......pvvvV
        .pwwv...vvV
        pwvvvV
        pvvvVV
        .vvVV
    """,
    "gear": """
        .....yyy
        .yy..ggY..yY
        .ygggggYyyYY
        ..ggYYYYYYY
        ..gYY...YYG
        yggY.....YGYY
        ygYY.....YGYY
        gYYY.....YGGG
        ..YYG...YGG
        ..gYYGGGGGG
        .ygYYYYGGGGG
        .gG..YYG..GG
        .....GGG
    """,
    "grain": """
        .......y
        ......ygg
        ......ygY
        ...yy..Y.yy
        ...ygY.YggY
        ....ggYYGY
        ..yy..Y
        ..ggYYGggg
        ...YYYggY
        .yy..GG
        .ggYYG
        ..YGG
        ...G
        ..G
    """,
    "berry": """
        ....l....llL
        ....llLlllL
        ....LLLlL
        ..prrr.Lrrr
        .pwrRrRprrrR
        .rrrrRRrrrRR
        .rrrRRR#RRRR
        ..RRRprrrRR
        ....pwrRrR
        ....rrrrRR
        ....rrrRRR
        .....RRRR
    """,
    "meat": """
        ......pppppp
        .....pprrrrpp
        ....pprrRRrrp
        ...pprrrRRrrP
        ..pprrrrRrrrP
        .pprrppprrrP
        pprrpwwPrrP
        prrrpwaPrP
        prrrrPPrP
        .prrrrrP
        ..PPPPP
    """,
    "roast_meat": """
        ......yyyyyy
        .....yynnNnna
        ....ynnNnnNna
        ...ynnNnnNnnA
        ..ynnNnnNnnNA
        .ynnNaaaNnnA
        ynnNawwAnnA
        annnawaAnA
        AnnnnAAnA
        .AnnNnnA
        ..AAAAA
    """,
    "fish": """
        ......bb
        .....bBB
        b...ccttttbb
        tb.cccttttttb
        .ttttTtttt#ttB
        ..TTTttttt#tbB
        .tTtttTttttbb
        tt.ccccccccb
        T...bbTbbb
        ......TT
    """,
    "roast_fish": """
        ......nN
        .....nNN
        n...yyaaayaa
        an.yyyNaynNnn
        .nnnnNnnnN#nnN
        ..nnNnnnNn#nNN
        .nnNnnnNnnnNN
        nn.aaaaaaaaA
        N...nnNnnn
        ......NN
    """,
    "bread": """
        .......yyyy
        .....yyynyygY
        ...yyynynnyggY
        ..yynynnyygggY
        .yynnyyyggggYG
        yyynyyggggYYG
        yyygggggYYG
        ggggggYYG
        .gggYYG
        ..YYG
    """,
    "roast_toadstool": """
        ....aaaag
        ..aannNnnnY
        .annnNnnNnnY
        annnNnnNnnnNG
        nnNnnnNnnNNNN
        .NNaaNaaNNNN
        ....yyaA
        ....yyaA
        ...ayyaAA
        ...aaaAAN
        ....AANN
    """,
    "honey_cap": """
        .....yyy
        ...yywwygg
        ..ywwyggggY
        .ywyggggggYY
        yyggggggggYYY
        gggYYYYYYYYYG
        .gY..yaaA..G
        .g...yaaA
        .....aaaA
        ....aaaaAA
        ....aaaAAA
    """,
    "pepper": """
        .........lL
        ........lL
        .......llLL
        ......rrLrrR
        .....rprrrrR
        .....prrrrRR
        .....rrrrrRR
        ....rorrRRR
        ....orrRRR
        ...orrRRR
        .rorRRR
        rRRRR
    """,
    "stew": """
        ....m...m
        ...m...m....a
        ....m...m..n
        ..........n
        ..yyoooloya
        .yorlloorooy
        wooyooorrollaw
        wmaaaaaaaaaaAs
        .bbttttttttTB
        .ttTTTTTTTBBB
        ..TBBBBBBBBB
        ....AAAAAA
    """,
    "dew": """
        .....c
        ....ccb
        ....cbb
        ...cwbbb
        ..cwwbbbb
        ..cwwbbbb
        .cwwbbbbbb
        cwccbbbtbbB
        cccbbbttbbB
        cbbbbttbbBB
        .bttttbbBB
        ..bbbbBBB
        ...BBBBB
    """,
    "ice_antler": """
        ............c
        .......c...cb
        .......b..cb
        ....c..b.cb.c
        ....b..bcbbc
        ....b.cbbB
        ....bcbbB
        ....bbBbbbbb
        ...cbB...TT
        ..cbB
        .cbB
        cbB
        bB
    """,
    "bell_hammer": """
        ......y
        .....yg.ayy
        ....ygnyyggY
        ...ygyyyggYYG
        ..ygyyyggYYYG
        ...GyyggYYGG
        ....GgYYGGG
        .....GYYGGGy
        ....nNGGGGy
        ...nN..GGy
        ..nN...gy
        .nN
        gn
        Y
    """,
    "web_bow": """
        mv
        mwvvv
        m.vmvvv
        m..m.mvv
        m.m.m..vV
        mm...m..vv
        mmmmmmmmgY
        mm...m..gY
        m.m.m..vV
        m..m.mvv
        m.m.mvv
        mvmvv
        mvV
        v
    """,
    "cinder_blade": """
        ...........orR
        ........r.ogRR
        ......r.rgyOR
        ......rogyOR
        ....r.ogyORRr
        ....rogyORR
        .gg.ogyORRr
        ..gggyORR
        ...GggRRr
        ...NGgg
        ..N..Ggg
        .N
        oN
        R
    """,
    "fork": """
        .........w
        ........wm
        .......wm...w
        ......wm.v.wm
        .....wm.vVwm
        ....wm.vVwm
        ....wm.Vwm
        ....wm.wm
        ....mmms
        ...wms
        ..wms
        .wms
        wms
        ms
    """,
    "raft": """
        .......nn..nn
        .....nnanGnann
        ...nnanGnanGNN
        .nnanGnanGNNnN
        nanGnanGNNnNnn
        nGnanGNNnNnnNN
        NnGGNNnNnnNN
        ..NNgNnnNN
        ....NNNN
    """,
}

JAR = """
    ..wcccccccb
    ..msssssssB
    ...c.....b
    ..c.......b
    .c.........b
    cw..........b
    cw4444444444b
    cw3333333333b
    cb3333333332b
    cb3333333322b
    .b332222222B
    .cb2222222bB
    ..cbbbbbbbB
"""


# A brass loop distinguishes a charm from a passing boon. Shared powers
# use the same little drawing with or without the loop.
MARKS = {
    "feather": """
        .....wwww
        ...wwwwmm
        ..wwwwmm
        ..wwwmM
        .wwwmMm
        .wwmMm
        .wmM
        .m
        M
    """,
    "swift": """
        yy..yy
        ygg.ygg
        .ygg.ygg
        ..ygg.ygg
        ...gY..gY
        ..gY..gY
        .gY..gY
        gY..gY
        Y...Y
    """,
    "moss": """
        ......llL
        ....lllLL
        ...lllLL
        .ll.lL.ll
        llllLlllL
        .llLlllL
        ...LLL
        ..LL
        .L
    """,
    "magnet": """
        ww.....ww
        mm.....mm
        rr.....bb
        rR.....bB
        rR.....bB
        rrR...bBB
        .rrrRbbb
        ..RRRBB
    """,
    "moon": """
        ...yyyy
        ..yyg
        .yyg
        yyg....w
        yg....www
        ygY....w
        .ggY...y
        ..ggggyY
        ...YYY
    """,
    "ember": """
        ....o
        ....yo
        ...oyo
        .o.oygo.o
        .rogygoor
        rogyyygoR
        rogwwwgoR
        .rogygoR
        ..rroRR
    """,
    "stone": """
        ...mmm
        ..mwwms
        .mwwmsss
        mmwmssssd
        smmsssdss
        sssssdssd
        .sssdddd
        ..ddddd
    """,
    "tide": """
        ...cccc
        ..cbbbbb
        .cbb...bB
        cbb...c.B
        cb...cb
        cb..cbbbB
        .cbbbbBB
        ..BBBBB
    """,
    "thief": """
        ....gg
        ...ggY
        ..VVVVV
        .vvVVVVV
        vVwwVwwVV
        VV#wV#wVV
        .VVVVVVV
        ..V...V
    """,
    "glow": """
        ....y
        .y..g..y
        ..y.g.y
        ...ywy
        yggwwwggy
        ...ywy
        ..y.g.y
        .y..g..y
        ....y
    """,
    "strong": """
        ..aa.a.a
        .ayyayaya
        .ayngngnN
        anNNNNNNN
        ayyyyNNnN
        nyynnnnnN
        .nnnnnnN
        ..nNNNN
        ..nnnnN
    """,
}

BOONS = {"moss": "moss", "light": "feather", "quick": "swift", "strong": "strong", "warm": "ember"}


# Fit the motif to a common centre line under its hanging ring.
def charm(mark):
    rows = MARKS[mark].split()
    left = (11-max(map(len, rows)))//2
    loop = "....yyy ...yg.GG ....gYG ..YYYYYGG"
    return miniature(loop + " " + " ".join("."*left + row for row in rows))


# The broad work surfaces and the black kiln mouth stay visible even with
# a count over the lower right corner of a slot.
FIXTURES = {
    "torch": """
        .....o
        ....og
        ....yg.o
        ..o.yyggo
        ..ogywygo
        ..oywwwgo
        ...oyygO
        ...GGGGN
        ....nNN
        ....nNN
        ....nNN
        ....nNN
        ....nNN
        ....NNN
    """,
    "lamp_post": """
        ....gg
        ...ygYG
        ..yYYYYG
        .GGGGGGGG
        ..GgyygG
        ..GywwyG
        ..GywwyG
        ..GgyygG
        ..YYYYGG
        ....nN
        ....nN
        ....nN
        ...sddd
        ..ssdddd
    """,
    "bench": """
        ..ayyyyyyyyyya
        .annnnnnnnnnnG
        ayyyyyyyyyyyGG
        nnnnnnnnnnnnNN
        GGGGGGGGGGGGNN
        .nNGNNNNNGnNN
        .nN......GnNN
        .nNGGGGGGGnNN
        .nNNNNNNNNnNN
        .nN.......nN
        .NN.......NN
    """,
    "kiln": """
        ....mmmmmm
        ...mmsssssA
        ..AAssAAssAA
        .msssAAsAAAAA
        .AAAAAmmAAAAA
        msssAddddAAAsA
        ssAA######AAsA
        AAA#O#o#O##AAA
        msA#royoor#AsA
        ssA#oywygo#AsA
        AAAAAAAAAAAAAA
        sssssssssssssd
    """,
    "anvil": """
        ......mmmmmmmm
        mmmmmmsssssssd
        .ssssssssssssd
        ..ssssdddddddd
        ....ddsssssd
        ......ssssd
        ......ssssd
        .....ssssssd
        ....msssssssd
        ....ddddddddd
    """,
    "chest": """
        ..yyyyyyyyyy
        .GannnnnnnnGG
        GGGGGGGGGGGGGG
        snsnnnnnnnsnsd
        snsnnnyynnsssd
        ddNNNygggNNddd
        sNsnnY##GnsNsd
        sNsnnYggGnsNsd
        sNsnnnNNnnsNsd
        sNsNNNNNNNsNsd
        ssdNNNNNNNssdd
    """,
    "bed": """
        n...........n
        nwwwm.......n
        nwwwwrrrrrrrn
        nmmmprrrrrrrn
        nrrrprrrrrrrn
        nrrrPRRRRRRRn
        nnnnnnnnnnnnn
        NNNNNNNNNNNNN
        nN.........nN
        NN.........NN
    """,
    "door": """
        .aaaaaaaaa
        annnnnnnnnN
        nNgggNgggNN
        nNbcbNbcbNN
        nNbcbNbcbNN
        nNNNNNNNNNN
        nnNNnnnnnnN
        nNnnnnnyyNN
        nNnnnnngGNN
        nNnnnnnnnNN
        nNnnnnnnnNN
        nNNNNNNNNNN
        nnnnnnnnnnN
        NNNNNNNNNNN
    """,
    "door_open": """
        .aaaaaaaaa
        annnnnnnnnN
        nnanN....nN
        nnbcN....nN
        nnbcN....nN
        nnNNN....nN
        nnnnN....nN
        nnnyg....nN
        nnnnN....nN
        nnnnN....nN
        nnnnN....nN
        nnnnN....nN
        nnNN.....nN
        NN.......NN
    """,
    "urn": """
        ..yyyyyyy
        ..nGGGGGN
        ...nnaAN
        ..annnnNN
        .aannnnnNN
        annnnnnnnNN
        yyyyyyggggG
        tttTTttTTTB
        ygggggggGGG
        .nnnnnnnNN
        ..nnnnnNN
        ...nnaNN
        ..nnnnnNN
    """,
    "nest": """
        .....v..v
        ..v.vvv.vV.v
        .vV.VVVvVVvV
        .vVVdddddVVV
        vVVd#####ddVv
        VVd#pv##pv#dV
        .Vd#vv##vv#dV
        nVdd######dVn
        nnnnVVVVVnnNN
        .NNnnnnnnnnN
        ..nnNNNNNnn
        ...NNNNNNN
    """,
    "flowers": """
        ...ww
        ..wyyw...pp
        ...ww...pyyp
        ...L.....pp
        ...L...l.L
        ll..L.ll.L.ll
        .ll.LlL.L.ll
        ..LLL..LLL
        ....L..L
        .....LL
        .....LL
    """,
    "tuft": """
        .....l
        .l...l....l
        .ll..lL..lL
        ..lL.lL.ll
        l.llLlL.lL..l
        ll.lLlLlL.ll
        .llLLlLlLlL
        ...LLlLLL
        ....LLLL
    """,
    "reeds": """
        ....gg
        ....yY
        ....yY..gg
        yy..YG..yY
        yY..l...yY
        YG..l.l.YG
        l..lL.l.l
        l.llL.lLl..l
        l.l.L..Ll.ll
        Lll.L..Ll.l
        .lLLL..LLlL
        .LL.L..LlL
        ...LLLLLL
    """,
    "lilypad": """
        ......p.p
        ....pppyp
        ..lllpypypLL
        .lltllpppLLTL
        lllttllLLLTLLL
        lllllllL....LL
        LLLllLLL
        .LLLLLLLLL
        ...TTTTTTT
    """,
    "toadstool": """
        .....rrr
        ...rwwwrrr
        ..prwwwrrrR
        .prrrrrrwwRR
        .rrwwrrrwwRR
        rrwwwrrrrrrRR
        RRRRRRRRRRRRR
        ..AAmwwmmAA
        ....awwmm
        ....awmma
        ...awwmmma
        ....aaaaa
    """,
    "crop_young": """
        .....l
        .ll..lL..l
        ..ll.lL.ll
        ...LlLLlL
        .ll.LLlL.ll
        ..lllLLllL
        ....LLL
        ..nnnnnNN
        .nnNNNNNNN
    """,
    "crop_ripe": """
        .....yy
        yy...gy..yy
        yg..yyy..yg
        yy...yG..yy
        .Y..ly..lYG
        .Y..LY.lLY
        .Yl.LY.l.Y
        lYLl.Yl.llYl
        .lLlLYLlLYl
        ..LLlYLLLY
        ....LYLLY
        ..nnnnnNN
        .nnNNNNNNN
    """,
    "sapling_pine": """
        ......l
        .....llL
        ....tlLLL
        ...tLLLTTL
        .....lLL
        ....lLLLL
        ...tlLLLTL
        ..tLLLTTTTL
        ....lLLLL
        ...tlLLLTL
        ..tLLLTTTTL
        .tLLTTTTTTTL
        .....nN
        .....nN
    """,
    "sapling_cap": """
        .....vvv
        ...vwwvvvv
        ..vvwwvvwvV
        .wvvvvvwwwvV
        vvvvvvvvvvvVV
        .VVVwmmVVVVV
        .....wmM
        .....wmM..vv
        .vv..wmM.vwvV
        wvvV.wmM.VmVV
        .mm..wmM..m
        ..m.awmmam
    """,
    "heartstone": """
        ..wwww..wwww
        .wpwppwwppppp
        wpwppppppppppv
        wppppppppppvvV
        .pppppppppvvV
        ..ppppppvvvV
        ...ppppvvvV
        ....ppvvvV
        .....pvvV
        ......vV
        ....yyyyyy
        ...ssyyyyss
        ..ssddddddss
    """,
}

BUSH = """
    .....lllL
    ...lllprLLL
    ..llLlrRllLL
    .llLllLLLlLL
    llprLLLllprLL
    lLrRllLLLrRLL
    LLlLllprLLLTL
    .LLLTLrRLLTL
    ...LLLTTLL
    .....nN
"""

SAPLING = """
    .....444
    ....44332
    ....43321
    .44..332..44
    4433..n..4332
    43221.n.43321
    .3221.n.3221
    ...n..n..n
    ....n.n.n
    .....nnN
    ......nN
    ......nN
    ......NN
"""

CROWNS = {"broad": "132 352 574 8a4 bc6", "pale": GEM["opal"], "amber": GEM["yellow"]}


# Keep unknown names available for the catalogue's fallback painter.
def draw(name):
    kind, _, part = name.partition("_")
    if kind in ("heart", "shard") and part in GEM:
        return miniature(HEART if kind == "heart" else SHARD, GEM[part])
    if kind == "crystal" and part in ("empty", "half", "full"):
        return health(part)
    if kind == "grade" and part in ("1", "2", "3", "4", "5"):
        return grade(int(part)-1)
    if name in ("copper", "iron", "star"):
        return miniature(GEAR["bar"], MATERIAL[name])
    if kind == "coat" and part in ("hide", "copper", "iron", "star"):
        return miniature(GEAR[kind], MATERIAL[part])
    if kind in ("sword", "hammer", "spear", "bow", "tools") and part in GRADES:
        return miniature(GEAR[kind], MATERIAL[part])
    if name in ("arrow", "arrow_ember", "arrow_frost", "arrow_lumen"):
        tints = {"": MATERIAL["iron"], "ember": GEM["red"], "frost": MATERIAL["star"],
                 "lumen": GEM["yellow"]}
        return miniature(GEAR["arrow"], tints[part])
    if name in ("lantern_star", "lantern_bright"):
        return miniature(GEAR["lantern"], MATERIAL["star"] if part == "star" else GEM["yellow"])
    if name in PACK:
        return miniature(PACK[name])
    if name == "dewstone":
        return miniature(PACK["dew"])
    if name in ("jar", "jar_water", "jar_lava"):
        if name == "jar":
            return miniature(JAR.translate(str.maketrans("234", "...")))
        return miniature(JAR, "721 b32 d52 f83 fea" if part == "lava" else GEM["blue"])
    if kind == "boon" and part in BOONS:
        return miniature(MARKS[BOONS[part]])
    if kind == "charm" and part in MARKS and part != "strong":
        return charm(part)
    if name in FIXTURES:
        return miniature(FIXTURES[name])
    if name in ("bed_head", "door_top", "door_open_top"):
        return miniature(FIXTURES[name.rsplit("_", 1)[0]])
    if name in ("bush", "bush_bare"):
        return miniature(BUSH if name == "bush" else BUSH.translate(str.maketrans("prR", "llL")))
    if kind == "sapling" and part in CROWNS:
        return miniature(SAPLING, CROWNS[part])
    return None
