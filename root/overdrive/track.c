/*
 * OVERDRIVE Track Generator, Biome Palettes, Vehicle Specs & Minimap Builder.
 *
 * Each stage is ~1,150-1,350 segments (230,000-270,000 world units, ~45-55s
 * at race pace). In Grand Tour mode, Stage 1 and Stage 2 end with a physical
 * 3D Y-fork where the highway splits smoothly into two diverging roads leading
 * into the next tier of the biome pyramid.
 */

#include "overdrive.h"

static struct Segment g_segs_storage[MAX_SEGS];
struct Segment* g_segs = NULL;
int g_seg_count;
struct MinimapPt g_minimap[MINIMAP_PTS];

/* Six distinct visual biomes (12-bit 0x0BGR sky/horizon colors + 256-color palette indices). */
const struct BiomeDesc g_biomes[NUM_BIOMES] = {
  /* 0: EMERALD COAST -- OutRun sunlit azure sky, lush palms & turquoise bay */
  {
    "EMERALD COAST", "SUNSET BAY HIGHWAY", 0,
    0x0B41, 0x0C84, 0x06CF,   /* sky: crisp azure zenith -> turquoise mid -> warm golden horizon */
    0x04FF, 0x02BF,           /* sun: brilliant golden sun -> warm apricot rim */
    0x0653, 0x0452,           /* deep coastal headland silhouettes */
    22, 20,                   /* crisp charcoal asphalt */
    104, 15,                  /* vivid racing red / pure white rumble curbs */
    140,                      /* solar gold dashed centerlines */
    168, 165,                 /* left terrain: lush emerald coastal grass! */
    55, 52,                   /* right terrain: vibrant sparkling turquoise bay! */
    24, 141,                  /* tunnel wall / warm sodium lamps */
    1, 0,                     /* ocean shimmer, daytime */
    140, 170, 130             /* warm afternoon sun vector */
  },
  /* 1: NEON METROPOLIS -- electric twilight cyber-expressway */
  {
    "NEON METROPOLIS", "MIDNIGHT CYBER EXPRESS", 1,
    0x0301, 0x0513, 0x0726,   /* sky: midnight navy -> violet -> neon magenta horizon */
    0x0F5F, 0x0FE4,           /* synthwave magenta/cyan moon */
    0x0412, 0x0312,           /* skyscraper skyline silhouette */
    19, 17,                   /* wet dark midnight asphalt */
    91, 60,                   /* neon magenta / electric cyan curbs */
    61,                       /* glowing cyan lane dashes */
    22, 18,                   /* left: elevated dark cyber deck */
    21, 17,                   /* right: city viaduct grid */
    20, 62,                   /* dark steel tunnel / bright cyan neon light strips */
    2, 1,                     /* neon rain streaks, night (headlights!) */
    -90, 180, 150
  },
  /* 2: RED ROCK CANYON -- blazing sunlit desert mesas & arches */
  {
    "RED ROCK CANYON", "MESA SUMMIT PASS", 2,
    0x0A52, 0x0886, 0x05BF,   /* sky: crisp azure -> warm apricot -> desert gold */
    0x04FF, 0x02BF,           /* blazing sun */
    0x0358, 0x0246,           /* layered red rock mesas */
    23, 21,                   /* sun-baked tarmac */
    104, 15,                  /* high-contrast crimson / white canyon curbs */
    139,                      /* yellow centerline */
    150, 148,                 /* left: ochre desert floor */
    149, 146,                 /* right: terracotta canyon strata */
    146, 139,                 /* sandstone rock tunnel / amber lamps */
    0, 0,                     /* clear sunny */
    160, 185, 80
  },
  /* 3: ALPINE MIDNIGHT -- aurora borealis snow mountain pass */
  {
    "ALPINE MIDNIGHT", "AURORA GLACIER SWITCHBACK", 3,
    0x0310, 0x0531, 0x0664,   /* sky: polar midnight blue -> aurora teal -> cool ice mist */
    0x0EEF, 0x0BBC,           /* pale ice-white arctic moon (contrasts green aurora!) */
    0x0643, 0x0432,           /* snow-capped alpine peaks */
    22, 19,                   /* crisp dark winter asphalt */
    60, 189,                  /* electric ice cyan / snow white curbs */
    188,                      /* frosty lane lines */
    181, 178,                 /* left: cool moonlit blue-silver snowbanks */
    180, 177,                 /* right: shadowed glacier drifts */
    24, 141,                  /* stone snow-shed tunnel / warm golden lamps */
    3, 1,                     /* falling snow particles, night (headlights!) */
    -110, 165, 160
  },
  /* 4: VOLCANIC CALDERA -- obsidian highway over molten lava */
  {
    "VOLCANIC CALDERA", "MAGMA RIDGE CIRCUIT", 4,
    0x0213, 0x0227, 0x025D,   /* sky: smoky ash -> crimson -> molten orange horizon */
    0x019F, 0x014F,           /* glowing volcanic sun */
    0x0224, 0x0113,           /* jagged caldera peaks */
    18, 16,                   /* obsidian basalt road */
    201, 138,                 /* glowing magma / gold curbs */
    124,                      /* ember orange lanes */
    21, 18,                   /* left: charred basalt rock */
    199, 196,                 /* right: glowing molten lava river! */
    19, 203,                  /* volcanic cavern tunnel / molten vents */
    4, 1,                     /* rising embers, dramatic dusk lighting */
    120, 150, 170
  },
  /* 5: STARLIGHT SKYWAY -- orbital prism highway above Dioptase */
  {
    "STARLIGHT SKYWAY", "ORBITAL DIOPTASE RING", 4,
    0x0200, 0x0411, 0x0632,   /* sky: deep space -> cosmic indigo -> emerald nebula */
    0x08F5, 0x05A2,           /* ringed Dioptase emerald planet! */
    0x0522, 0x0321,           /* orbital ring silhouette */
    24, 21,                   /* sleek reflective titanium skyway */
    43, 93,                   /* Dioptase emerald / neon magenta energy rails */
    46,                       /* glowing crystal-green lanes */
    66, 64,                   /* left: deep starlight void */
    66, 64,                   /* right: deep starlight void */
    40, 46,                   /* crystal prism tunnel / bright emerald rings */
    5, 1,                     /* starfield streaks, cosmic lighting */
    100, 195, 125
  }
};

