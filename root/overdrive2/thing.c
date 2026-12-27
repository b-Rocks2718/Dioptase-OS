/* What stands along the roads and answers. Every kind of thing is a case in three places: what it does
 * in a beat, what it does when lamps are flashed at it, what is drawn of it. Whether something has been
 * opened, lit or taken is one byte in the save for each thing of a region. */
#include "../crt/string.h"
#include "thing.h"
#include "traffic.h"
#include "things.h"
#include "figure.h"
#include "radio.h"
#include "rival.h"
#include "film.h"
#include "photo.h"
#include "hud.h"

#define UNITS_CM(n) ((n) * 64 / 25)
#define DONE 1                       /* open, awake, lit, taken, said */
#define THERE 8                      /* a figure that has been told to be there */


static unsigned char inside[THINGS_MAX];     /* we were in it a beat ago */
static short figure_of[THINGS_MAX];
static short lit[256];               /* how bright a style of lamp light should be */
static int count;
static int answered[THINGS_MAX];     /* the beat in which a figure has answered us, 0 not */
int g_station_ago;

static unsigned char* state_of(int i){ return &st.thing[st.region * THINGS_MAX + i]; }

void meet(int what){
  st.met |= what;
  g_keep = 1;
}

int met(int what){ return (st.met & what) != 0; }

void thing_spot(int i, struct Spot* s){
  struct Thing* t = &g_region.things[i];
  s->edge = t->edge;
  s->along = FROM_UNITS(t->along);
  s->across = FROM_UNITS(t->across);
  s->over = FROM_UNITS(t->over);
  s->yaw = 0;
  if (t->edge < 0) return;
  /* Which way it looks, against the road's own direction. */
  struct Lie lie;
  road_lie(&lie, s);
  int road = fx_atan2(lie.ahead[1], lie.ahead[0]);
  /* yaw in the file is counted against the sun, on the road to the right. */
  s->yaw = (road - t->yaw * 16) & ANGLE_MASK;
}

int station_thing(int number){
  for (int i = 0; i < count; ++i) if (g_region.things[i].kind == THING_STATION && g_region.things[i].p[0] == number) return i;
  return NONE;
}

/* The number of a figure by its name, or -1. What follows a point only tells two of a kind apart. */
static int figure_number(char* name){
  char* at = figure_names;
  int long_ = 0;
  while (name[long_] && name[long_] != '.') ++long_;
  for (int i = 0; i < FIG_COUNT; ++i){
    if (strneq(at, name, long_) && !at[long_]) return i;
    at += strlen(at) + 1;
  }
  return -1;
}

static void hide(int chunk, int hidden){
  if (chunk < 0) return;
  if (hidden) g_hidden[chunk >> 3] |= (unsigned char)(1 << (chunk & 7));
  else g_hidden[chunk >> 3] &= (unsigned char)~(1 << (chunk & 7));
}

void things_open(void){
  photos_open();
  count = g_region.head->nthing;
  if (count > THINGS_MAX) count = THINGS_MAX;
  for (int i = 0; i < 256; ++i) lit[i] = g_style[i] = 16;
  g_station_ago = 0;
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    int done = *state_of(i) & DONE;
    inside[i] = 0;
    answered[i] = 0;
    figure_of[i] = -1;
    if (t->kind == THING_GATE) hide(t->chunk, done);
    if (t->kind == THING_FIGURE) figure_of[i] = (short)figure_number(region_name(t->name));
    if (t->kind == THING_LIGHTS && t->p[1]) lit[t->p[0]] = g_style[t->p[0]] = done || t->p[1] == 3 ? 16 : 0;
    if (t->kind == THING_STATION && t->p[1]) lit[t->p[4]] = g_style[t->p[4]] = done ? 16 : 0;
  }
}

/* ---- Gates ---- */

