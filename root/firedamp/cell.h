#ifndef FIREDAMP_CELL_H
#define FIREDAMP_CELL_H

/* The world is a grid of cells, one per pixel. A cell is a halfword: the
 * material in the low 6 bits, the colour in the upper 10. The colour is an index
 * into the stratum's palette (look.h) and, for materials that change, also holds
 * their state: how much longer a flame lives, which way water is flowing.
 * AIR is the all-zero cell, so empty space can be skipped quickly.
 *
 * The material numbers are grouped, because the simulation asks "which kind is
 * this" far more often than "which one". */

#define COL_SHIFT 6
#define CELL_MAT(c) ((c) & 63)
#define CELL_COL(c) ((c) >> COL_SHIFT)
#define CELL(mat, col) ((mat) | (col) << COL_SHIFT)

#define AIR 0

/* Light gases rise and gather under ceilings, heavy ones fall and spread. */
#define SMOKE 1
#define STEAM 2
#define FIREDAMP 3                   /* light, invisible but for a shimmer, burns in one go */
#define BLACKDAMP 4                  /* heavy, smothers flames */
#define MIASMA 5                     /* heavy, poisonous, burns slowly */
#define FLAME 6                      /* free fire; its colour is hue and remaining life */
#define GAS_END 8

#define WATER 8
#define OIL 9
#define TAR 10
#define ACID 11
#define LAVA 12
#define GLOW 13                      /* water that shines by itself */
#define WAX 14                       /* molten */
#define GLOOM 15                     /* the Damp itself: liquid darkness */
#define LIQUID_END 16

#define SAND 16
#define RUBBLE 17
#define ASH 18
#define COALDUST 19
#define SNOW 20
#define POWDER 21                    /* black powder */
#define SALT 22
#define SODIUM 23                    /* explodes in water */
#define SPORE 24
#define CINDER 25                    /* a glowing grain that dies to ash */
#define LOOSE_END 28

/* Everything from here on stays where it is. */
#define ROCK 28
#define HARDROCK 29
#define DIRT 30
#define BRICK 31
#define WOOD 32
#define COAL 33
#define ICE 34
#define METAL 35
#define CRYSTAL 36
#define GLASS 37
#define MOSS 38
#define VINE 39
#define FUNGUS 40
#define WEB 41
#define TALLOW 42                    /* solid wax */
#define OBSIDIAN 43
#define BURNING 44                   /* a solid on fire; colour as for FLAME */
#define COKE 45                      /* coal on fire: glows rather than flames, and for long */
#define HOTMETAL 46                  /* glowing and soft; cools back to METAL */
#define BEDROCK 47                   /* the edge of the world; nothing harms it */
#define FUSE 48
#define ROPE 49
#define BONE 50
#define SPIKE 51                     /* hurts to touch */
#define WARD 52                      /* the Damp's crust: only fire of its own hue burns it, see WARD_HUE */
#define MATS 64

#define IS_SOLID(mat) ((mat) >= LOOSE_END)
/* What stops a body that walks: solids and heaps of loose matter. */
#define IS_FIRM(mat) ((mat) >= LIQUID_END)
#define IS_LIQUID(mat) ((mat) >= GAS_END && (mat) < LIQUID_END)

/* Rows of cells are 4096 bytes, one page of memory each. */
#define WORLD_W 2048
#define WORLD_SHIFT 11
#define WORLD_H_MAX 1536             /* rows that there is room for, */
#define WORLD_CELLS 3145728          /* and cells: WORLD_W * WORLD_H_MAX, as one number for bcc */

/* A border this wide around every world is BEDROCK, so that nothing that looks
 * at its neighbours has to check for the end of the world. */
#define WORLD_RIM 16

/* Colours. Those below COL_OWN mean the same in every stratum; the rest belong
 * to its painted textures. Whatever flows has 16 colours at a multiple of 16:
 * bit 3 says that it is on its way to the left, bits 0-2 are its shade. */
#define COLOURS 1024
#define COL_CLEAR 0
#define COL_FIREDAMP 2               /* 2 */
#define COL_SPORE 4                  /* 4 */
#define COL_SMOKE 8                  /* 8, thinner and thinner */
#define COL_STEAM 16                 /* 8 */
#define COL_CHAR 24                  /* 8: what fire leaves of a solid */
#define COL_BLACKDAMP 32             /* 16 */
#define COL_MIASMA 48                /* 16 */
#define COL_LIQUID 64                /* 16 for each of the 8 liquids */
#define COL_LAVA 128                 /* of those */
#define COL_SAND 192                 /* 8 */
#define COL_RUBBLE 200               /* 8 */
#define COL_ASH 208                  /* 4 */
#define COL_COALDUST 212             /* 4 */
#define COL_SNOW 216                 /* 4 */
#define COL_POWDER 220               /* 4 */
#define COL_SALT 224                 /* 4 */
#define COL_SODIUM 228               /* 4 */
#define COL_OBSIDIAN 232             /* 8 */
#define COL_WARD 240                 /* 8, by the hue that it yields to; its cracks have colours of a dim flame */
#define COL_EDGE 248                 /* the rim of the world */
#define COL_RIM 249                  /* 5: natural wall beside a hole, see look_rims */
#define COL_FLAME 256                /* 64: hue << 3 | remaining life */
#define COL_OWN 320

#define FLAME_COL(hue, life) (COL_FLAME + ((hue) << 3) + (life))
#define COL_HUE(col) ((col) >> 3 & 7)
/* The hue of what burns or glows in a cell. Metal that green fire has just run through
 * is dark as char for a moment (sim.c), and still full of it. */
#define FIRE_HUE(col) ((col) < COL_FLAME ? HUE_COPPER : COL_HUE(col))
/* The hue that crust of either kind of colour yields to. */
#define WARD_HUE(col) ((col) < COL_FLAME ? (col) - COL_WARD & 7 : COL_HUE(col))

/* Hues of flame. Which mineral burns decides the colour. */
#define HUE_CARBON 0                 /* orange */
#define HUE_COPPER 1                 /* green */
#define HUE_STRONTIUM 2              /* crimson */
#define HUE_SODIUM 3                 /* yellow */
#define HUE_POTASSIUM 4              /* violet */
#define HUE_MAGNESIUM 5              /* white */
#define HUE_CRYOLITE 6               /* pale blue, cold */
#define HUE_SULPHUR 7                /* deep blue */
#define HUES 8

#endif