/* Three selectable player supercars (real 3D mesh + handling + livery). */
const struct CarSpec g_car_specs[3] = {
  {
    "NEON GT-R", "BALANCED DIOPTASE SUPER-COUPE",
    0, 28500, 150, 112, 105,
    /* BODY, DARK, STRIPE, CANOPY, WING, WHEEL, TAIL, HEAD, EXH, DIFF */
    { 42, 39, 62, 232, 41, 17, 106, 142, 124, 21 }
  },
  {
    "SOLARIS F1", "BLISTERING TOP-SPEED HYPERCAR",
    1, 30500, 142, 106, 96,
    { 105, 102, 140, 231, 104, 17, 108, 142, 124, 20 }
  },
  {
    "KITSUNE RS", "TURBO DRIFT-CHARGE SPECIALIST",
    2, 27600, 162, 122, 130,
    { 90, 87, 15, 233, 61, 17, 107, 142, 61, 22 }
  }
};

/* Seven colorful rival supercar liveries. */
const unsigned char g_rival_mats[7][10] = {
  { 105, 100, 15,  230, 102, 17, 107, 142, 122, 20 }, /* 0: Crimson */
  { 72,  67,  61,  232, 69,  17, 107, 142, 122, 20 }, /* 1: Cobalt */
  { 138, 133, 18,  230, 136, 17, 107, 142, 122, 20 }, /* 2: Solar Gold */
  { 90,  85,  62,  232, 87,  17, 107, 142, 122, 20 }, /* 3: Violet */
  { 121, 116, 15,  230, 118, 17, 107, 142, 122, 20 }, /* 4: Tangerine */
  { 188, 182, 105, 231, 104, 17, 107, 142, 122, 20 }, /* 5: Pearl White */
  { 42,  37,  140, 232, 39,  17, 107, 142, 122, 20 }, /* 6: Emerald */
};