/* Splinters and sparks where something has broken. */
static void splinters(struct Thing* t, int colour){
  int x = FROM_UNITS(t->x);
  int y = FROM_UNITS(t->y);
  int z = FROM_UNITS(t->z);
  struct Lie* l = &me.car.lie;
  int vx = BYDIR(me.car.v, l->ahead[0]) * 3 / 4;
  int vy = BYDIR(me.car.v, l->ahead[1]) * 3 / 4;
  if (fx_cos(me.car.course) < 0){
    vx = -vx;
    vy = -vy;
  }
  for (int i = 0; i < 26; ++i){
    unsigned r = fx_rand(&g_seed);
    int off = (int)(r & 0x3FFFF) - 0x20000;
    spark_new(x + BYDIR(off, l->right[0]), y + BYDIR(off, l->right[1]), z + (int)(r >> 18 & 0xFFFF) * 2 + CM(30), vx + (int)(r >> 8 & 0x3FFF) - 0x2000, vy + (int)(r >> 14 & 0x3FFF) - 0x2000,
              (int)(r >> 5 & 0x1FFF), 30 + i, 14 + (i & 7) * 3, colour, SPARK_SPLINTER);
  }
}

static void open_gate(int i, int loudly){
  struct Thing* t = &g_region.things[i];
  if (*state_of(i) & DONE) return;
  *state_of(i) |= DONE;
  hide(t->chunk, 1);
  if (!loudly) return;
  if (t->p[1] == 2) meet(MET_MESH);
  splinters(t, t->p[1] == 2 ? 0x468 : 0x59C);
  audio_effect(t->p[1] == 2 ? SFX_MESH_GIVE : SFX_WOOD_BREAK, 230);
}

static void shut_gate(int i){
  *state_of(i) &= (unsigned char)~DONE;
  hide(g_region.things[i].chunk, 0);
}

static void light_up(int i, int on){
  struct Thing* t = &g_region.things[i];
  int style = t->kind == THING_STATION ? t->p[4] : t->p[0];
  if (on) *state_of(i) |= DONE;
  else *state_of(i) &= (unsigned char)~DONE;
  lit[style] = on ? 16 : 0;
}

void thing_tell(char* name, int open){
  int i = region_thing(name);
  if (i < 0) return;
  int kind = g_region.things[i].kind;
  if (kind == THING_GATE){
    if (open) open_gate(i, 0);
    else shut_gate(i);
  } else if (kind == THING_LIGHTS || kind == THING_STATION) light_up(i, open);
  else if (kind == THING_FIGURE){
    if (open) *state_of(i) |= THERE;
    else *state_of(i) &= (unsigned char)~THERE;
  }
  else if (kind == THING_FILM) film_start(i);
}

int thing_open(char* name){
  int i = region_thing(name);
  return i >= 0 && *state_of(i) & DONE;
}

int exit_leads(struct Thing* t, int* start){
  *start = t->p[1];
  /* Whoever has found the ring early, over the broken viaduct, gets back the way he came: the other road is
   * only there in the light of the old lamps. */
  if (st.region == REGION_RING && t->p[0] == REGION_TIDE && !(st.parts & PART_OLD_LAMPS)){
    *start = 3;
    return REGION_PASS;
  }
  return t->p[0];
}

/* ---- Finding ---- */

