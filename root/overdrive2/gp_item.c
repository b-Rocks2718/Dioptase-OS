/* What lies on the road during a race (gp.h): pads and ramps, strings of bulbs, rows of cassettes, and what the cassettes
 * have been turned into: puddles, cones, flares on their way. Whoever leads gets what one leaves behind, whoever is last
 * what carries one forward. */
#include "../crt/string.h"
#include "gp.h"
#include "thing.h"
#include "things.h"

struct Lying g_lying[LYING_MAX];
int g_lyings;
static short bulb_colours[6] = {0x4AF, 0x5F6, 0xF95, 0x46F, 0xD5F, 0x5DF};

/* Put something down at a place of the lap. */
static struct Lying* lay(int kind, int at, int side, int half, int wide){
  int i = 0;
  while (i < LYING_MAX && g_lying[i].kind) ++i;
  if (i == LYING_MAX) return NULL;
  struct Lying* l = &g_lying[i];
  if (i >= g_lyings) g_lyings = i + 1;
  memset(l, 0, sizeof(struct Lying));
  l->kind = kind;
  l->at = lap_wrap(at);
  l->side = side;
  l->half = half;
  l->wide = wide;
  l->from = l->to = NONE;
  lap_spot(&l->spot, l->at, side);
  road_lie(&l->lie, &l->spot);
  return l;
}

/* The same for something that the file has put on a road, which may be a short cut. */
static struct Lying* lay_thing(int kind, struct Spot* s, int half, int wide){
  int branch;
  int at = lap_of(s, &branch);
  if (at < 0) return NULL;
  struct Lying* l = lay(kind, at, lap_side(s), half, wide);
  if (!l) return NULL;
  l->branch = branch;
  l->spot = *s;
  l->spot.over = 0;
  l->spot.yaw = lap_back(s) ? ANGLE_HALF : 0;
  road_lie(&l->lie, &l->spot);
  return l;
}

void items_open(void){
  g_lyings = 0;
  for (int i = 0; i < LYING_MAX; ++i) g_lying[i].kind = 0;
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = &g_region.things[i];
    struct Spot s;
    if (t->edge < 0) continue;
    s.edge = t->edge;
    s.along = FROM_UNITS(t->along);
    s.across = FROM_UNITS(t->across);
    s.over = 0;
    s.yaw = 0;
    int way = lap_back(&s) ? -1 : 1;
    if (t->kind == THING_PAD) lay_thing(LIES_PAD, &s, CM(t->p[0]), CM(t->p[1]));
    else if (t->kind == THING_RAMP) lay_thing(LIES_RAMP, &s, M(3), M(20));
    else if (t->kind == THING_BULBS && !g_prix.alone){
      for (int k = 0; k < t->p[0]; ++k){
        struct Spot b = s;
        b.along += way * CM(t->p[1]) * k;
        b.across += CM(t->p[2]) / fx_max(t->p[0] - 1, 1) * k;
        if (road_cross(&b) < 0) break;
        struct Lying* l = lay_thing(LIES_BULB, &b, CM(150), CM(110));
        if (l) l->colour = bulb_colours[(i + k) % 6];
      }
    } else if (t->kind == THING_TAPES && !g_prix.alone){
      for (int k = 0; k < t->p[0]; ++k){
        struct Spot b = s;
        b.across += CM(t->p[1]) * (2 * k - t->p[0] + 1) / 2;
        lay_thing(LIES_TAPE, &b, CM(120), CM(110));
      }
    }
  }
}

/* How far something lies before a racer along the lap, 16.16 m, negative behind him. */
static int before(struct Racer* r, struct Lying* l){
  int by = l->at - r->at;
  if (by > g_lap.length / 2) by -= g_lap.length;
  else if (by < -g_lap.length / 2) by += g_lap.length;
  return by;
}

void bulbs_scatter(struct Racer* r, int many){
  many = fx_min(many, r->bulbs);
  r->bulbs -= many;
  if (r->branch) return;
  for (int i = 0; i < many; ++i){
    struct Step* s = lap_step(r->at);
    int side = fx_clamp(r->side + CM(fx_random(&g_seed, 600) - 300), -CM(s->left - 100), CM(s->right - 100));
    struct Lying* l = lay(LIES_BULB, r->at + CM(fx_random(&g_seed, 1000) + 300), side, CM(150), CM(110));
    if (!l) return;
    l->colour = bulb_colours[fx_random(&g_seed, 6)];
    l->life = 60 * 9;
    l->gone = 25;
  }
}

