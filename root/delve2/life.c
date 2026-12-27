/* The small life (life.c): subtle ambient motion discovered procedurally per region from
 * what is actually present in g_region (lamps, water, waterfalls, rose windows, candles,
 * books, curtains, banners, doors, clocks, tall ceilings).
 *
 * Strict guarantees:
 *   - Uses its own PRNG (life_seed), never g_seed, and never writes st.
 *   - Enforces hard per-frame caps: <= 30 glows+strokes and <= 4 figures.
 *   - Runs in O(1) per tick (< 60,000 instructions; all region scans happen once in life_region).
 *   - Holds its breath while any great creature is awake (nothing new spawns in boss fights).
 *   - Never emits crystal-green glitter or musical sign notes. */
#include "../crt/string.h"
#include "life.h"
#include "realm.h"
#include "body.h"
#include "figures.h"
#include "ending.h"

#define BUDGET_GLOWS 30
#define BUDGET_FIGS 4

/* Own PRNG — completely independent of g_seed so recordings stay bit-identical. */
static unsigned life_seed = 0x51A7B3D1u;

/* Advance the private ambient PRNG and return an integer in [0, n - 1]. */
static int lrand(int n){
  life_seed = life_seed * 1664525u + 1013904223u;
  return n > 0 ? (int)((life_seed >> 16) % (unsigned)n) : 0;
}

/* Return a uniform integer in [lo, hi] using life_seed. */
static int lrange(int lo, int hi){
  return hi <= lo ? lo : lo + lrand(hi - lo + 1);
}

/* ---- Hard-capped draw helpers ---- */
static int budget_g;
static int budget_f;

/* Emit a glow if the per-frame ambient glow+stroke budget allows. */
static void life_glow(struct Frame* f, int x, int y, int z, int size, int colour, int kind){
  if (budget_g >= BUDGET_GLOWS) return;
  budget_g += 1;
  glow_add(f, x, y, z, size, colour, kind, 0);
}

/* Emit a world-space light stroke within the ambient glow+stroke budget. */
static void life_stroke(struct Frame* f, int x0, int y0, int z0, int x1, int y1, int z1, int size, int colour){
  if (budget_g >= BUDGET_GLOWS || f->strokes >= STROKES_MAX) return;
  budget_g += 1;
  struct Stroke* s = &f->stroke[f->strokes++];
  s->x0 = x0;
  s->y0 = y0;
  s->z0 = z0;
  s->x1 = x1;
  s->y1 = y1;
  s->z1 = z1;
  s->size = (short)size;
  s->colour = (short)colour;
  s->over = 0;
  s->spare = 0;
}

/* Submit an ambient figure if the per-frame BUDGET_FIGS cap has room. */
static struct FigureDraw* life_fig(struct Frame* f, int fig, int anim, int at, int x, int y, int z, int yaw, int zone){
  if (budget_f >= BUDGET_FIGS) return 0;
  struct FigureDraw* d = draw_figure(f, fig, anim, at, x, y, z, yaw, zone);
  if (d) budget_f += 1;
  return d;
}

/* Whether any great creature (boss) is currently awake in combat. */
static int great_awake(void){
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || !g_beast[b->kind].great) continue;
    if (b->mood != MOOD_REST && b->mood < MOOD_CALM) return 1;
  }
  return 0;
}

/* Horizontal distance from player, 16.16 m. */
static int from_pl(int x, int y, int z){
  return fx_near_hypot(fx_near_hypot(x - pl.m.x, y - pl.m.y), z - pl.m.z);
}

/* ---- Procedurally discovered region anchors (populated once in life_region) ---- */

struct Spot {
  int x;
  int y;
  int z;
  short zone;
  short aux;                         /* thing index, yaw, or height in cm */
  short nx;                          /* outward normal (2.14) for curtains/banners */
  short ny;
};

#define ANCHOR_MAX 16
static struct Spot lamps[ANCHOR_MAX];
static int n_lamps;
static short lamp_lit_age[ANCHOR_MAX]; /* ticks since lamp turned on */

static struct Spot candles[ANCHOR_MAX];
static int n_candles;
static short candle_out[ANCHOR_MAX];   /* ticks left blown out by PUSH */
static short candle_lean[ANCHOR_MAX];  /* flame lean strength from running past */
static short candle_dx[ANCHOR_MAX];
static short candle_dy[ANCHOR_MAX];

static struct Spot waters[ANCHOR_MAX];
static int n_waters;

static struct Spot falls[8];
static int n_falls;

static struct Spot roses[8];
static int n_roses;

static struct Spot books[8];
static int n_books;

static struct Spot curtains[24];
static int n_curtains;
static short curtain_sway[24];       /* per-banner sway from running past */

static struct Spot doors[ANCHOR_MAX];
static int n_doors;

static struct Spot clocks[4];
static int n_clocks;

static struct Spot perches[8];       /* outdoor crates/barrels in Home for the rain cat */
static int n_perches;

/* Small ambient particle pool (drops, rings, dust, smoke, motes, foam, pollen, grit). */
#define MOTES_MAX 24
#define MK_NONE 0
#define MK_DROP 1                    /* ceiling drop falling toward water */
#define MK_RING 2                    /* expanding puddle splash ring */
#define MK_DUST 3                    /* trickling beam dust / door dust / shaft grit */
#define MK_SMOKE 4                   /* curling candle smoke */
#define MK_MOTE 5                    /* rose-window mote / sunlit pollen / spray */
#define MK_FOAM 6                    /* sea tide foam spark */
#define MK_LEAF 7                    /* wood wind leaf-fleck */

struct Mote {
  short kind;
  short life;
  short whole;
  short size;
  short colour;
  short target_z;                    /* water surface z in units for MK_DROP */
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
};
static struct Mote motes[MOTES_MAX];

/* ---- Region-specific quiet creature / phenomenon states ---- */

/* 1. Workings: moths around freshly lit lamp or LIGHT patch + stone mouse. */
#define MOTHS_MAX 5
/* One Workings moth orbiting a newly lit lamp or LIGHT patch. */
struct Moth {
  int active;
  int anchor_x;
  int anchor_y;
  int anchor_z;
  int ang;
  int rad;
  int phase;
  int life;
};
static struct Moth moths[MOTHS_MAX];
static int moth_lamp_x;
static int moth_lamp_y;
static int moth_lamp_z;
static int moth_lamp_t;              /* ticks left moths stay attracted */

struct StoneMouse {
  int state;                         /* 0 hidden, 1 sitting still, 2 looked once, 3 darting, 4 greeting HELLO */
  int x;
  int y;
  int z;
  int yaw;
  int zone;
  int timer;
  int looked;                        /* 1 once player's gaze swept over it */
  int away;                          /* ticks player looked away after first glance */
  int cooldown;
};
static struct StoneMouse mouse;

/* 2. Halls: self-turning book page & swaying banner gusts. */
static int page_book;                /* index in books[], or -1 */
static int page_t;                   /* 0 idle, 1..30 turning */
static int page_wait;
static int mote_gust;                /* ticks of swirling PUSH gust on rose motes */

/* 3. Sea: small light-fish in troughs + tide foam + distant bell. */
#define LFIL_MAX 4
/* One small luminous trough fish in the Sea that tracks tide height and flees footsteps. */
struct LightFish {
  int active;
  int home_w;                        /* index into waters[] so z tracks moving tide */
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int home_x;
  int home_y;
  int flee;
};
static struct LightFish lfish[LFIL_MAX];
static int sea_prev_tide;
static int sea_bell_wait;

/* 4. Wood: synchronized night glow-worms + traveling wind rustle + day folded butterflies. */
#define WORMS_MAX 7
/* One Wood glow-worm pulsing in synchrony with nearby trees and darkening on noise. */
struct GlowWorm {
  int x;
  int y;
  int z;
  int phase;
};
static struct GlowWorm worms[WORMS_MAX];
static int n_worms;
static int worms_dark;               /* ticks glow-worms stay dark after noise/SLEEP */
static int worms_ripple;             /* ticks of shy ripple after HELLO */

static int wind_t;                   /* 0 calm, 1..200 traveling wind front across valley */
static int wind_wait;
static int wind_x;
static int wind_y;
static int wind_dx;
static int wind_dy;
static int wind_hit_mask;            /* bitmask of trees already rustled by this gust */