static void take(int i){
  struct Thing* t = &g_region.things[i];
  int bit = 1 << (t->p[1] & 31);
  *state_of(i) |= DONE;
  if (t->p[0] == 0){
    st.cassettes |= bit;
    audio_effect(SFX_CASSETTE_FOUND, 230);
    radio_found(t->p[1]);
  } else if (t->p[0] == 1){
    st.lamps = fx_min(st.lamps + 1, LAMPS_MOST);
    me_mend();
    audio_effect(SFX_PART_GET, 220);
  } else if (t->p[0] == 2){
    st.valves += 1;
    me.car.bar = FIX_ONE;
    audio_effect(SFX_PART_GET, 220);
  } else if (t->p[0] == 3){
    st.paints |= bit;
    st.paint = t->p[1];
    audio_effect(SFX_POSTCARD, 220);
  } else {
    st.postcards |= bit;
    audio_effect(SFX_POSTCARD, 220);
  }
  g_keep = 1;
  me.found = 100;
  me.found_what = t->p[0] * 32 + (t->p[1] & 31);
  for (int k = 0; k < 14; ++k){
    unsigned r = fx_rand(&g_seed);
    spark_new(FROM_UNITS(t->x), FROM_UNITS(t->y), FROM_UNITS(t->z) + CM(60), BYDIR(me.car.v, me.car.lie.ahead[0]) + (int)(r & 0x1FFF) - 0x1000, BYDIR(me.car.v, me.car.lie.ahead[1]) + (int)(r >> 13 & 0x1FFF) - 0x1000,
              (int)(r >> 20 & 0x7FF), 30, 10, 0x6DF, SPARK_FLOAT);
  }
}

/* ---- A beat ---- */

/* Whether we are in the box of a thing on our own road: half lengths in units. */
static int within(struct Thing* t, int half, int wide){
  return t->edge == me.car.at.edge && fx_abs(TO_UNITS(me.car.at.along) - t->along) < half && fx_abs(TO_UNITS(me.car.at.across) - t->across) < wide;
}

static void station(int i, int in){
  struct Thing* t = &g_region.things[i];
  if (t->p[1] && !(*state_of(i) & DONE)){
    /* Dark: somebody who comes up to it for the first time is shown which key speaks. */
    if (!st.keys[KEY_FLASH] && within(t, UNITS_PER_M * 110, UNITS_PER_M * 40)) hud_key(KEY_FLASH);
    return;
  }
  if (!in) return;
  g_station_ago = 0;
  if (inside[i]) return;
  audio_effect(SFX_STATION_BELL, 230);
  radio_tell("station_first");
  if (me_lamps() < st.lamps) audio_effect(SFX_STATION_ARRIVE, 190);
  me_mend();
  st.station = t->p[0];
  st.station_region = st.region;
  *state_of(i) |= 2;                 /* it is on the map now */
  g_keep = 1;
}

static void area(int i, int in){
  struct Thing* t = &g_region.things[i];
  char* to = region_name(t->target);
  if (!in || inside[i]) return;
  if (strneq(to, "say_", 4)){
    /* What has been said is remembered line by line, so that it can be said again in another year. */
    radio_tell(to + 4);
    return;
  }
  if (t->p[2] && *state_of(i) & DONE) return;
  *state_of(i) |= DONE;
  if (strneq(to, "shut_", 5)) thing_tell(to + 5, 0);
  else thing_tell(to, 1);
}