/* Return the next-tier biome pair for Grand Tour Y-forks. */
void track_get_fork_targets(int biome, int* left_b, int* right_b) {
  if (biome == BIOME_EMERALD) {
    *left_b = BIOME_NEON;
    *right_b = BIOME_CANYON;
  } else if (biome == BIOME_NEON) {
    *left_b = BIOME_ALPINE;
    *right_b = BIOME_VOLCANIC;
  } else if (biome == BIOME_CANYON) {
    *left_b = BIOME_VOLCANIC;
    *right_b = BIOME_STARLIGHT;
  } else {
    *left_b = BIOME_EMERALD;
    *right_b = BIOME_NEON;
  }
}

/* Smooth cosine ease 0..65536 for t in [0, len]. */
static int ease_in_out(int t, int len) {
  int ang;
  if (len <= 0) return FIX_ONE;
  if (t <= 0) return 0;
  if (t >= len) return FIX_ONE;
  ang = (t * 512) / len;
  return (FIX_ONE - fast_cos(ang)) >> 1;
}

/* Append a smooth road section with enter/hold/leave ramps for curve & hill. */
static void add_section(int* cursor, int enter, int hold, int leave,
                        int curve, int hill_delta, unsigned char flags) {
  int start = *cursor;
  int total = enter + hold + leave;
  int base_y = (start > 0) ? g_segs[start - 1].world_y : 0;
  int i;
  for (i = 0; i < total; ++i) {
    int idx = start + i;
    int c_val = 0;
    int h_ease;
    if (idx >= MAX_SEGS) break;
    if (i < enter) {
      c_val = (curve * ease_in_out(i, enter)) >> 16;
    } else if (i < enter + hold) {
      c_val = curve;
    } else {
      int rem = total - i;
      c_val = (curve * ease_in_out(rem, leave)) >> 16;
    }
    h_ease = ease_in_out(i + 1, total);
    g_segs[idx].curve = (short)c_val;
    g_segs[idx].bank = (short)(c_val >> 2);
    g_segs[idx].world_y = base_y + ((hill_delta * h_ease) >> 16);
    g_segs[idx].fork_gap = 0;
    g_segs[idx].width_scale = 256;
    g_segs[idx].flags = flags;
    g_segs[idx].light = 0;
    g_segs[idx].skid_l = 0;
    g_segs[idx].skid_r = 0;
    g_segs[idx].prop_l.spr_id = 255;
    g_segs[idx].prop_r.spr_id = 255;
  }
  *cursor = start + total;
  if (*cursor > MAX_SEGS) *cursor = MAX_SEGS;
}

/* Stamp a turbo boost pad strip spanning 10 segments on lane (-1=L, 0=C, +1=R). */
static void add_boost_pad(int seg_start, int lane) {
  unsigned char bit = (lane < 0) ? SEG_F_BOOST_L : (lane > 0 ? SEG_F_BOOST_R : SEG_F_BOOST_C);
  int i;
  for (i = 0; i < 10; ++i) {
    int idx = seg_start + i;
    if (idx >= 0 && idx < g_seg_count) {
      g_segs[idx].flags |= bit;
    }
  }
}