/* Splinters where something has gone to pieces. */
static void pieces(struct Lying* l, int colour, int many){
  for (int i = 0; i < many; ++i){
    unsigned k = fx_rand(&g_seed);
    spark_new(l->lie.x, l->lie.y, l->lie.z + CM(40), (int)(k & 0x3FFF) - 0x2000, (int)(k >> 9 & 0x3FFF) - 0x2000, (int)(k >> 19 & 0x1FFF), 26 + i, 12 + (i & 7) * 3, colour, SPARK_SPLINTER);
  }
}

/* ---- What is in a cassette ---- */

/* What comes out for whom, in shares: the first, 2nd and 3rd, 4th to 6th, 7th to 9th, the last three. */
static char chances[5][ITEMS] = {
  {0, 14, 6, 44, 30, 0, 14, 0, 0, 0},
  {0, 22, 24, 18, 18, 8, 10, 0, 0, 0},
  {0, 34, 26, 8, 6, 14, 8, 2, 6, 0},
  {0, 36, 14, 0, 0, 20, 6, 8, 18, 0},
  {0, 24, 0, 0, 0, 14, 4, 10, 24, 26}
};

#define PEACE 900                    /* beats after the start */

/* Between two blackouts everybody gets to see the road for a while: until then a rope comes out instead. */
#define LIT_BEATS 1500
static int dark_at;                  /* when the last one was played */
static int just_dark(void){
  int since = g_prix.time - dark_at;
  return dark_at && since >= 0 && since < LIT_BEATS;
}

/* What the next cassette is for somebody at this place. */
static int draws(struct Racer* r){
  int group = r->place == 1 ? 0 : r->place < 4 ? 1 : r->place < 7 ? 2 : r->place < 10 ? 3 : 4;
  int sum = 0;
  for (int i = 1; i < ITEMS; ++i) sum += chances[group][i];
  int k = fx_random(&g_seed, sum);
  for (int i = 1; i < ITEMS; ++i){
    k -= chances[group][i];
    if (k < 0) return i == ITEM_BLACKOUT && just_dark() ? ITEM_ROPE : i;
  }
  return ITEM_NITRO;
}

/* A cassette goes into the radio, or waits behind the one that is in it. */
static void takes(struct Racer* r){
  if (r->item && r->spare) return;
  int got = draws(r);
  if (r->item){
    r->spare = got;
    return;
  }
  r->item = got;
  r->many = got == ITEM_NITRO && r->place > 7 && fx_random(&g_seed, 100) < 40 ? 3 : 1;
  r->rattles = 55;
  r->waits = 50 + fx_random(&r->dice, 160);
}

/* What can hang behind the car first and be let go later. */
static int droppable(int item){ return item == ITEM_OIL || item == ITEM_WORKS || item == ITEM_FLARE; }

/* One of what is in hand has been used up. */
static void used(struct Racer* r){
  r->drags = 0;
  if (--r->many > 0) return;
  r->item = r->spare;
  r->spare = 0;
  r->many = r->item == ITEM_NITRO && r->place > 6 ? 2 : 1;
  r->rattles = r->item ? 14 : 0;
  r->waits = 60 + fx_random(&r->dice, 160);
}

/* Somebody blows the horn: everybody near is thrown aside, what lies near and what flies is gone. */
static void horn(struct Racer* r){
  r->horn = 26;
  gp_sound(r, SFX_GP_MEGA_HORN, 255);
  for (int i = 0; i < g_prix.many; ++i){
    struct Racer* o = &g_racers[i];
    if (o == r || o->branch != r->branch || fx_abs(gp_ahead(r, o)) > M(16)) continue;
    if (o == g_racers && !gp_may(r)) continue;
    if (!gp_blow(o, 40, 1)) continue;
    if (o == g_racers) gp_took(r, 1);
    gp_blame(o, r, ITEM_HORN);
    int way = o->side > r->side ? 1 : -1;
    o->car->push = (lap_back(&o->car->at) ? -way : way) * CM(38);
  }
  for (int i = 0; i < g_lyings; ++i){
    struct Lying* l = &g_lying[i];
    if (l->branch != r->branch || fx_abs(before(r, l)) > M(l->kind == LIES_FLARE ? 30 : 18)) continue;
    if (l->kind != LIES_OIL && l->kind != LIES_WORKS && l->kind != LIES_FLARE) continue;
    pieces(l, 0x7BF, 6);
    l->kind = 0;
  }
}

