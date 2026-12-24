/* The Mother of Moths and her hall of lanterns. Main process.
 *
 * The lanterns of the hall hang on chains from its roof, their glass wrapped in
 * silk. Fire burns the silk away, and then a lantern shines out. The Mother goes
 * to the brightest light in the hall (lure_find), clings below it and drinks:
 * what she drinks heals her and makes her grow, and what is dark she leaves. So
 * she comes, out of the dark and hungry, to the one lantern that has lost its
 * silk, and drinks it dark before she turns to Wick: the first thing that is
 * seen of her. She hangs her whole weight from a lantern she drinks from: hurt
 * her there, or hit the lantern, and it comes down on her, oil and all, and she
 * lies in the fire, open, for a while. That holds for the first lantern, too:
 * whoever comes back and knows it need not watch her drink. Between meals she
 * attacks. Red fire
 * stuck to a wall is a light too, which she gulps down in passing and is healed
 * a little by. Wick is a light as well: when nothing outshines him she comes for
 * him, with swoops and with gusts of her wings that blow flame off him unless he
 * holds on. In flight the dust of her wings takes most of a blow.
 * Hurt to two thirds she sheds scales that burn all at once and lets out her
 * brood; hurt to a quarter she forgets the lamps, her wings catch fire, the
 * lanterns that are left come down, and she rushes at him. When she falls the
 * hall burns around her, and one small moth comes out of the ashes.
 *
 * When she fights with all she has (game_bites) her blows come close on each
 * other, two swoops at a time in her second part; once a lantern has fallen on
 * her she shuns the one that he stands under; in her last quarter she makes one
 * great effort; and there is little oil on the floor to warm him. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "flame.h"
#include "mote.h"
#include "spit.h"
#include "sound.h"
#include "thing.h"
#include "teach.h"
#include "strata.h"
#include "stratum2.h"
#include "deep.h"
#include "rival.h"

/* ---- The hall ---- */

/* Where the hall is, in cells, from the arena of the fight; kept after the fight
 * ends, when play.arena is cleared, for the burning of the hall. */
static int hall_x0;
static int hall_y0;
static int hall_x1;
static int hall_y1;

/* What the Mother is doing: her states. */
#define MO_COMES 0                   /* down out of the dark */
#define MO_SEEKS 1                   /* to the brightest light in the hall */
#define MO_FEEDS 2                   /* clings below it and drinks */
#define MO_GUSTS 3
#define MO_SWOOPS 4
#define MO_SHEDS 5                   /* scales */
#define MO_BROODS 6
#define MO_FALLS 7                   /* a lantern fell on her: down she goes, and lies */
#define MO_RAGES 8
#define MO_STORMS 9                  /* her great effort: up under the roof, and along it, raining fire */

static struct Kind* lamp_kind;
static struct Kind* mother_kind;
static int mother;                   /* her number among the beasts while she lives, or -1 */
static int part_lantern;
static int part_link;
static int part_wing;
static int part_burnt;

/* The last gust: where it came from (1/256 cells), and how hard it still pushes
 * the chains of the lanterns, dying away. */
static int gust_x;
static int gust_push;

/* The player has bared a lantern, or been told that fire does it. */
static int told_lantern;

/* What is said of her drinking: as she begins, and once she has drunk a lantern
 * dark. They go as soon as one falls on her (game_learnt). */
static char* drink_hint = "She drinks. Hit her or the lantern now: it comes down on her.";
static char* drank_hint = "She heals while she drinks. Hit her or the lantern then, and it comes down on her.";

/* How many lanterns shine now: counted by hall_tick while she lives. */
static int lamps_bare;

/* The Mother, if she is alive. */
static struct Beast* mother_now(void){
  if (mother < 0 || beasts[mother].kind != mother_kind) return NULL;
  return &beasts[mother];
}

static int drinking(struct Beast* b);

/* Is she drinking from this lantern now? */
static int drunk_from(struct Beast* lamp){
  struct Beast* m = mother_now();
  return m && drinking(m) && m->c == LURE_HALL && m->d == beast_number(lamp);
}

int mother_drinks(void){
  struct Beast* m = mother_now();
  return m && m->state == MO_FEEDS;
}

/* Distance between two places in cells, roughly, for places far apart. */
static int cells_apart(int x0, int y0, int x1, int y1){
  int dx = num_clamp(x1 - x0, -400000, 400000) >> 4;
  int dy = num_clamp(y1 - y0, -400000, 400000) >> 4;
  return num_length(dx, dy) >> 4;
}

/* The first firm cell straight up or down from (x, y), cells, that is not
 * silk: webs hang in the roof of the hall, and in front of it. */
static int firm_from(int x, int y, int step, int most){
  for (int k = 0; k < most; k++){
    int mat = CELL_MAT(world_at(x, y + k * step));
    if (IS_FIRM(mat) && mat != WEB) return y + k * step;
  }
  return y + most * step;
}

/* ---- The lanterns ---- */

/* "foe hall-lamp N": a lantern on a chain of N links from the roof. Its place is
 * the middle of the lantern, LAMP_LONG below the ring it hangs by; a is the
 * light left in it, 0..256, c how far it hangs aslant. The Mother's pull to it
 * is worked out in lure_find, whose kind LURE_HALL it is (by the letters "ha"). */
#define LAMP_BARE 0                  /* it shines */
#define LAMP_WRAPPED 1               /* silk around the glass: a glimmer */
#define LAMP_FALLS 2
#define LAMP_LONG 3072               /* from the ring at the end of its chain to its middle */
#define LAMP_STEP 1024               /* from point to point of its chain */
#define LAMP_LINK 1536               /* from link to link, as painted */
#define LAMP_DARK 24                 /* with less light than this left it is dark */
#define LAMP_RELIT 48                /* light that a hit of fire gives back to one that was drunk */
#define LAMP_TEARS 30                /* a blow this strong tears it from its chain: a bomb */
#define LAMP_SINGES 20               /* harm to the Mother from one she tore down herself */
#define ROOF_CATCHES 40              /* ticks from the burning roof to the first lantern flaring up */
#define ROOF_NEXT 45                 /* and from one to the next */

/* Hang a lantern from the roof, wrapped in silk. */
static void lamp_begin(struct Beast* b){
  b->home_x = b->x;
  b->home_y = (firm_from(b->x >> 8, b->y >> 8, -1, 160) + 1) << 8;
  b->chain = chain_new(num_clamp(b->e ? b->e : 5, 2, LINKS), b->home_x, b->home_y);
  b->state = LAMP_WRAPPED;
  b->a = 256;
  b->d = 0;
  b->f = 0;
  /* Aim is taken at it (it is hidden only so that the hands of the tests and
   * the count of enemies leave it alone): spits sent up at a lantern must not
   * be bent away to the Mother beside it. */
  b->shown = 1;
}

/* Its silk burns away and the lantern shines: from a hit of fire, or from the
 * burning roof dripping on it. */
static void lamp_bare(struct Beast* b, int hue){
  b->state = LAMP_BARE;
  b->f = 0;
  b->flash = 15;
  sound_play(SFX_WHOOSH, 200, 330);
  spark_fire(SPARK_EMBER, b->x, b->y, 18, 500, 0, -100, hue);
  for (int k = 0; k < 4; k++) spark_carry(b->x + num_spread(900), b->y + num_spread(900), num_spread(160), 60, CELL(FLAME, FLAME_COL(hue, 6)));
}

/* Take it off its chain: it falls, still burning, but no longer a light that
 * the Mother would go to. torn: she tore it down herself, and it does her
 * little harm if it falls on her. */
static void lamp_drop(struct Beast* b, int torn){
  if (b->state == LAMP_FALLS) return;
  b->state = LAMP_FALLS;
  b->shown = 0;
  b->d = torn;
  b->b = b->a;
  b->a = 0;
  b->vx = num_spread(100);
  b->vy = 0;
  if (b->chain >= 0) chains[b->chain].used = 0;
  b->chain = -1;
  sound_play(SFX_CLANG, 220, 300);
}

static void mother_crushed(struct Beast* m, struct Beast* lamp);
static int mother_touches(struct Beast* b, int x, int y, int r);

/* Swing on its chain, catch fire from the roof, or fall and burst on whatever is
 * below: on the Mother, if she is there. */
static void lamp_think(struct Beast* b){
  if (b->state == LAMP_FALLS){
    /* It falls, and bursts on whatever it meets: the Mother first of all. */
    b->vy = num_min(b->vy + 46, 1400);
    b->y += b->vy;
    b->x += b->vx;
    b->c += b->vx / 6 + 4;
    struct Beast* m = mother_now();
    if (m && mother_touches(m, b->x, b->y, 1200)){
      if (b->d) beast_harm(m, LAMP_SINGES, HUES, b->x, b->y, 0, 0);
      else mother_crushed(m, b);
      beast_harm(b, 999, HUES, b->x, b->y, 0, 0);
      return;
    }
    int mat = CELL_MAT(world_at(b->x >> 8, (b->y >> 8) + 7));
    if (IS_FIRM(mat) && mat != WEB) beast_harm(b, 999, HUES, b->x, b->y, 0, 0);
    return;
  }
  if (b->chain < 0) return;
  /* Fire from the roof has caught on its silk (f is the ticks left until it is
   * burnt through). */
  if (b->state == LAMP_WRAPPED && b->f > 0){
    if (b->age % 5 == 0) spark_fire(SPARK_EMBER, b->x, b->y - 1800, 1, 200, 0, -150, HUE_CARBON);
    if (--b->f == 0) lamp_bare(b, HUE_CARBON);
  }
  struct Chain* c = &chains[b->chain];
  int n = c->n - 1;
  /* A draught, whoever passes by and the Mother's wings set it swinging. */
  c->x[n] += num_sin(play.time * 3 + b->home_x) >> 9;
  if (b->far < 14) c->x[n] += wick.vx / 6;
  if (gust_push) c->x[n] += c->x[n] > gust_x ? gust_push : -gust_push;
  chain_hang(b->chain, b->home_x, b->home_y, LAMP_STEP, 40);
  int dx = c->x[n] - c->x[n - 1];
  int dy = c->y[n] - c->y[n - 1];
  b->c += num_turn(b->c, num_angle(dx, dy) - TURN / 4) / 4;
  b->x = c->x[n] - (num_sin(b->c) * (LAMP_LONG >> 6) >> 6);
  b->y = c->y[n] + (num_cos(b->c) * (LAMP_LONG >> 6) >> 6);
  if (b->state == LAMP_BARE && b->a < LAMP_DARK) b->a = 0;
}

/* Fire burns its silk off, or lights it again once the Mother has drunk it; a
 * hit while she hangs under it, or a blast, brings it down. */
static int lamp_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state == LAMP_FALLS) return hue >= HUES ? points : 0;
  struct Beast* m = mother_now();
  if (m && m->state == MO_COMES && !drinking(m)) return 0;
  int hers = drunk_from(b);
  if (points >= LAMP_TEARS || (hers && hue < HUES)){
    lamp_drop(b, 0);
    return 0;
  }
  if (hue >= HUES || hue == HUE_CRYOLITE) return 0;
  if (b->state == LAMP_WRAPPED){
    lamp_bare(b, hue);
    told_lantern = 1;
  }
  else if (b->a < 256){
    b->a = num_min(256, b->a + LAMP_RELIT);
    b->flash = 10;
    sound_play(SFX_SOCKET, 120, 300);
  }
  return 0;
}