struct Butterfly {
  int active;
  int x;
  int y;
  int z;
  int yaw;
  int phase;
  int zone;
};
static struct Butterfly bfly[2];

/* 5. House: breathing curtain draft + door-behind footsteps + rolling marble + clock hush. */
static int curtain_gust;             /* extra billow from PUSH */
static int door_step_idx;            /* door index with footsteps behind it, or -1 */
static int door_step_t;              /* 0 idle, 1..75 muffled walk + dust puff */
static int door_step_wait;

/* House hallway marble that rolls out of the dark, pauses, and rolls back. */
struct Marble {
  int state;                         /* 0 hidden, 1 rolling out, 2 paused, 3 rolling back */
  int x;
  int y;
  int z;
  int home_x;
  int home_y;
  int dx;
  int dy;
  int roll;
  int zone;
  int timer;
  int wait;
};
static struct Marble marble;
static int clock_hush;               /* ticks left with HUM_CLOCK silenced by SLEEP */

/* 6. Home / Shaft: endless falling grit + black cat sitting on a wall/crate/step in the rain. */
static int cat_state;                /* 0 absent, 1 watching, 2 blinking shut */
static int cat_x;
static int cat_y;
static int cat_z;                    /* perch surface z (16.16 m) */
static int cat_yaw;                  /* facing toward the player */
static int cat_zone;
static int cat_timer;
static int cat_gaze;                 /* ticks player has been staring straight at the cat */
static int cat_wait;

/* ---- Mote spawner ---- */

static void mote_add(int kind, int x, int y, int z, int vx, int vy, int vz, int life, int size, int colour, int target_z){
  int slot = -1;
  for (int i = 0; i < MOTES_MAX; ++i){
    if (motes[i].kind == MK_NONE){
      slot = i;
      break;
    }
  }
  if (slot < 0) return;
  struct Mote* m = &motes[slot];
  m->kind = (short)kind;
  m->life = (short)life;
  m->whole = (short)life;
  m->size = (short)size;
  m->colour = (short)colour;
  m->target_z = (short)target_z;
  m->x = x;
  m->y = y;
  m->z = z;
  m->vx = vx;
  m->vy = vy;
  m->vz = vz;
}

/* Check if substring needle appears in haystack (small helper, bcc safe). */
static int has_word(char* hay, char* needle){
  if (!hay || !*hay) return 0;
  for (int i = 0; hay[i]; ++i){
    int k = 0;
    while (needle[k] && hay[i + k] == needle[k]) ++k;
    if (!needle[k]) return 1;
  }
  return 0;
}

/* Append a discovered region anchor to list[] unless another entry already lies within min_sep. */
static void spot_push(struct Spot* list, int* n, int cap, int x, int y, int z, int zone, int aux, int nx, int ny, int min_sep){
  if (*n >= cap) return;
  for (int i = 0; i < *n; ++i){
    if (fx_near_hypot(list[i].x - x, list[i].y - y) < min_sep && fx_abs(list[i].z - z) < min_sep) return;
  }
  struct Spot* s = &list[(*n)++];
  s->x = x;
  s->y = y;
  s->z = z;
  s->zone = (short)zone;
  s->aux = (short)aux;
  s->nx = (short)nx;
  s->ny = (short)ny;
}

/* Find the region-local texture index matching `name`, or -1. */
static int region_tex(char* name){
  for (int i = 0; i < g_region.head->ntex; ++i){
    if (!strcmp(g_region.names + g_region.tex[i], name)) return i;
  }
  return -1;
}

/* Populate up to WORMS_MAX glow-worms near trees within 22 m of the player. */
static void wood_cluster_worms(void){
  n_worms = 0;
  for (int i = 0; i < BEASTS_MAX && n_worms < WORMS_MAX; ++i){
    if (beasts[i].kind != BEAST_TREE) continue;
    if (from_pl(beasts[i].m.x, beasts[i].m.y, beasts[i].m.z) > M(22)) continue;
    worms[n_worms].x = beasts[i].m.x + lrange(-CM(110), CM(110));
    worms[n_worms].y = beasts[i].m.y + lrange(-CM(110), CM(110));
    worms[n_worms].z = beasts[i].m.z + lrange(CM(55), CM(175));
    worms[n_worms].phase = lrand(65536);
    n_worms += 1;
  }
}

/* ---- Procedural region discovery (called once per region load) ---- */

void life_region(void){
  n_lamps = n_candles = n_waters = n_falls = n_roses = n_books = n_curtains = n_doors = n_clocks = n_perches = 0;
  for (int i = 0; i < MOTES_MAX; ++i) motes[i].kind = MK_NONE;
  for (int i = 0; i < MOTHS_MAX; ++i) moths[i].active = 0;
  for (int i = 0; i < LFIL_MAX; ++i) lfish[i].active = 0;
  for (int i = 0; i < 2; ++i) bfly[i].active = 0;
  moth_lamp_t = 0;
  mouse.state = 0;
  mouse.cooldown = 180;
  page_book = -1;
  page_t = 0;
  page_wait = 240;
  mote_gust = 0;
  sea_prev_tide = st.own[REGION_SEA * 16 + 1];
  sea_bell_wait = 420;
  n_worms = 0;
  worms_dark = 0;
  worms_ripple = 0;
  wind_t = 0;
  wind_wait = 320;
  curtain_gust = 0;
  door_step_idx = -1;
  door_step_t = 0;
  door_step_wait = 260;
  marble.state = 0;
  marble.wait = 260;
  clock_hush = 0;
  cat_state = 0;
  cat_wait = 180;

  if (!g_region.head) return;

  /* 1. Scan things for lamps, candles, books, curtains, doors, clocks, water sounds. */
  int nt = fx_min(g_region.head->nthing, THINGS_MAX);
  for (int i = 0; i < nt; ++i){
    struct Thing* t = &g_region.things[i];
    int x = FROM_UNITS(t->x);
    int y = FROM_UNITS(t->y);
    int z = FROM_UNITS(t->z);
    char* nm = t->name >= 0 ? region_name(t->name) : "";
    if (t->kind == THING_LAMP){
      spot_push(lamps, &n_lamps, ANCHOR_MAX, x, y, z, t->zone, i, 0, 0, M(2));
      if (st.region == REGION_HALLS || has_word(nm, "Candle") || has_word(nm, "candle") || t->p[0] == 1){
        spot_push(candles, &n_candles, ANCHOR_MAX, x, y, z, t->zone, i, 0, 0, M(1));
      }
    } else if (t->kind == THING_FIGURE){
      if (has_word(nm, "candlestick") || has_word(nm, "chandelier")){
        spot_push(candles, &n_candles, ANCHOR_MAX, x, y, z + CM(118), t->zone, -1, 0, 0, CM(140));
      } else if (has_word(nm, "book") || has_word(nm, "lectern")){
        spot_push(books, &n_books, 8, x, y, z + CM(22), t->zone, t->yaw << 4, 0, 0, M(1));
      } else if (has_word(nm, "curtain")){
        spot_push(curtains, &n_curtains, 24, x, y, z + CM(140), t->zone, t->yaw << 4, fx_cos(t->yaw << 4), fx_sin(t->yaw << 4), M(2));
      } else if (st.region == REGION_HOME && (has_word(nm, "crate") || has_word(nm, "barrel"))){
        int out = !(x > CM(-510) && x < CM(610) && y > CM(-510) && y < CM(1020));
        if (out) spot_push(perches, &n_perches, 8, x, y, z + (has_word(nm, "barrel") ? CM(88) : CM(74)), t->zone, 0, 0, 0, M(1));
      }
    } else if (t->kind == THING_DOOR){
      spot_push(doors, &n_doors, ANCHOR_MAX, x, y, z, t->zone, i, 0, 0, M(2));
    } else if (t->kind == THING_SOUND){
      if (t->p[0] == HUM_CLOCK) spot_push(clocks, &n_clocks, 4, x, y, z, t->zone, i, 0, 0, M(2));
      else if (t->p[0] == HUM_WATER) spot_push(falls, &n_falls, 8, x, y, z, t->zone, i, 0, 0, M(3));
    }
  }
  for (int i = 0; i < n_lamps; ++i){
    int ti = lamps[i].aux;
    lamp_lit_age[i] = (ti >= 0 && items[ti].state == 1) ? 400 : 0;
  }
  for (int i = 0; i < n_candles; ++i){
    candle_out[i] = 0;
    candle_lean[i] = 0;
  }
  for (int i = 0; i < 24; ++i) curtain_sway[i] = 0;

  /* 2. Scan faces once for rose windows, curtains/banners, water surfaces, and waterfalls. */
  int tex_rose = region_tex("rose_window");
  int tex_curtain = region_tex("curtain");
  int tex_choir = region_tex("choir_cloth");
  int tex_indigo = region_tex("cloth_indigo");
  int nf = g_region.head->nface;
  for (int i = 0; i < nf; ++i){
    struct Face* fa = &g_region.faces[i];
    if (fa->flags & FACE_PORTAL) continue;
    int gx = FROM_UNITS(fa->cx);
    int gy = FROM_UNITS(fa->cy);
    int gz = FROM_UNITS(fa->cz);
    struct Plane* pln = &g_region.planes[fa->plane];
    int nx = fa->back ? -pln->nx : pln->nx;
    int ny = fa->back ? -pln->ny : pln->ny;
    int nz = fa->back ? -pln->nz : pln->nz;
    int tx = fa->tex;
    if (tx >= 0 && tx == tex_rose){
      spot_push(roses, &n_roses, 8, gx, gy, gz, 0, fa->reach, nx, ny, M(5));
    } else if (tx >= 0 && (tx == tex_curtain || tx == tex_choir || (st.region == REGION_HOUSE && tx == tex_indigo))){
      if (fx_abs(nz) < 8000){
        spot_push(curtains, &n_curtains, 24, gx, gy, gz, 0, fa->reach, nx, ny, M(4));
      }
    }
    if (fa->flags & FACE_FLOW){
      spot_push(falls, &n_falls, 8, gx, gy, gz, 0, fa->reach, nx, ny, M(4));
    } else if ((fa->flags & FACE_WATER) && nz > 10000){
      spot_push(waters, &n_waters, ANCHOR_MAX, gx, gy, gz, 0, fa->reach, 0, 0, M(4));
    }
  }

  /* 3. Wood glow-worm anchors: gather quietly around dark trunks/trees near the player. */
  if (st.region == REGION_WOOD) wood_cluster_worms();
}

