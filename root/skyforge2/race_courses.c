/* Course tables and named rival roster for SKYFORGE 2 Races Mode (race.h).
 *
 * Four cups of four closed-loop courses across the entire 8 x 8 km world, each
 * hand-built around real region landmarks (~5.5 to 6.2 km per lap, 40 to 55 s/lap
 * in Open class; Grand Landfall is a single ~18.5 km tour across all eight regions).
 * Every gate stores whole-metre (x, y), height offset or absolute altitude, half-width,
 * and feature flags (start gantry, boost ring, pickup orb row, bend chevrons, sky/submerged). */
#include "race.h"

struct CourseInfo g_courses[RACE_COURSES] = {
  /* Cup 1: Colony Cup (easy, wide sightlines across Emerald Basin, Citadel, and Shallows) */
  {"EMERALD CIRCUIT", "COLONY CUP",    0, 0, 0, 3, 0,                 BIOME_EMERALD},
  {"CITADEL TOWERS",  "COLONY CUP",    0, 1, 1, 3, 0,                 BIOME_CITADEL},
  {"SALT MIRROR",     "COLONY CUP",    0, 2, 6, 3, 0,                 BIOME_SHALLOWS},
  {"CORAL BREAK",     "COLONY CUP",    0, 3, 3, 3, 0,                 BIOME_SHALLOWS},
  /* Cup 2: Caldera Cup (black basalt, ash, crystal cavern, magma funnels — lava burns!) */
  {"BASALT SHELVES",  "CALDERA CUP",   1, 0, 2, 3, 0,                 BIOME_CALDERA},
  {"ASH STRAIT",      "CALDERA CUP",   1, 1, 5, 3, 0,                 BIOME_CALDERA},
  {"CRYSTAL CAVERN",  "CALDERA CUP",   1, 2, 3, 3, 0,                 BIOME_CALDERA},
  {"MAGMA FUNNELS",   "CALDERA CUP",   1, 3, 7, 3, COURSE_NIGHT,      BIOME_CALDERA},
  /* Cup 3: Frontier Cup (cryo ridges, ice fortress, taken land, neon midnight citadel) */
  {"CRYO RIDGES",     "FRONTIER CUP",  2, 0, 2, 3, 0,                 BIOME_CRYO},
  {"GLACIER VAULT",   "FRONTIER CUP",  2, 1, 7, 3, COURSE_NIGHT,      BIOME_CRYO},
  {"TAKEN REACH",     "FRONTIER CUP",  2, 2, 6, 3, 0,                 BIOME_TAKEN},
  {"CITADEL NIGHT",   "FRONTIER CUP",  2, 3, 7, 3, COURSE_NIGHT,      BIOME_CITADEL},
  /* Cup 4: Dioptase Cup (hardest: spire spiral, seven swells, abyssal trench, grand tour) */
  {"SPIRE SPIRAL",    "DIOPTASE CUP",  3, 0, 6, 2, 0,                 BIOME_CRYO},
  {"SEVEN SWELLS",    "DIOPTASE CUP",  3, 1, 5, 3, COURSE_WAVES,      BIOME_SHALLOWS},
  {"ABYSSAL TRENCH",  "DIOPTASE CUP",  3, 2, 2, 3, COURSE_WATER,      BIOME_SHALLOWS},
  {"GRAND DIOPTASE",  "DIOPTASE CUP",  3, 3, 5, 1, COURSE_SINGLE_LAP, BIOME_EMERALD},
};

/* Seven named Sky League rivals in loud neon liveries, lane preferences, and driving styles. */
struct RivalInfo g_rivals[RACE_RIVALS] = {
  {"SWALLOW", 0xFE2, 266,  -8, 236, 26, 0},  /* electric cyan front-runner, razor apexes */
  {"KESTREL", 0x32F, 264,  +8, 224, 14, 1},  /* hot crimson diver, chases every boost ring */
  {"SPARROW", 0x1DF, 256, -16, 198, 12, 2},  /* neon gold skimmer, lays defensive walls */
  {"PIPIT",   0x4F2, 252, +16, 186, 11, 2},  /* acid emerald drifter, rockets out of bends */
  {"TERN",    0xFFF, 246,   0, 174, 18, 0},  /* frost-white steady line */
  {"ROOK",    0xE3F, 240, +22, 152,  9, 3},  /* laser magenta brawler, wide lines and slings */
  {"FINCH",   0x28F, 234, -22, 134,  7, 1},  /* solar orange rookie, wobbles early, pushes late */
};