/* Chain, lantern, its silk or its flame, and the light it gives; without
 * `whole`, only the lantern and its flame. The one she drinks from swells and
 * beats, the size of her head: it is what to hit. */
#define LAMP_SWELLS 120              /* of 256: how much larger it is drawn then, */
#define LAMP_BEATS 40                /* and how much more at the top of a beat */
static void lamp_paint(struct Beast* b, int whole){
  int waver = num_sin(play.time * 33 + b->home_x) + num_sin(play.time * 51 + b->home_x) >> 8;
  int x = b->x;
  int y = b->y;
  int swell = 256;
  if (drunk_from(b)) swell += LAMP_SWELLS + (LAMP_BEATS * num_abs(num_sin(play.time * 10)) >> 12);
  skin_open();
  if (whole && b->chain >= 0){
    struct Chain* c = &chains[b->chain];
    for (int along = 0; along < (c->n - 1) * LAMP_STEP; along += LAMP_LINK){
      int k = along / LAMP_STEP;
      int f = along % LAMP_STEP;
      int dx = c->x[k + 1] - c->x[k];
      int dy = c->y[k + 1] - c->y[k];
      skin_part(part_link, c->x[k] + dx * f / LAMP_STEP, c->y[k] + dy * f / LAMP_STEP, num_angle(dx, dy) - TURN / 4, 0, 256, 256);
    }
  }
  skin_layer = 2;
  int ring = (LAMP_LONG >> 6) * swell >> 8;                /* from its middle to the ring it hangs by */
  skin_part(part_lantern, x + (num_sin(b->c) * ring >> 6), y - (num_cos(b->c) * ring >> 6), b->c, 0, swell, swell);
  skin_layer = 3;
  if (b->state == LAMP_WRAPPED){
    /* A cocoon of silk around the glass, a glimmer inside. */
    skin_limb(x, y - 2600, 700, x, y + 1900, 1250, C_SILK);
    skin_limb(x - 150, y - 2200, 520, x - 100, y + 1300, 1000, C_SILK + 1);
    skin_ball(x + 300, y + 500, 600, C_SILK + 1);
    for (int k = -2; k <= 2; k++) skin_limb(x - 1300, y + k * 900 - 500, 70, x + 1300, y + k * 900 + 300, 70, C_SILK + 2);
    skin_limb(x - 300, y + 1900, 60, x - 500 + waver * 4, y + 3600, 40, C_SILK + 2);
    skin_limb(x + 400, y + 1800, 60, x + 600 - waver * 3, y + 3000, 40, C_SILK + 2);
    /* While no other shines and she is after Wick, the light in it beats: here
     * is something for his fire to do. */
    struct Beast* m = mother_now();
    int calls = m && m->state != MO_COMES && m->a < 3 && !lamps_bare;
    int beat = calls ? 160 + (num_sin(play.time * 13) >> 5) : 0;
    skin_layer = 4;
    skin_ball(x + waver * 3, y + 300, 330 + beat, SKIN_FIRE(HUE_CARBON, 6));
    /* Fire from the roof eats down through the silk. */
    if (b->f > 0){
      skin_ball(x + waver * 4, y - 2400, 420, SKIN_FIRE(HUE_CARBON, 6));
      skin_ball(x - waver * 3, y - 3000, 260, SKIN_FIRE(HUE_CARBON, 4));
    }
    skin_close(b->flash);
    fire_lamp(x, y - (b->f > 0 ? 2400 : 0), b->f > 0 ? 12 : 7 + (beat >> 5), HUE_CARBON, b->f > 0 ? 700 + waver * 6 : 280 + waver * 3 + beat * 2);
    return;
  }
  int a = b->state == LAMP_FALLS ? b->b : b->a;
  if (a > 0){
    skin_ball(x + waver * 5, y + 400, (120 + 300 * a / 256) * swell >> 8, SKIN_FIRE(HUE_CARBON, 6));
    skin_ball(x + waver * 9, y - 200 - waver * 6, (60 + 170 * a / 256) * swell >> 8, SKIN_FIRE(HUE_CARBON, 5));
  }
  skin_close(b->flash);
  if (whole && a > 0) fire_lamp(x, y, (12 + 26 * a / 256) * swell >> 8, HUE_CARBON, (300 + (1100 + waver * 12) * a / 256) * swell >> 8);
}

/* One of the lamps that she throws, with its light. */
static void lamp_draw(struct Beast* b){ lamp_paint(b, 1); }

/* It bursts where it fell: oil and fire. */
#define BURST_OIL 6                  /* cells: the pool of oil that a lantern leaves, */
#define BURST_FIRE 8                 /* and the fire, */
#define BURST_SHARP 3                /* both at the full pace: fire on the floor is food for Wick (flame.c), and
                                      * pools as large let even somebody who never dodged warm himself back to
                                      * full in every part of the fight */
static void lamp_dies(struct Beast* b){
  int sharp = game_bites();
  if (!sharp) scene_edit(EDIT_POUR, b->x >> 8, b->y >> 8, BURST_OIL, OIL, 210);
  scene_edit(EDIT_FIRE, b->x >> 8, b->y >> 8, sharp ? BURST_SHARP : BURST_FIRE, HUE_CARBON, 200);
  spark_fire(SPARK_SPARK, b->x, b->y, 26, 1100, 0, -300, HUE_CARBON);
  sound_play(SFX_GLASS, 230, 230);
}

/* ---- Her scales ---- */

/* What she shakes from her wings: bright flakes that drift down and burn all at
 * once when fire comes near them, and Wick is fire. One that goes up lights the
 * others near it in the next tick, so a whole curtain of them goes up as a
 * wave; it burns Wick in it, and the Mother if she is still above it. Then
 * each falls on as a drop of fire, on whoever is still under it. */
#define SCALES 40                    /* her scales and the drops of her great effort together */
#define SCALE_FALLS 330              /* 1/256 cells a tick at the most */
#define SCALE_NEAR 12                /* cells from Wick or fire at which one goes up */
#define SCALE_SPREADS 16             /* cells to the next one that it lights */
#define SCALE_DROPS 760              /* 1/256 cells a tick at the most, once it has gone up */
#define SCALE_BURN 5                 /* points of harm to Wick */
#define SCALE_SINGES 2               /* and to the Mother */
#define STORM_BURN 9                 /* a burning drop of her great effort (storm_drop) to Wick */
struct Scale {
  int x;                             /* 1/256 cells */
  int y;
  int vy;
  int life;                          /* ticks; 0 for none */
  int lit;                           /* ticks until it goes up; 0 while it is not lit, -1 once it burns */
  int hue;
  int heavy;                         /* a drop of her great effort: it burns harder and leaves no fire */
};
static struct Scale scales[SCALES];

/* Let some scales go at places around (x, y), as far as there are free ones. */
static void scales_shed(int x, int y, int spread, int count){
  for (int k = 0; k < SCALES && count > 0; k++){
    struct Scale* s = &scales[k];
    if (s->life) continue;
    s->x = x + num_spread(spread);
    s->y = y + num_spread(2000);
    s->vy = 60 + num_random(100);
    s->life = 400;
    s->lit = 0;
    s->heavy = 0;
    count--;
  }
}

/* Light a scale with fire of a hue, unless it is already. */
static void scale_light(struct Scale* s, int hue){
  if (s->lit) return;
  s->lit = 3;
  s->hue = hue;
}

/* Let the scales drift, and go up where fire is near: from the world, from Wick, from
 * his spits, or from the next scale. */
static void scales_tick(void){
  int x0 = 1 << 30;
  int x1 = -(1 << 30);
  int y0 = 1 << 30;
  int y1 = -(1 << 30);
  int any = 0;
  for (int k = 0; k < SCALES; k++){
    struct Scale* s = &scales[k];
    if (!s->life) continue;
    any = 1;
    s->life--;
    if (s->lit > 0){
      if (--s->lit) continue;
      /* It goes up, and lights those near it. */
      spark_fire(SPARK_SPARK, s->x, s->y, 8, 700, 0, -200, s->hue);
      scene_edit(EDIT_FIRE, s->x >> 8, s->y >> 8, 2, s->hue, 160);
      if (num_abs(wick.x - s->x) < SCALE_NEAR << 8 && num_abs(wick.y - s->y) < SCALE_NEAR << 8) flame_hurt(SCALE_BURN, s->x, s->y);
      struct Beast* m = mother_now();
      if (m && mother_touches(m, s->x, s->y, 600)) beast_harm(m, SCALE_SINGES, HUES, s->x, s->y, 0, 0);
      for (int j = 0; j < SCALES; j++){
        struct Scale* o = &scales[j];
        if (o->life && !o->lit && num_abs(o->x - s->x) < SCALE_SPREADS << 8 && num_abs(o->y - s->y) < SCALE_SPREADS << 8) scale_light(o, s->hue);
      }
      if ((k & 3) == 0) sound_play(SFX_WHOOSH, 140, 380 + num_random(80));
      s->lit = -1;
      continue;
    }
    s->vy = num_min(s->vy + (s->lit ? 14 : 4), s->lit ? SCALE_DROPS : SCALE_FALLS);
    s->y += s->vy;
    s->x += num_sin(s->life * 9 + k * 100) >> 6;
    if (gust_push) s->x += s->x > gust_x ? gust_push * 2 : -gust_push * 2;
    int cell = world_at(s->x >> 8, s->y >> 8);
    int mat = CELL_MAT(cell);
    if (s->lit < 0 && (IS_FIRM(mat) || (num_abs(wick.x - s->x) < 1500 && num_abs(wick.y - s->y) < 1500 && flame_hurt(s->heavy ? STORM_BURN : SCALE_BURN, s->x, s->y)))){
      if (s->heavy) spark_fire(SPARK_SPARK, s->x, s->y - 512, 5, 600, 0, -250, s->hue);
      else scene_edit(EDIT_FIRE, s->x >> 8, (s->y >> 8) - 2, 2, s->hue, 150);
      s->life = 0;
    } else if (mat == FLAME || mat == BURNING || mat == LAVA) scale_light(s, mat == LAVA ? HUE_CARBON : COL_HUE(CELL_COL(cell)));
    else if (IS_FIRM(mat) || IS_LIQUID(mat)) s->life = 0;
    else if (!play.ember && !play.died && num_abs(wick.x - s->x) < SCALE_NEAR << 8 && num_abs(wick.y - s->y) < SCALE_NEAR << 8) scale_light(s, saved.hue);
    x0 = num_min(x0, s->x);
    x1 = num_max(x1, s->x);
    y0 = num_min(y0, s->y);
    y1 = num_max(y1, s->y);
  }
  if (!any) return;
  /* Wick's fire flying through them. */
  for (int i = 0; i < SPITS; i++){
    struct Spit* p = &spits[i];
    if (p->side != SPIT_OURS || p->x < x0 - 2048 || p->x > x1 + 2048 || p->y < y0 - 2048 || p->y > y1 + 2048) continue;
    for (int k = 0; k < SCALES; k++){
      struct Scale* s = &scales[k];
      if (s->life && num_abs(p->x - s->x) < 2048 && num_abs(p->y - s->y) < 2048) scale_light(s, p->hue);
    }
  }
}