void things_beat(void){
  struct Car* c = &me.car;
  g_station_ago += 1;
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    int in = 0;
    if (t->kind == THING_STATION) station(i, in = within(t, UNITS_CM(t->p[2]), UNITS_CM(t->p[3])));
    else if (t->kind == THING_AREA) area(i, in = within(t, UNITS_CM(t->p[0]), UNITS_CM(t->p[1])));
    else if (t->kind == THING_EXIT){
      in = within(t, UNITS_PER_M * 4, UNITS_PER_M * 40);
      if (in && !inside[i]){
        int start;
        int to = exit_leads(t, &start);
        game_leave(to, start);
      }
    } else if (t->kind == THING_TITLE){
      in = within(t, UNITS_PER_M * 6, UNITS_PER_M * 40);
      if (in && !(*state_of(i) & DONE)){
        *state_of(i) |= DONE;
        me.title = 300;
        radio_tell_about(g_region_file[st.region], "_arrive");
      }
    } else if (t->kind == THING_PICK){
      if (!(*state_of(i) & DONE) && within(t, UNITS_PER_M * 3, UNITS_PER_M * 5 / 2) && fx_abs(TO_UNITS(c->at.over) - t->over) < UNITS_PER_M * 3) take(i);
    } else if (t->kind == THING_LIGHTS){
      if (t->p[1] == 3) lit[t->p[0]] = g_beats >> 5 & 1 ? 16 : 3;
      if (t->p[1] == 4 && lit[t->p[0]] == 0 && within(t, UNITS_PER_M * 90, UNITS_PER_M * 60)) lit[t->p[0]] = 16;
    } else if (t->kind == THING_GATE){
      /* Beside the first fence of mesh the key of the new trick shows once more. */
      int first = t->p[1] == 2 && st.parts & PART_SHUNT && !met(MET_MESH) && !(*state_of(i) & DONE) && within(t, UNITS_PER_M * 45, UNITS_PER_M * 14);
      /* Whoever stops to think about it may take all the time in the world. */
      if (first) me.still = fx_min(me.still, 100);
      if (first)
        hud_remind(KEY_SHUNT, (t->across > TO_UNITS(c->at.across)) == (fx_cos(c->course) > 0) ? 1 : -1);
      /* Those that come back do so when we are far. */
      if (t->p[1] == 4 && *state_of(i) & DONE && g_beats % 60 == i % 60 && fx_abs(FROM_UNITS(t->x) - c->lie.x) + fx_abs(FROM_UNITS(t->y) - c->lie.y) > M(300)) shut_gate(i);
    } else if (t->kind == THING_SOUND && (g_beats + i) % 8 == 0){
      int far = fx_near_hypot(FROM_UNITS(t->x) - c->lie.x, FROM_UNITS(t->y) - c->lie.y) >> 16;
      audio_hum(t->p[0], far < t->p[1] ? 255 - far * 255 / t->p[1] : 0);
    } else if (t->kind == THING_FILM) film_near(i);
    else if (t->kind == THING_PHOTO) photo_near(i);
    inside[i] = (unsigned char)in;
  }
  /* Lamps go on like old tubes: they flicker, then they burn. */
  for (int i = 0; i < 256; ++i){
    if (g_style[i] == lit[i]) continue;
    if (g_style[i] > lit[i]) g_style[i] -= 1;
    else {
      unsigned r = fx_rand(&g_seed);
      g_style[i] = (unsigned char)((r & 15) < 2 ? lit[i] : (r & 15) < 8 ? 2 : g_style[i] ? g_style[i] : 1);
    }
  }
}

void things_flash(void){
  int answer = 0;
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    int somebody = t->kind == THING_FIGURE && t->p[2] && (!t->p[4] || *state_of(i) & THERE);
    int flash = (t->kind == THING_STATION && t->p[1]) || (t->kind == THING_LIGHTS && t->p[1] == 1) || (t->kind == THING_GATE && t->p[1] == 1);
    if (!somebody && (!flash || *state_of(i) & DONE)) continue;
    /* What stands within a hundred and forty metres in the light; people nearer. */
    int far = somebody ? M(60) : M(140);
    int dx = FROM_UNITS(t->x) - me.car.lie.x;
    int dy = FROM_UNITS(t->y) - me.car.lie.y;
    if (fx_abs(dx) > far || fx_abs(dy) > far) continue;
    int a[3];
    int r[3];
    lie_axes(&me.car.lie, me.car.at.yaw, a, r);
    int ahead = BYDIR(dx, a[0]) + BYDIR(dy, a[1]);
    int aside = BYDIR(dx, r[0]) + BYDIR(dy, r[1]);
    if (ahead < 0 || fx_abs(aside) > ahead / 2 + M(12)) continue;
    answer = 1;
    if (somebody){
      answered[i] = g_beats;
      *state_of(i) |= DONE;
      continue;
    }
    if (t->kind == THING_GATE) open_gate(i, 0);
    else light_up(i, 1);
    if (t->kind == THING_STATION) audio_effect(SFX_STATION_WAKE, 220);
  }
  if (answer) audio_effect(SFX_FLASH_ANSWER, 200);
}