int life_clock_hushed(void){ return clock_hush > 0; }

/* ---- Sign reactions (cheap & funny!) ---- */

void life_sign(int sign, int x, int y, int z){
  if (sign == SIGN_LIGHT){
    /* LIGHT calls moths to gather round the light! */
    moth_lamp_x = x;
    moth_lamp_y = y;
    moth_lamp_z = z;
    moth_lamp_t = 480;
    for (int i = 0; i < MOTHS_MAX; ++i){
      if (!moths[i].active){
        moths[i].active = 1;
        moths[i].anchor_x = x;
        moths[i].anchor_y = y;
        moths[i].anchor_z = z;
        moths[i].ang = lrand(65536);
        moths[i].rad = lrange(CM(26), CM(68));
        moths[i].phase = lrand(65536);
        moths[i].life = lrange(260, 440);
      }
    }
  } else if (sign == SIGN_PUSH){
    /* PUSH blows out nearby candles with a puff of smoke, scatters motes, billows curtains! */
    for (int i = 0; i < n_candles; ++i){
      if (fx_near_hypot(candles[i].x - x, candles[i].y - y) < M(7) && fx_abs(candles[i].z - z) < M(4)){
        candle_out[i] = 720;
        for (int k = 0; k < 3; ++k){
          mote_add(MK_SMOKE, candles[i].x, candles[i].y, candles[i].z + CM(12),
                   lrange(-250, 250), lrange(-250, 250), lrange(500, 950),
                   lrange(45, 75), 14, 0x555, 0);
        }
      }
    }
    mote_gust = 110;
    curtain_gust = 110;
    for (int i = 0; i < MOTES_MAX; ++i){
      if (motes[i].kind == MK_MOTE || motes[i].kind == MK_DUST){
        motes[i].vx += lrange(-900, 900);
        motes[i].vy += lrange(-900, 900);
        motes[i].vz += lrange(200, 700);
      }
    }
    if (marble.state == 1 || marble.state == 2) marble.state = 3;
  } else if (sign == SIGN_SLEEP){
    /* SLEEP lets Wood glow-worms fall dark, closes cat eyes, and stops House clock ticking! */
    worms_dark = 600;
    if (cat_state == 1){
      cat_state = 2;
      cat_timer = 0;
    }
    for (int i = 0; i < n_clocks; ++i){
      if (fx_near_hypot(clocks[i].x - x, clocks[i].y - y) < M(16) ||
          fx_near_hypot(clocks[i].x - pl.m.x, clocks[i].y - pl.m.y) < M(16)){
        clock_hush = 900;
        sound_at(SFX_SLEEP_HUSH, clocks[i].x, clocks[i].y, clocks[i].z, 110);
        for (int k = 0; k < 3; ++k){
          mote_add(MK_DUST, clocks[i].x + lrange(-CM(40), CM(40)), clocks[i].y + lrange(-CM(40), CM(40)),
                   clocks[i].z + CM(120), 0, 0, -280, 60, 7, 0x567, 0);
        }
      }
    }
  } else if (sign == SIGN_HELLO){
    /* HELLO makes the stone mouse look straight at you, ripples glow-worms, shyly calls marble back! */
    if (mouse.state == 1 || mouse.state == 2){
      mouse.state = 4;
      mouse.timer = 0;
      mouse.yaw = fx_atan2(pl.m.y - mouse.y, pl.m.x - mouse.x);
      sound_at(SFX_DOG_CLAW, mouse.x, mouse.y, mouse.z, 55);
    }
    worms_ripple = 120;
    worms_dark = 0;
    if (marble.state == 2) marble.state = 3;
    if (cat_state == 1){
      cat_state = 2;
      cat_timer = 0;
    }
  }
}

/* ---- Per-region lightweight tick updaters ---- */

static void tick_motes(void){
  for (int i = 0; i < MOTES_MAX; ++i){
    struct Mote* m = &motes[i];
    if (m->kind == MK_NONE) continue;
    m->life -= 1;
    if (m->life <= 0){
      m->kind = MK_NONE;
      continue;
    }
    if (m->kind == MK_DROP){
      m->vz -= 180;
      m->z += m->vz;
      int wz = FROM_UNITS(m->target_z);
      if (m->z <= wz){
        /* Turn into a delicate puddle splash ring + quiet drop sound! */
        m->kind = MK_RING;
        m->z = wz + CM(3);
        m->life = 26;
        m->whole = 26;
        m->size = 16;
        m->colour = 0xCA7;
        m->vx = m->vy = m->vz = 0;
        sound_at(SFX_STEP_WATER, m->x, m->y, m->z, 44);
      }
      continue;
    }
    if (m->kind == MK_RING){
      m->size += 4;
      continue;
    }
    if (m->kind == MK_DUST){
      m->vz = fx_max(m->vz - 12, -1100);
    } else if (m->kind == MK_SMOKE){
      m->vx += fx_sin(g_ticks * 420 + i * 9000) >> 9;
      m->vy += fx_cos(g_ticks * 380 + i * 7000) >> 9;
    } else if (m->kind == MK_MOTE || m->kind == MK_LEAF){
      m->vx = m->vx * 15 / 16 + (fx_sin(g_ticks * 190 + i * 11000) >> 10);
      m->vy = m->vy * 15 / 16 + (fx_cos(g_ticks * 170 + i * 8000) >> 10);
    }
    m->x += m->vx;
    m->y += m->vy;
    m->z += m->vz;
  }
}