static char* pick_names[PICK_COUNT] = {
  "", "AFTERBURNER", "PLASMA MINE", "SEEKER PULSE", "ENERGY SHIELD", "ROCKET POD", "SLIPDRIVE"
};

/* "" for none. */
char* race_pickup_name(int pick){
  return (unsigned)pick < PICK_COUNT ? pick_names[pick] : "";
}

/* ---- Cup 1: MORNING CUP ---- */

/* Course 0: MORNING CIRCUIT — 5.8 km clockwise loop over Morning Downs.
 * First Light valley -> Lake W1 water skim -> The Whorls drift -> North Downs ->
 * Harbour overlook -> smooth south-east valley sprint back into First Light. */
static struct CourseGate course_0[12] = {
  {2480, 3920, 16, 44, GATE_START},
  {2040, 3990, 14, 42, GATE_PICKUP},
  {1660, 4060,  8, 42, GATE_BOOST},
  {1180, 4220, 18, 44, GATE_CHEVRON_R},
  { 960, 4640, 22, 42, GATE_CHEVRON_R},
  {1360, 4940, 20, 42, GATE_PICKUP},
  {1940, 4940, 18, 44, 0},
  {2540, 4800, 18, 42, GATE_BOOST},
  {3080, 4480, 18, 44, GATE_CHEVRON_R},
  {3240, 4040, 16, 42, GATE_PICKUP | GATE_CHEVRON_R},
  {3060, 3760, 24, 44, GATE_BOOST | GATE_CHEVRON_R},
  {2760, 3880, 22, 42, 0},
};

/* Course 1: CITADEL TOWERS — 5.2 km loop threading South Gate canyon and BETWEEN THE FIVE TOWERS!
 * Blast straight north through the South Gate slot (4300, 3400), weave cleanly through the 268 m
 * flat floor between Central Tower (4300, 4000) and the SE/NE towers (4500, 3800/4200), sweep past
 * Tower of Drips, rail wide around the West Moat canyon, and whip back into the South Gate! */
static struct CourseGate course_1[12] = {
  {4300, 3260, 14, 42, GATE_START},
  {4300, 3440, 24, 32, GATE_PICKUP},                  /* between the open leaves, and up over the quay */
  {4340, 3760, 16, 36, GATE_BOOST},                   /* flat floor between Central & SE towers! */
  {4460, 4000, 16, 36, 0},                            /* flat avenue beside Central Tower! */
  {4340, 4240, 16, 36, GATE_CHEVRON_L},               /* flat floor between Central & NE towers! */
  {4240, 4640, 18, 40, GATE_PICKUP | GATE_CHEVRON_L},
  {3720, 4820, 20, 42, GATE_CHEVRON_L},               /* clear of Tower of Drips */
  {3400, 4440, 16, 42, GATE_BOOST | GATE_CHEVRON_L},
  {3320, 3920, 14, 42, 0},
  {3460, 3420, 14, 42, GATE_PICKUP | GATE_CHEVRON_L},
  {3820, 3040, 14, 42, GATE_BOOST | GATE_CHEVRON_L},
  {4240, 3080, 14, 42, 0},
};