/* The next one before somebody, within so many metres; NULL: nobody. */
static struct Racer* next_ahead(struct Racer* r, int metres){
  if (r->place < 2) return NULL;
  struct Racer* o = g_order[r->place - 2];
  return o->done || gp_ahead(r, o) > M(metres) ? NULL : o;
}

/* And the next one behind, for whoever looks back. */
static struct Racer* next_behind(struct Racer* r, int metres){
  if (r->place >= g_prix.many) return NULL;
  struct Racer* o = g_order[r->place];
  return o->done || gp_ahead(o, r) > M(metres) ? NULL : o;
}

int rope_on_us(void){
  for (int i = 1; i < g_prix.many; ++i) if (g_racers[i].towed && !g_racers[i].tows) return 1;
  return 0;
}

struct Dropped g_let_go;

/* The display shows what leaves our hands. */
static void dropped(int what, int ahead){
  g_let_go.at = g_beats;
  g_let_go.what = what;
  g_let_go.ahead = ahead;
}

/* Whom somebody hits: the next one before him, or the one before that, if that is us and he may not. */
static struct Racer* aim(struct Racer* r, int metres){
  struct Racer* o = next_ahead(r, metres);
  if (o != g_racers || r == g_racers || gp_may(r)) return o;
  if (o->place < 2) return NULL;
  o = g_order[o->place - 2];
  return o->done || gp_ahead(r, o) > M(metres) ? NULL : o;
}

void item_play(struct Racer* r, int ahead){
  struct Lying* l;
  struct Racer* o;
  if (!r->item || r->rattles || r->hit || r->fetched || r->car->fall) return;
  switch (r->item){
  case ITEM_NITRO:
    gp_push(r, SPEED(25), 62);
    gp_sound(r, SFX_GP_NITRO, 240);
    break;
  case ITEM_FLARE:
    l = lay(LIES_FLARE, r->at + (ahead < 0 ? -M(5) : M(4)), r->side, CM(90), CM(110));
    if (!l) return;
    o = ahead < 0 ? next_behind(r, 160) : aim(r, 260);
    if (o == g_racers) gp_took(r, 0);        /* it counts when it hits */
    l->colour = 0;
    if (r == g_racers) dropped(ITEM_FLARE, ahead >= 0);
    l->from = r->no;
    l->to = o ? o->no : NONE;
    l->v = fx_max(r->car->v + SPEED(26), gp_quick(SPEED(96)));
    if (ahead < 0){
      l->back = 1;
      l->v = fx_max(r->car->v - SPEED(38), SPEED(8));
    }
    l->life = 60 * 6;
    l->branch = r->branch;
    gp_sound(r, SFX_GP_FLARE_LAUNCH, 230);
    break;
  case ITEM_OIL:
  case ITEM_WORKS:
    if (r->branch) return;           /* not in a lane where nobody could get round it */
    l = lay(r->item == ITEM_OIL ? LIES_OIL : LIES_WORKS, r->at + (ahead ? r->car->v * 50 + M(18) : -M(5)), r->side, r->item == ITEM_OIL ? CM(150) : CM(60), r->item == ITEM_OIL ? CM(150) : CM(250));
    if (!l) return;
    l->from = r->no;
    l->life = 60 * 30;
    if (r == g_racers) dropped(r->item, ahead);
    l->gone = ahead ? 24 : 8;
    gp_sound(r, r->item == ITEM_OIL ? SFX_GP_OIL_GLUG : SFX_GP_WORKS_DROP, 210);
    break;
  case ITEM_ROPE:
    o = aim(r, 170);
    if (!o){
      if (r == g_racers) audio_effect(SFX_OVERDRIVE_OFF, 130);
      return;
    }
    r->towed = 170;
    r->tows = o->no;
    if (o == g_racers){
      gp_blame(o, r, ITEM_ROPE);
      gp_took(r, 0);
    }
    gp_sound(r, SFX_GP_ROPE_THROW, 230);
    break;
  case ITEM_HORN: horn(r); break;
  case ITEM_BLACKOUT:
    dark_at = g_prix.time;
    for (int i = 0; i < r->place - 1; ++i){
      o = g_order[i];
      if (o->done || o->light || o->bus || o->fetched || o->hit || o->car->fall) continue;
      /* There is nothing one could do against it, so it comes to us once in a race. */
      if (o == g_racers && g_prix.darks++ > g_prix.class / 2) continue;
      o->dark = 180;
      o->car->rushing = o->car->kick = o->push_beats = 0;
      gp_blame(o, r, ITEM_BLACKOUT);
    }
    audio_effect(SFX_GP_BLACKOUT_ON, 240);
    if (g_racers[0].dark) audio_effect(SFX_GP_BLACKOUT_SPUTTER, 220);
    break;
  case ITEM_LIGHT:
    r->light = 60 * 6;
    gp_push(r, SPEED(10), 60);
    gp_sound(r, SFX_GP_GHOST_ON, 240);
    break;
  case ITEM_BUS:
    r->bus = 60 * 6;
    gp_push(r, SPEED(14), 40);
    gp_sound(r, SFX_GP_BUS_HORN, 255);
    break;
  }
  used(r);
}