/* The scales, turning over as they fall, bright once they are lit. */
static void scales_draw(void){
  int any = 0;
  for (int k = 0; k < SCALES; k++) any |= scales[k].life;
  if (!any) return;
  skin_open();
  for (int k = 0; k < SCALES; k++){
    struct Scale* s = &scales[k];
    if (!s->life) continue;
    if (s->heavy){
      /* A drop of her great effort: a gob of fire with its flame streaming up
       * behind it, large enough to be seen coming from the top of the picture. */
      skin_limb(s->x, s->y - 1800, 120, s->x, s->y, 520, SKIN_FIRE(s->hue, 5));
      skin_ball(s->x, s->y, 420, SKIN_FIRE(s->hue, 7));
      continue;
    }
    int turn = num_sin(s->life * 21 + k * 77);
    int w = 90 + (num_abs(turn) >> 6);
    skin_limb(s->x - w, s->y, 70, s->x + w, s->y + (turn >> 7), 70, s->lit ? SKIN_FIRE(s->hue, 7) : C_PALE + (k % 3));
  }
  skin_close(0);
}

/* ---- The Mother of Moths ---- */

/* Her place is her shoulders, where the wings join; her size f is how large she
 * is drawn, 256 as painted. Measures below are in cells at that size, so that
 * `cells * f` is 1/256 cells. b->a is her phase, 1..3; b->b counts her
 * attacks; b->c, b->d are the kind and number of the light she goes to (as from
 * lure_find), home_x and home_y its place. */
#define MOTHER_LIFE 1250
#define MOTHER_SIZE 168
#define MOTHER_BIGGEST 212
#define MOTHER_TOUCH 12              /* Wick runs into her body */
#define MOTHER_RUSH 18               /* she runs into him */
#define GUST_HIT 9                   /* the wind of her wings, close by */
#define LAMP_CRUSH 200               /* a lantern falls on her, */
#define CRUSH_EARLY 100              /* the first one, while she is still coming, */
#define CRUSH_GIVES 4                /* and so many bits of flame fly out of it */
#define LIES_ABOVE 100              /* her place above the floor while she lies there, by her size: her tails touch it */
#define FEED_DROPS 4                 /* the least blow of fire on her or her lantern that brings it down while she
                                      * drinks (the flare that burns on her does 3) */
#define FEED_LONGEST 600
#define FEED_GROWS 48                /* light drunk for each step she grows; each drop heals a point */
#define FEED_SIPS 3                  /* she drinks in two ticks of so many: a lantern lasts her some 350 ticks, the
                                      * time to come from the far end of the hall at a run and spit three times */
#define FEED_SINGS 96                /* ticks from one note of her drinking song to the next */
#define FEED_NOTE 150                /* the pitch of the first, of 256 (A3 and a little): lower as the light goes */
#define CRUSH_HOLDS 8                /* ticks for which all stands still when a lantern has fallen on her, */
#define CRUSH_SLOW 30                /* and ticks of half speed after that */
#define OPEN_MARKS 12                /* marks around her while she lies open: they go out one by one */
#define GULP_HEALS 30                /* life that a flare gives back, gulped down in passing */
#define GUST_BLOWS 7                 /* flame the wind of her wings takes off whoever does not hold on */


#define COMES_TICKS 170
#define COMES_DRINKS 150             /* ticks at the most that she drinks the first lantern, before the fight */
#define COMES_HUNGRY 85              /* percent of her life that she comes down with: the first lantern fills her up */
#define GUST_STRIKES 37              /* the tick of mother-gusts at which the wings come down */
#define GUST_TICKS 70
#define GUST_REACH 260               /* cells */
#define SWOOP_WARNS 42
#define SWOOP_TICKS 56               /* after the warning */
#define SWOOP_REACHES 28             /* ticks from her setting off to where he was: the time a dodge has */
#define SHED_WARNS 34
#define SHED_TICKS 64
#define BROOD_TICKS 80
#define BROOD_MOST 4                 /* moths in the hall */
#define FALL_TICKS 62                /* mother-falls, to its last pose */
#define FALL_LIES 130
#define RAGE_WARNS 36
#define RAGE_RUSH 40
#define RAGE_BRAKE 34
#define RAGE_SPEED 1050              /* 1/256 cells a tick: some 35 ticks to where he was */
#define RAGE_FROM 120                /* cells from Wick (at her first size) that she backs off before she rushes */
#define RAGE_HOLDS 40                /* ticks by which the scream may be drawn out for that */
#define RAGE_REELS 330               /* of 256: how fast she comes back off a wall she rushed into, so that
                                      * her body leaves the foot of it */
#define RAGE_ACROSS 170              /* cells to the side of Wick (at size 256) from which she rushes: her
                                      * body reaches him some 30 ticks after she sets off */
#define RAGE_LOW 60                  /* how low she rushes: her middle 30 above the floor (times her size) */
#define RAGE_BODY 36                 /* the half height of her body in a rush; a dash up from the floor clears
                                      * 30 + 36 and Wick by about 8 cells even at her biggest */
#define BODY_TALL 48                 /* the half height of her body otherwise */
#define LOW_BODY 70                  /* how low she flies otherwise: her body clear of the floor */
#define RISE_BACK 256                /* 1/256 cells a tick: up from a rush that went lower than that */

static int seek_speed[4] = {0, 520, 600, 700};      /* 1/256 cells a tick, by phase */
static int rest_between[4] = {0, 80, 65, 0};        /* ticks of seeking before the next attack */
static int rest_sharp[4] = {0, 36, 26, 0};          /* and at the full pace (teeth) */

/* At the full pace (teeth): */
#define SWOOP_AGAIN 28               /* ticks of warning of the second swoop of a pair, from where the first left her, */
#define SWOOP_FAST 22                /* and ticks from its setting off to where he was: it dives faster */
#define COMES_AGAIN 90               /* ticks she takes to come down from the second try on */
#define LAMP_WARY 40                 /* cells across from a lantern within which Wick keeps her from it, once one has
                                      * fallen on her */
#define FEED_HASTY 200               /* ticks she drinks at the most once one has fallen on her */
#define STORM_RISES 50               /* ticks up under the roof, screaming, while dust sifts down from all of it, */
#define STORM_SWEEPS 110             /* and along it from end to end, */
#define STORM_EVERY 2                /* dropping fire every so many ticks */
#define STORM_HIGH 44                /* cells below the roof that her shoulders fly along */
#define STORM_FROM 30                /* cells from the end of the hall that she sets out from */
#define SPENT_LIES 60                /* ticks she lies longer after it than under a lantern */
#define CRUSH_OIL 6                  /* cells: the oil a lantern pours over her as it bursts, */
#define CRUSH_OIL_SHARP 2            /* at the full pace (lamp_dies says why) */
#define LIFE_SHARP 110               /* percent of her life at the full pace: a fight that is won still takes
                                      * between one and two minutes */

static int fed;                      /* light drunk at this sitting */
static int owed;                     /* attacks she makes before she goes to a light again: after a fall, after a meal */
static int slow_left;                /* ticks of half speed still to come (hall_tick) */
static int drink_told;               /* the player has been told what to do while she drinks */
static int told_drop;                /* the player has brought a lantern down on her, or been told how */
static int early;                    /* the lantern she lies under fell on her before the fight had begun */
static int struck_once;              /* a swoop or a rush has hit Wick already */
static int rage_count;
static int rage_held;                /* ticks the scream before this rush has been drawn out */
static int floor_y;                  /* where she lies, 1/256 cells */
static int told_gust;                /* the player has been told about Shift */
static int swoop_pair;               /* the swoop now is the second of a pair */
static int crushes;                  /* lanterns that have fallen on her in this fight */
static int stormed;                  /* she has made her great effort */
static int spent;                    /* she lies after it, not under a lantern */
static int spent_held;               /* ticks that her lying has been drawn out for that */
static int comes_ticks;              /* how long she takes to come down in this fight */

/* Does she hang under a lantern and drink: at it in the fight, or at the
 * first one as she comes? */
static int drinking(struct Beast* b){
  return b->state == MO_FEEDS || (b->state == MO_COMES && b->timer >= comes_ticks && b->c == LURE_HALL);
}

/* How far her fore wings reach out, 0..256: wide in flight, drawn in when she
 * clings and drinks. */
static int wing_reach(struct Beast* b){
  if (drinking(b)) return 90;
  if (b->state == MO_FALLS) return 150;
  return 230;
}

/* Which part of her a circle is on: 1 her body or head, 2 a wing, 0 none. */
static int mother_touches(struct Beast* b, int x, int y, int r){
  int f = b->f;
  if (on_oval(b->x, b->y + 30 * f, 22 * f, 48 * f, x, y, r) || on_oval(b->x, b->y - 22 * f, 20 * f, 18 * f, x, y, r)) return 1;
  int wide = wing_reach(b);
  int wx = (30 + 62 * wide / 256) * f;
  int ww = (24 + 44 * wide / 256) * f;
  if (on_oval(b->x - wx, b->y + 4 * f, ww, 50 * f, x, y, r) || on_oval(b->x + wx, b->y + 4 * f, ww, 50 * f, x, y, r)) return 2;
  return 0;
}

/* Where she hangs back before a swoop or a rush: `across` to the side of Wick
 * that she is on and `up` above him (1/256 cells). Where a wall leaves her less
 * room across she goes higher by as much, so that she never sets off from
 * closer than in the open: a dodge needs that time. */
static void hang_back(struct Beast* b, int side, int across, int up, int* x, int* y){
  int tx = num_clamp(wick.x + side * across, (hall_x0 + 40) << 8, (hall_x1 - 40) << 8);
  *x = tx;
  *y = wick.y - up - (across - num_abs(tx - wick.x));
}

/* Begin a state of hers; every attack can hit Wick once. */
static void mother_go(struct Beast* b, int state){
  beast_go(b, state);
  struck_once = 0;
}

/* Fly towards (x, y), slower as she comes close, turning by at most `gain` a
 * tick; she stays in the hall, her body clear of its floor. */
static void mother_fly(struct Beast* b, int x, int y, int speed, int gain){
  int dx = num_clamp(x - b->x, -30000, 30000);
  int dy = num_clamp(y - b->y, -30000, 30000);
  int l = num_length(dx, dy) + 1;
  int want = num_min(speed, l / 12 + 30);
  b->vx += num_clamp(dx * want / l - b->vx, -gain, gain);
  b->vy += num_clamp(dy * want / l - b->vy, -gain, gain);
  b->x += b->vx;
  b->y += b->vy;
}

/* Keeps her body in the hall, no lower than `low` (times her size) above its
 * floor; returns KEPT_END if an end of it stopped her. Her body reaches the
 * walls at its ends (her wings go into them): no corner is out of her way. */