/* Populate biome-specific roadside landmarks, hairpin chevrons, lights & gantries. */
static void decorate_track(int biome, int has_fork) {
  int i;
  for (i = 0; i < g_seg_count; ++i) {
    struct Segment* s = &g_segs[i];
    int abs_c = abs_i(s->curve);
    int in_tun = (s->flags & SEG_F_TUNNEL) != 0;

    /* Tunnel overhead rhythmic light pools every 12 segments */
    if (in_tun) {
      if ((i % 12) < 3) s->light = 1;
      continue;
    }

    /* Checkpoints & Start/Finish gantries */
    if (i == 6 || i == g_seg_count - 12 || (i == g_seg_count / 2)) {
      s->flags |= SEG_F_CHECKPOINT;
    }

    /* Hairpin chevron warning signs on outside of sharp turns! */
    if (abs_c >= 42 && (i % 7) == 0 && s->fork_gap == 0) {
      if (s->curve > 0) {
        /* Right turn -> chevrons on LEFT outer shoulder pointing >>> */
        s->prop_l.spr_id = SPR_CHEVRON_R;
        s->prop_l.offset_x = -2650;
        s->prop_l.scale = 18;
      } else {
        /* Left turn -> chevrons on RIGHT outer shoulder pointing <<< */
        s->prop_r.spr_id = SPR_CHEVRON_L;
        s->prop_r.offset_x = 2650;
        s->prop_r.scale = 18;
      }
      continue;
    }

    /* Skip props near Y-fork split so dual roads stay crisp & readable */
    if (s->fork_gap > 120) {
      if (i % 14 == 0) {
        s->prop_l.spr_id = (biome == BIOME_NEON) ? SPR_NEON_PYLON : SPR_STREETLAMP;
        s->prop_l.offset_x = -(2600 + s->fork_gap);
        s->prop_l.scale = 20;
        s->prop_r.spr_id = s->prop_l.spr_id;
        s->prop_r.offset_x = (2600 + s->fork_gap);
        s->prop_r.scale = 20;
      }
      continue;
    }

    /* Start-line grandstands */
    if (i < 42 && (i % 10) == 2) {
      s->prop_l.spr_id = SPR_GRANDSTAND;
      s->prop_l.offset_x = -3350;
      s->prop_l.scale = 24;
      if (biome != BIOME_EMERALD && biome != BIOME_VOLCANIC) {
        s->prop_r.spr_id = SPR_GRANDSTAND;
        s->prop_r.offset_x = 3350;
        s->prop_r.scale = 24;
      }
      continue;
    }

    /* Biome-specific bold, rhythmic arcade roadside scenery (OutRun scale & rhythm!) */
    if (biome == BIOME_EMERALD) {
      if ((i % 5) == 0) {
        s->prop_l.spr_id = SPR_PALM_L;
        s->prop_l.offset_x = -2600 - ((i * 37) & 255);
        s->prop_l.scale = 28;
      } else if ((i % 5) == 2) {
        s->prop_l.spr_id = SPR_BUSH;
        s->prop_l.offset_x = -2550;
        s->prop_l.scale = 22;
      }
      /* Keep right-side beach palms strictly on the golden sand strip (never in ocean!) */
      if ((i % 7) == 0 && !(s->flags & SEG_F_BRIDGE)) {
        s->prop_r.spr_id = SPR_PALM_R;
        s->prop_r.offset_x = 2460;
        s->prop_r.scale = 27;
      }
      if ((i % 40) == 18) {
        s->prop_l.spr_id = SPR_BILLBOARD_0 + ((i / 40) % 3);
        s->prop_l.offset_x = -3000;
        s->prop_l.scale = 30;
      }
    } else if (biome == BIOME_NEON) {
      if ((i % 6) == 0) {
        s->prop_l.spr_id = SPR_NEON_PYLON;
        s->prop_l.offset_x = -2550;
        s->prop_l.scale = 26;
        s->prop_r.spr_id = SPR_NEON_PYLON;
        s->prop_r.offset_x = 2550;
        s->prop_r.scale = 26;
        s->light = 1;
      } else if ((i % 18) == 9) {
        s->prop_l.spr_id = SPR_BILLBOARD_1;
        s->prop_l.offset_x = -3050;
        s->prop_l.scale = 26;
        s->prop_r.spr_id = SPR_BILLBOARD_0;
        s->prop_r.offset_x = 3050;
        s->prop_r.scale = 26;
      }
    } else if (biome == BIOME_CANYON) {
      if ((i % 5) == 0) {
        s->prop_l.spr_id = SPR_CANYON_SPIRE;
        s->prop_l.offset_x = -2950 - ((i * 53) & 511);
        s->prop_l.scale = 32;
      }
      if ((i % 6) == 3) {
        s->prop_r.spr_id = SPR_CANYON_SPIRE;
        s->prop_r.offset_x = 2950 + ((i * 29) & 511);
        s->prop_r.scale = 30;
      }
      if ((i % 9) == 2) {
        s->prop_l.spr_id = SPR_BOULDER;
        s->prop_l.offset_x = -2650;
        s->prop_l.scale = 26;
      }
      if ((i % 44) == 22) {
        s->prop_r.spr_id = SPR_BILLBOARD_2;
        s->prop_r.offset_x = 2950;
        s->prop_r.scale = 28;
      }
    } else if (biome == BIOME_ALPINE) {
      if ((i % 4) == 0) {
        s->prop_l.spr_id = SPR_PINE;
        s->prop_l.offset_x = -2650 - ((i * 41) & 383);
        s->prop_l.scale = 28;
      }
      if ((i % 4) == 2) {
        s->prop_r.spr_id = SPR_PINE;
        s->prop_r.offset_x = 2650 + ((i * 61) & 383);
        s->prop_r.scale = 28;
      }
      if ((i % 14) == 7) {
        s->prop_l.spr_id = SPR_STREETLAMP;
        s->prop_l.offset_x = -2450;
        s->prop_l.scale = 28;
        s->light = 1;
      }
    } else if (biome == BIOME_VOLCANIC) {
      if ((i % 6) == 0) {
        s->prop_l.spr_id = SPR_CANYON_SPIRE;
        s->prop_l.offset_x = -2900;
        s->prop_l.scale = 30;
      }
      if ((i % 8) == 4) {
        s->prop_l.spr_id = SPR_BOULDER;
        s->prop_l.offset_x = -2600;
        s->prop_l.scale = 24;
      }
      if ((i % 10) == 5) {
        s->prop_r.spr_id = SPR_STREETLAMP;
        s->prop_r.offset_x = 2450;
        s->prop_r.scale = 28;
        s->light = 1;
      }
    } else { /* BIOME_STARLIGHT */
      if ((i % 6) == 0) {
        s->prop_l.spr_id = SPR_STAR_PYLON;
        s->prop_l.offset_x = -2950;
        s->prop_l.scale = 26;
        s->prop_r.spr_id = SPR_STAR_PYLON;
        s->prop_r.offset_x = 2950;
        s->prop_r.scale = 26;
        s->light = 1;
      }
    }
  }

  /* Physical 3D Y-Fork near the end of Tier 1 & Tier 2 stages in Grand Tour! */
  if (has_fork && g_seg_count > 160) {
    int fork_start = g_seg_count - 125;
    int fork_sign = fork_start - 18;
    if (fork_sign >= 0) {
      g_segs[fork_sign].flags |= SEG_F_FORK_SIGN;
    }
    for (i = fork_start; i < g_seg_count; ++i) {
      int t = i - fork_start;
      int gap = (t * 2800) / 110;
      if (gap > 2800) gap = 2800;
      g_segs[i].fork_gap = (short)gap;
      g_segs[i].curve = 0;
    }
  }
}