/* 1. Workings: lamp moths, ceiling drops into puddles, beam dust, and the stone mouse. */
static void tick_mine(int hush){
  /* Track freshly lit lamps -> attract moths after ~2.5 seconds, disperse when dark! */
  for (int i = 0; i < n_lamps; ++i){
    int ti = lamps[i].aux;
    int on = ti >= 0 && items[ti].state == 1;
    if (on){
      if (lamp_lit_age[i] < 1000) lamp_lit_age[i] += 1;
      if (!hush && lamp_lit_age[i] == 150 && from_pl(lamps[i].x, lamps[i].y, lamps[i].z) < M(18)){
        moth_lamp_x = lamps[i].x;
        moth_lamp_y = lamps[i].y;
        moth_lamp_z = lamps[i].z;
        moth_lamp_t = 420;
      }
    } else {
      if (lamp_lit_age[i] > 0 && fx_near_hypot(lamps[i].x - moth_lamp_x, lamps[i].y - moth_lamp_y) < M(2)){
        moth_lamp_t = 0;
      }
      lamp_lit_age[i] = 0;
    }
  }
  /* Also occasionally orbit any nearby already-lit lamp if quiet. */
  if (!hush && moth_lamp_t <= 0 && (g_ticks & 127) == 0 && lrand(3) == 0){
    for (int i = 0; i < n_lamps; ++i){
      int ti = lamps[i].aux;
      if (ti >= 0 && items[ti].state == 1 && from_pl(lamps[i].x, lamps[i].y, lamps[i].z) < M(14)){
        moth_lamp_x = lamps[i].x;
        moth_lamp_y = lamps[i].y;
        moth_lamp_z = lamps[i].z;
        moth_lamp_t = 360;
        break;
      }
    }
  }
  if (moth_lamp_t > 0){
    moth_lamp_t -= 1;
    for (int i = 0; i < MOTHS_MAX; ++i){
      if (!moths[i].active && !hush && lrand(24) == 0){
        moths[i].active = 1;
        moths[i].anchor_x = moth_lamp_x;
        moths[i].anchor_y = moth_lamp_y;
        moths[i].anchor_z = moth_lamp_z;
        moths[i].ang = lrand(65536);
        moths[i].rad = lrange(CM(24), CM(65));
        moths[i].phase = lrand(65536);
        moths[i].life = lrange(220, 400);
      }
    }
  }
  for (int i = 0; i < MOTHS_MAX; ++i){
    if (!moths[i].active) continue;
    moths[i].ang = (moths[i].ang + 740 + (i * 130)) & ANGLE_MASK;
    moths[i].phase = (moths[i].phase + 2900) & ANGLE_MASK;
    moths[i].life -= 1;
    if (moth_lamp_t <= 0) moths[i].rad += 520;  /* drift away when lamp goes out */
    if (moths[i].life <= 0 || moths[i].rad > M(4)) moths[i].active = 0;
  }

  /* Drops falling from the real rock ceiling above a puddle, with a splash ring and sound. */
  if (!hush && n_waters > 0 && (g_ticks % 42 == 0) && lrand(3) == 0){
    int k = lrand(n_waters);
    struct Spot* w = &waters[k];
    if (from_pl(w->x, w->y, w->z) < M(18)){
      int dx = lrange(-CM(120), CM(120));
      int dy = lrange(-CM(120), CM(120));
      int from[3];
      int to[3];
      struct Sweep s;
      from[0] = to[0] = w->x + dx;
      from[1] = to[1] = w->y + dy;
      from[2] = w->z + CM(25);
      to[2] = w->z + M(9);
      clip_ray(&s, from, to, CLIP_WORLD);
      int cz = s.hit ? s.z - CM(8) : w->z + CM(340);
      if (cz > w->z + M(1)){
        mote_add(MK_DROP, from[0], from[1], cz, 0, 0, -160, 110, 6, 0xDA8, (short)(w->z >> 8));
      }
    }
  }

  /* Dust trickling from beams when a cart/wheel rolls by or something heavy steps nearby/above. */
  int shake_x = pl.m.x;
  int shake_y = pl.m.y;
  int shake_z = pl.m.z;
  int trickle = pl.lag < -4500;
  for (int i = 0; i < LOOSE_MAX && !trickle; ++i){
    struct Loose* b = &loose[i];
    if (!b->kind || (b->kind != LOOSE_CART && b->kind != LOOSE_WHEEL)) continue;
    if (fx_near_hypot(b->vx, b->vy) > 900 && from_pl(b->x, b->y, b->z) < M(20)){
      trickle = 1;
      shake_x = b->x;
      shake_y = b->y;
      shake_z = b->z;
    }
  }
  for (int i = 0; i < BEASTS_MAX && !trickle; ++i){
    struct Beast* b = &beasts[i];
    if (b->kind != BEAST_BIGDOG && b->kind != BEAST_DOG) continue;
    if (fx_near_hypot(b->m.vx, b->m.vy) > 1400 && from_pl(b->m.x, b->m.y, b->m.z) < M(22)){
      trickle = 1;
      shake_x = pl.m.x;
      shake_y = pl.m.y;
      shake_z = pl.m.z;
    }
  }
  if (!hush && (trickle || ((g_ticks % 90 == 0) && lrand(4) == 0))){
    if (g_ticks % 6 == 0){
      mote_add(MK_DUST, shake_x + lrange(-CM(160), CM(160)), shake_y + lrange(-CM(160), CM(160)),
               shake_z + CM(310), lrange(-60, 60), lrange(-60, 60), -340,
               lrange(55, 95), 6, 0x567, 0);
    }
  }

  /* Stone mouse: sits quietly at the edge of the light, gone when one looks twice! */
  if (mouse.cooldown > 0) mouse.cooldown -= 1;
  if (mouse.state == 0 && !hush && mouse.cooldown <= 0 && (g_ticks & 63) == 0 && lrand(3) == 0){
    /* Place on the real floor at the edge of a nearby lamp's light (5..14 m from player). */
    for (int i = 0; i < n_lamps; ++i){
      int d = from_pl(lamps[i].x, lamps[i].y, lamps[i].z);
      if (d < M(4) || d > M(15)) continue;
      int tx = lamps[i].x + lrange(-CM(210), CM(210));
      int ty = lamps[i].y + lrange(-CM(210), CM(210));
      int from[3];
      int to[3];
      struct Sweep s;
      from[0] = to[0] = tx;
      from[1] = to[1] = ty;
      from[2] = lamps[i].z;
      to[2] = lamps[i].z - M(5);
      clip_ray(&s, from, to, CLIP_WORLD);
      int tz = s.hit && s.n[2] > 10000 ? s.z : pl.m.z;
      int zq = region_zone(tx, ty, tz + CM(30), pl.zone, 0);
      if (zq >= 0){
        mouse.state = 1;
        mouse.x = tx;
        mouse.y = ty;
        mouse.z = tz;
        mouse.yaw = fx_atan2(pl.m.y - ty, pl.m.x - tx);
        mouse.zone = zq;
        mouse.timer = 0;
        mouse.looked = 0;
        mouse.away = 0;
        break;
      }
    }
  } else if (mouse.state > 0){
    mouse.timer += 1;
    int dx = mouse.x - pl.m.x;
    int dy = mouse.y - pl.m.y;
    int far = fx_near_hypot(dx, dy);
    int ang = fx_abs(fx_turn(pl.yaw, fx_atan2(dy, dx)));
    if (mouse.state == 1){
      if (ang < 4800 && far < M(16)) mouse.looked = 1;
      else if (mouse.looked && ang > 7200) mouse.away += 1;
      /* Looked once, looked away, now looking a second time -> gone! */
      if ((mouse.looked && mouse.away > 12 && ang < 5500) || far < CM(360) || mouse.timer > 600){
        mouse.state = 3;
        mouse.timer = 0;
        mouse.yaw = (fx_atan2(dy, dx) + ANGLE_QUARTER) & ANGLE_MASK;
        sound_at(SFX_DOG_CLAW, mouse.x, mouse.y, mouse.z, 46);
      }
    } else if (mouse.state == 4){
      /* Answered HELLO: gazes curiously back for ~1.4 s, then darts off. */
      mouse.yaw = fx_atan2(pl.m.y - mouse.y, pl.m.x - mouse.x);
      if (mouse.timer > 84){
        mouse.state = 3;
        mouse.timer = 0;
        mouse.yaw = (mouse.yaw + ANGLE_QUARTER) & ANGLE_MASK;
      }
    } else if (mouse.state == 3){
      mouse.x += BYDIR(3600, fx_cos(mouse.yaw));
      mouse.y += BYDIR(3600, fx_sin(mouse.yaw));
      if (mouse.timer > 24){
        mouse.state = 0;
        mouse.cooldown = 420;
      }
    }
  }
}