#define KEPT_END 1
static int keep_in(struct Beast* b, int low){
  int x0 = (hall_x0 << 8) + 14 * b->f;
  int x1 = (hall_x1 << 8) - 14 * b->f;
  int y0 = (hall_y0 + 28) << 8;
  int y1 = (hall_y1 << 8) - low * b->f;
  int kept = 0;
  if (b->x < x0 || b->x > x1){
    b->x = num_clamp(b->x, x0, x1);
    b->vx = 0;
    kept = KEPT_END;
  }
  if (b->y < y0){
    b->y = y0;
    b->vy = 0;
  } else if (b->y > y1){
    /* Where she flies down into it she stops there; below it already (after
     * a rage rush, which may go lower) she rises to it a little at a time. */
    b->y = b->vy > 0 && b->y - b->vy <= y1 ? y1 : num_max(y1, b->y - RISE_BACK);
    b->vy = num_min(b->vy, 0);
  }
  return kept;
}

/* Where she looks for light: in the last phase she sees only Wick, and before
 * that only him while she owes him attacks. */
static void mother_look(struct Beast* b){
  int lx = wick.x;
  int ly = wick.y;
  int which = -1;
  int kind = LURE_WICK;
  if (b->a < 3 && !owed){
    kind = lure_find(b->x, b->y - 20 * b->f, 700, 1, &lx, &ly, &which);
    /* A lantern still in its silk is no meal; Wick out of sight is still
     * Wick, and she knows where he is. */
    int wrapped = kind == LURE_HALL && (which < 0 || beasts[which].kind != lamp_kind || beasts[which].state != LAMP_BARE);
    /* Once a lantern has fallen on her she has learnt: one that he stands
     * under she leaves alone, and goes for him. */
    int wary = kind == LURE_HALL && !wrapped && game_bites() && crushes && num_abs(beasts[which].x - wick.x) < LAMP_WARY << 8;
    if (kind == LURE_NONE || kind == LURE_WICK || wrapped || wary){
      kind = LURE_WICK;
      lx = wick.x;
      ly = wick.y;
      which = -1;
    }
  }
  b->c = kind;
  b->d = which;
  b->home_x = lx;
  b->home_y = ly;
}

/* Is the light she drinks still there, and where is it now? Returns what is
 * left of it. */
static int light_left(struct Beast* b){
  if (b->c == LURE_HALL){
    if (b->d < 0 || b->d >= BEASTS) return 0;
    struct Beast* l = &beasts[b->d];
    if (l->kind != lamp_kind || l->state != LAMP_BARE) return 0;
    b->home_x = l->x;
    b->home_y = l->y;
    return l->a;
  }
  if (b->c == LURE_FLARE){
    if (b->d < 0 || b->d >= SPITS) return 0;
    struct Spit* s = &spits[b->d];
    if (s->side != SPIT_OURS || s->way != FLY_STICK || s->beast >= 0) return 0;
    b->home_x = s->x;
    b->home_y = s->y;
    return s->life;
  }
  return 0;
}

/* Where she hangs to drink from a light: her head just below it, so that the
 * lantern is seen above it. */
static void drinking_place(struct Beast* b, int* x, int* y){
  *x = b->home_x;
  *y = b->home_y + 46 * b->f;
}

/* The air under her wings: streaks of it are drawn in from all sides while they rise,
 * and fly out again once they have come down. So a gust shows before it comes, also
 * where Wick is, and how far it goes. */
#define STREAKS 26
#define STREAK_FAR 190               /* cells from her that they set out */
#define STREAK_LONG 30
#define STREAK_FAST 9                /* cells a tick, in; */
#define STREAK_OUT 15                /* and out, */
#define STREAK_AFTER 17              /* for so many ticks */
static void wind_draw(struct Beast* b){
  int t = b->timer;
  if (t < 4 || t >= GUST_STRIKES + STREAK_AFTER) return;
  skin_open();
  for (int k = 0; k < STREAKS; k++){
    int a = k * TURN / STREAKS + k * k * 11 % 40;
    int late = k * 7 % 19;           /* ticks */
    int from = t < GUST_STRIKES ? STREAK_FAR - (t + late) % 19 * STREAK_FAST : 30 + (t - GUST_STRIKES) * STREAK_OUT - late;
    int to = from + STREAK_LONG;
    if (from < 26) continue;
    int c = num_cos(a) >> 4;
    int s = num_sin(a) >> 4;
    skin_limb(b->x + c * from, b->y + s * from, 90, b->x + c * to, b->y + s * to, 250, C_PALE + (k & 1));
  }
  skin_close(t < GUST_STRIKES ? num_min(t / 3, 11) : 13);
}

/* The moment her wings come down: fire near her goes out, flares are torn loose, and
 * Wick loses flame and is thrown across the hall unless he holds on (with Shift he
 * does not move at all). */
static void gust_strike(struct Beast* b){
  int f = b->f;
  int cx = b->x;
  int cy = b->y + 20 * f;
  gust_x = cx;
  gust_push = 700;
  game_shake(1700);
  sound_play(SFX_WHOOSH, 256, 80);
  sound_play(SFX_ROAR, 160, 230);
  spark_burst(SPARK_FLAKE, cx, cy, 40, 1500, 0, 0, 50, skin_tone[C_PALE + 1], 1);
  for (int k = 0; k < 16; k++){
    int a = k * 64 + num_random(40);
    spark_add(SPARK_DUST, cx + (num_cos(a) * 40 >> 4), cy + (num_sin(a) * 30 >> 4), num_cos(a) >> 2, num_sin(a) >> 3, 26, skin_tone[C_SILK + 2], 2);
  }
  /* The fire near her goes out, hers too. */
  scene_edit(EDIT_TURN, cx >> 8, cy >> 8, 44, FLAME, AIR);
  b->burning = 0;
  /* Flares come off where they stuck, and are blown away. */
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    if (s->side != SPIT_OURS || s->way != FLY_STICK || s->beast >= 0 || cells_apart(cx, cy, s->x, s->y) > GUST_REACH) continue;
    s->way = FLY_LOB;
    s->vx = s->x > cx ? 900 : -900;
    s->vy = -300;
    s->life = num_min(s->life, 50);
  }
  /* Wick, unless he holds on. */
  if (play.died || play.held) return;
  int d = cells_apart(cx, cy, wick.x, wick.y);
  if (d < 80 * f / 256) flame_hurt(GUST_HIT, cx, cy);
  if (d > GUST_REACH) return;
  int holds = wick.mode == HERO_HOLDS;
  if (holds && play.brace){
    /* His claws do not give way. */
    spark_fire(SPARK_SPARK, wick.x - wick.nx * 6, wick.y - wick.ny * 6, 12, 600, wick.x > cx ? 700 : -700, -100, HUE_SODIUM);
    spark_burst(SPARK_DUST, wick.x, wick.y, 10, 700, wick.x > cx ? 1200 : -1200, 0, 26, skin_tone[C_SILK + 2], 2);
    sound_play(SFX_LAND, 230, 330);
    return;
  }
  if (flame_hurt(GUST_BLOWS, cx, cy)) spark_fire(SPARK_EMBER, wick.x, wick.y, 14, 500, wick.x > cx ? 900 : -900, -150, saved.hue);
  if (holds) teach_keys(KEYS_HOLD, HOLD_SHOWN);
  flame_throw(cx, cy, (holds ? 900 : 1400) * (GUST_REACH + 60 - d) / (GUST_REACH + 60) + 300);
}

/* The light of a lantern flows to her tongue while she drinks. */
static void drink_draw(struct Beast* b){
  if (b->age % 3) return;
  int f = b->f;
  int hx = b->x;
  int hy = b->y - 30 * f;
  int k = num_random(8);
  int x = b->home_x + (hx - b->home_x) * k / 8;
  int y = b->home_y + (hy - b->home_y) * k / 8;
  spark_add(SPARK_GLINT, x + num_spread(300), y + num_spread(300), (hx - b->home_x) / 40, (hy - b->home_y) / 40, 14, fire_tone(HUE_CARBON, 6), 2 + SPARK_ADD);
}

/* She has begun to drink from a lantern of the hall: the moment to bring it down
 * on her, and everything says so. She sings a note that nothing else in Rootwell
 * sings, the lantern swells (lamp_paint), the scales still drifting in the air
 * go out, her brood leaves Wick alone (mother_drinks), and the picture takes in
 * the lantern (drink_watch). */
static void drink_begins(struct Beast* b){
  sound_play(SFX_CHOIR, 256, FEED_NOTE);
  sound_play(SFX_FLUTTER, 200, 160);
  for (int k = 0; k < SCALES; k++){
    struct Scale* s = &scales[k];
    if (!s->life || s->lit) continue;
    spark_burst(SPARK_FLAKE, s->x, s->y, 2, 200, 0, 60, 30, skin_tone[C_PALE + k % 3], 1);
    s->life = 0;
  }
  if (b->d >= 0) beasts[b->d].flash = 12;
  if (!drink_told && !told_drop) drink_told = game_hint(drink_hint);
}

/* While she drinks the picture holds Wick and the lantern both (game_watch keeps
 * him in it however far he is), and the arrow at its edge that points to her
 * is gold. */
static void drink_watch(struct Beast* b){
  game_arrow_gold();
  game_watch((wick.x >> 1) + (b->home_x >> 1), (wick.y >> 1) + (b->home_y >> 1));
}

/* A lantern has fallen on her: a crash, a moment in which all stands still and
 * then goes on at half speed (hall_tick), and she goes down under it, burning. */
static void mother_crushed(struct Beast* m, struct Beast* lamp){
  told_drop = 1;
  sound_play(SFX_ROAR, 256, 150);
  sound_play(SFX_BLAST_SMALL, 230, 200);
  sound_play(SFX_CLANG, 256, 150);
  game_shake(2600);
  game_flash(90);
  game_stop(CRUSH_HOLDS);
  slow_left = CRUSH_SLOW;
  game_learnt(drink_hint);
  game_learnt(drank_hint);
  spark_fire(SPARK_SPARK, lamp->x, lamp->y, 30, 1300, 0, -200, HUE_CARBON);
  spark_fire(SPARK_EMBER, lamp->x, lamp->y, 20, 900, 0, -400, HUE_CARBON);
  scene_edit(EDIT_POUR, m->x >> 8, (m->y >> 8) + 30, game_bites() ? CRUSH_OIL_SHARP : CRUSH_OIL, OIL, 200);
  crushes++;
  m->burning = 240;
  m->burn_hue = HUE_CARBON;
  early = m->state == MO_COMES;
  beast_harm(m, early ? CRUSH_EARLY : LAMP_CRUSH, HUES, lamp->x, lamp->y, 0, 0);
  /* Some of what she drank is his again. */
  mote_add(MOTE_FLAME, lamp->x, lamp->y, CRUSH_GIVES);
  if (m->kind && m->state != MO_FALLS) mother_go(m, MO_FALLS);
}