/* Integrate track curvature into a normalized 64-point 2D minimap loop/path. */
static void build_minimap(void) {
  int px[MINIMAP_PTS];
  int py[MINIMAP_PTS];
  int x = 0, y = 0, heading = 0;
  int min_x = 0, max_x = 0, min_y = 0, max_y = 0;
  int i, step;

  step = g_seg_count / MINIMAP_PTS;
  if (step < 1) step = 1;

  for (i = 0; i < MINIMAP_PTS; ++i) {
    int s0 = i * step;
    int s1 = s0 + step;
    int k;
    if (s1 > g_seg_count) s1 = g_seg_count;
    for (k = s0; k < s1; ++k) {
      heading += g_segs[k].curve;
    }
    /* Scale heading into 1024-unit trig angle */
    {
      int ang = (heading >> 5) & TRIG_MASK;
      x += fast_sin(ang) >> 10;
      y -= fast_cos(ang) >> 10;
    }
    px[i] = x;
    py[i] = y;
    if (i == 0 || x < min_x) min_x = x;
    if (i == 0 || x > max_x) max_x = x;
    if (i == 0 || y < min_y) min_y = y;
    if (i == 0 || y > max_y) max_y = y;
  }

  {
    int span_x = max_x - min_x;
    int span_y = max_y - min_y;
    int span = span_x > span_y ? span_x : span_y;
    int cx = (min_x + max_x) >> 1;
    int cy = (min_y + max_y) >> 1;
    if (span < 16) span = 16;
    for (i = 0; i < MINIMAP_PTS; ++i) {
      g_minimap[i].x = (signed char)clamp_i(((px[i] - cx) * 24) / span, -12, 12);
      g_minimap[i].y = (signed char)clamp_i(((py[i] - cy) * 24) / span, -12, 12);
    }
  }
}