/* 2. Halls: leaning candle flames & smoke, rose-window motes, self-turning pages, banners. */
static void tick_halls(int hush){
  int pspd = fx_near_hypot(pl.m.vx, pl.m.vy);
  /* Candles: running past leans the flame and draws a wisp of smoke. */
  for (int i = 0; i < n_candles; ++i){
    if (candle_out[i] > 0) candle_out[i] -= 1;
    if (candle_lean[i] > 0) candle_lean[i] -= 1;
    if (candle_out[i] > 0) continue;
    if (pspd > 2400 && from_pl(candles[i].x, candles[i].y, candles[i].z) < CM(360)){
      candle_lean[i] = 48;
      candle_dx[i] = (short)fx_clamp(pl.m.vx >> 4, -400, 400);
      candle_dy[i] = (short)fx_clamp(pl.m.vy >> 4, -400, 400);
      if ((g_ticks & 7) == (i & 7)){
        mote_add(MK_SMOKE, candles[i].x, candles[i].y, candles[i].z + CM(14),
                 pl.m.vx / 6, pl.m.vy / 6, 480, 56, 12, 0x555, 0);
      }
    }
  }

  /* Motes drifting in the angled shaft of light beneath rose windows. */
  if (mote_gust > 0) mote_gust -= 1;
  if (!hush && n_roses > 0 && (g_ticks % 12 == 0)){
    for (int i = 0; i < n_roses; ++i){
      if (from_pl(roses[i].x, roses[i].y, roses[i].z) < M(28)){
        int fwd = lrange(CM(80), M(6));
        int mx = roses[i].x + BYDIR(fwd, roses[i].nx) + lrange(-CM(220), CM(220));
        int my = roses[i].y + BYDIR(fwd, roses[i].ny) + lrange(-CM(220), CM(220));
        int mz = roses[i].z - lrange(CM(140), CM(620));
        mote_add(MK_MOTE, mx, my, mz,
                 lrange(-70, 70), lrange(-70, 70), lrange(-55, 35),
                 lrange(120, 180), lrange(10, 12), lrand(2) ? 0x9AD : 0xABE, 0);
        break;
      }
    }
  }

  /* Book page turning by itself on a desk when player is near. */
  if (page_t > 0){
    page_t += 1;
    if (page_t > 32){
      page_t = 0;
      page_book = -1;
      page_wait = lrange(340, 620);
    }
  } else if (!hush && n_books > 0){
    if (page_wait > 0) page_wait -= 1;
    else {
      for (int i = 0; i < n_books; ++i){
        if (from_pl(books[i].x, books[i].y, books[i].z) < M(11)){
          page_book = i;
          page_t = 1;
          sound_at(SFX_PAGE_TURN, books[i].x, books[i].y, books[i].z, 54);
          break;
        }
      }
      if (page_book < 0) page_wait = 90;
    }
  }

  /* Banners/cloth drifting slightly when one runs past. */
  for (int i = 0; i < n_curtains; ++i){
    if (curtain_sway[i] > 0) curtain_sway[i] -= 1;
    if (pspd > 2400 && from_pl(curtains[i].x, curtains[i].y, curtains[i].z) < M(9)){
      curtain_sway[i] = 72;
      if ((g_ticks & 15) == (i & 15)){
        mote_add(MK_MOTE, curtains[i].x + lrange(-CM(50), CM(50)), curtains[i].y + lrange(-CM(50), CM(50)),
                 curtains[i].z - CM(60), pl.m.vx / 7, pl.m.vy / 7, 120, 46, 8, 0x877, 0);
      }
    }
  }
}

/* 3. Sea: small light-fish in troughs fleeing feet, tide foam sparks, waterfall spray, distant bell. */
static void tick_sea(int hush){
  int tide_u = st.own[REGION_SEA * 16 + 1];
  int tide_shift = FROM_UNITS(tide_u);

  /* Light-fish in discovered water troughs (track moving tide surface dynamically). */
  if (!hush && n_waters > 0 && (g_ticks & 31) == 0){
    for (int i = 0; i < LFIL_MAX; ++i){
      if (lfish[i].active) continue;
      for (int w = 0; w < n_waters; ++w){
        int wz = waters[w].z + tide_shift;
        if (from_pl(waters[w].x, waters[w].y, wz) < M(24)){
          lfish[i].active = 1;
          lfish[i].home_w = w;
          lfish[i].home_x = waters[w].x + lrange(-CM(220), CM(220));
          lfish[i].home_y = waters[w].y + lrange(-CM(220), CM(220));
          lfish[i].x = lfish[i].home_x;
          lfish[i].y = lfish[i].home_y;
          lfish[i].z = wz - CM(12);
          lfish[i].vx = lrange(-400, 400);
          lfish[i].vy = lrange(-400, 400);
          lfish[i].flee = 0;
          break;
        }
      }
      break;
    }
  }
  for (int i = 0; i < LFIL_MAX; ++i){
    struct LightFish* f = &lfish[i];
    if (!f->active) continue;
    int dx = f->x - pl.m.x;
    int dy = f->y - pl.m.y;
    int far = fx_near_hypot(dx, dy);
    if (far > M(30)){
      f->active = 0;
      continue;
    }
    if (far < M(6)){
      int away = fx_atan2(dy, dx);
      f->vx += (BYDIR(2600, fx_cos(away)) - f->vx) / 4;
      f->vy += (BYDIR(2600, fx_sin(away)) - f->vy) / 4;
      f->flee = 45;
    } else {
      if (f->flee > 0) f->flee -= 1;
      int ang = (g_ticks * 260 + i * 16384) & ANGLE_MASK;
      int tx = f->home_x + BYDIR(CM(110), fx_cos(ang));
      int ty = f->home_y + BYDIR(CM(110), fx_sin(ang));
      f->vx += ((tx - f->x) / 32 - f->vx) / 8;
      f->vy += ((ty - f->y) / 32 - f->vy) / 8;
    }
    f->x += f->vx;
    f->y += f->vy;
    int base_z = (f->home_w >= 0 && f->home_w < n_waters ? waters[f->home_w].z : 0) + tide_shift - CM(12);
    f->z = base_z + (fx_sin(g_ticks * 520 + i * 9000) >> 6);
  }

  /* Foam sparks when the tide moves! */
  if (tide_u != sea_prev_tide && n_waters > 0 && (g_ticks % 4 == 0)){
    int k = lrand(n_waters);
    struct Spot* w = &waters[k];
    if (from_pl(w->x, w->y, w->z + tide_shift) < M(26)){
      mote_add(MK_FOAM, w->x + lrange(-CM(260), CM(260)), w->y + lrange(-CM(260), CM(260)),
               w->z + tide_shift + CM(6), lrange(-300, 300), lrange(-300, 300), lrange(120, 340),
               lrange(30, 50), 10, 0xFED, 0);
    }
  }
  sea_prev_tide = tide_u;

  /* Mist spray at waterfalls. */
  if (!hush && n_falls > 0 && (g_ticks % 12 == 0)){
    for (int i = 0; i < n_falls; ++i){
      if (from_pl(falls[i].x, falls[i].y, falls[i].z) < M(28)){
        mote_add(MK_MOTE, falls[i].x + lrange(-CM(120), CM(120)), falls[i].y + lrange(-CM(120), CM(120)),
                 falls[i].z - CM(120), lrange(-220, 220), lrange(-220, 220), lrange(180, 460),
                 lrange(40, 70), 16, 0xCB9, 0);
        break;
      }
    }
  }

  /* A faint bell ringing far out across the sea. */
  if (!hush){
    if (sea_bell_wait > 0) sea_bell_wait -= 1;
    else {
      audio_effect(SFX_BELL, 34);
      sea_bell_wait = lrange(1100, 1900);
    }
  }
}