/* ---- Solid things ---- */

int blocks_meet(struct Car* c, int ours){
  int along = TO_UNITS(c->at.along);
  int across = TO_UNITS(c->at.across);
  int over = TO_UNITS(c->at.over);
  int back = fx_cos(c->course) < 0;
  int nblock = g_region.head->nblock;
  for (int i = 0; i < nblock; ++i){
    struct Block* b = &g_region.blocks[i];
    if (b->edge != c->at.edge) continue;
    int long_by = b->half + TO_UNITS(CAR_LONG) - fx_abs(along - b->along);
    if (long_by <= 0) continue;
    int wide_by = b->wide + TO_UNITS(CAR_HALF) - fx_abs(across - b->across);
    if (wide_by <= 0 || over > b->high || over + UNITS_PER_M < b->low) continue;
    if (b->thing >= 0 && *state_of(b->thing) & DONE) continue;
    if (ours && b->thing >= 0){
      int gives = b->kind == BLOCK_LIGHT || (b->kind == BLOCK_BREAKS && (c->rushing || c->kick)) || (b->kind == BLOCK_MESH && c->shunt);
      if (gives){
        open_gate(b->thing, 1);
        c->v -= c->v / 12;
        me.shake = 8;
        continue;
      }
    }
    /* Out of it the shorter way: sideways along its flank, or it stops us. */
    int way = across >= b->across ? 1 : -1;
    if (wide_by < long_by && wide_by < UNITS_PER_M){
      c->at.across += FROM_UNITS(wide_by) * way;
      c->push = way * CM(12);
      c->shunt = 0;
      road_lie(&c->lie, &c->at);
      return DID_SLAM;
    }
    int hard = c->v > (rival_duel() ? SPEED(14) : SPEED(20));
    c->at.along += FROM_UNITS(long_by) * (along >= b->along ? 1 : -1);
    c->v = (along >= b->along) != back ? c->v : -c->v / 5;
    c->push = way * CM(30);
    c->slide = c->charge = c->kick = 0;
    road_lie(&c->lie, &c->at);
    return hard ? DID_HIT : DID_SLAM;
  }
  return 0;
}

/* ---- Pictures ---- */

/* A figure that stands at a thing. */
static struct FigureDraw* standing(struct Frame* f, struct Thing* t, int fig, int pose, int turned){
  if (f->figures >= DRAWN_FIGURES) return NULL;
  struct FigureDraw* d = &f->figure[f->figures++];
  int yaw = t->yaw * 16 + turned;
  d->fig = (short)fig;
  d->pose = d->pose2 = (short)pose;
  d->mix = 0;
  d->x = FROM_UNITS(t->x);
  d->y = FROM_UNITS(t->y);
  d->z = FROM_UNITS(t->z);
  d->ahead[0] = (short)fx_cos(yaw);
  d->ahead[1] = (short)fx_sin(yaw);
  d->ahead[2] = 0;
  d->right[0] = (short)fx_sin(yaw);
  d->right[1] = (short)-fx_cos(yaw);
  d->right[2] = 0;
  d->up[0] = d->up[1] = 0;
  d->up[2] = DIR_ONE;
  d->scale = 256;
  int light = 60;
  if (t->edge >= 0){
    struct Edge* e = &g_region.edges[t->edge];
    light = g_region.samples[e->first + fx_clamp(t->along / (SAMPLE_M * UNITS_PER_M), 0, e->count - 1)].light;
  }
  light_of_hour(&d->light, light);
  d->paint = -1;
  d->look = LOOK_PLAIN;
  d->much = 0;
  d->tint = 0;
  d->shine = 60;
  d->lamps = 0xFFFFFFFF;
  d->parts = 0;
  return d;
}

/* The photographer: a red light that blinks slowly, so that one sees from afar that somebody stands there and
 * waits for something; whoever has been photographed gets a wave. */