/* What is dragged behind somebody takes the blow for him. */
static int shielded(struct Racer* r, struct Lying* l){
  if (!r->drags || !droppable(r->item)) return 0;
  used(r);
  pieces(l, 0x7BF, 8);
  gp_sound(r, SFX_HIT_LIGHT, 220);
  return 1;
}

/* What lay on the road has turned us round: the pause begins, though it counts for nobody. */
static void taken(struct Racer* r){ if (r == g_racers) gp_took(NULL, 0); }

/* What happens when somebody is at the place of something. */
static void meets(struct Racer* r, struct Lying* l){
  int over = r->car->at.over > CM(60) || r->hop > 2 && r->hop < 13;
  switch (l->kind){
  case LIES_PAD:
    if (r->pad < 40 || r->car->at.over > CM(60)) return;
    r->pad = 0;
    gp_push(r, SPEED(20), 44);
    gp_sound(r, SFX_GP_PAD, 230);
    break;
  case LIES_BULB:
    if (r->bus) return;
    if (l->life) l->kind = 0;
    else l->gone = 60 * 3;
    r->bulbs = fx_min(r->bulbs + 1, BULBS_MOST);
    if (r == g_racers) audio_bulb(r->bulbs);
    break;
  case LIES_TAPE:
    if (r->bus) return;
    l->gone = 60 * 3 / 2;
    if (r == g_racers) audio_effect(SFX_GP_TAPE_TAKE, 230);
    if (r == g_racers && !r->item) audio_effect(SFX_GP_TAPE_RATTLE, 200);
    takes(r);
    break;
  case LIES_OIL:
    if (over || r->light) return;    /* one can hop over a puddle */
    if (r == g_racers && !gp_may(NULL)) return;
    l->kind = 0;
    gp_sound(r, SFX_GP_OIL_SLIP, 220);
    if (!r->bus && gp_blow(r, 58, 2)) taken(r), gp_blame(r, &g_racers[l->from], ITEM_OIL);
    break;
  case LIES_WORKS:
    if (r->car->at.over > CM(140) || r->light) return;
    l->kind = 0;
    pieces(l, 0x4AF, 14);
    gp_sound(r, SFX_GP_WORKS_CRASH, 240);
    if (!r->bus && (r != g_racers || gp_may(NULL)) && gp_blow(r, 58, 3)) taken(r), gp_blame(r, &g_racers[l->from], ITEM_WORKS);
    break;
  case LIES_FLARE:
    if (r->no == l->from && l->life > 60 * 6 - 40) return;
    if (r->car->shunt || r->light){
      /* A jump aside at the right moment: it flies on and has lost him. */
      if (l->to == r->no) l->to = NONE;
      if (r == g_racers) audio_effect(SFX_GP_FLARE_PASS, 230);
      l->life = fx_min(l->life, 50);
      return;
    }
    if (r == g_racers && l->to != r->no) return;      /* meant for somebody else, and we have not been warned: it goes by */
    l->kind = 0;
    gp_sound(r, SFX_GP_FLARE_HIT, 240);
    if (!shielded(r, l) && gp_blow(r, 66, 3)){
      gp_blame(r, &g_racers[l->from], ITEM_FLARE);
      if (r == g_racers) gp_took(&g_racers[l->from], 1);
    }
    break;
  }
}