/* Course 2: MIRROR FLATS — 6.1 km ultra-fast low skim across the reflective Flats & Mirror Pools. */
static struct CourseGate course_2[12] = {
  {2540, 1820, 12, 44, GATE_START},
  {3120, 1860, 10, 42, GATE_PICKUP},
  {3720, 2040,  9, 42, GATE_BOOST},
  {4360, 2020, 10, 44, 0},
  {4920, 2240, 12, 42, GATE_CHEVRON_L},
  {4760, 2660, 14, 42, GATE_PICKUP | GATE_CHEVRON_L},
  {4160, 2760, 12, 44, GATE_BOOST},
  {3480, 2760, 12, 42, 0},
  {2800, 2700, 12, 44, GATE_PICKUP},
  {2180, 2560, 14, 42, GATE_CHEVRON_L},
  {2060, 2140, 12, 44, GATE_BOOST | GATE_CHEVRON_L},
  {2240, 1860, 12, 42, GATE_CHEVRON_L},
};

/* Course 3: CORAL BREAK — 5.8 km coastal sprint along the turquoise surf line & Runners' Wash. */
static struct CourseGate course_3[12] = {
  {2340, 1280, 12, 44, GATE_START},
  {2860, 1240, 10, 42, GATE_PICKUP},
  {3460, 1260, 10, 42, GATE_BOOST},
  {4080, 1240, 10, 44, 0},
  {4660, 1300, 12, 42, GATE_CHEVRON_L},
  {4980, 1560, 12, 42, GATE_PICKUP | GATE_CHEVRON_L},
  {4720, 1880, 12, 44, GATE_BOOST | GATE_CHEVRON_L},
  {4120, 1900, 12, 42, 0},
  {3500, 1860, 12, 44, GATE_PICKUP},
  {2880, 1800, 12, 42, 0},
  {2320, 1680, 12, 44, GATE_BOOST | GATE_CHEVRON_L},
  {2100, 1440, 12, 42, GATE_CHEVRON_L},
};

/* ---- Cup 2: CANYON CUP ---- */

/* Course 4: BASALT SHELVES — 5.8 km Caldera run diving straight DOWN THE TERRACED LAVA FALLS!
 * Climb onto the Crown Lava Pool (7080, 3680), plunge low over the glowing eastern lava falls
 * (7480, 2960 -> 7240, 2160), skim Twin Deeps & Lower Lava Basin (6760, 2480), and climb Chalk Steps. */
static struct CourseGate course_4[12] = {
  {6480, 3260, 16, 40, GATE_START},
  {6780, 3560, 18, 38, GATE_PICKUP},
  {7080, 3680, 14, 38, GATE_BOOST | GATE_CHEVRON_R},  /* Crown glowing lava caldera! */
  {7460, 3480, 16, 38, GATE_CHEVRON_R},
  {7480, 2960, 14, 38, GATE_PICKUP},                  /* plunge over glowing Lava Falls! */
  {7440, 2500, 14, 38, GATE_CHEVRON_R},
  {7240, 2160, 12, 38, GATE_BOOST | GATE_CHEVRON_R},  /* Twin Deeps glowing lava skim! */
  {6760, 2480, 14, 38, GATE_CHEVRON_R},               /* Lower Lava Basin! */
  {6420, 2720, 16, 38, GATE_PICKUP},
  {6300, 3000, 16, 40, GATE_BOOST | GATE_CHEVRON_R},
  {6360, 3140, 16, 40, 0},
  {6420, 3200, 16, 40, 0},
};

/* Course 5: ASH STRAIT — 5.9 km Caldera canyon run threading BOTH narrow river passes (W5 & W2)!
 * Launches on the clean southern volcanic strait, blasts NORTH through the tight W5 river canyon
 * (x=4600, zero trunk walls!), races east along the rim, and plunges SOUTH through the W2 canyon
 * (x=5600) past the towering leaning White Plume back onto the southern flats! */
static struct CourseGate course_5[12] = {
  {4120, 5200, 14, 40, GATE_START},
  {4560, 5200, 14, 36, GATE_PICKUP | GATE_CHEVRON_L},
  {4600, 5540, 14, 34, GATE_BOOST},                   /* tight W5 canyon pass, walls left & right! */
  {4640, 5920, 16, 38, GATE_CHEVRON_R},
  {5180, 6020, 16, 40, GATE_PICKUP},
  {5620, 5940, 16, 38, GATE_CHEVRON_R},
  {5600, 5540, 14, 34, GATE_BOOST},                   /* tight W2 canyon plunge past White Plume! */
  {5600, 5180, 14, 38, GATE_CHEVRON_R},
  {5180, 5060, 14, 40, GATE_PICKUP},
  {4620, 4960, 14, 40, 0},
  {4020, 4940, 14, 40, GATE_BOOST | GATE_CHEVRON_R},
  {3840, 5140, 14, 40, GATE_CHEVRON_R},
};