/* The next attack, when she has come for Wick and rested enough. */
static void mother_attack(struct Beast* b){
  static int plan1[2] = {MO_SWOOPS, MO_GUSTS};
  static int plan2[4] = {MO_SWOOPS, MO_SHEDS, MO_GUSTS, MO_BROODS};
  int next = b->a == 1 ? plan1[b->b % 2] : plan2[b->b % 4];
  b->b++;
  swoop_pair = 0;
  if (owed > 0) owed--;
  if (next == MO_BROODS){
    int n = 0;
    for (int i = 0; i < BEASTS; i++) if (beasts[i].kind && thing_same(beasts[i].kind->name, "moth")) n++;
    if (n >= BROOD_MOST) next = MO_SWOOPS;
  }
  mother_go(b, next);
}

/* Hurt past two thirds, and past a quarter: the hall changes. */
static void mother_phase(struct Beast* b){
  int phase = b->life * 3 > b->most * 2 ? 1 : b->life * 4 > b->most ? 2 : 3;
  if (phase <= b->a || b->state == MO_FALLS || b->state == MO_COMES) return;
  b->a = phase;
  sound_play(SFX_CRY + 1, 256, phase == 2 ? 270 : 220);
  game_shake(2400);
  if (phase == 2){
    /* She tears at the silk of the roof, and it catches; burning threads drop on
     * the lanterns that are still wrapped, and one after another they flare up:
     * from now on the hall is bright, and she has more to drink and more to
     * fall on her. */
    for (int k = 0; k < 7; k++) scene_edit(EDIT_KINDLE, hall_x0 + 20 + num_random(hall_x1 - hall_x0 - 40), hall_y0 + 6, 9, HUE_CARBON, 220);
    int n = 0;
    for (int i = 0; i < BEASTS; i++)
      if (beasts[i].kind == lamp_kind && beasts[i].state == LAMP_WRAPPED && !beasts[i].f) beasts[i].f = ROOF_CATCHES + n++ * ROOF_NEXT + num_random(20);
    mother_go(b, MO_GUSTS);
    return;
  }
  /* Her wings catch fire, and the lanterns that are left come down. */
  b->burning = 300;
  b->burn_hue = HUE_CARBON;
  game_flash(80);
  for (int i = 0; i < BEASTS; i++) if (beasts[i].kind == lamp_kind) lamp_drop(&beasts[i], 1);
  rage_count = 0;
  mother_go(b, MO_RAGES);
}

/* Measure the hall from the arena of the fight, and set her above it, beside Wick. */
static void mother_begin(struct Beast* b){
  mother = beast_number(b);
  if (game_bites()){
    b->most = b->most * LIFE_SHARP / 100;
    b->life = b->most;
  }
  hall_x0 = play.arena[0];
  hall_y0 = play.arena[1];
  hall_x1 = play.arena[2];
  hall_y1 = play.arena[3];
  if (!hall_x1){
    hall_x0 = (b->x >> 8) - 300;
    hall_y0 = (b->y >> 8) - 70;
    hall_x1 = (b->x >> 8) + 300;
    hall_y1 = (b->y >> 8) + 200;
  }
  /* The arena reaches into the ground under the hall, so that the picture shows
   * what Wick stands on; her floor is found from the middle of the hall. */
  hall_y1 = firm_from((hall_x0 + hall_x1) / 2, hall_y0 + 16, 1, hall_y1 - hall_y0);
  b->a = 1;
  b->b = 0;
  b->c = LURE_WICK;
  b->d = -1;
  b->f = MOTHER_SIZE;
  /* She comes down where Wick can see her, a little towards the middle of the
   * hall from him. */
  int middle = (hall_x0 + hall_x1) << 7;
  b->x = num_clamp(wick.x + (middle > wick.x ? 110 << 8 : -(110 << 8)), (hall_x0 + 60) << 8, (hall_x1 - 60) << 8);
  b->y = (hall_y0 - 110) << 8;
  b->home_x = b->x;
  b->home_y = (hall_y0 + 96) << 8;
  b->facing = 1;
  b->shown = 1;
  /* The lantern nearest the middle of the hall has lost its silk: she comes
   * down to it out of the dark, hungry, and drinks it dark before she turns
   * to Wick, where everybody sees what the lanterns are for and what they
   * do for her. */
  struct Beast* first = NULL;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* l = &beasts[i];
    if (l->kind == lamp_kind && l->state == LAMP_WRAPPED && (!first || num_abs(l->home_x - middle) < num_abs(first->home_x - middle))) first = l;
  }
  if (first){
    lamp_bare(first, HUE_CARBON);
    b->c = LURE_HALL;
    b->d = beast_number(first);
    b->x = first->x;
    b->home_x = first->x;
    b->home_y = first->y;
    b->life = b->most * COMES_HUNGRY / 100;
  }
  fed = 0;
  owed = 0;
  rage_count = 0;
  swoop_pair = 0;
  crushes = 0;
  stormed = 0;
  spent = 0;
  /* Whoever has lost to her and comes back does not wait as long for her. */
  comes_ticks = game_bites() && game_tries() ? COMES_AGAIN : COMES_TICKS;
  for (int k = 0; k < SCALES; k++) scales[k].life = 0;
  mother_go(b, MO_COMES);
}

/* She has hurt Wick with her body. In a dive or a rush a burst of the dust off
 * her wings flies on with her where she struck, and a heavy blow is heard; where
 * he ran into her, her fur singes him, and it hisses softly. So her blows are
 * told from each other, and from the moths, which drink (stratum2_beasts.c). */
static void struck_wick(struct Beast* b, int rushing){
  int x = wick.x + (b->x - wick.x) / 5;
  int y = wick.y + (b->y + 30 * b->f - wick.y) / 5;
  if (rushing){
    spark_burst(SPARK_FLAKE, x, y, 26, 1100, b->vx / 2, b->vy / 2, 50, skin_tone[C_PALE + 1], 2);
    sound_play(SFX_LAND, 256, 160);
    sound_play(SFX_FLUTTER, 256, 120);
  } else {
    spark_fire(SPARK_EMBER, x, y, 10, 500, 0, -200, HUE_CARBON);
    spark_burst(SPARK_FLAKE, x, y, 8, 500, 0, -100, 40, skin_tone[C_PALE], 1);
    sound_play(SFX_SQUISH, 230, 170);
  }
}

/* A swoop begins: from the side of him that she is on, with its warning, which
 * is higher for the second of a pair. */
static void swoop_begins(struct Beast* b){
  b->e = b->x < wick.x ? -1 : 1;
  sound_play(SFX_WARN, 240, swoop_pair ? 260 : 200);
  sound_play(SFX_ROAR, 220, swoop_pair ? 300 : 260);
}

/* Her great effort drops fire: a scale that burns already, and falls fast. */
static void storm_drop(int x, int y){
  for (int k = 0; k < SCALES; k++){
    struct Scale* s = &scales[k];
    if (s->life) continue;
    s->x = x;
    s->y = y;
    s->vy = 200;
    s->life = 300;
    s->lit = -1;
    s->hue = HUE_CARBON;
    s->heavy = 1;
    return;
  }
}

/* One tick of the fight: whichever state she is in decides how she moves and what
 * comes next. Rushes and swoops aim once, at the end of their warning. */