/* A flare keeps to the line of the road until it is near whom it follows. */
static void flies(struct Lying* l){
  struct Racer* o = l->to >= 0 ? &g_racers[l->to] : NULL;
  int gap = o ? before(o, l) : 0;    /* negative: he is still before it */
  int goal = CM(lap_step(l->at + l->v * 20)->line);
  if (o && (l->back ? gap < -M(3) : gap > M(3))) l->to = NONE;
  if (o && (l->back ? gap < M(90) : gap > -M(70)) && o->branch == l->branch) goal = o->side;
  /* From the moment in which the display asks for it a leap aside always shakes it off. */
  if (o == g_racers && !l->back && gap > -M(WARN_NEAR) && o->car->shunt){
    l->to = NONE;
    o = NULL;
  }
  /* Whoever plays has a whole second from the warning to the blow, however near it was fired. */
  if (o == g_racers && !l->back && gap > -M(WARN_NEAR) && gap <= 0){
    int left = 60 - ++l->colour, room = fx_max(-gap - M(5), 0), v = o->car->v;
    l->v = left <= 0 ? fx_max(l->v, v + SPEED(26)) : room < left * SPEED(26) ? v + room / left : l->v;
  }
  l->at = lap_wrap(l->at + l->v);
  l->side = fx_toward(l->side, goal, CM(13));
  if (l->branch && lap_wrap(l->at - g_lap.cut[l->branch - 1].to) < g_lap.length / 2) l->branch = 0;
  lap_spot(&l->spot, l->at, l->side);
  l->spot.over = CM(70);
  road_lie(&l->lie, &l->spot);
  if (g_beats % 2) spark_new(l->lie.x, l->lie.y, l->lie.z, 0, 0, 200, 22, 40, 0x89B, SPARK_SMOKE);
  spark_new(l->lie.x, l->lie.y, l->lie.z, (g_beats * 7919 & 0xFFF) - 0x800, (g_beats * 6151 & 0xFFF) - 0x800, 400, 12, 5, 0x3AF, SPARK_LIGHT);
}

/* The rope: it pulls the one to the other, and slings him past when he is there. */
static void ropes(struct Racer* r){
  if (!r->towed) return;
  struct Racer* o = &g_racers[r->tows];
  int gap = gp_ahead(r, o);
  r->towed -= 1;
  /* A leap aside tears off a rope that somebody has thrown at us. */
  if (o == g_racers && o->car->shunt && r->towed < 160){
    r->towed = 0;
    gp_sound(o, SFX_GP_ROPE_RELEASE, 230);
    return;
  }
  if (r->hit || o->car->fall || o->fetched || o->light || gap > M(210)){ r->towed = 0; return; }
  gp_push(r, SPEED(20), 2);
  if (r->towed == 150) gp_sound(r, SFX_GP_ROPE_TAUT, 200);
  o->car->v -= o->car->v / 260;
  if (gap > M(7) && r->towed) return;
  r->towed = 0;
  gp_push(r, SPEED(24), 40);
  if (!o->safe && !o->bus) o->car->v = o->car->v * 7 / 8;
  gp_sound(r, SFX_GP_ROPE_RELEASE, 230);
}

void items_beat(void){
  for (int i = 0; i < g_prix.many; ++i){
    struct Racer* r = &g_racers[i];
    if (r->rattles && --r->rattles == 0 && r == g_racers) audio_effect(SFX_GP_TAPE_LOCK, 220);
    if (r->horn) r->horn -= 1;
    ropes(r);
  }
  for (int i = 0; i < g_lyings; ++i){
    struct Lying* l = &g_lying[i];
    if (!l->kind) continue;
    if (l->gone){ l->gone -= 1; continue; }
    if (l->kind == LIES_RAMP) continue;
    if (l->life && --l->life == 0){ l->kind = 0; continue; }
    if (l->kind == LIES_FLARE) flies(l);
    int reach = l->half + CM(120);
    int wide = l->wide + CM(60);
    for (int k = 0; k < g_prix.many; ++k){
      struct Racer* r = &g_racers[k];
      int by = r->at - l->at;
      if (by > reach || by < -reach || r->branch != l->branch) continue;
      int off = r->side - l->side;
      if (off > wide || off < -wide || r->fetched || r->car->fall || r->car->at.over > M(2)) continue;
      meets(r, l);
      if (!l->kind || l->gone) break;
    }
  }
}