/* Course 6: CRYSTAL CAVERN — 5.8 km signature set piece flying STRAIGHT THROUGH THE GREEN HALL VAULT!
 * Launch on the clean open approach (6460, 5520), fly straight into the emerald west mouth (6920, 5520),
 * blast 280 m INSIDE the glowing crystal vault (z=14 m), burst out the east portal into a giant Boost Ring,
 * then dive south over BOTH High Caldera Lava Lakes (7400, 4240 & 6600, 4400)! */
static struct CourseGate course_6[12] = {
  {6480, 5520, 16, 40, GATE_START},
  {6840, 5520, 14, 34, GATE_PICKUP},                  /* emerald crystal cavern west mouth */
  {7060, 5520, 14, 32, 0},                            /* INSIDE the 280 m emerald crystal vault! */
  {7320, 5520, 16, 38, GATE_BOOST | GATE_CHEVRON_R},  /* burst out east portal into Boost Ring! */
  {7560, 5140, 18, 40, GATE_CHEVRON_R},
  {7400, 4640, 16, 40, GATE_PICKUP},
  {7400, 4240, 14, 38, GATE_BOOST | GATE_CHEVRON_R},  /* skim High Caldera Lava Reservoir! */
  {6960, 4220, 16, 40, GATE_CHEVRON_R},
  {6600, 4440, 14, 38, GATE_PICKUP | GATE_CHEVRON_R}, /* skim West Caldera Lava Basin! */
  {6440, 4880, 16, 40, 0},
  {6340, 5260, 16, 40, GATE_BOOST | GATE_CHEVRON_R},
  {6360, 5460, 16, 40, GATE_CHEVRON_R},
};

/* Course 7: MAGMA FUNNELS — 5.9 km Caldera canyon drift weaving low across the giant dry magma pits. */
static struct CourseGate course_7[10] = {
  {4860, 6220, 16, 40, GATE_START},
  {5460, 6160, 16, 38, GATE_PICKUP},
  {6060, 6320, 18, 38, GATE_BOOST | GATE_CHEVRON_L},
  {6460, 6780, 20, 40, GATE_CHEVRON_L},
  {6140, 7280, 18, 38, GATE_PICKUP | GATE_CHEVRON_L},
  {5480, 7420, 16, 40, 0},
  {4820, 7300, 16, 38, GATE_BOOST | GATE_CHEVRON_L},
  {4380, 6920, 16, 40, GATE_CHEVRON_L},
  {4340, 6460, 16, 38, GATE_PICKUP | GATE_CHEVRON_L},
  {4560, 6240, 16, 40, 0},
};

/* ---- Cup 3: FRONTIER CUP ---- */

/* Course 8: CRYO RIDGES — 5.9 km low-altitude slalom across frozen woven dunes & Golden Coolant Lake.
 * Cleanly skirts south and east of the 260 m White Block fortress cliffs with zero wall snags! */
static struct CourseGate course_8[10] = {
  {1040, 6540, 16, 38, GATE_START},
  {1320, 6940, 16, 36, GATE_PICKUP},
  {1680, 7240, 16, 36, GATE_BOOST},
  {1820, 7640, 12, 38, GATE_CHEVRON_R},               /* skim Golden Coolant Lake! */
  {2340, 7620, 16, 36, GATE_PICKUP | GATE_CHEVRON_R},
  {2640, 7140, 16, 38, GATE_CHEVRON_R},
  {2500, 6560, 16, 36, GATE_BOOST | GATE_CHEVRON_R},
  {1980, 6220, 16, 38, GATE_CHEVRON_R},
  {1420, 6200, 16, 36, GATE_PICKUP},
  {1060, 6340, 16, 38, GATE_CHEVRON_R},
};