/* 4. Wood: night glow-worms & traveling wind rustle; day sunlit pollen & two folded butterflies. */
static void tick_wood(int hush){
  int is_day = st.own[REGION_WOOD * 16 + 2] != 0;
  if (worms_dark > 0) worms_dark -= 1;
  if (worms_ripple > 0) worms_ripple -= 1;

  if (!is_day){
    /* Night: re-cluster worms near the player when walking across the valley. */
    if (!hush && (g_ticks & 63) == 0){
      int any_near = 0;
      for (int i = 0; i < n_worms; ++i){
        if (from_pl(worms[i].x, worms[i].y, worms[i].z) < M(22)){
          any_near = 1;
          break;
        }
      }
      if (!any_near) wood_cluster_worms();
    }
    /* Loud running, landing, or casting startles glow-worms into darkness. */
    int loud = fx_near_hypot(pl.m.vx, pl.m.vy) > 3800 || pl.lag < -6000 || pl.spark_wait > 8;
    if (loud || hush) worms_dark = fx_max(worms_dark, 240);
    bfly[0].active = bfly[1].active = 0;
  } else {
    /* Day: drifting golden pollen + two butterflies made of a fold! */
    if (!hush && (g_ticks % 16 == 0)){
      mote_add(MK_MOTE,
               pl.m.x + lrange(-M(7), M(7)),
               pl.m.y + lrange(-M(7), M(7)),
               pl.m.z + lrange(CM(80), CM(340)),
               lrange(80, 260), lrange(-80, 120), lrange(-50, 70),
               lrange(90, 150), 7, lrand(2) ? 0x5CE : 0x7DF, 0);
    }
    if (!hush && !bfly[0].active && (g_ticks & 63) == 0){
      int ahead_x = pl.m.x + BYDIR(M(5), fx_cos(pl.yaw));
      int ahead_y = pl.m.y + BYDIR(M(5), fx_sin(pl.yaw));
      for (int i = 0; i < 2; ++i){
        bfly[i].active = 1;
        bfly[i].x = ahead_x + (i ? CM(55) : -CM(55));
        bfly[i].y = ahead_y;
        bfly[i].z = pl.m.z + CM(165) + i * CM(25);
        bfly[i].phase = i * 32768;
        bfly[i].zone = pl.zone;
      }
    }
    for (int i = 0; i < 2; ++i){
      if (!bfly[i].active) continue;
      bfly[i].phase = (bfly[i].phase + 420 + i * 70) & ANGLE_MASK;
      int cx = pl.m.x + BYDIR(CM(420), fx_cos(pl.yaw)) + BYDIR(CM(140), fx_cos(bfly[i].phase));
      int cy = pl.m.y + BYDIR(CM(420), fx_sin(pl.yaw)) + BYDIR(CM(110), fx_sin(bfly[i].phase * 2));
      int cz = pl.m.z + CM(165) + (fx_sin(bfly[i].phase * 3) >> 3);
      int vx = (cx - bfly[i].x) / 20;
      int vy = (cy - bfly[i].y) / 20;
      bfly[i].x += vx;
      bfly[i].y += vy;
      bfly[i].z += (cz - bfly[i].z) / 14;
      if (fx_near_hypot(vx, vy) > 40) bfly[i].yaw = fx_atan2(vy, vx);
      bfly[i].zone = pl.zone;
    }
  }

  /* Traveling wind rustling trees/hands in turn so you hear it approach and pass through. */
  if (wind_t > 0){
    wind_t += 1;
    wind_x += wind_dx;
    wind_y += wind_dy;
    if ((wind_t & 3) == 0){
      for (int i = 0; i < BEASTS_MAX; ++i){
        if (beasts[i].kind != BEAST_TREE || (wind_hit_mask >> (i & 31) & 1)) continue;
        if (fx_near_hypot(beasts[i].m.x - wind_x, beasts[i].m.y - wind_y) < M(7)){
          wind_hit_mask |= 1 << (i & 31);
          sound_at(SFX_TREE_SWAY, beasts[i].m.x, beasts[i].m.y, beasts[i].m.z + M(4), 78);
          for (int k = 0; k < 2; ++k){
            mote_add(MK_LEAF, beasts[i].m.x + lrange(-CM(110), CM(110)), beasts[i].m.y + lrange(-CM(110), CM(110)),
                     beasts[i].m.z + CM(360), wind_dx / 4, wind_dy / 4, -220, 70, 7, is_day ? 0x69B : 0x768, 0);
          }
        }
      }
    }
    if (wind_t > 180){
      wind_t = 0;
      wind_wait = lrange(650, 1200);
    }
  } else if (!hush){
    if (wind_wait > 0) wind_wait -= 1;
    else {
      int ang = lrand(65536);
      wind_dx = BYDIR(CM(22), fx_cos(ang));
      wind_dy = BYDIR(CM(22), fx_sin(ang));
      wind_x = pl.m.x - wind_dx * 85;
      wind_y = pl.m.y - wind_dy * 85;
      wind_hit_mask = 0;
      wind_t = 1;
    }
  }
}

/* 5. House: breathing curtain, dust under closed door, shy rolling marble, clock SLEEP hush. */
static void tick_house(int hush){
  if (curtain_gust > 0) curtain_gust -= 1;
  if (clock_hush > 0) clock_hush -= 1;

  /* Dust drifting out from under a closed door as quiet footsteps pass behind it. */
  if (door_step_t > 0 && door_step_idx >= 0){
    door_step_t += 1;
    struct Spot* d = &doors[door_step_idx];
    if (door_step_t == 12 || door_step_t == 34 || door_step_t == 56){
      sound_at(SFX_STEP_WOOD, d->x, d->y, d->z, 44);
      for (int k = 0; k < 2; ++k){
        mote_add(MK_DUST, d->x + lrange(-CM(45), CM(45)), d->y + lrange(-CM(45), CM(45)),
                 d->z + CM(8), lrange(-220, 220), lrange(-220, 220), 60, 48, 8, 0x567, 0);
      }
    }
    if (door_step_t > 76){
      door_step_t = 0;
      door_step_idx = -1;
      door_step_wait = lrange(480, 900);
    }
  } else if (!hush && n_doors > 0){
    if (door_step_wait > 0) door_step_wait -= 1;
    else {
      for (int i = 0; i < n_doors; ++i){
        int ti = doors[i].aux;
        if (ti >= 0 && items[ti].p[0] == 0 && from_pl(doors[i].x, doors[i].y, doors[i].z) < M(11)){
          door_step_idx = i;
          door_step_t = 1;
          break;
        }
      }
      if (door_step_idx < 0) door_step_wait = 120;
    }
  }

  /* A marble that rolls out of the dark, stops to listen, and rolls back! */
  if (marble.state == 0 && !hush){
    if (marble.wait > 0) marble.wait -= 1;
    else if (pl.m.ground && (g_ticks & 31) == 0 && lrand(3) == 0){
      /* Spawn off to one side ahead of the player on the same floor plane. */
      int side = lrand(2) ? ANGLE_QUARTER : -ANGLE_QUARTER;
      int sx = pl.m.x + BYDIR(M(5), fx_cos(pl.yaw)) + BYDIR(CM(240), fx_cos(pl.yaw + side));
      int sy = pl.m.y + BYDIR(M(5), fx_sin(pl.yaw)) + BYDIR(CM(240), fx_sin(pl.yaw + side));
      int zq = region_zone(sx, sy, pl.m.z + CM(40), pl.zone, 0);
      if (zq >= 0){
        marble.state = 1;
        marble.home_x = sx;
        marble.home_y = sy;
        marble.x = sx;
        marble.y = sy;
        marble.z = pl.m.z;
        int ang = (pl.yaw - side) & ANGLE_MASK;
        marble.dx = BYDIR(1150, fx_cos(ang));
        marble.dy = BYDIR(1150, fx_sin(ang));
        marble.roll = 0;
        marble.zone = zq;
        marble.timer = 0;
        sound_at(SFX_WHEEL_ROLL, sx, sy, pl.m.z, 38);
      }
    }
  } else if (marble.state > 0){
    marble.timer += 1;
    if (marble.state == 1){
      int slow = fx_max(16 - marble.timer / 6, 4);
      marble.x += marble.dx * slow / 16;
      marble.y += marble.dy * slow / 16;
      marble.roll += slow * 140;
      if (marble.timer > 72){
        marble.state = 2;
        marble.timer = 0;
      }
    } else if (marble.state == 2){
      if (marble.timer > 105 || from_pl(marble.x, marble.y, marble.z) < CM(240)){
        marble.state = 3;
        marble.timer = 0;
        sound_at(SFX_WHEEL_ROLL, marble.x, marble.y, marble.z, 34);
      }
    } else if (marble.state == 3){
      marble.x -= marble.dx;
      marble.y -= marble.dy;
      marble.roll -= 1600;
      if (marble.timer > 60 || fx_near_hypot(marble.x - marble.home_x, marble.y - marble.home_y) < CM(35)){
        marble.state = 0;
        marble.wait = lrange(600, 1100);
      }
    }
  }
}