int flare_near(struct Racer* r){
  int near = 0;
  for (int i = 0; i < g_lyings; ++i){
    struct Lying* l = &g_lying[i];
    if (l->kind != LIES_FLARE || l->to != r->no) continue;
    int by = -before(r, l);
    if (by > 0 && by < M(120) && (!near || by < near)) near = by;
  }
  return near;
}

int item_wish(struct Racer* r, int metres, int* side){
  int keen = g_drivers[r->who].keen;
  int best = 0;
  int far = M(metres);
  for (int i = 0; i < g_lyings; ++i){
    struct Lying* l = &g_lying[i];
    int by = l->at - r->at;
    if (by < -far) by += g_lap.length;
    if (by > far || by < M(4) || !l->kind || l->gone || l->branch != r->branch || l->kind == LIES_RAMP || l->kind == LIES_FLARE) continue;
    int off = fx_abs(l->side - r->side);
    if (l->kind == LIES_OIL || l->kind == LIES_WORKS){
      /* Round it, by those who look where they drive: over a puddle one can also hop. */
      if (off > l->wide + CM(150) || (i * 31 + r->who * 17) % 100 > g_drivers[r->who].clean) continue;
      int right = lap_step(l->at)->right, left = lap_step(l->at)->left;
      int way = r->side > l->side ? 1 : -1;
      if (way > 0 && l->side + l->wide + CM(150) > CM(right)) way = -1;
      if (way < 0 && l->side - l->wide - CM(150) < -CM(left)) way = 1;
      *side = l->side + way * (l->wide + CM(160));
      return 1000;
    }
    /* Only what lies nearly on his way. */
    if (off > by / 9 + CM(40)) continue;
    int worth = (l->kind == LIES_PAD ? 160 : l->kind == LIES_TAPE ? (r->item && r->spare ? 0 : 130) : r->bulbs < BULBS_MOST ? 70 : 0) * keen / 100 - (off >> 14) - (by >> 18);
    if (worth <= best) continue;
    best = worth;
    *side = l->side;
  }
  return best;
}

/* When one of the others plays what he has: not at once, and not for nothing. */
void item_think(struct Racer* r){
  if (!r->item || r->rattles) return;
  int hunted = droppable(r->item) || r->item == ITEM_HORN ? flare_near(r) : 0;
  if (hunted && fx_random(&r->dice, 100) < 3 + g_drivers[r->who].clean / 20){
    if (r->item == ITEM_HORN && hunted < M(24)) item_play(r, 0);
    else if (r->item != ITEM_HORN) r->drags = 60;
  }
  if (r->drags) r->drags -= 1;
  if (r->waits){ r->waits -= 1; return; }
  /* The first seconds belong to the driving: nobody is thrown about before he has had a cassette himself. */
  if (g_prix.time < PEACE && !g_prix.leg && (r->item == ITEM_FLARE || r->item == ITEM_HORN || r->item == ITEM_BLACKOUT)) return;
  struct Racer* back = r->place < g_prix.many ? g_order[r->place] : NULL;
  struct Racer* front = aim(r, 110);
  int chased = back ? gp_ahead(back, r) : M(400);
  int long_ago = ++r->patience > 60 * 9;
  int now = 0;
  switch (r->item){
  case ITEM_NITRO: now = !r->car->slide && !r->push_beats && (r->branch || fx_abs(lap_step(r->at + M(40))->bend) < 60); break;
  case ITEM_FLARE: now = front && gp_ahead(r, front) > M(10); break;
  case ITEM_OIL:
  case ITEM_WORKS: now = chased < M(26) && chased > M(4); break;
  case ITEM_ROPE: now = front && gp_ahead(r, front) > M(18); break;
  case ITEM_HORN:
    /* Not if it would only throw us, and he may not. */
    if (!gp_may(r) && fx_abs(gp_ahead(r, g_racers)) < M(18)) return;
    now = chased < M(11) || (front && gp_ahead(r, front) < M(11)); break;
  default: now = 1;
  }
  if (!now && !long_ago) return;
  r->patience = 0;
  item_play(r, 0);
  if (r->item) r->waits = fx_max(r->waits, 40);
}