/* Course 9: GLACIER VAULT — 5.7 km signature Cryo set piece blasting THROUGH THE 300 m DEEP ICE CANYON!
 * Launch north straight down the narrow x=900 chute (Steaming Tower 320 m tall on LEFT, White Block
 * 260 m tall on RIGHT!), sweep past Golden Coolant Lake, and dive across the frozen W4 Ice Dam! */
static struct CourseGate course_9[10] = {
  { 900, 6800, 16, 38, GATE_START},
  { 900, 7280, 16, 34, GATE_PICKUP},                  /* 300 m sheer ice spires on BOTH sides! */
  { 940, 7660, 16, 36, GATE_BOOST | GATE_CHEVRON_R},  /* burst out north ice canyon mouth! */
  {1480, 7700, 16, 38, 0},
  {1960, 7560, 14, 36, GATE_PICKUP | GATE_CHEVRON_R}, /* skim Golden Coolant Lake! */
  {2180, 7040, 16, 38, GATE_BOOST | GATE_CHEVRON_R},  /* jump over frozen W4 Ice Dam! */
  {1840, 6540, 16, 36, GATE_CHEVRON_R},
  {1360, 6460, 16, 38, GATE_PICKUP},
  { 960, 6540, 16, 36, GATE_CHEVRON_R},
  { 900, 6660, 16, 38, 0},
};

/* Course 10: TAKEN REACH — 5.9 km violet-veined alien terrain swooping cleanly across the Taken basin. */
static struct CourseGate course_10[10] = {
  {3560, 7180, 18, 38, GATE_START},
  {4120, 7200, 18, 36, GATE_PICKUP},
  {4760, 7260, 18, 36, GATE_BOOST},
  {5360, 7240, 18, 38, GATE_CHEVRON_R},
  {5620, 6880, 18, 36, GATE_PICKUP | GATE_CHEVRON_R},
  {5220, 6640, 18, 38, GATE_BOOST | GATE_CHEVRON_R},
  {4560, 6660, 18, 36, 0},
  {3940, 6720, 18, 38, GATE_PICKUP},
  {3460, 6860, 18, 36, GATE_CHEVRON_R},
  {3360, 7060, 18, 38, GATE_BOOST | GATE_CHEVRON_R},
};

/* Course 11: CITADEL NIGHT — 5.6 km neon midnight weave BETWEEN THE FIVE TOWERS (West Avenue)!
 * Plunge south down the flat 268 m West Tower corridor (NW/SW towers right, Central Tower left),
 * rocket straight out the South Gate canyon slot, and sweep wide around the starry East Moat! */
static struct CourseGate course_11[10] = {
  {4300, 4560, 18, 38, GATE_START},
  {4260, 4240, 16, 36, GATE_PICKUP},                  /* between NW & Central towers by night! */
  {4140, 4000, 16, 36, GATE_BOOST},                   /* flat West Avenue beside Central Tower! */
  {4260, 3740, 16, 36, 0},                            /* between SW & Central towers by night! */
  {4300, 3380, 14, 36, GATE_CHEVRON_L},               /* shoot straight out South Gate slot! */
  {4780, 3260, 16, 38, GATE_PICKUP | GATE_CHEVRON_L},
  {5180, 3840, 18, 38, 0},
  {5100, 4520, 18, 36, GATE_BOOST | GATE_CHEVRON_L},
  {4760, 4920, 18, 38, GATE_CHEVRON_L},
  {4360, 4880, 18, 36, GATE_PICKUP | GATE_CHEVRON_L},
};

/* ---- Cup 4: SKYFORGE CUP (Hardest) ---- */

/* Course 12: THREAD SPIRAL — 2-lap vertical 3D corkscrew ascending & diving around The Thread!
 * All 12 gates are absolute-altitude glowing sky rings (GATE_ABS) climbing from 480 m to 960 m
 * and plunging straight back down into the canyon base. */