/* 6. Shaft & Home: falling stone grit + cat's two amber eyes on a wall in the rain that close. */
static void tick_shaft_home(int hush){
  /* Endless quiet grit falling down the shaft inside the player's view. */
  if (st.region == REGION_SHAFT && !hush && (g_ticks % 10 == 0)){
    int ang = (pl.yaw + lrange(-12000, 12000)) & ANGLE_MASK;
    int r = lrange(CM(160), CM(480));
    mote_add(MK_DUST, pl.m.x + BYDIR(r, fx_cos(ang)), pl.m.y + BYDIR(r, fx_sin(ang)),
             pl.m.z + lrange(CM(240), M(6)), 0, 0, -lrange(1200, 2100),
             lrange(75, 130), 7, 0x789, 0);
    if (lrand(26) == 0) sound_at(SFX_STEP_GRAVEL, pl.m.x, pl.m.y, pl.m.z + M(2), 34);
  }

  /* Home at night in the rain: a small black cat perched on top of a wall, crate, or step. */
  if (st.region == REGION_HOME && !ending_morning()){
    int outside = !(pl.m.x > CM(-510) && pl.m.x < CM(610) && pl.m.y > CM(-510) && pl.m.y < CM(1020));
    if (cat_state == 0 && !hush && outside){
      if (cat_wait > 0) cat_wait -= 1;
      else if ((g_ticks & 15) == 0){
        int found = 0;
        /* First prefer an outdoor crate or barrel ahead in the rain. */
        for (int p = 0; p < n_perches && !found; ++p){
          int d = from_pl(perches[p].x, perches[p].y, perches[p].z);
          if (d < CM(260) || d > M(12)) continue;
          int dyaw = fx_abs(fx_turn(pl.yaw, fx_atan2(perches[p].y - pl.m.y, perches[p].x - pl.m.x)));
          if (dyaw > 9500) continue;
          cat_state = 1;
          cat_x = perches[p].x;
          cat_y = perches[p].y;
          cat_z = perches[p].z;
          cat_yaw = fx_atan2(pl.m.y - cat_y, pl.m.x - cat_x);
          cat_zone = perches[p].zone;
          cat_timer = 0;
          cat_gaze = 0;
          found = 1;
        }
        /* Otherwise probe rays for a real flat horizontal stone wall top or step (never mid-fence). */
        static short probe[5] = {0, 3400, -3400, 6800, -6800};
        int eye[3];
        int to[3];
        struct Sweep s;
        player_eye(eye);
        int start = lrand(5);
        for (int p = 0; p < 5 && !found; ++p){
          int ang = (pl.yaw + probe[(start + p) % 5]) & ANGLE_MASK;
          to[0] = eye[0] + BYDIR(M(11), fx_cos(ang));
          to[1] = eye[1] + BYDIR(M(11), fx_sin(ang));
          to[2] = eye[2] - CM(35);
          clip_ray(&s, eye, to, CLIP_BODY);
          if (!s.hit || from_pl(s.x, s.y, s.z) < CM(260)) continue;
          /* Step slightly inward onto the wall/step coping and probe straight down for its flat top. */
          int px = s.x - BYDIR(CM(12), s.n[0]);
          int py = s.y - BYDIR(CM(12), s.n[1]);
          int down0[3];
          int down1[3];
          struct Sweep top;
          down0[0] = down1[0] = px;
          down0[1] = down1[1] = py;
          down0[2] = pl.m.z + CM(220);
          down1[2] = pl.m.z + CM(18);
          clip_ray(&top, down0, down1, CLIP_BODY);
          if (!top.hit || top.n[2] < 14000) continue;
          if (top.z < pl.m.z + CM(22) || top.z > pl.m.z + CM(195)) continue;
          /* Confirm open air above the perch (not inside a wall or under a low lintel). */
          int up0[3];
          int up1[3];
          struct Sweep head;
          up0[0] = up1[0] = px;
          up0[1] = up1[1] = py;
          up0[2] = top.z + CM(10);
          up1[2] = top.z + CM(65);
          clip_ray(&head, up0, up1, CLIP_BODY);
          if (head.hit) continue;
          int zq = region_zone(px, py, top.z + CM(30), pl.zone, 0);
          if (zq < 0) continue;
          cat_state = 1;
          cat_x = px;
          cat_y = py;
          cat_z = top.z;
          cat_yaw = fx_atan2(pl.m.y - py, pl.m.x - px);
          cat_zone = zq;
          cat_timer = 0;
          cat_gaze = 0;
          found = 1;
        }
        if (!found) cat_wait = 45;
      }
    } else if (cat_state == 1){
      cat_timer += 1;
      int dx = cat_x - pl.m.x;
      int dy = cat_y - pl.m.y;
      int ang = fx_abs(fx_turn(pl.yaw, fx_atan2(dy, dx)));
      if (ang < 4800) cat_gaze += 1;
      if (cat_gaze > 75 || cat_timer > 420 || from_pl(cat_x, cat_y, cat_z) < CM(250)){
        cat_state = 2;
        cat_timer = 0;
      }
    } else if (cat_state == 2){
      cat_timer += 1;
      if (cat_timer > 24){
        cat_state = 0;
        cat_wait = lrange(600, 1100);
      }
    }
  }
}

void life_tick(void){
  if (!g_region.head) return;
  int hush = great_awake();
  tick_motes();
  switch (st.region){
  case REGION_MINE:  tick_mine(hush); break;
  case REGION_HALLS: tick_halls(hush); break;
  case REGION_SEA:   tick_sea(hush); break;
  case REGION_WOOD:  tick_wood(hush); break;
  case REGION_HOUSE: tick_house(hush); break;
  case REGION_SHAFT:
  case REGION_HOME:  tick_shaft_home(hush); break;
  }
}

/* ---- Drawing (strictly <= 30 glows/strokes & <= 4 figures) ---- */

