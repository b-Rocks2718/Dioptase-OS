/* Surface finishes in cover.h order. The map and its material physics
 * are identical across fronts. Emission raises diffuse light even on a
 * shaded facet. The last material is the untinted mirror in every zone. */
#ifndef SKY_FINISH_H
#define SKY_FINISH_H
#include "cover.h"
#include "view.h"

/* Packed RGB in white light, relief map, strength, reflection and
 * emission. The three lighting tables are rebuilt only as light changes. */
struct Finish {
  unsigned rgb;
  unsigned char grain;
  unsigned char rough;
  unsigned char reflects;
  unsigned char glow;
};

static struct Finish finishes[BIOMES][COVERS] = {
  { /* Emerald */
    {0x6eac4e, GRAIN_WEED,  62, 0, 0},       /* sand */
    {0x44964e, GRAIN_WEED,  63, 0, 0},       /* damp */
    {0x185a49, GRAIN_RIPPLES, 48, 1, 0},     /* wet */
    {0xe1e8ae, GRAIN_PEBBLES, 145, 0, 0},    /* shells */
    {0x29bd99, GRAIN_PEBBLES,  76, 0, 61},   /* pebbles */
    {0xc6d8a4, GRAIN_CRACKS, 154, 0, 0},     /* crust */
    {0xedeacb, GRAIN_ROCK, 193, 0, 0},       /* rock */
    {0x174c3b, GRAIN_WEED,  76, 0, 0},       /* weed */
    {0x246349, GRAIN_WEED,  88, 0, 0},       /* green */
    {0x875c44, GRAIN_WOOD, 190, 0, 0},       /* wood */
    {0xdb6942, GRAIN_CLOTH, 146, 0, 0},      /* cloth a */
    {0xf0eccc, GRAIN_CLOTH, 130, 0, 0},      /* cloth b */
    {0x377676, GRAIN_CLOTH, 166, 0, 0},      /* cloth c */
    {0xe9ba46, GRAIN_CLOTH, 140, 0, 0},      /* cloth d */
    {0xacebe8, GRAIN_NONE, 0, 1, 0},         /* ice */
    {0xe0f4d2, GRAIN_NONE, 0, 0, 0},         /* hard white */
    {0x239aad, GRAIN_NONE, 0, 0, 0},         /* hard blue */
    {0xd65a34, GRAIN_NONE, 0, 0, 0},         /* hard red */
    {0xf2d245, GRAIN_NONE, 0, 0, 0},         /* hard yellow */
    {0xf8efbe, GRAIN_PEBBLES, 60, 0, 0},     /* paper */
    {0x182b30, GRAIN_ROCK, 60, 0, 0},        /* ink */
    {0x68a941, GRAIN_WEED,  74, 0, 0},       /* grass */
    {0x25bb92, GRAIN_NONE, 0, 0,  70},       /* glass */
    {0xaec5bf, GRAIN_NONE, 0, 1, 0},         /* metal */
    {0xe7f9ca, GRAIN_PEBBLES, 80, 0, 0},     /* stone white */
    {0x122131, GRAIN_PEBBLES, 110, 0, 0},    /* stone black */
    {0xd0ccaa, GRAIN_NONE, 0, 0, 0},         /* built */
    {0xccb875, GRAIN_RIPPLES, 42, 0, 0},     /* road */
    {0x6b826a, GRAIN_ROCK, 170, 0, 0},       /* old */
    {0x2e583e, GRAIN_CRACKS, 125, 1, 0},     /* mud */
    {0xf3ffcf, GRAIN_PEBBLES, 74, 0, 0},     /* foam */
    {0x101019, GRAIN_NONE, 0, 1, 0},         /* mirror */
  },
  { /* Citadel */
    {0xdcc7a2, GRAIN_PEBBLES, 32, 0, 0},     /* sand */
    {0xa39482, GRAIN_PEBBLES, 40, 0, 0},     /* damp */
    {0x556473, GRAIN_RIPPLES, 32, 1, 0},     /* wet */
    {0xf2e2c2, GRAIN_PEBBLES,  56, 0, 0},    /* shells */
    {0x87979d, GRAIN_PEBBLES, 144, 0, 0},    /* pebbles */
    {0xd0c8b8, GRAIN_CRACKS,  67, 0, 0},     /* crust */
    {0x856a61, GRAIN_ROCK, 150, 0, 0},       /* rock */
    {0x353145, GRAIN_WEED, 160, 0, 0},       /* weed */
    {0x4b7871, GRAIN_WEED, 142, 0, 0},       /* green */
    {0x965e3c, GRAIN_WOOD, 165, 0, 0},       /* wood */
    {0xed6332, GRAIN_CLOTH, 138, 0, 0},      /* cloth a */
    {0xf7f3dc, GRAIN_CLOTH, 90, 0, 0},       /* cloth b */
    {0x29638b, GRAIN_CLOTH, 120, 0, 0},      /* cloth c */
    {0xf6b32c, GRAIN_CLOTH, 114, 0, 0},      /* cloth d */
    {0x87cbe9, GRAIN_NONE, 0, 1, 0},         /* ice */
    {0xf4f0d6, GRAIN_NONE, 0, 0, 0},         /* hard white */
    {0x2882b6, GRAIN_NONE, 0, 0, 0},         /* hard blue */
    {0xef4424, GRAIN_NONE, 0, 0, 0},         /* hard red */
    {0xffc633, GRAIN_NONE, 0, 0, 0},         /* hard yellow */
    {0xf4e6c5, GRAIN_PEBBLES, 43, 0, 0},     /* paper */
    {0x2a3147, GRAIN_NONE, 0, 0, 0},         /* ink */
    {0x9b9a51, GRAIN_WEED, 152, 0, 0},       /* grass */
    {0x2985b4, GRAIN_NONE, 0, 1, 32},        /* glass */
    {0x738598, GRAIN_NONE, 0, 1, 0},         /* metal */
    {0xf8edda, GRAIN_PEBBLES, 55, 0, 0},     /* stone white */
    {0x151c38, GRAIN_NONE, 0, 0, 0},         /* stone black */
    {0xe3e4e2, GRAIN_NONE, 0, 0, 0},         /* built */
    {0x41465b, GRAIN_NONE, 0, 0, 0},         /* road */
    {0xb09a80, GRAIN_ROCK,  72, 0, 0},       /* old */
    {0x5c514a, GRAIN_CRACKS, 110, 1, 0},     /* mud */
    {0xfbe6bc, GRAIN_PEBBLES, 38, 0, 0},     /* foam */
    {0x101019, GRAIN_NONE, 0, 1, 0},         /* mirror */
  },
  { /* Shallows */
    {0xeadfca, GRAIN_RIPPLES, 86, 0, 0},     /* sand */
    {0xe0d5bc, GRAIN_CRACKS, 87, 0, 0},      /* damp */
    {0x82c4b9, GRAIN_RIPPLES, 37, 1, 0},     /* wet */
    {0xff937a, GRAIN_PEBBLES, 162, 0, 0},    /* shells */
    {0xf4ab8f, GRAIN_PEBBLES, 185, 0, 0},    /* pebbles */
    {0xe4e8e6, GRAIN_CRACKS, 153, 0, 0},     /* crust */
    {0x93433d, GRAIN_ROCK, 174, 0, 0},       /* rock */
    {0x901b49, GRAIN_WEED, 225, 0, 0},       /* weed */
    {0xef433c, GRAIN_WEED, 222, 0, 0},       /* green */
    {0xd38365, GRAIN_WOOD, 165, 0, 0},       /* wood */
    {0xf45349, GRAIN_CLOTH, 108, 0, 0},      /* cloth a */
    {0xf3fbfe, GRAIN_CLOTH, 115, 0, 0},      /* cloth b */
    {0x22a1b0, GRAIN_CLOTH, 110, 0, 0},      /* cloth c */
    {0xebc448, GRAIN_CLOTH, 105, 0, 0},      /* cloth d */
    {0xd5fafa, GRAIN_NONE, 0, 1, 0},         /* ice */
    {0xfffdfe, GRAIN_NONE, 0, 0, 0},         /* hard white */
    {0x307fa8, GRAIN_NONE, 0, 0, 0},         /* hard blue */
    {0xf5524c, GRAIN_NONE, 0, 0, 0},         /* hard red */
    {0xfce347, GRAIN_NONE, 0, 0, 0},         /* hard yellow */
    {0xf6ede8, GRAIN_PEBBLES, 66, 0, 0},     /* paper */
    {0x30355a, GRAIN_ROCK, 49, 0, 0},        /* ink */
    {0xde4a53, GRAIN_WEED, 166, 0, 0},       /* grass */
    {0x4bd4ce, GRAIN_NONE, 0, 1, 85},        /* glass */
    {0x93bac4, GRAIN_NONE, 0, 1, 0},         /* metal */
    {0xfff9fe, GRAIN_PEBBLES, 83, 0, 0},     /* stone white */
    {0x212744, GRAIN_PEBBLES, 60, 0, 0},     /* stone black */
    {0xf0d1ac, GRAIN_NONE, 0, 0, 0},         /* built */
    {0xe5b39d, GRAIN_CRACKS, 80, 0, 0},      /* road */
    {0xbd6459, GRAIN_ROCK, 151, 0, 0},       /* old */
    {0xe65653, GRAIN_CRACKS, 150, 0, 0},     /* mud */
    {0xfffff5, GRAIN_PEBBLES, 165, 0, 0},    /* foam */
    {0x101019, GRAIN_NONE, 0, 1, 0},         /* mirror */
  },
  { /* Caldera */
    {0x564449, GRAIN_CRACKS, 210, 0, 0},     /* sand */
    {0x63322e, GRAIN_CRACKS, 180, 0, 0},     /* damp */
    {0x822415, GRAIN_ROCK, 217, 0, 0},       /* wet */
    {0xa86a4a, GRAIN_PEBBLES, 221, 0, 0},    /* shells */
    {0x6a5254, GRAIN_PEBBLES, 231, 0, 0},    /* pebbles */
    {0x311f28, GRAIN_CRACKS, 252, 0, 0},     /* crust */
    {0x393341, GRAIN_CRACKS, 232, 0, 0},       /* rock */
    {0x251b28, GRAIN_CRACKS, 255, 0, 0},     /* weed */
    {0x86301c, GRAIN_CRACKS, 241, 0, 0},     /* green */
    {0x49303b, GRAIN_WOOD, 180, 0, 0},       /* wood */
    {0xa7281e, GRAIN_CRACKS, 190, 0, 0},     /* cloth a */
    {0x836869, GRAIN_CRACKS, 160, 0, 0},     /* cloth b */
    {0x36283e, GRAIN_CRACKS, 206, 0, 0},     /* cloth c */
    {0xe76523, GRAIN_CRACKS, 178, 0, 0},     /* cloth d */
    {0x905951, GRAIN_CRACKS, 158, 0, 0},     /* ice */
    {0xc3ae92, GRAIN_NONE, 0, 0, 0},         /* hard white */
    {0x0f9a68, GRAIN_ROCK, 120, 0, 74},      /* hard blue: here the crystal of the cavern */
    {0xc5371f, GRAIN_NONE, 0, 0, 0},         /* hard red */
    {0x59f5b8, GRAIN_NONE, 0, 0, 170},       /* hard yellow: its seams */
    {0x998488, GRAIN_PEBBLES, 100, 0, 0},    /* paper */
    {0x261d26, GRAIN_ROCK, 100, 0, 0},       /* ink */
    {0x63312b, GRAIN_CRACKS, 215, 0, 0},     /* grass */
    {0xff490a, GRAIN_CRACKS, 181, 0, 125},   /* glass */
    {0x705361, GRAIN_NONE, 0, 0, 0},         /* metal */
    {0x9c8376, GRAIN_PEBBLES, 140, 0, 0},    /* stone white */
    {0x291c2a, GRAIN_ROCK, 146, 0, 0},       /* stone black */
    {0x675155, GRAIN_NONE, 0, 0, 0},         /* built */
    {0x473745, GRAIN_CRACKS, 104, 0, 0},     /* road */
    {0x3c3241, GRAIN_ROCK, 206, 0, 0},       /* old */
    {0x6e271d, GRAIN_CRACKS, 212, 0, 0},     /* mud */
    {0xdf6a1e, GRAIN_CRACKS, 124, 0, 42},    /* foam */
    {0x101019, GRAIN_NONE, 0, 1, 0},         /* mirror */
  },
  { /* Cryo */
    {0xe7f4ff, GRAIN_RIPPLES, 78, 0, 0},     /* sand */
    {0xb0d8ff, GRAIN_RIPPLES, 61, 0, 0},     /* damp */
    {0x6ec4ec, GRAIN_NONE, 0, 1, 0},         /* wet */
    {0xe4ffff, GRAIN_PEBBLES, 79, 0, 0},     /* shells */
    {0x77ccea, GRAIN_PEBBLES, 132, 0, 0},    /* pebbles */
    {0xdbe9ff, GRAIN_CRACKS, 115, 0, 0},     /* crust */
    {0x554c8c, GRAIN_ROCK, 170, 0, 0},       /* rock */
    {0x382e68, GRAIN_WEED, 163, 0, 0},       /* weed */
    {0x6971be, GRAIN_WEED, 210, 0, 0},       /* green */
    {0x585797, GRAIN_WOOD, 154, 0, 0},       /* wood */
    {0x99c9ff, GRAIN_CRACKS, 74, 0, 0},      /* cloth a */
    {0xf6faff, GRAIN_RIPPLES, 54, 0, 0},     /* cloth b */
    {0x5c8cd6, GRAIN_ROCK, 89, 0, 0},        /* cloth c */
    {0x9ddde5, GRAIN_RIPPLES, 77, 0, 0},     /* cloth d */
    {0x67c9fb, GRAIN_NONE, 0, 1, 0},         /* ice */
    {0xfcfcff, GRAIN_RIPPLES, 43, 0, 0},     /* hard white */
    {0x3175d2, GRAIN_NONE, 0, 0, 0},         /* hard blue */
    {0xb77edf, GRAIN_NONE, 0, 0, 0},         /* hard red */
    {0xf8d7ef, GRAIN_NONE, 0, 0, 0},         /* hard yellow */
    {0xefe7ff, GRAIN_RIPPLES, 67, 0, 0},     /* paper */
    {0x2e2960, GRAIN_ROCK, 75, 0, 0},        /* ink */
    {0xacbef9, GRAIN_WEED, 138, 0, 0},       /* grass */
    {0x63e5fd, GRAIN_NONE, 0, 1, 86},        /* glass */
    {0x93a5dd, GRAIN_NONE, 0, 1, 0},         /* metal */
    {0xeffaff, GRAIN_PEBBLES, 48, 0, 0},     /* stone white */
    {0x241b49, GRAIN_PEBBLES, 80, 0, 0},     /* stone black */
    {0xc7d3ef, GRAIN_NONE, 0, 0, 0},         /* built */
    {0xa996dd, GRAIN_RIPPLES, 63, 0, 0},     /* road */
    {0x6c74b5, GRAIN_ROCK, 165, 0, 0},       /* old */
    {0x615aa8, GRAIN_CRACKS, 118, 1, 0},     /* mud */
    {0xf6fbff, GRAIN_PEBBLES, 100, 0, 0},    /* foam */
    {0x101019, GRAIN_NONE, 0, 1, 0},         /* mirror */
  },
  { /* Taken */
    {0x3f214c, GRAIN_CRACKS, 171, 0, 0},     /* sand */
    {0x481854, GRAIN_WEED, 176, 0, 0},       /* damp */
    {0x211131, GRAIN_CRACKS, 41, 1, 0},      /* wet */
    {0xaa347a, GRAIN_PEBBLES, 180, 0, 0},    /* shells */
    {0x863ea6, GRAIN_PEBBLES, 221, 0, 0},    /* pebbles */
    {0x220e32, GRAIN_CRACKS, 213, 0, 0},     /* crust */
    {0x21142f, GRAIN_ROCK, 200, 0, 0},       /* rock */
    {0x180c26, GRAIN_WEED, 224, 0, 0},       /* weed */
    {0x712892, GRAIN_WEED, 234, 0, 0},       /* green */
    {0x45214b, GRAIN_WOOD, 143, 0, 0},       /* wood */
    {0xe03cc1, GRAIN_CLOTH, 120, 0, 0},      /* cloth a */
    {0x9857cf, GRAIN_CLOTH, 96, 0, 0},       /* cloth b */
    {0x5035ae, GRAIN_CLOTH, 142, 0, 0},      /* cloth c */
    {0xb823ac, GRAIN_CLOTH, 155, 0, 0},      /* cloth d */
    {0x6a3cc4, GRAIN_NONE, 0, 1, 0},         /* ice */
    {0xac7dd3, GRAIN_NONE, 0, 0, 0},         /* hard white */
    {0x5021b1, GRAIN_NONE, 0, 0, 0},         /* hard blue */
    {0xf03596, GRAIN_NONE, 0, 0, 0},         /* hard red */
    {0xf353d9, GRAIN_NONE, 0, 0, 0},         /* hard yellow */
    {0xa973ce, GRAIN_PEBBLES, 71, 0, 0},     /* paper */
    {0x150825, GRAIN_ROCK, 79, 0, 0},        /* ink */
    {0x731650, GRAIN_WEED, 173, 0, 0},       /* grass */
    {0xf635cd, GRAIN_NONE, 0, 1, 146},       /* glass */
    {0x564373, GRAIN_NONE, 0, 1, 0},         /* metal */
    {0xa584ec, GRAIN_PEBBLES, 98, 0, 0},     /* stone white */
    {0x1b092d, GRAIN_ROCK, 128, 0, 0},       /* stone black */
    {0x472c64, GRAIN_NONE, 0, 0, 0},         /* built */
    {0x382947, GRAIN_CRACKS,  92, 0, 0},     /* road */
    {0x593968, GRAIN_CRACKS, 115, 0, 0},     /* old */
    {0x5d1b4e, GRAIN_CRACKS, 141, 1, 0},     /* mud */
    {0xf04bae, GRAIN_PEBBLES, 109, 0, 74},   /* foam */
    {0x101019, GRAIN_NONE, 0, 1, 0},         /* mirror */
  },
};
#endif