static struct CourseGate course_12[12] = {
  {6860, 6500, 480, 38, GATE_START | GATE_ABS},
  {7040, 7020, 570, 36, GATE_PICKUP | GATE_ABS | GATE_CHEVRON_R},
  {7540, 7120, 670, 36, GATE_BOOST | GATE_ABS | GATE_CHEVRON_R},
  {7840, 6660, 770, 36, GATE_ABS | GATE_CHEVRON_R},
  {7700, 6100, 870, 36, GATE_PICKUP | GATE_ABS | GATE_CHEVRON_R},
  {7180, 6000, 950, 36, GATE_BOOST | GATE_ABS | GATE_CHEVRON_R},
  {6820, 6460, 980, 38, GATE_ABS | GATE_CHEVRON_R},
  {7040, 6980, 880, 36, GATE_PICKUP | GATE_ABS | GATE_CHEVRON_R},
  {7560, 7060, 760, 36, GATE_ABS | GATE_CHEVRON_R},
  {7800, 6580, 640, 36, GATE_BOOST | GATE_ABS | GATE_CHEVRON_R},
  {7600, 6080, 540, 36, GATE_ABS | GATE_CHEVRON_R},
  {7100, 6140, 490, 38, GATE_ABS | GATE_CHEVRON_R},
};

/* Course 13: SEVEN WAVES — 6.0 km high-speed ocean circuit crossing the seven rolling giant waves. */
static struct CourseGate course_13[12] = {
  {3120,  960, 22, 40, GATE_START},
  {3680,  920, 24, 38, GATE_PICKUP},
  {4300,  940, 28, 38, GATE_BOOST},
  {4920,  960, 24, 40, 0},
  {5420, 1180, 22, 38, GATE_CHEVRON_L},
  {5320, 1580, 24, 38, GATE_PICKUP | GATE_CHEVRON_L},
  {4780, 1740, 26, 40, GATE_BOOST},
  {4240, 1720, 28, 38, 0},
  {3660, 1680, 24, 40, GATE_PICKUP},
  {3120, 1540, 22, 38, GATE_CHEVRON_L},
  {2880, 1240, 22, 40, GATE_BOOST | GATE_CHEVRON_L},
  {2960, 1040, 22, 38, GATE_CHEVRON_L},
};

/* Course 14: SUNKEN POOLS — 5.7 km amphibious submarine circuit in the deep 55 m southern sea shelf!
 * Eight submerged gates 18..28 m underwater (z = 172..182 m under the 200 m sea surface) plus
 * dramatic sunlit dolphin-breach aerial boost rings (z = 216..220 m) above the waves! */
static struct CourseGate course_14[12] = {
  {2240,  560, 178, 40, GATE_START | GATE_ABS | GATE_UNDER},
  {2780,  520, 176, 38, GATE_PICKUP | GATE_ABS | GATE_UNDER},
  {3360,  520, 218, 38, GATE_BOOST | GATE_ABS},              /* breach into sunlit sky boost! */
  {3940,  560, 178, 38, GATE_ABS | GATE_UNDER},              /* plunge back beneath the sea */
  {4360,  760, 176, 40, GATE_ABS | GATE_UNDER | GATE_CHEVRON_L},
  {4180, 1040, 180, 38, GATE_PICKUP | GATE_ABS | GATE_UNDER | GATE_CHEVRON_L},
  {3620, 1060, 218, 38, GATE_BOOST | GATE_ABS},              /* second dolphin-breach boost! */
  {3040, 1040, 178, 38, GATE_ABS | GATE_UNDER},
  {2460, 1000, 176, 40, GATE_PICKUP | GATE_ABS | GATE_UNDER},
  {1960,  880, 178, 38, GATE_ABS | GATE_UNDER | GATE_CHEVRON_L},
  {1840,  660, 180, 40, GATE_BOOST | GATE_ABS | GATE_UNDER | GATE_CHEVRON_L},
  {2020,  580, 178, 38, GATE_ABS | GATE_UNDER},
};