static void mother_think(struct Beast* b){
  int f = b->f;
  mother_phase(b);
  int t = b->timer;
  if (gust_push > 0) gust_push = gust_push * 15 / 16 - 4;
  if (gust_push < 0) gust_push = 0;
  /* Her body burns Wick if he runs into it; her wings are only dust. In a
   * rage rush she flies lower and draws her body in (RAGE_LOW, RAGE_BODY):
   * whoever stands in her way is hit, whoever dashes straight up from the
   * floor goes over her. */
  int rushing = (b->state == MO_SWOOPS && t >= SWOOP_WARNS) || (b->state == MO_RAGES && t % (RAGE_WARNS + RAGE_RUSH + RAGE_BRAKE) >= RAGE_WARNS);
  int tall = b->state == MO_RAGES && rushing ? RAGE_BODY : BODY_TALL;
  if (b->state != MO_COMES && b->far < 140 && on_oval(b->x, b->y + 30 * f, 22 * f, tall * f, wick.x, wick.y, 700)){
    if ((!rushing || !struck_once) && flame_hurt(rushing ? MOTHER_RUSH : MOTHER_TOUCH, b->x, b->y + 30 * f)){
      struck_once = 1;
      struck_wick(b, rushing);
    }
  }
  /* Burnt wings shed fire. */
  if (b->a == 3 && b->age % 10 == 0){
    int x = b->x + num_spread(70 * f);
    spark_fire(SPARK_EMBER, x, b->y + num_spread(30 * f), 2, 300, 0, -60, HUE_CARBON);
    if (b->age % 40 == 0 && !game_bites()) scene_edit(EDIT_FIRE, x >> 8, (b->y >> 8) + 40, 2, HUE_CARBON, 140);
  }
  b->facing = wick.x < b->x ? -1 : 1;

  if (b->state == MO_COMES){
    /* Down out of the dark, slowly: to the lantern that shines, if one does,
     * which she drinks dark; what she drinks heals her. Until she hangs there
     * nothing harms her or it. */
    int x = b->x;
    int y = b->home_y;
    if (b->c == LURE_HALL) drinking_place(b, &x, &y);
    int y0 = (hall_y0 - 110) << 8;
    int p = num_min(t, comes_ticks) * 256 / comes_ticks;
    int part = p * p * (768 - 2 * p) >> 16;
    b->y = y0 + (y - y0) * part / 256;
    if (t == 2) sound_play(SFX_FLUTTER, 220, 110);
    if (t == comes_ticks * 9 / 17) sound_play(SFX_CRY + 1, 256, 256);
    if (t < comes_ticks){
      if (t % 9 == 0) spark_burst(SPARK_FLAKE, b->x + num_spread(70 * f), b->y + 30 * f, 3, 200, 0, 100, 70, skin_tone[C_PALE + num_random(2)], 1);
      return;
    }
    if (b->c == LURE_HALL && beasts[b->d].kind == lamp_kind && beasts[b->d].state == LAMP_FALLS) return;
    if (b->c == LURE_HALL && t < comes_ticks + COMES_DRINKS && light_left(b) > 0){
      if (t == comes_ticks) sound_play(SFX_CHOIR, 256, FEED_NOTE);
      b->x += (x - b->x) / 6;
      lure_drink(LURE_HALL, b->d, 2);
      b->life = num_min(b->most, b->life + 3);
      if (t % 40 == 0) sound_play(SFX_SLURP, 150, 150);
      return;
    }
    /* What is dark she leaves, and turns to him. */
    owed = 1;
    sound_play(SFX_CRY + 1, 230, 300);
    mother_go(b, MO_SEEKS);
    return;
  }

  if (b->state == MO_SEEKS){
    if (t % 8 == 1) mother_look(b);
    if (b->c == LURE_WICK){
      /* Above Wick and to the side, until she has rested enough. */
      int side = b->x < wick.x ? -1 : 1;
      mother_fly(b, wick.x + side * 150 * f, wick.y - 130 * f, seek_speed[b->a], 16);
      if (b->a == 3) mother_go(b, MO_RAGES);
      else if (t > (game_bites() ? rest_sharp : rest_between)[b->a] && b->far < 260) mother_attack(b);
      if (!told_lantern && b->a == 1 && b->b >= 3){
        told_lantern = game_hint("Fire takes the silk off a lantern, and she comes to drink.");
      }
    } else {
      int x;
      int y;
      drinking_place(b, &x, &y);
      mother_fly(b, x, y, seek_speed[b->a], 18);
      if (cells_apart(b->x, b->y, x, y) < 14 && light_left(b) > 0){
        if (b->c == LURE_FLARE){
          /* A flare she gulps down in passing: it heals her a little, and
           * she does not stay for it. */
          spits[b->d].side = 0;
          b->life = num_min(b->most, b->life + GULP_HEALS);
          spark_fire(SPARK_SPARK, b->home_x, b->home_y, 10, 500, 0, 0, HUE_STRONTIUM);
          sound_play(SFX_SLURP, 230, 230);
          mother_look(b);
        } else {
          fed = 0;
          mother_go(b, MO_FEEDS);
          drink_begins(b);
        }
      } else if (b->far < 60 && t > 70) mother_go(b, MO_GUSTS);
    }
    keep_in(b, LOW_BODY);
    return;
  }

  if (b->state == MO_FEEDS){
    struct Beast* l = b->d >= 0 && beasts[b->d].kind == lamp_kind ? &beasts[b->d] : NULL;
    if (l && l->state == LAMP_FALLS){
      /* It has come off its chain and falls on her (lamp_think): she has no
       * time to let go. */
      b->vx = 0;
      b->vy = 0;
      return;
    }
    int left = light_left(b);
    if (!left || t > (game_bites() && crushes ? FEED_HASTY : FEED_LONGEST)){
      /* What is dark she leaves; who has watched her drink it is told what
       * else it could have been. */
      game_past(drink_hint);
      if (!told_drop && l){
        told_drop = game_hint(drank_hint);
      }
      owed = 1;
      mother_go(b, MO_SEEKS);
      return;
    }
    int x;
    int y;
    drinking_place(b, &x, &y);
    y += num_sin(b->age * 6) >> 5;
    b->vx = 0;
    b->vy = 0;
    b->x += (x - b->x) / 6;
    b->y += (y - b->y) / 6;
    keep_in(b, LOW_BODY);
    if (t % FEED_SIPS){
      lure_drink(b->c, b->d, 1);
      b->life = num_min(b->most, b->life + 1);
      if (++fed % FEED_GROWS == 0) b->f = num_min(b->f + 2, MOTHER_BIGGEST);
    }
    /* Her song goes on while she drinks, lower as the light runs out: how
     * long she still hangs there is heard from anywhere in the hall. */
    if (t % FEED_SINGS == 0) sound_play(SFX_CHOIR, 230, FEED_NOTE - 40 + 40 * left / 256);
    if (t % 40 == 20) sound_play(SFX_SLURP, 150, 150);
    drink_watch(b);
    return;
  }

  if (b->state == MO_GUSTS){
    if (t == 1){
      sound_play(SFX_WARN, 230, 150);
      sound_play(SFX_FLUTTER, 256, 90);
      if (!told_gust){
        told_gust = game_hint("When her wings rise, hold Shift: what holds on stays.");
      }
    }
    b->vx = b->vx * 7 / 8;
    b->vy = b->vy * 7 / 8;
    if (t > 11 && t < GUST_STRIKES) b->vy -= 12;
    b->x += b->vx;
    b->y += b->vy;
    keep_in(b, LOW_BODY);
    if (t == GUST_STRIKES) gust_strike(b);
    if (t >= GUST_TICKS) mother_go(b, b->a == 3 ? MO_RAGES : MO_SEEKS);
    return;
  }

  if (b->state == MO_SWOOPS){
    if (t == 1) swoop_begins(b);
    if (t < SWOOP_WARNS){
      /* Up beside him, and still for a moment. */
      int x;
      int y;
      hang_back(b, b->e, 150 * f, 120 * f, &x, &y);
      mother_fly(b, x, y, 900, 40);
      keep_in(b, LOW_BODY);
      if (t == SWOOP_WARNS - 1){
        /* At where he will be if he goes on as he goes: who runs on is hit,
         * who turns or leaps is not. */
        int dx = num_clamp(wick.x + wick.vx * (swoop_pair ? SWOOP_REACHES : SWOOP_REACHES / 2) - b->x, -60000, 60000);
        int dy = num_clamp(wick.y + 2000 - b->y - 30 * f, -60000, 60000);
        int reach = swoop_pair ? SWOOP_FAST : SWOOP_REACHES;
        b->vx = num_clamp(dx / reach, -1800, 1800);
        b->vy = num_clamp(dy / reach, -1800, 1800);
        sound_play(SFX_WHOOSH, 220, 160);
      }
      return;
    }
    /* Down through where he was, and up again. */
    b->x += b->vx;
    b->y += b->vy;
    if (t > SWOOP_WARNS + (swoop_pair ? SWOOP_FAST : SWOOP_REACHES) - 2) b->vy -= 70;
    keep_in(b, LOW_BODY);
    if (t >= SWOOP_WARNS + SWOOP_TICKS){
      if (b->a == 2 && game_bites() && !swoop_pair){
        /* In her second part a swoop comes twice: the second from where the
         * first took her, with a shorter warning of its own, and aimed further
         * ahead of him, at whoever dodges the same way twice. */
        mother_go(b, MO_SWOOPS);
        swoop_pair = 1;
        b->timer = SWOOP_WARNS - SWOOP_AGAIN;
        swoop_begins(b);
        return;
      }
      swoop_pair = 0;
      mother_go(b, MO_SEEKS);
    }
    return;
  }

  if (b->state == MO_SHEDS){
    if (t == 1){
      sound_play(SFX_WARN, 220, 170);
      sound_play(SFX_FLUTTER, 230, 70);
    }
    if (t < SHED_WARNS){
      mother_fly(b, wick.x, wick.y - 150 * f, 800, 30);
      keep_in(b, LOW_BODY);
      if (t % 4 == 0) spark_burst(SPARK_FLAKE, b->x + num_spread(70 * f), b->y + 30 * f, 2, 200, 0, 200, 50, skin_tone[C_PALE + 2], 1);
      return;
    }
    b->vx = b->vx * 7 / 8;
    b->vy = b->vy * 7 / 8;
    b->x += b->vx;
    b->y += b->vy;
    if (t == SHED_WARNS){
      scales_shed(b->x, b->y + 30 * f, 90 * f, 16);
      sound_play(SFX_FLUTTER, 256, 60);
    }
    if (t >= SHED_TICKS) mother_go(b, b->a == 3 ? MO_RAGES : MO_SEEKS);
    return;
  }

  if (b->state == MO_BROODS){
    b->vx = b->vx * 7 / 8;
    b->vy = b->vy * 7 / 8;
    b->x += b->vx;
    b->y += b->vy;
    keep_in(b, LOW_BODY);
    if (t == 1) sound_play(SFX_FLUTTER, 220, 140);
    if (t == 30 || t == 55){
      struct Beast* m = beast_spawn("moth", b->x + num_spread(30 * f), b->y + 70 * f);
      if (m) m->stun = 20;
      spark_burst(SPARK_FLAKE, b->x, b->y + 70 * f, 12, 400, 0, 100, 40, skin_tone[C_SILK + 2], 1);
      sound_play(SFX_SQUISH, 160, 300);
    }
    if (t >= BROOD_TICKS) mother_go(b, MO_SEEKS);
    return;
  }

  if (b->state == MO_STORMS){
    /* Her great effort, once, in her last quarter: she screams and goes up
     * under the roof at the end of the hall she is nearer to, while dust sifts
     * down from all of the roof; then she flies along it to the other end, and
     * fire rains from her burning wings behind her. Under the brass galleries
     * it does not reach him. Then she is spent, and falls, and lies open. */
    if (t == 1){
      b->e = b->x < (hall_x0 + hall_x1) << 7 ? 1 : -1;
      sound_play(SFX_CRY + 1, 256, 200);
      sound_play(SFX_WARN, 250, 120);
      game_shake(1600);
    }
    int high = (hall_y0 + STORM_HIGH) << 8;
    int x0 = (b->e > 0 ? hall_x0 + STORM_FROM : hall_x1 - STORM_FROM) << 8;
    int x1 = (b->e > 0 ? hall_x1 - STORM_FROM : hall_x0 + STORM_FROM) << 8;
    if (t < STORM_RISES){
      mother_fly(b, x0, high, 1300, 60);
      keep_in(b, LOW_BODY);
      if (t % 2 == 0) spark_add(SPARK_DUST, (hall_x0 + 8 + num_random(hall_x1 - hall_x0 - 16)) << 8, (hall_y0 + 2) << 8, num_spread(60), 300, 60, skin_tone[C_SILK + num_random(3)], 2);
      if (t % 12 == 0) sound_play(SFX_CRUMBLE, 130, 160 + num_random(60));
      return;
    }
    if (t < STORM_RISES + STORM_SWEEPS){
      int k = t - STORM_RISES;
      b->x += (x0 + (x1 - x0) / STORM_SWEEPS * k - b->x) / 3;
      b->y += (high - b->y) / 4;
      b->vx = (x1 - x0) / STORM_SWEEPS;
      b->vy = 0;
      if (t % STORM_EVERY == 0) storm_drop(b->x + num_spread(36 * f), b->y + 40 * f);
      if (t % 10 == 0) sound_play(SFX_WHOOSH, 160, 300 + num_random(80));
      return;
    }
    spent = 1;
    spent_held = 0;
    mother_go(b, MO_FALLS);
    return;
  }

  if (b->state == MO_FALLS){
    if (t == 1){
      /* Through the galleries, down to the floor of the hall. */
      floor_y = (hall_y1 << 8) - LIES_ABOVE * f;
      b->vy = 0;
    }
    if (b->y < floor_y){
      b->vy = num_min(b->vy + 40, 1300);
      b->y = num_min(b->y + b->vy, floor_y);
      b->x += b->vx;
      b->vx = b->vx * 15 / 16;
      if (b->y == floor_y){
        game_shake(2600);
        sound_play(SFX_CROAK, 256, 90);
        spark_burst(SPARK_DUST, b->x, b->y + 60 * f, 30, 900, 0, -200, 50, skin_tone[C_SILK + 1], 2);
      }
    }
    /* Spent, she lies longer than under a lantern (beast.c moves the timer on
     * before each think, so this holds it; the marks around her wait too). */
    if (spent && t == FALL_TICKS && spent_held < SPENT_LIES){
      spent_held++;
      b->timer--;
    }
    if (t == FALL_TICKS + FALL_LIES - 30){
      sound_play(SFX_WARN, 200, 150);
      sound_play(SFX_FLUTTER, 230, 100);
    }
    if (t >= FALL_TICKS + FALL_LIES){
      /* Up, and at him before she drinks again. */
      b->vy = -500;
      owed = 2;
      spent = 0;
      mother_go(b, b->a >= 2 ? MO_GUSTS : MO_SEEKS);
    }
    return;
  }

  /* MO_RAGES: she hangs back a moment, screaming, then rushes straight at where
   * he is, and brakes. Every third time a gust instead, every fourth scales. */
  int cycle = RAGE_WARNS + RAGE_RUSH + RAGE_BRAKE;
  int u = t % cycle;
  if (u == 0 && t > 0 && game_bites() && !stormed && b->life * 8 <= b->most){
    stormed = 1;
    mother_go(b, MO_STORMS);
    return;
  }
  if (u == 0 && t > 0){
    rage_count++;
    if (rage_count % 3 == 0){
      mother_go(b, MO_GUSTS);
      return;
    }
    if (rage_count % 4 == 0){
      mother_go(b, MO_SHEDS);
      return;
    }
  }
  if (u < RAGE_WARNS){
    int x;
    int y;
    /* From the side of him that she is on, unless a wall is too close to him
     * there: then she would come down on him from above, where a leap goes into
     * her (as it did in the tests). From where there is room she comes low
     * across the floor, and a leap straight up clears her wherever he is. */
    int side = b->x < wick.x ? -1 : 1;
    int room = RAGE_ACROSS * f * 3 / 4;
    if (side < 0 && wick.x - (hall_x0 << 8) < room) side = 1;
    else if (side > 0 && (hall_x1 << 8) - wick.x < room) side = -1;
    hang_back(b, side, RAGE_ACROSS * f, 50 * f, &x, &y);
    mother_fly(b, x, y, 900, 36);
    keep_in(b, LOW_BODY);
    if (u == 1){
      struck_once = 0;
      rage_held = 0;
      sound_play(SFX_WARN, 250, 230);
      sound_play(SFX_ROAR, 230, 200);
    }
    /* She sets off only from far enough for a dodge to have time (a rush that
     * missed may have left her beside him): until she is, the scream goes on.
     * beast.c moves the timer on before each think, so this holds it. */
    if (u == RAGE_WARNS - 2 && rage_held < RAGE_HOLDS && num_length((wick.x - b->x) >> 8, (wick.y - b->y - 30 * f) >> 8) < RAGE_FROM * f / 256){
      rage_held++;
      b->timer--;
    }
    if (u == RAGE_WARNS - 1){
      int dx = num_clamp(wick.x - b->x, -30000, 30000);
      int dy = num_clamp(wick.y - b->y - 30 * f, -30000, 30000);
      int l = num_length(dx, dy) + 1;
      b->vx = dx * RAGE_SPEED / l;
      b->vy = dy * RAGE_SPEED / l;
      sound_play(SFX_WHOOSH, 240, 140);
    }
    return;
  }
  if (u >= RAGE_WARNS + RAGE_RUSH){
    b->vx = b->vx * 7 / 8;
    b->vy = b->vy * 7 / 8;
  }
  int vx = b->vx;
  b->x += b->vx;
  b->y += b->vy;
  if ((keep_in(b, RAGE_LOW) & KEPT_END) && u <= RAGE_WARNS + RAGE_RUSH){
    /* A rush that runs into an end of the hall: she reels back from it and
     * brakes at once. Held there she would wait at the foot of the wall for
     * whoever leapt out of her way, and he would come down on her. */
    b->vx = -vx * RAGE_REELS / 256;
    b->vy = b->vy / 2;
    b->timer += RAGE_WARNS + RAGE_RUSH - u;
    sound_play(SFX_CRUMBLE, 240, 110);
    game_shake(900);
    spark_burst(SPARK_FLAKE, b->x + (vx > 0 ? 20 : -20) * f, b->y + 30 * f, 14, 900, -vx / 3, 0, 60, skin_tone[C_PALE + 1], 1);
  }
}