void life_draw(struct Frame* f){
  if (!g_region.head) return;
  budget_g = 0;
  budget_f = 0;

  /* 1. Draw active motes, drops, rings, dust, smoke, foam, leaves. */
  for (int i = 0; i < MOTES_MAX; ++i){
    struct Mote* m = &motes[i];
    if (m->kind == MK_NONE) continue;
    int fade = m->life < 16 ? m->life : (m->whole - m->life < 10 ? m->whole - m->life + 6 : 14);
    int col = dimmed_colour(m->colour, fx_clamp(fade, 2, 15));
    if (m->kind == MK_DROP){
      life_stroke(f, m->x, m->y, m->z + CM(14), m->x, m->y, m->z, 2, col);
      continue;
    }
    if (m->kind == MK_DUST && st.region == REGION_SHAFT){
      life_stroke(f, m->x, m->y, m->z + CM(12), m->x, m->y, m->z, 2, col | STROKE_COVERS);
      continue;
    }
    int gkind = m->kind == MK_RING ? GLOW_RING :
                m->kind == MK_DUST || m->kind == MK_LEAF ? GLOW_DUST : GLOW_ROUND;
    life_glow(f, m->x, m->y, m->z, m->size, col, gkind);
  }

  /* 2. Workings: moths + stone mouse. */
  if (st.region == REGION_MINE){
    for (int i = 0; i < MOTHS_MAX; ++i){
      if (!moths[i].active) continue;
      int mx = moths[i].anchor_x + BYDIR(moths[i].rad, fx_cos(moths[i].ang));
      int my = moths[i].anchor_y + BYDIR(moths[i].rad, fx_sin(moths[i].ang));
      int mz = moths[i].anchor_z + (fx_sin(moths[i].phase) >> 4);
      int flap = (fx_sin(moths[i].phase * 3) > 0) ? 11 : 7;
      life_glow(f, mx, my, mz, flap, i & 1 ? 0x9BE : 0x7AC, GLOW_ROUND);
    }
    if (mouse.state > 0){
      int anim = mouse.state == 3 ? DOG_RUN : mouse.state == 4 ? DOG_SIT : DOG_CROUCH;
      struct FigureDraw* d = life_fig(f, FIG_DOG, anim, mouse.timer, mouse.x, mouse.y, mouse.z, mouse.yaw, mouse.zone);
      if (d){
        d->scale = 52;
        d->look = LOOK_TINTED;
        d->much = 120;
        d->tint = 210u << 1 | 220u << 11 | 240u << 21;
      }
    }
  }

  /* 3. Halls: leaning candle flames, self-turning book page, swaying cloth banners. */
  if (st.region == REGION_HALLS){
    for (int i = 0; i < n_candles; ++i){
      if (candle_out[i] > 0 || from_pl(candles[i].x, candles[i].y, candles[i].z) > M(14)) continue;
      if (candle_lean[i] > 0){
        int lx = candles[i].x + candle_dx[i] * candle_lean[i];
        int ly = candles[i].y + candle_dy[i] * candle_lean[i];
        int lz = candles[i].z + CM(18);
        life_stroke(f, candles[i].x, candles[i].y, candles[i].z + CM(6), lx, ly, lz, 4, 0x28D);
        life_glow(f, lx, ly, lz, 10, 0x3AF, GLOW_ROUND);
      }
    }
    if (page_t > 0 && page_book >= 0 && page_book < n_books){
      struct Spot* b = &books[page_book];
      int ang = page_t * ANGLE_HALF / 32;
      int rx = -fx_sin(b->aux);
      int ry = fx_cos(b->aux);
      int fx = fx_cos(b->aux);
      int fy = fx_sin(b->aux);
      int ox = BYDIR(BYDIR(CM(22), fx_cos(ang)), rx);
      int oy = BYDIR(BYDIR(CM(22), fx_cos(ang)), ry);
      int oz = BYDIR(CM(22), fx_sin(ang));
      int dx = BYDIR(CM(14), fx);
      int dy = BYDIR(CM(14), fy);
      life_stroke(f, b->x - dx, b->y - dy, b->z, b->x - dx + ox, b->y - dy + oy, b->z + oz, 4, 0xABD | STROKE_COVERS);
      life_stroke(f, b->x + dx, b->y + dy, b->z, b->x + dx + ox, b->y + dy + oy, b->z + oz, 4, 0xABD | STROKE_COVERS);
    }
    for (int i = 0; i < n_curtains; ++i){
      if (curtain_sway[i] <= 0 || from_pl(curtains[i].x, curtains[i].y, curtains[i].z) > M(16)) continue;
      int puff = (fx_sin(g_ticks * 700 + i * 7000) * curtain_sway[i]) >> 9;
      int cx = curtains[i].x + BYDIR(CM(8), curtains[i].nx);
      int cy = curtains[i].y + BYDIR(CM(8), curtains[i].ny);
      int cz = curtains[i].z;
      int bx = cx + BYDIR(puff, curtains[i].nx);
      int by = cy + BYDIR(puff, curtains[i].ny);
      life_stroke(f, cx, cy, cz + CM(110), bx, by, cz - CM(110), 10, 0x532 | STROKE_COVERS);
      break;
    }
  }

  /* 4. Sea: small fish of light in troughs. */
  if (st.region == REGION_SEA){
    for (int i = 0; i < LFIL_MAX; ++i){
      struct LightFish* lf = &lfish[i];
      if (!lf->active) continue;
      int tx = lf->x - lf->vx * 6;
      int ty = lf->y - lf->vy * 6;
      life_stroke(f, lf->x, lf->y, lf->z, tx, ty, lf->z, 4, 0xECA);
      life_glow(f, lf->x, lf->y, lf->z, 12, 0xFD9, GLOW_ROUND);
    }
  }

  /* 5. Wood: synchronized amber glow-worms at night, or two folded butterflies by day. */
  if (st.region == REGION_WOOD){
    int is_day = st.own[REGION_WOOD * 16 + 2] != 0;
    if (!is_day && worms_dark == 0){
      int sync = (fx_sin(g_ticks * 260) + 16384) >> 11;  /* 0..16 unison pulse */
      for (int i = 0; i < n_worms; ++i){
        if (from_pl(worms[i].x, worms[i].y, worms[i].z) > M(24)) continue;
        int rip = worms_ripple > 0 ? ((fx_sin(g_ticks * 900 + i * 7000) + 16384) >> 11) : sync;
        int k = fx_clamp(rip, 2, 14);
        life_glow(f, worms[i].x, worms[i].y, worms[i].z, 12 + k / 2, dimmed_colour(0x4AE, k), GLOW_ROUND);
      }
    } else if (is_day){
      for (int i = 0; i < 2; ++i){
        if (!bfly[i].active) continue;
        struct FigureDraw* d = life_fig(f, FIG_BIRD, BIRD_FLY, g_ticks * 2 + i * 9,
                                        bfly[i].x, bfly[i].y, bfly[i].z, bfly[i].yaw, bfly[i].zone);
        if (d){
          d->scale = 34;
          d->look = LOOK_TINTED;
          d->much = 210;
          d->tint = i == 0 ? (380u << 1 | 270u << 11 | 110u << 21) : (240u << 1 | 290u << 11 | 400u << 21);
        }
      }
    }
  }

  /* 6. House: breathing curtain fold & shy rolling marble. */
  if (st.region == REGION_HOUSE){
    for (int i = 0; i < n_curtains; ++i){
      if (from_pl(curtains[i].x, curtains[i].y, curtains[i].z) > M(14)) continue;
      int phase = fx_sin(g_ticks * 210 + i * 9000);
      int swell = ((phase + 16384) * CM(16)) >> 15;
      if (curtain_gust > 0) swell += ((fx_sin(g_ticks * 1100) + 16384) * CM(14)) >> 15;
      int tx = -curtains[i].ny;
      int ty = curtains[i].nx;
      for (int rib = -1; rib <= 1; ++rib){
        int sx = curtains[i].x + BYDIR(CM(16), curtains[i].nx) + BYDIR(rib * CM(36), tx);
        int sy = curtains[i].y + BYDIR(CM(16), curtains[i].ny) + BYDIR(rib * CM(36), ty);
        int bx = sx + BYDIR(swell, curtains[i].nx);
        int by = sy + BYDIR(swell, curtains[i].ny);
        life_stroke(f, sx, sy, curtains[i].z + CM(75), bx, by, curtains[i].z - CM(90), 10, (rib == 0 ? 0x435 : 0x324) | STROKE_COVERS);
      }
      break;
    }
    if (marble.state > 0){
      struct FigureDraw* d = life_fig(f, FIG_BALL, 0, 0, marble.x, marble.y, marble.z, 0, marble.zone);
      if (d){
        d->scale = 30;
        d->tip = (short)(marble.roll & ANGLE_MASK);
        d->look = LOOK_TINTED;
        d->much = 140;
        d->tint = 220u << 1 | 280u << 11 | 380u << 21;
      }
    }
  }

  /* 7. Home in the rain: small dark sitting cat on a wall/crate/step, with two amber eyes in its head. */
  if (st.region == REGION_HOME && cat_state > 0){
    struct FigureDraw* d = life_fig(f, FIG_DOG, DOG_SIT, 0, cat_x, cat_y, cat_z, cat_yaw, cat_zone);
    if (d){
      d->scale = 68;
      d->look = LOOK_TINTED;
      d->much = 242;
      d->tint = 14u << 1 | 16u << 11 | 22u << 21;
    }
    int k = cat_state == 2 ? fx_max(15 - cat_timer * 15 / 24, 0) : 15;
    if (k > 0){
      int fx = BYDIR(CM(11), fx_cos(cat_yaw));
      int fy = BYDIR(CM(11), fx_sin(cat_yaw));
      int ox = BYDIR(CM(4), -fx_sin(cat_yaw));
      int oy = BYDIR(CM(4), fx_cos(cat_yaw));
      int ez = cat_z + CM(27);
      int sz = cat_state == 2 ? fx_max(11 - cat_timer * 9 / 24, 2) : 11;
      life_glow(f, cat_x + fx - ox, cat_y + fy - oy, ez, sz, dimmed_colour(0x3BF, k), GLOW_ROUND);
      life_glow(f, cat_x + fx + ox, cat_y + fy + oy, ez, sz, dimmed_colour(0x3BF, k), GLOW_ROUND);
    }
  }
}