/* Course 15: GRAND DIOPTASE — 1 epic ~19 km single-lap grand tour across ALL SIX BIOMES (20 gates,
 * zero dead air > 10 s!). First Light -> Lake W1 -> Cryo Ice Canyon -> Golden Coolant -> Taken Reach ->
 * Magma Funnels -> The Thread -> Crystal Cavern -> Caldera Lava Falls -> Coral Break -> Salt Mirror ->
 * South Gate & Five Towers -> First Light Finish! */
static struct CourseGate course_15[20] = {
  {2480, 3920, 16, 44, GATE_START},                          /* 0  Emerald Basin First Light */
  {1660, 4060, 10, 42, GATE_BOOST},                          /* 1  Turquoise Lake W1 skim */
  {1020, 4960, 20, 42, GATE_PICKUP},                         /* 2  The Whorls -> Cryo climb */
  { 920, 5860, 18, 42, 0},                                   /* 3  Grey Wall cryo pass */
  { 920, 6760, 18, 42, GATE_BOOST},                          /* 4  Cryo Spires Canyon approach */
  { 920, 7660, 18, 40, GATE_PICKUP | GATE_CHEVRON_R},        /* 5  300 m Ice Canyon Chute exit! */
  {1960, 7660, 16, 42, 0},                                   /* 6  Golden Coolant Lake */
  {2920, 7420, 18, 42, GATE_BOOST},                          /* 7  Taken frontier ridge */
  {3940, 7180, 18, 42, GATE_PICKUP},                         /* 8  Taken Reach valley */
  {5180, 7180, 18, 42, GATE_BOOST | GATE_CHEVRON_R},         /* 9  Magma Funnels north rim */
  {6320, 6760, 20, 42, 0},                                   /* 10 Funnels canyon */
  {7240, 6440, 34, 42, GATE_BOOST | GATE_CHEVRON_R},         /* 11 The Thread monolith pass */
  {7060, 5520, 14, 36, GATE_PICKUP},                         /* 12 INSIDE the Crystal Cavern! */
  {7380, 4460, 16, 40, 0},                                   /* 13 High Caldera Lava Lake */
  {7080, 3680, 16, 40, GATE_BOOST | GATE_CHEVRON_R},         /* 14 Crown Lava Falls */
  {6540, 2740, 16, 42, GATE_PICKUP},                         /* 15 Chalk Steps descent */
  {5120, 1480, 12, 42, GATE_BOOST | GATE_CHEVRON_R},         /* 16 Coral Break surf */
  {3580, 1980, 12, 42, GATE_PICKUP | GATE_CHEVRON_R},        /* 17 Salt Mirror Flats */
  {4400, 3960, 18, 38, GATE_BOOST},                          /* 18 Between the Five Towers! */
  {3360, 3920, 18, 42, 0},                                   /* 19 Final sprint into First Light */
};

int race_course_gates(int course_id, struct CourseGate* out, int max_gates){
  struct CourseGate* src = course_0;
  int n = 12;
  if (course_id == 0){ src = course_0; n = 12; }
  else if (course_id == 1){ src = course_1; n = 12; }
  else if (course_id == 2){ src = course_2; n = 12; }
  else if (course_id == 3){ src = course_3; n = 12; }
  else if (course_id == 4){ src = course_4; n = 12; }
  else if (course_id == 5){ src = course_5; n = 12; }
  else if (course_id == 6){ src = course_6; n = 12; }
  else if (course_id == 7){ src = course_7; n = 10; }
  else if (course_id == 8){ src = course_8; n = 10; }
  else if (course_id == 9){ src = course_9; n = 10; }
  else if (course_id == 10){ src = course_10; n = 10; }
  else if (course_id == 11){ src = course_11; n = 10; }
  else if (course_id == 12){ src = course_12; n = 12; }
  else if (course_id == 13){ src = course_13; n = 12; }
  else if (course_id == 14){ src = course_14; n = 12; }
  else if (course_id == 15){ src = course_15; n = 20; }
  if (n > max_gates) n = max_gates;
  for (int i = 0; i < n; ++i) out[i] = src[i];
  return n;
}