/* How much of a blow she feels, in sixteenths, by what she is doing and where
 * it strikes her (part as from mother_touches). In flight the dust of her
 * wings and her fur take the blows: her body feels three sixteenths of one, her
 * wings one; once her wings have burnt, twice as much and more. While she
 * drinks her body is open (her wings half); braking after a rush, two thirds
 * (her wings a third); lying under a fallen lantern, half (her wings a
 * quarter). */
static int felt(struct Beast* b, int part){
  int u = b->timer % (RAGE_WARNS + RAGE_RUSH + RAGE_BRAKE);
  int k = b->state == MO_FEEDS ? 16 : b->state == MO_RAGES && u >= RAGE_WARNS + RAGE_RUSH ? 11 : b->state == MO_FALLS && b->timer >= FALL_TICKS / 2 ? (spent ? 16 : 8) : b->a == 3 ? 6 : 3;
  return part == 2 ? k / 2 : k;
}

/* Blows as felt (above), rounded at random so that small ones count for what
 * they are; where her dust takes most of one, it flies. While she drinks she
 * hangs her whole weight from the lantern: a blow of fire on her or on it
 * brings it down on her at once (and is spent on the chain). */
static int mother_struck(struct Beast* b, int points, int hue, int x, int y){
  /* Her own burning (beast.c harms a burning creature every 16 ticks): it
   * harms her as a blow would, but is not let through to beast_harm, which
   * would light her again each time, and she would burn for the rest of the
   * fight. */
  if (b->burning > 0 && hue == b->burn_hue && points <= 3 && b->age % 16 == 0){
    if (b->life <= points) return points;
    b->life -= beast_bears(b, (points * felt(b, 1) + num_random(16)) >> 4);
    return 0;
  }
  if (b->state == MO_COMES && !drinking(b)){
    spark_burst(SPARK_FLAKE, x, y, 2, 300, 0, 0, 30, skin_tone[C_PALE + 1], 1);
    return 0;
  }
  /* While she lies she cannot turn to her next phase: blows take her no lower
   * than its end until she is up, so that no phase is passed over; and if that
   * is before the fight, not even to its end. */
  if (b->state == MO_FALLS){
    int floor = b->a == 1 ? early ? b->most * 3 / 4 : b->most * 2 / 3 : b->a == 2 ? b->most / 4 : 0;
    points = num_min(points, num_max(0, b->life - floor));
    if (points <= 0) return 0;
  }
  if (hue >= HUES) return points;
  if (drinking(b) && b->c == LURE_HALL && b->d >= 0 && beasts[b->d].kind == lamp_kind && points >= FEED_DROPS){
    lamp_drop(&beasts[b->d], 0);
    return 0;
  }
  int k = felt(b, mother_touches(b, x, y, 600));
  points = (points * k + num_random(16)) >> 4;
  if (k < 8) spark_burst(SPARK_FLAKE, x, y, 2, 300, 0, 0, 30, skin_tone[C_PALE + 1], 1);
  return points;
}

/* Marks in a ring around her while she lies open, as many lit as there is time
 * left of it, of `all` ticks: they go out one by one, clockwise from the top, and
 * the last ones beat. */
static void open_marks(int x, int y, int r, int left, int all){
  int lit = (left * OPEN_MARKS + all - 1) / all;
  int beat = lit <= 3 && (play.time & 8);
  for (int i = 0; i < OPEN_MARKS; i++){
    int a = i * TURN / OPEN_MARKS - TURN / 4;
    int c = num_cos(a);
    int s = num_sin(a);
    int from = r;
    int to = r + (9 << 8);
    int x0 = x + (c * (from >> 4) >> 8);
    int y0 = y + (s * (from >> 4) >> 8);
    int x1 = x + (c * (to >> 4) >> 8);
    int y1 = y + (s * (to >> 4) >> 8);
    skin_open();
    skin_limb(x0, y0, 460, x1, y1, 700, SKIN_GLOOM);
    skin_layer = 2;
    if (i < lit) skin_limb(x0, y0, 220, x1, y1, 450, SKIN_FIRE(saved.hue, beat ? 5 : 7));
    else skin_limb(x0, y0, 120, x1, y1, 200, SKIN_GLOOM + 2);
    skin_close(0);
  }
}

/* What is left of the lantern that fell on her lies on her back, burning, while
 * she lies. */
#define WRECK_SIZE 512                /* of 256, as lamp_paint draws one she drinks from */
static void wreck_draw(struct Beast* b){
  int f = b->f;
  int x = b->x + 4 * f;
  int y = b->y + 16 * f;
  int waver = num_sin(play.time * 37) + num_sin(play.time * 59) >> 8;
  int ring = (LAMP_LONG >> 6) * WRECK_SIZE >> 8;
  int a = TURN / 4 + 30;                                    /* on its side, its ring towards her head */
  if (b->timer >= FALL_TICKS + FALL_LIES - 20) return;     /* she shakes it off */
  skin_open();
  skin_part(part_lantern, x + (num_sin(a) * ring >> 6), y - (num_cos(a) * ring >> 6), a, 0, WRECK_SIZE, WRECK_SIZE);
  skin_layer = 2;
  skin_ball(x + waver * 4, y - 500, 900 + waver * 3, SKIN_FIRE(HUE_CARBON, 6));
  skin_ball(x - 1700 - waver * 3, y - 1200, 520, SKIN_FIRE(HUE_CARBON, 5));
  skin_ball(x + 1800, y - 900 + waver * 3, 440, SKIN_FIRE(HUE_CARBON, 7));
  skin_close(0);
  fire_lamp(x, y, 30, HUE_CARBON, 1000 + waver * 8);
}

/* Her picture for the state she is in, and her eyes, which blaze up before every
 * attack. */
static void mother_draw(struct Beast* b){
  int f = b->f;
  int t = b->timer;
  int move = mv_mother_flies;
  int time = b->age;
  int tilt = num_clamp(b->vx / 8, -60, 60);
  if (drinking(b)) move = mv_mother_feeds;
  else if (b->state == MO_GUSTS){
    move = mv_mother_gusts;
    time = t;
  } else if (b->state == MO_FALLS){
    move = mv_mother_falls;
    time = num_min(t, FALL_TICKS);
    tilt = 0;
  } else if (b->state == MO_RAGES || b->state == MO_STORMS) move = mv_mother_rages;
  else if (b->state == MO_SWOOPS && t < SWOOP_WARNS) time = b->age * 2;
  else if (b->state == MO_SHEDS && t < SHED_WARNS){
    time = b->age * 3;
    tilt += num_sin(b->age * 120) >> 8;
  }
  /* Down out of the dark: she is dark herself until she is in the light. */
  skin_open();
  if (b->state == MO_COMES) skin_most = 40 + num_min(t, 120) / 2;
  if (b->a == 3 && move == mv_mother_flies) act_swap(part_wing, part_burnt);
  if (move >= 0) act_draw(move, time, b->x, b->y, tilt, 0, f);
  else {
    int beat = num_sin(b->age * 40) >> 4;
    skin_limb(b->x, b->y, 600, b->x - 70 * f, b->y - beat * 8, 5000, C_PALE);
    skin_limb(b->x, b->y, 600, b->x + 70 * f, b->y - beat * 8, 5000, C_PALE);
    skin_layer = 2;
    skin_limb(b->x, b->y - 20 * f, 4000, b->x, b->y + 60 * f, 5000, C_PALE + 1);
  }
  skin_close(b->flash);
  /* Her eyes hold a light that blazes before she strikes. */
  int warns = (b->state == MO_SWOOPS && t < SWOOP_WARNS) || (b->state == MO_RAGES && t % (RAGE_WARNS + RAGE_RUSH + RAGE_BRAKE) < RAGE_WARNS) || (b->state == MO_GUSTS && t < GUST_STRIKES) || (b->state == MO_SHEDS && t < SHED_WARNS) || (b->state == MO_STORMS && t < STORM_RISES);
  if (warns) fire_lamp(b->x, b->y - 26 * f, 10 + (t & 7), HUE_STRONTIUM, 700 + (num_sin(t * 80) >> 3));
  fire_lamp(b->x, b->y + 20 * f, 14, b->a == 3 ? HUE_CARBON : HUE_MAGNESIUM, b->a == 3 ? 700 : 260);
  if (drinking(b)){
    /* The lantern she drinks from, over her head, and its light running
     * into her mouth. */
    if (b->c == LURE_HALL && b->d >= 0 && beasts[b->d].kind == lamp_kind) lamp_paint(&beasts[b->d], 0);
    drink_draw(b);
  }
  if (b->state == MO_GUSTS) wind_draw(b);
  /* Where his fire does most: at the lantern she hangs from, and at her while
   * she lies under it, for as long as the marks around her last. */
  if (b->state == MO_FEEDS && b->c == LURE_HALL) thing_mark(b->home_x, b->home_y, 18);
  if (b->state == MO_FALLS){
    if (!spent) wreck_draw(b);
    if (t >= FALL_TICKS / 2) open_marks(b->x, b->y + 30 * f, 64 * f, FALL_TICKS + FALL_LIES - t, FALL_TICKS / 2 + FALL_LIES);
  }
}