/* Architectural track set-piece builders for varied, memorable circuits! */
static void add_chicane(int* c, int dir, int amp, int len, int hill, unsigned char flags) {
  add_section(c, 8, len, 8,  dir * amp,  hill, flags);
  add_section(c, 8, len, 8, -dir * amp, -hill, flags);
}

static void add_double_apex(int* c, int dir, int amp1, int amp2, int hill, unsigned char flags) {
  add_section(c, 16, 28, 10, dir * amp1, hill, flags);
  add_section(c,  6, 12,  6, dir * (amp1 >> 1), 0, flags);
  add_section(c, 10, 34, 18, dir * amp2, -hill, flags);
}

static void add_crest_jump(int* c, int curve, int climb, int drop, unsigned char flags) {
  add_section(c, 10, 22, 8, curve, climb, flags);
  add_section(c,  6, 18, 10, curve >> 1, -drop, flags);
}

/* Generate the complete 3D highway for the selected biome and game mode. */
void track_generate(int biome, int mode) {
  int c = 0;
  if (g_segs == NULL) g_segs = g_segs_storage;
  int has_fork = (mode == MODE_TOUR && (biome == BIOME_EMERALD || biome == BIOME_NEON || biome == BIOME_CANYON));

  if (biome == BIOME_EMERALD) {
    /* Coastal showcase: sunlit sprint, bay double-apex, beach chicane, sky bridge, cliff hairpin & tunnel plunge! */
    add_section(&c, 10, 42, 10,   0,     0, 0);
    add_double_apex(&c, 1, 32, 54, 1500, 0);
    add_chicane(&c, -1, 46, 20, 700, 0);
    add_section(&c, 14, 52, 14,  18,  2600, SEG_F_BRIDGE);
    add_crest_jump(&c, 22, 1200, 2900, 0);
    add_section(&c, 16, 46, 18, -72,  1400, 0);                /* Cliffside ocean hairpin */
    add_section(&c, 10, 44, 10,   0,  -800, SEG_F_WET);        /* Beachfront sprint */
    add_chicane(&c, 1, 52, 18, 900, 0);
    add_section(&c, 16, 50, 16,  42,  1200, SEG_F_TUNNEL);     /* Curving headland tunnel */
    add_crest_jump(&c, -30, 800, 2600, 0);                     /* Sunset plunge out of tunnel */
    add_section(&c, 18, 38, 18, -56, -1000, 0);
    add_section(&c, 14, 128, 14,  0,     0, 0);                /* Wide Y-fork approach */
    g_seg_count = c;
    add_boost_pad(90, 0);
    add_boost_pad(270, -1);
    add_boost_pad(495, 1);
    add_boost_pad(740, 0);
  } else if (biome == BIOME_NEON) {
    /* Midnight cyber-expressway: immediate urban S-chicane, twin curved neon tunnels, wet viaduct & downtown double-hairpin! */
    add_section(&c, 10, 32, 10,   0,     0, SEG_F_WET);
    add_chicane(&c, -1, 54, 18, 600, SEG_F_WET);               /* Instant downtown S-chicane */
    add_section(&c, 14, 54, 14,  48, -1100, SEG_F_TUNNEL);     /* Neon Tube #1 (curving right) */
    add_double_apex(&c, 1, 44, 70, 1800, SEG_F_WET);           /* Tight cyber ramp */
    add_section(&c, 12, 48, 12, -16,  1400, SEG_F_BRIDGE | SEG_F_WET); /* Elevated skyline viaduct */
    add_section(&c, 14, 38, 14, -76, -1900, SEG_F_WET);        /* 90-deg downtown hairpin */
    add_section(&c, 10, 36, 10,  74,  1100, SEG_F_WET);        /* Instant counter-hairpin! */
    add_section(&c, 14, 58, 14, -42,   900, SEG_F_TUNNEL);     /* Neon Tube #2 (curving left) */
    add_chicane(&c, 1, 58, 16, -800, SEG_F_WET);               /* High-speed expressway chicane */
    add_section(&c, 14, 128, 14,  0,     0, SEG_F_WET);        /* Y-fork deck */
    g_seg_count = c;
    add_boost_pad(64, 1);
    add_boost_pad(235, 0);
    add_boost_pad(460, -1);
    add_boost_pad(685, 0);
    add_boost_pad(865, 1);
  } else if (biome == BIOME_CANYON) {
    /* Desert rollercoaster: blind mesa crests, big airtime drops, red-rock bowl drift, sandstone tunnel & canyon switchbacks! */
    add_section(&c, 10, 36, 10,   0,  1100, 0);
    add_crest_jump(&c, 24, 2400, 3200, 0);                     /* Opening desert leap! */
    add_double_apex(&c, -1, 46, 74, 2100, 0);                  /* Red-rock canyon bowl */
    add_crest_jump(&c, -18, 2200, 3400, 0);                    /* Second rollercoaster plunge */
    add_section(&c, 14, 54, 14,  34,  1500, SEG_F_TUNNEL);     /* Carved mesa sandstone tunnel */
    add_section(&c, 16, 42, 16,  78, -2600, 0);                /* Steep downhill hairpin */
    add_chicane(&c, -1, 56, 20, 1400, 0);                      /* Canyon floor S-bends */
    add_crest_jump(&c, 36, 2600, 3500, 0);                     /* Massive summit jump crest! */
    add_section(&c, 16, 38, 16, -64,  1200, 0);
    add_section(&c, 14, 128, 14,  0,  -500, 0);                /* Y-fork mesa split */
    g_seg_count = c;
    add_boost_pad(96, 0);
    add_boost_pad(320, 1);
    add_boost_pad(575, -1);
    add_boost_pad(810, 0);
  } else if (biome == BIOME_ALPINE) {
    /* High-altitude mountain pass: serpentine triple switchbacks, curving snow-shed tunnel, glacier gorge bridge & summit plunge! */
    add_section(&c, 10, 34, 10,   0,  1500, 0);
    add_section(&c, 14, 42, 14, -74,  2200, 0);                /* Switchback #1 Left */
    add_section(&c, 14, 42, 14,  78,  1900, 0);                /* Switchback #2 Right */
    add_section(&c, 14, 40, 14, -76,  1500, 0);                /* Switchback #3 Left */
    add_section(&c, 14, 56, 14,  38, -1400, SEG_F_TUNNEL);     /* Curved alpine snow-shed tunnel */
    add_crest_jump(&c, 16, 1100, 3200, 0);                     /* Glacier drop! */
    add_section(&c, 14, 52, 14,  24, -1800, SEG_F_BRIDGE);     /* Frozen gorge suspension bridge */
    add_chicane(&c, 1, 60, 18, 1200, 0);                       /* Icy forest chicane */
    add_double_apex(&c, -1, 48, 72, -1600, 0);                 /* Aurora sweep */
    add_section(&c, 14, 50, 14,  44, -2200, SEG_F_TUNNEL);     /* Final snow-shed descent */
    add_section(&c, 14, 72, 14,   0,  -800, 0);
    g_seg_count = c;
    add_boost_pad(78, -1);
    add_boost_pad(345, 0);
    add_boost_pad(590, 1);
    add_boost_pad(860, 0);
  } else if (biome == BIOME_VOLCANIC) {
    /* Molten caldera circuit: lava-gorge bridge, double-apex corkscrew, magma cavern tunnel, ridge jump & river chicanes! */
    add_section(&c, 10, 34, 10,   0,  1000, 0);
    add_section(&c, 14, 50, 14,  34,  1800, SEG_F_BRIDGE);     /* Lava-gorge steel bridge */
    add_double_apex(&c, -1, 52, 80, 2200, 0);                  /* Caldera corkscrew left */
    add_section(&c, 14, 56, 14,  50, -1800, SEG_F_TUNNEL);     /* Glowing magma cavern */
    add_crest_jump(&c, -28, 2200, 3400, 0);                    /* Obsidian ridge leap! */
    add_chicane(&c, 1, 64, 18, 1100, 0);                       /* Rapid lava-river S-chicane */
    add_double_apex(&c, 1, 48, 76, -2100, 0);                  /* Magma bowl right */
    add_section(&c, 14, 50, 14, -28,  1400, SEG_F_BRIDGE);     /* Geothermal overpass */
    add_section(&c, 14, 42, 14, -68, -1700, 0);
    add_section(&c, 14, 72, 14,   0,  -700, 0);
    g_seg_count = c;
    add_boost_pad(85, 0);
    add_boost_pad(285, 1);
    add_boost_pad(535, 0);
    add_boost_pad(755, -1);
    add_boost_pad(915, 0);
  } else { /* BIOME_STARLIGHT */
    /* Orbital grand finale: cosmic wave crests, hyper-flow S-chicanes, twin prism tunnels & boost-chain sprint! */
    add_section(&c, 10, 36, 10,   0,   800, SEG_F_WET);
    add_chicane(&c, 1, 56, 18, 1400, SEG_F_WET);               /* Orbital wave chicane #1 */
    add_crest_jump(&c, -20, 2200, 3200, SEG_F_WET);            /* Zero-G crest drop */
    add_section(&c, 14, 56, 14,  46,  1600, SEG_F_TUNNEL);     /* Crystal Prism Tunnel #1 */
    add_double_apex(&c, -1, 50, 76, -1900, SEG_F_WET);         /* Starlight spiral left */
    add_double_apex(&c,  1, 50, 76,  1900, SEG_F_WET);         /* Starlight spiral right */
    add_crest_jump(&c, 26, 2000, 3100, SEG_F_WET);             /* Orbital plunge */
    add_section(&c, 14, 56, 14, -48,  1400, SEG_F_TUNNEL);     /* Crystal Prism Tunnel #2 */
    add_chicane(&c, -1, 60, 16, -1200, SEG_F_WET);             /* Final prism S-bend */
    add_section(&c, 14, 82, 14,   0,  -500, SEG_F_WET);        /* Boost-chain finish straight */
    g_seg_count = c;
    add_boost_pad(58, 0);
    add_boost_pad(190, 1);
    add_boost_pad(360, 0);
    add_boost_pad(540, -1);
    add_boost_pad(730, 0);
    add_boost_pad(905, 1);
    add_boost_pad(985, 0);
  }

  decorate_track(biome, has_fork);
  build_minimap();
}

/* Linearly interpolate road elevation Y at arbitrary track distance z. */
int track_interp_y(int z) {
  int total_z = g_seg_count * SEG_LEN;
  int wz, idx, next_idx, frac;
  if (g_seg_count <= 0) return 0;
  wz = z % total_z;
  if (wz < 0) wz += total_z;
  idx = wz / SEG_LEN;
  frac = wz - idx * SEG_LEN;
  next_idx = (idx + 1) % g_seg_count;
  return g_segs[idx].world_y + ((g_segs[next_idx].world_y - g_segs[idx].world_y) * frac) / SEG_LEN;
}