static void photographer_draw(struct Frame* f, int i){
  struct Thing* t = &g_region.things[i];
  int done = *state_of(i) & DONE;
  if (photo_by() == i) return;       /* we look out of the camera */
  if (!done && g_beats % 80 < 14) glow_add(f, FROM_UNITS(t->x), FROM_UNITS(t->y), FROM_UNITS(t->z) + CM(165), 90, 0x23F, GLOW_ROUND, 1);
#ifdef FIG_PHOTOGRAPHER
  int looks = fx_atan2(me.car.lie.y - FROM_UNITS(t->y), me.car.lie.x - FROM_UNITS(t->x));
  int pose = photo_lowered(i) ? figure_wave(FIG_PHOTOGRAPHER, PHOTOGRAPHER_SHAKE, g_beats >> 4)
             : done ? figure_wave(FIG_PHOTOGRAPHER, PHOTOGRAPHER_WAVE, g_beats >> 4) : figure_pose(FIG_PHOTOGRAPHER, PHOTOGRAPHER_LOOK);
  standing(f, t, FIG_PHOTOGRAPHER, pose, looks - t->yaw * 16);
#endif
}

void things_draw(struct Frame* f){
  struct Car* c = &me.car;
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind != THING_FIGURE && t->kind != THING_PICK && t->kind != THING_PHOTO) continue;
    int far = fx_near_hypot(FROM_UNITS(t->x) - c->lie.x, FROM_UNITS(t->y) - c->lie.y);
    if (far > M(230)) continue;
    if (t->kind == THING_PHOTO){
      if (in_sight(f, FROM_UNITS(t->x), FROM_UNITS(t->y), far)) photographer_draw(f, i);
      continue;
    }
    if (t->kind == THING_PICK){
      if (*state_of(i) & DONE) continue;
      /* What can be found turns slowly in a steady light that breathes, in the colour of its kind. */
      static short colours[5] = {0x59F, 0xBEF, 0xF95, 0x7F9, 0xEEE};
      static short figures[5] = {FIG_TAPE, FIG_BULB, FIG_VALVE, FIG_TIN, FIG_CARD};
      int size = 200 + (fx_sin(g_beats * 700) >> 8);
      glow_add(f, FROM_UNITS(t->x), FROM_UNITS(t->y), FROM_UNITS(t->z) + CM(80), size, dimmed(colours[t->p[0]], 6), GLOW_ROUND, 1);
      struct FigureDraw* d = standing(f, t, figures[t->p[0]], 0, g_beats * 420);
      if (d){
        d->z += CM(35) + BYDIR(CM(12), fx_sin(g_beats * 500));
        d->light.r = d->light.g = d->light.b = 330;
        d->scale = 380;
        if (t->p[0] == 3) d->paint = (short)paint_colour(t->p[1]);
      }
      continue;
    }
    if (figure_of[i] < 0 || (t->p[4] && !(*state_of(i) & THERE)) || !in_sight(f, FROM_UNITS(t->x), FROM_UNITS(t->y), far)) continue;
    int pose = t->p[0];
    /* Whoever stands at a station raises a hand when we come. */
    if (figure_of[i] == FIG_ATTENDANT && far < M(70)) pose = figure_pose(FIG_ATTENDANT, g_beats >> 4 & 1 ? ATTENDANT_WAVE : ATTENDANT_RAISE);
    int ago = answered[i] ? g_beats - answered[i] : 1000;
    if (t->p[2] == 1 && ago < 150) pose = figure_wave(figure_of[i], t->p[3], g_beats >> 4);
    struct FigureDraw* d = standing(f, t, figure_of[i], pose, 0);
    if (!d) continue;
    if (t->p[1]) d->scale = (short)(t->p[1] * 256 / 100);
    if (t->p[2] == 2 && ago < 90 && (ago / 11 & 1)) d->lamps = 0;
  }
}