/* The hall burns around her: what is left of her is drawn by hall_draw. */
static int end_time;                 /* ticks since she fell; 0 when no end is played */
static int end_x;
static int end_y;
static int end_size;
static int end_floor;
static int end_vy;

/* Hand her over to the burning of the hall (hall_tick), which goes on for some seconds
 * without her as a creature. */
static void mother_dies(struct Beast* b){
  mother = -1;
  end_time = 1;
  end_x = b->x;
  end_y = b->y;
  end_size = b->f;
  end_vy = 0;
  end_floor = (hall_y1 << 8) - LIES_ABOVE * b->f;
  for (int k = 0; k < SCALES; k++) scales[k].life = 0;
  spark_fire(SPARK_SPARK, b->x, b->y, 60, 1500, 0, -300, HUE_CARBON);
  sound_play(SFX_ROAR, 256, 100);
}

/* ---- The one that follows ---- */

/* "pale": a small moth that came out of her ashes. It flutters around Wick,
 * drinks nothing, and nothing harms it. */
static void pale_think(struct Beast* b){
  int a = b->age * 6 + b->a;
  int tx = wick.x + (num_cos(a) * 22 >> 4) - wick.facing * 2000;
  int ty = wick.y - 3600 + (num_sin(a * 2) * 6 >> 4);
  beast_fly(b, num_clamp(tx - b->x, -20000, 20000) / 24, num_clamp(ty - b->y, -20000, 20000) / 24, 30, 600);
}

/* Nothing harms it. */
static int pale_struck(struct Beast* b, int points, int hue, int x, int y){ return 0; }

/* A moth of the painted kind, small and lit from inside. */
static void pale_draw(struct Beast* b){
  skin_open();
  if (mv_moth_flies >= 0) act_draw(mv_moth_flies, b->age, b->x, b->y, num_clamp(b->vx / 6, -60, 60), 0, 150);
  else skin_ball(b->x, b->y, 500, C_PALE + 1);
  skin_close(4);
  fire_lamp(b->x, b->y, 5, HUE_MAGNESIUM, 240);
}

/* ---- The hall's own hooks, from stratum2.c ---- */

void hall_enter(void){
  mother = -1;
  end_time = 0;
  gust_push = 0;
  slow_left = 0;
  for (int k = 0; k < SCALES; k++) scales[k].life = 0;
  part_lantern = skin_figure("lantern");
  part_link = skin_figure("link");
  part_wing = skin_figure("mother-wing");
  part_burnt = skin_figure("mother-burnt");
}

/* How the hall burns at the end: her oil runs both ways along the floor from
 * where she fell, burning, and burning silk comes down all over the picture.
 * Fire in the world is dear. Every flame there turns to smoke that the world
 * moves for seconds, in the one job of each picture that the machine cannot
 * share out (scene_move), and with fire laid as freely as it was at first, the
 * machine showed twelve pictures a second for all of the end. So the oil is lit
 * by small flames and burns on by itself, and the floor around and the ends of
 * the runs throw sparks rather than fire. */
#define END_RUNS_FROM 20             /* ticks after her fall */
#define END_RUNS_TO 300
#define END_RUN_SPEED 330            /* 1/256 cells a tick, each way */

void hall_tick(void){
  /* After a lantern fell on her every other tick stands still (game_stop holds
   * the tick after this one, and with it this hook). */
  if (slow_left > 0){
    slow_left--;
    game_stop(1);
  }
  scales_tick();
  lamps_bare = 0;
  if (mother >= 0) for (int i = 0; i < BEASTS; i++) lamps_bare += beasts[i].kind == lamp_kind && beasts[i].state == LAMP_BARE;
  if (!end_time) return;
  int t = end_time++;
  if (t >= END_RUNS_FROM && t < END_RUNS_TO && t % 3 == 0){
    int run = (t - END_RUNS_FROM) * END_RUN_SPEED >> 8;
    for (int side = -1; side <= 1; side += 2){
      int x = (end_x >> 8) + side * run;
      if (x <= hall_x0 + 4 || x >= hall_x1 - 4) continue;
      scene_edit(EDIT_POUR, x, hall_y1 - 4, 3, OIL, 150);
      scene_edit(EDIT_FIRE, x, hall_y1 - 3, 2, HUE_CARBON, 170);
      spark_fire(SPARK_EMBER, x << 8, (hall_y1 - 4) << 8, 3, 300, 0, -260, HUE_CARBON);
    }
  }
  if (t < 380){
    /* Wherever Wick looks the floor burns, and burning threads come down. */
    int x = scene->view.x + num_random(SCREEN_W);
    int y = scene->view.y + 2;
    if (t % 2 == 0) spark_add(SPARK_SPARK, x << 8, y << 8, num_spread(80), 100, 70 + num_random(40), fire_tone(HUE_CARBON, 3 + num_random(4)), 2 + SPARK_ADD);
    if (t % 8 == 0) spark_carry((x + 61) << 8, y << 8, num_spread(120), 0, CELL(FLAME, FLAME_COL(HUE_CARBON, 6)));
    if (t >= END_RUNS_FROM && t % 6 == 0){
      int fx = scene->view.x + 8 + num_random(SCREEN_W - 16);
      if (fx > hall_x0 + 4 && fx < hall_x1 - 4) spark_fire(SPARK_EMBER, fx << 8, (hall_y1 - 3) << 8, 3, 260, 0, -220, HUE_CARBON);
    }
  }
  /* She falls, burning, and lies there; the silk of the hall catches and comes
   * down in flames all around. */
  if (end_y < end_floor){
    end_vy = num_min(end_vy + 34, 1200);
    end_y = num_min(end_y + end_vy, end_floor);
    if (end_y == end_floor){
      /* All the lamp oil she ever drank runs out of her, and catches. */
      game_shake(2400);
      sound_play(SFX_CROAK, 256, 80);
      scene_edit(EDIT_POUR, end_x >> 8, hall_y1 - 8, 6, OIL, 200);
      scene_edit(EDIT_FIRE, end_x >> 8, (end_y >> 8) + 50, 4, HUE_CARBON, 200);
      spark_fire(SPARK_EMBER, end_x, end_y + (50 << 8), 30, 900, 0, -500, HUE_CARBON);
    }
  }
  if (t < 240 && t % 4 == 0) spark_fire(SPARK_EMBER, end_x + num_spread(60 * end_size), end_y + num_spread(40 * end_size), 3, 400, 0, -200, HUE_CARBON);
  if (t < 400 && t % 7 == 0){
    int x = hall_x0 + 10 + num_random(num_max(hall_x1 - hall_x0 - 20, 1));
    scene_edit(EDIT_KINDLE, x, hall_y0 + 5, 8, HUE_CARBON, 200);
    spark_carry(x << 8, (hall_y0 + 12) << 8, num_spread(200), 100, CELL(FLAME, FLAME_COL(HUE_CARBON, 6)));
  }
  if (t == 200){
    mote_embers(end_x, end_y, 160);
    mote_add(MOTE_FLAME, end_x, end_y, 14);
    scene_edit(EDIT_POUR, end_x >> 8, (end_y >> 8) + 40, 12, ASH, 200);
    spark_burst(SPARK_FLAKE, end_x, end_y + 30 * end_size, 60, 1000, 0, -300, 90, skin_tone[C_SILK], 2);
  }
  if (t == 270){
    struct Beast* p = beast_spawn("pale", end_x, end_y + 30 * end_size);
    if (p) p->a = num_random(TURN);
    sound_play(SFX_FLUTTER, 120, 420);
  }
  if (t > 420) end_time = 0;
}

void hall_draw(void){
  scales_draw();
  if (!end_time) return;
  int t = end_time;
  /* The two ends of the burning oil light the hall as they run. */
  if (t >= END_RUNS_FROM && t < END_RUNS_TO){
    int run = (t - END_RUNS_FROM) * END_RUN_SPEED;
    for (int side = -1; side <= 1; side += 2){
      int x = end_x + side * run;
      if (x > (hall_x0 + 4) << 8 && x < (hall_x1 - 4) << 8) fire_lamp(x, (hall_y1 - 8) << 8, 24, HUE_CARBON, 1100 + (num_sin(t * 70 + side * 300) >> 4));
    }
  }
  if (t > 240) return;
  /* She chars from the edges in: darker and darker, then gone in flakes. */
  if (t > 170 && (t & 1)) return;
  skin_open();
  skin_most = num_max(30, 96 - t / 3);
  skin_tint = (TONE(10, 3, 0) << 2) * (t & 2) / 2;
  if (mv_mother_falls >= 0) act_draw(mv_mother_falls, num_min(t, FALL_TICKS), end_x, end_y, 0, 0, end_size);
  skin_close(0);
  fire_lamp(end_x, end_y + 30 * end_size, 26, HUE_CARBON, 1200 - t * 4);
}

void root_mother(void){
  struct Kind* k;
  k = beast_kind("mother", MOTHER_LIFE, 9000, MOTHER_TOUCH, mother_think, mother_draw);
  mother_kind = k;
  k->flags = KIND_BOSS;
  k->begin = mother_begin;
  k->touches = mother_touches;
  k->struck = mother_struck;
  k->dies = mother_dies;
  k = beast_kind("hall-lamp", 1, 2700, 0, lamp_think, lamp_draw);
  lamp_kind = k;
  k->flags = KIND_CALM | KIND_HIDDEN;
  k->begin = lamp_begin;
  k->struck = lamp_struck;
  k->dies = lamp_dies;
  k = beast_kind("pale", 1, 800, 0, pale_think, pale_draw);
  k->flags = KIND_CALM | KIND_HIDDEN;
  k->struck = pale_struck;
}
