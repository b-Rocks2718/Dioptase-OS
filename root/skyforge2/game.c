/* The course of things: one beat of the game after the other. The hands move us, we move the land and fire, the land moves
 * water and wind, everybody else answers. */
#include "game.h"
#include "land_load.h"
#include "plat.h"
#include "figures.h"
#include "figure_format.h"
#include "spark.h"
#include "ribbon.h"
#include "lump.h"
#include "folk.h"
#include "harbour.h"
#include "scene.h"
#include "giant.h"
#include "ending.h"
#include "hud.h"
#include "region.h"
#include "race.h"
#include "glass.h"
#include "waves.h"
#include "fleet.h"
#include "menu.h"
#include "mission.h"
#include "hangar.h"
#include "free.h"

int g_ticks;
int g_beats;
unsigned g_seed = 1;
struct State st;
struct Me me;
int g_invert;
int g_keep;
int g_shakes = 1;
int g_slow;
int g_time;

static struct Stick stick;

#define CAM_FAR M(46)                /* how far behind us the eye is: we are a quarter of the picture wide */
#define CAM_HIGH M(12)
#define WATCH_SWING 16               /* beats in which the eye swings round to a deed, and back */

int game_open(void){
  if (water_init() || wind_init() || forge_init()) return -1;
  return 0;
}

/* Springs from the land's things. One that lies in water keeps it at the level it has now. */
static void springs(void){
  g_springs = 0;
  for (int i = 0; g_land && i < g_land->nthing; ++i){
    struct LandThing* t = &g_things[i];
    if (t->kind != THING_SPRING || g_springs >= SPRINGS_MAX) continue;
    struct Spring* s = &g_spring[g_springs++];
    s->x = (short)(t->x >> CELL_SHIFT);
    s->y = (short)(t->y >> CELL_SHIFT);
    s->rate = t->p[1];
    s->from = t->p[0];
    s->stage = t->p[2];
    int at = land_at(s->x, s->y);
    s->level = (unsigned short)(g_water[at] ? g_ground[at] + g_water[at] : 0);
  }
}

void game_begin(void){
  g_time = st.stage * 256;
  /* The land has just been put back, and with it the sea: whatever is dug under water fills up to this level. */
  g_sea = g_land->sea;
  g_springs_stage = st.stage;
  springs();
  water_open();
  day_wind(g_time);
  wind_open();
  forge_open();
  harbour_open();
  things_open();
  folk_open();
  lumps_open();
  sparks_clear();
  giants_open();
  regions_open();
  race_open();
  glass_open();
  hud_open();
  blast_clear();
  targets_open();
  shots_open();
  air_open();
  ground_open();
  arms_open(st.arm[0], st.arm[1]);
  me.falling = 0;
  me.hurt = 0;
  me.watch = me.watch_beats = me.wall = me.wreck = 0;
  me.hull = 100;
  me.bird.swims = 1;
  me.bird.boost = BOOST_MOST;
}

int figure_first(int fig, int anim){
  struct FigAnim* a = figure_anim(fig, anim);
  return a ? a->frame : 0;
}

/* A pose that goes on with `step`, round and round; the clock is the caller's. */
int figure_wave(int fig, int anim, int step){
  struct FigAnim* a = figure_anim(fig, anim);
  return a ? a->frame + step % fx_max(a->count, 1) : 0;
}

void game_place(int x, int y, int above, int yaw){
  struct Bird* b = &me.bird;
  b->x = x;
  b->y = y;
  b->z = land_surface(x, y) + above;
  b->speed = CRUISE;
  b->yaw = yaw & ANGLE_MASK;
  b->climb = 0;
  b->bank = 0;
  b->nose = 0;
  b->turning = 0;
  b->lift = 0;
  b->boost = BOOST_MOST;
  b->pushing = 0;
  b->braking = 0;
  b->rolling = 0;
  b->looping = 0;
  b->extra = 0;
  b->grip = 256;
  hangar_take();
  b->nose_x = fx_cos(b->yaw);
  b->nose_y = fx_sin(b->yaw);
  b->nose_z = 0;
  me.cam_yaw = b->yaw;
  me.cam_climb = 0;
  me.cam_bank = 0;
  me.cam_far = CAM_FAR;
  me.watch = me.watch_beats = me.wreck = 0;
  me.cut = 1;
  ribbons_open();
}

/* Part of the way towards a value, never standing still before it is there: k of 256. */
static int ease(int a, int b, int k){
  int d = (b - a) * k;
  return a + (d >= 0 ? (d + 255) >> 8 : -((255 - d) >> 8));
}

/* A blow takes so much of the hull and throws us away from where it came. 1 if it did. */
static int struck(int x, int y, int z, int much){
  struct Bird* b = &me.bird;
  if (me.hurt || me.leads || b->rolling || b->looping || me.falling || scene_runs()) return 0;
  target_hurt(TARGET_ME, much, NONE, HOW_RAM);
  me.hurt = HURT_BEATS;
  int dx = (b->x - x) >> 8, dy = (b->y - y) >> 8, dz = (b->z - z) >> 8;
  int far = fx_max(fx_hypot3(dx, dy, dz), 1);
  me_push(PER_BEAT(2600) / 64 * (dx * 64 / far), PER_BEAT(2600) / 64 * (dy * 64 / far), PER_BEAT(1200));
  return 1;
}

int me_hurt(int x, int y, int z){ return struck(x, y, z, BLOW); }

int me_brushed(int x, int y, int z){ return struck(x, y, z, BRUSH); }

/* Beats until we run into a wall if we go on like this, 0: none for more than a second. Whoever only comes down flat is caught
 * by the air over the ground and needs no warning. */
#define WALL_LOOKS 7
#define WALL_STEP 10
static int wall_ahead(void){
  struct Bird* b = &me.bird;
  int before = b->z - b->above, far = b->speed * WALL_STEP;
  for (int n = 1; n <= WALL_LOOKS; ++n){
    int floor = land_ground(b->x + BYDIR(far, b->nose_x) * n, b->y + BYDIR(far, b->nose_y) * n);
    if (floor > b->z + BYDIR(far, b->nose_z) * n){
      int slope = fx_atan2(floor - before, far);
      if (slope > 32767) slope -= ANGLE_TURN;
      return slope - b->climb > DEGREES(36) ? n * WALL_STEP : 0;
    }
    before = floor;
  }
  return 0;
}

/* How many thirds of the hull are left. */
static int thirds(int hull){ return fx_min((hull + 32) / 33, 3); }

/* What has been done to us since the last beat is seen and heard; with each third of the hull pieces fly. */
static void damage(void){
  struct Bird* b = &me.bird;
  int hull = g_target[TARGET_ME].hull;
  if (hull < me.hull && !me.falling){
    int much = me.hull - hull;
    me.shake = fx_max(me.shake, fx_min(40 + much * 6, 230));
    me.stung = fx_min(me.stung + much * 8, 256);
    spark_burst(b->x, b->y, b->z, PER_BEAT(1500), 4 + much / 3, 30, 60, 0x9EF, SPARK_LIGHT);
    audio_shot(SFX_HULL_HIT, 0, 0);
  }
  if (thirds(hull) < thirds(me.hull)){
    ribbon_torn();
    audio_effect(SFX_RIBBON_TEAR, 235);
  }
  me.hull = hull;
  if (hull <= 0 && !me.falling){
    me.falling = 1;
    hud_fallen();
    me.trail = trail_new(TRAIL_SMOKE);
    fx_burst(BLAST_MEDIUM, b->x, b->y, b->z, b->speed, 0, 0);
  }
}

static int thrown[3];                /* what has thrown us, dying away */

void me_push(int vx, int vy, int vz){
  thrown[0] = vx;
  thrown[1] = vy;
  thrown[2] = vz;
}

/* The same key twice within a quarter of a second: a roll to that side. */
#define TWICE 15
static int twice(struct Input* in){
  static int last[2];
  int way = 0;
  for (int side = 0; side < 2; ++side){
    if (!(in->pressed & (side ? IN_RIGHT : IN_LEFT))) continue;
    if (g_ticks - last[side] < TWICE && g_ticks >= last[side]) way = side ? 1 : -1;
    last[side] = way ? -100 : g_ticks;
  }
  return way;
}

/* Whoever dives at something on the ground keeps it before him without holding the key until he pulls up or has it behind him. */
static int dives(void){
  struct Bird* b = &me.bird;
  if (race_active() || arms.target <= 0 || b->climb > -DEGREES(5)) return 0;
  struct Target* t = &g_target[arms.target];
  if (t->hull <= 0 || !(t->bits & TARGET_GROUND)) return 0;
  int dx = t->x - b->x, dy = t->y - b->y, far = fx_hypot(dx, dy);
  if (far > M(1100) || fx_abs(fx_turn(b->yaw, fx_atan2(dy, dx))) > DEGREES(32)) return 0;
  int down = fx_turn(0, fx_atan2(t->z - b->z, far));
  return fx_min(down, 0);
}

/* Keys into the stick. It gives way in some beats, so that a tap is a small movement. */
static void steer(struct Input* in){
  int invert = g_invert ? -1 : 1;
  /* Keys are all or nothing; the hands are not: a key that has just gone down counts for less. */
  int turn = (in->held & IN_RIGHT ? 256 : 0) - (in->held & IN_LEFT ? 256 : 0);
  int climb = ((in->held & IN_UP ? 256 : 0) - (in->held & IN_DOWN ? 256 : 0)) * invert;
  stick.turn = fx_toward(stick.turn, turn, turn && (turn ^ stick.turn) >= 0 ? 32 : 52);
  stick.climb = fx_toward(stick.climb, climb, climb && (climb ^ stick.climb) >= 0 ? 30 : 48);
  stick.down = dives();
  stick.push = in->held & IN_PUSH ? 1 : 0;
  stick.brake = in->held & IN_BRAKE ? 1 : 0;
  stick.roll = twice(in);
  if (in->pressed & IN_ROLL) stick.roll = turn < 0 ? -1 : 1;
  stick.loop = in->pressed & IN_LOOP ? 1 : 0;
  stick.flare = in->pressed & IN_FLARE ? 1 : 0;
  stick.fire = in->held & IN_FIRE ? 1 : 0;
  stick.special = in->pressed & IN_DROP ? 2 : in->held & IN_DROP ? 1 : 0;
  stick.swap = in->pressed & IN_SWAP ? 1 : 0;
  stick.next = in->pressed & IN_NEXT ? 1 : 0;
}

/* The eye goes behind our plane, a little late in everything: so one sees the bend one is going into. */
static void look(void){
  struct Bird* b = &me.bird;
  int d = fx_turn(me.cam_yaw, b->yaw);
  me.cam_yaw = (me.cam_yaw + ((d * 30) >> 8)) & ANGLE_MASK;
  me.cam_climb = ease(me.cam_climb, b->climb * 5 >> 3, 26);
  me.cam_bank = ease(me.cam_bank, b->bank * 7 >> 4, 24);
  /* Boost leaves the eye behind for a moment, the brake lets it come near. */
  int far = CAM_FAR + (b->speed - CRUISE) * 10;
  me.cam_far = ease(me.cam_far, fx_clamp(far, CAM_FAR - M(9), CAM_FAR + M(13)), 14);
}

/* What our wake does to the ground close below: dust, or spray. */
static void dust(void){
  struct Bird* b = &me.bird;
  if (b->above > M(14) || b->under || g_ticks % 3) return;
  int bx = BYDIR(M(9), fx_cos(b->yaw)), by = BYDIR(M(9), fx_sin(b->yaw));
  int at = land_at(b->x >> CELL_SHIFT, b->y >> CELL_SHIFT);
  if (g_water[at]) for (int side = -1; side <= 1; side += 2)
    spark_new(b->x - bx, b->y - by, b->z - b->above + CM(40), BYDIR(PER_BEAT(700) * side, fx_sin(b->yaw)), -BYDIR(PER_BEAT(700) * side, fx_cos(b->yaw)), PER_BEAT(500), 36, 110, 0xFFE, SPARK_SPRAY);
  else if (g_cover[at] == COVER_SAND) spark_new(b->x - bx, b->y - by, b->z - b->above + M(1), 0, 0, 1200, 70, 420, 0xACE, SPARK_PUFF);
}

/* The four nearest aircraft of others are heard, each from its side and with its pitch as it comes and goes. */
static void neighbours(void){
  struct Bird* b = &me.bird;
  int near[OTHER_SLOTS], best[OTHER_SLOTS];
  for (int s = 0; s < OTHER_SLOTS; ++s){
    near[s] = NONE;
    best[s] = 600;
  }
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || (t->kind != KIND_WING && (t->kind < KIND_SPARROW || t->kind > KIND_AIRSHIP))) continue;
    int far = fx_hypot3(t->x - b->x, t->y - b->y, t->z - b->z) >> 16;
    for (int s = 0; s < OTHER_SLOTS; ++s) if (far < best[s]){
      for (int k = OTHER_SLOTS - 1; k > s; --k){
        best[k] = best[k - 1];
        near[k] = near[k - 1];
      }
      best[s] = far;
      near[s] = i;
      break;
    }
  }
  for (int s = 0; s < OTHER_SLOTS; ++s){
    if (near[s] == NONE){
      audio_other(s, OTHER_NONE, 0, 0, 0, 0);
      continue;
    }
    struct Target* t = &g_target[near[s]];
    int kind = t->kind == KIND_DART || t->kind == KIND_MINER ? OTHER_DART : t->kind == KIND_KETTLE ? OTHER_BOMBER : t->kind == KIND_WASP ? OTHER_WASP : t->kind == KIND_AIRSHIP ? OTHER_AIRSHIP
             : t->kind == KIND_WING ? OTHER_RACER : OTHER_BIPLANE;
    /* How fast it comes nearer: its speed and ours along the line between us, cm a second. */
    int dx = (t->x - b->x) >> 16, dy = (t->y - b->y) >> 16, dz = (t->z - b->z) >> 16, far = fx_max(best[s], 1);
    int closing = ((g_target[TARGET_ME].vx - t->vx) >> 6) * dx / far + ((g_target[TARGET_ME].vy - t->vy) >> 6) * dy / far + ((g_target[TARGET_ME].vz - t->vz) >> 6) * dz / far;
    int side = fx_turn(b->yaw, fx_atan2(t->y - b->y, t->x - b->x));
    audio_other(s, kind, fx_hypot3(t->vx, t->vy, t->vz) * 6000 >> 16, best[s], closing * 6000 >> 10, -fx_sin(side) * 127 >> 14);
  }
}

/* What the ears are told, once a beat. */
static void sounds(void){
  struct Bird* b = &me.bird;
  static struct Rush rush;
  int damp = g_cover[land_at(b->x >> CELL_SHIFT, b->y >> CELL_SHIFT)];
  int flags = (b->climb < -DEGREES(24) ? AIR_DIVE : 0) | (b->pushing ? AIR_BREATH : 0) | (b->rolling ? AIR_ROLL : 0) | (b->under ? AIR_UNDERWATER : 0);
  audio_air(b->speed * 6000 >> 16, b->above >> 16, fx_clamp((b->lift * 60 >> 16) * 24, -255, 255), fx_min(fx_abs(b->bank) * 255 / DEGREES(62), 255), flags);
  audio_land(damp, fx_min(g_sliding_cells >> 3, 255));
  if (g_ticks % 12 == 0) water_near(b->x, b->y, &rush);
  int at = land_at(b->x >> CELL_SHIFT, b->y >> CELL_SHIFT);
  int side = fx_turn(b->yaw, fx_atan2(rush.y - b->y, rush.x - b->x));
  int pan = -fx_sin(side) * 127 >> 14;
  if (b->under) audio_water(WATER_UNDER, 200, b->speed * 200 / FASTEST, 0);
  else if (rush.much > 6) audio_water(rush.much < 30 ? WATER_TRICKLE : WATER_RUSH, fx_min(rush.much * 3, 255), rush.fast, pan);
  else if (g_from[at] == FROM_SEA) audio_water(WATER_SURF, fx_max(0, 200 - (b->above >> 16)), 60, 0);
  else if (g_water[at]) audio_water(WATER_LAKE, fx_max(0, 160 - (b->above >> 15)), 20, 0);
  else audio_water(WATER_NONE, 0, 0, 0);
  if (!race_active()){
    audio_engine(st.plane & 7, b->speed * 6000 >> 16, b->pushing ? 255 : b->braking ? 95 : 185,
                 ENG_RUNNING | (b->pushing ? ENG_BOOST : 0) | (b->braking ? ENG_BRAKE : 0) | (b->climb < -DEGREES(22) ? ENG_DIVE : 0) | (b->rolling ? ENG_ROLL : 0) | (me.hull < 34 ? ENG_LOW_HULL : 0));
    if (g_ticks & 1) neighbours();
  }
  if (mission.number){
    /* Battle pieces: flying there, fighting, danger. */
    int fight = target_find(SIDE_FOE, b->x, b->y, b->z, NULL, 32768, M(1100)) != NONE;
    audio_layers(LAYER_GLIDE | (fight ? 62 : 0) | (giant_fights() || me.hull < 34 || arms.warned ? LAYER_DANGER : 0));
    return;
  }
  int layers = LAYER_GLIDE | (b->speed > PER_BEAT(6500) || race_active() ? LAYER_FAST : 0) | (b->above < M(20) ? LAYER_LOW : 0) | (b->lift > PER_BEAT(250) ? LAYER_CLIMB : 0) |
               (giant_fights() || race_urgent() ? LAYER_DANGER : 0);
  audio_layers(layers);
}

/* Shot down: a tumble with smoke, a blow, dark; then whoever runs the game puts us somewhere again. */
#define FALL_MOST 84
#define FALL_DARK 42
#define FALL_LIGHT 34
static int fallen;                   /* beats since we have hit the ground; 0: still in the air */

static void fall_beat(void){
  struct Bird* b = &me.bird;
  ++me.falling;
  if (!fallen){
    b->bank += DEGREES(9);
    b->climb = fx_max(b->climb - DEGREES(1), -DEGREES(50));
    b->nose_x = fx_cos(b->yaw) * fx_cos(b->climb) >> 14;
    b->nose_y = fx_sin(b->yaw) * fx_cos(b->climb) >> 14;
    b->nose_z = fx_sin(b->climb);
    b->x += BYDIR(b->speed, b->nose_x);
    b->y += BYDIR(b->speed, b->nose_y);
    b->z += BYDIR(b->speed, b->nose_z);
    trail_point(me.trail, b->x, b->y, b->z);
    if (b->z > land_surface(b->x, b->y) + M(2) && me.falling < FALL_MOST) return;
    fallen = 1;
    trail_end(me.trail);
    fx_burst(BLAST_LARGE, b->x, b->y, b->z, 0, 0, 0);
    audio_effect(SFX_FALL_DARK, 235);
    me.shake = 256;
    return;
  }
  if (++fallen < FALL_DARK) return;
  if (fallen == FALL_DARK){
    b->bank = 0;
    b->climb = 0;
    /* Whoever is called now may wake a giant, which sleeps while somebody falls. */
    me.falling = 0;
    if (!mission_fell() && !giant_again()) game_place(b->x, b->y, M(170), b->yaw);
    me.falling = FALL_MOST;
    me.hull = g_target[TARGET_ME].hull = 100;
    me.stung = 0;
    me.shake = 0;
  } else if (fallen >= FALL_DARK + FALL_LIGHT){
    me.falling = 0;
    fallen = 0;
  }
}

/* There is no other plane: the eye rises and goes round the place where the last one burns. */
#define WRECK_FAR 95                 /* metres from it */
static void wreck_beat(void){
  struct Bird* b = &me.bird;
  if (me.wreck == 1){
    me.wreck = 2;
    b->bank = b->climb = 0;
    b->z = land_surface(b->x, b->y) + M(2);
    me.cam_bank = 0;
    g_target[TARGET_ME].bits |= TARGET_HIDDEN;        /* nobody shoots at us any more */
  }
  me.cam_yaw = (me.cam_yaw + 110) & ANGLE_MASK;
  me.cam_climb = ease(me.cam_climb, -DEGREES(13), 12);
  me.cam_far = ease(me.cam_far, M(WRECK_FAR), 12);
  /* A column that leans with the wind: wherever in it a puff is born, it is as wide as the column is there. */
  if (g_ticks & 1) return;
  int high = spark_random(M(64));
  spark_new(b->x + high / 3, b->y + high / 5, b->z + M(5) + high, PER_BEAT(160), PER_BEAT(100), PER_BEAT(600), 46, 420 + (high >> 16) * 13, 0x222, SPARK_PUFF);
  if (g_ticks & 7) return;
  spark_new(b->x + spark_about(M(5)), b->y + spark_about(M(5)), b->z, 0, 0, PER_BEAT(900), 30, 900, 0x4AF, SPARK_LIGHT);
}

/* The land itself goes on, whatever we do. */
static void world_beat(void){
  forge_beat();
  water_beat();
  if (g_ticks % 4 == 0) sand_step();
  wind_beat();
  things_beat();
  folk_beat();
  harbour_beat();
  sparks_beat();
  streaks_beat();
}

/* Everybody who is not us. */
static void others_beat(struct Input* in){
  world_beat();
  air_beat();
  ground_beat();
  lumps_beat();
  shots_beat();
  if (!race_active()) giants_beat();
  regions_beat();
  race_beat(in);
  /* Last of all, for it counts what has happened in this beat. */
  if (mission.number) mission_beat(in);
}

/* Our plane does what the hands say; land, water and air answer. */
void game_beat(struct Input* in){
  struct Bird* b = &me.bird;
  ++g_ticks;
  ++g_beats;
  blast_beat();
  targets_beat();
  if (scene_runs()){
    scene_beat(in);
    world_beat();
    if (mission.number) mission_beat(in);
    ribbons_beat();
    audio_air(3000, 60, 0, 0, 0);
    return;
  }
  if (me.falling){
    fall_beat();
    others_beat(in);
    ribbons_beat();
    if (!fallen || fallen > FALL_DARK) look();
    me.shake = me.shake * 15 >> 4;
    hud_beat(in);
    return;
  }
  if (me.wreck){
    wreck_beat();
    others_beat(in);
    ribbons_beat();
    hud_beat(in);
    return;
  }
  steer(in);
  if (in->pressed & IN_CAMERA) me.view = (me.view + 1) % CAMERAS;
  if (me.leads && me.leads != LEADS_FILM) mission_leads(&stick);
  fly(b, &stick);
  if (thrown[0] | thrown[1] | thrown[2]) for (int i = 0; i < 3; ++i){
    int* p = i == 0 ? &b->x : i == 1 ? &b->y : &b->z;
    *p += thrown[i];
    thrown[i] -= thrown[i] / 16;
    if (fx_abs(thrown[i]) < 600) thrown[i] = 0;
  }
  if (b->z > M(CEILING)) b->z = M(CEILING);
  if (g_waves) wave_touch();
  if (b->bump == 2) me_hurt(b->x + BYDIR(M(4), b->nose_x), b->y + BYDIR(M(4), b->nose_y), b->z - M(2));
  arms_beat(&stick);
  others_beat(in);
  damage();
  ribbons_beat();
  dust();
  sounds();
  hud_beat(in);
  if (me.hurt) --me.hurt;
  if (!(g_ticks & 3)) me.wall = b->looping || me.leads ? 0 : wall_ahead();
  me.stung = me.stung * 15 >> 4;
  if (me.swing) me.swing = me.swing * 250 >> 8;
  me.shake = me.shake * 15 >> 4;
  me.back = fx_toward(me.back, in->held & IN_BACK ? 256 : 0, 40);
  me.watch = fx_toward(me.watch, me.watch_beats > WATCH_SWING ? 256 : 0, 256 / WATCH_SWING);
  /* Whoever has seen enough presses a key. */
  if (me.watch_beats > WATCH_SWING && me.watch == 256 && in->pressed) me.watch_beats = WATCH_SWING;
  if (me.watch_beats && !--me.watch_beats && me.leads == LEADS_WATCH) me.leads = 0;
  look();
}

/* The eye behind our plane, near it, or at its wing; at the beginning of a mission it comes round from before us, and after
 * a great deed it swings round to where that was done. If that is far away it looks from our own seat and through a glass. */
#define GLASS_MOST 640               /* 256ths: so much nearer at the most */
static int peers;                    /* the eye is where our plane is, which would be in its way */
void game_eye(struct Camera* c){
  struct Bird* b = &me.bird;
  int yaw = me.cam_yaw + me.back * 128 + me.swing, pitch = me.cam_climb - DEGREES(7), roll = me.back > 128 ? -me.cam_bank : me.cam_bank;
  int far = me.view == CAMERA_NEAR ? me.cam_far * 9 >> 4 : me.cam_far, high = me.view == CAMERA_NEAR ? M(5) : CAM_HIGH, aside = 0;
  int glass = 256;
  peers = 0;
  if (me.view == CAMERA_WING){
    far = far >> 1;
    aside = M(12);
    high = M(3);
    pitch += DEGREES(5);
  }
  if (me.shake && g_shakes){
    roll += (fx_sin(g_beats * 9000) * me.shake) >> 13;
    pitch += (fx_sin(g_beats * 12345) * me.shake) >> 14;
  }
  if (me.watch){
    /* Round our plane until the place lies beyond it, and higher, so that the plane stands below. */
    int dx = (me.watch_at[0] - b->x) >> 8, dy = (me.watch_at[1] - b->y) >> 8, dz = (me.watch_at[2] - b->z) >> 8;
    int k = me.watch * me.watch * (768 - 2 * me.watch) >> 16, down = fx_atan2(dz, fx_max(fx_hypot(dx, dy), 1));
    if (down > 32767) down -= ANGLE_TURN;
    yaw += fx_turn(yaw, fx_atan2(dy, dx)) * k >> 8;
    pitch += (fx_clamp(down, -DEGREES(68), DEGREES(58)) - DEGREES(4) - pitch) * k >> 8;
    roll = roll * (256 - k) >> 8;
    high += M(5) * k >> 8;
    int most = fx_clamp((fx_hypot3(dx, dy, dz) >> 8) * 256 / me.watch_well, 256, GLASS_MOST);
    if (most > 320){
      glass += (most - 256) * k >> 8;
      far = far * (256 - k) >> 8;
      peers = k > 150;
    }
  }
  int cy = fx_cos(yaw), sy = fx_sin(yaw), cp = fx_cos(pitch), sp = fx_sin(pitch), cr = fx_cos(roll), sr = fx_sin(roll);
  int right[3], up[3], ahead[3];
  ahead[0] = cy * cp >> 14;
  ahead[1] = sy * cp >> 14;
  ahead[2] = sp;
  right[0] = sy;
  right[1] = -cy;
  right[2] = 0;
  up[0] = -(cy * sp >> 14);
  up[1] = -(sy * sp >> 14);
  up[2] = cp;
  /* Behind and above, not turned with the picture. */
  c->x = b->x - BYDIR(far, ahead[0]) + BYDIR(high, up[0]) + BYDIR(aside, right[0]);
  c->y = b->y - BYDIR(far, ahead[1]) + BYDIR(high, up[1]) + BYDIR(aside, right[1]);
  c->z = b->z - BYDIR(far, ahead[2]) + BYDIR(high, up[2]);
  int least = (b->under ? land_ground(c->x, c->y) : land_surface(c->x, c->y)) + M(4);
  if (g_waves && !b->under) least = fx_max(least,wave_surface(c->x,c->y)+M(4));
  if (c->z < least) c->z = least;
  for (int i = 0; i < 3; ++i){
    c->ahead[i] = (short)ahead[i];
    c->right[i] = (short)((right[i] * cr - up[i] * sr) >> 14);
    c->up[i] = (short)((up[i] * cr + right[i] * sr) >> 14);
  }
  c->focal = (short)((FOCAL - fx_clamp((b->speed - CRUISE) / 2100, -8, 40)) * glass >> 8);
}

/* Ourselves. */
static void bird_draw(struct Frame* f){
  struct Bird* b = &me.bird;
  int ahead[3], right[3], up[3];
  if (me.wreck == 2) glow_add(f, b->x, b->y, b->z + M(4), 2600 + (fx_sin(g_beats * 5000) >> 5), 0x28F, GLOW_ROUND);
  if (peers || me.wreck || (me.hurt && me.hurt >> 2 & 1 && !me.falling) || (fallen && fallen <= FALL_DARK)) return;
  int fig = me.fig ? me.fig : FIG_BIRD;
  struct FigureDraw* d = figure_add(f, fig, figure_first(fig, BIRD_GLIDE), b->x, b->y, b->z);
  d->paint = g_paints[st.paint & 7];
  bird_axes(b, ahead, right, up);
  for (int i = 0; i < 3; ++i){
    d->ahead[i] = (short)ahead[i];
    d->right[i] = (short)right[i];
    d->up[i] = (short)up[i];
  }
  /* The wings give a little in a bend, the tail in a climb. */
  int lean = b->bank * 256 / DEGREES(62), bow = b->nose * 256 / DEGREES(9);
  int other = fx_abs(lean) >= fx_abs(bow) ? lean > 0 ? BIRD_BANK_R : BIRD_BANK_L : bow > 0 ? BIRD_NOSE_UP : BIRD_NOSE_DOWN;
  d->pose2 = (short)figure_first(fig, other);
  d->mix = (short)(fx_clamp(fx_max(fx_abs(lean), fx_abs(bow)), 0, 256) >> 1);
  d->shine = 256;
  d->casts = CAST_OURS;
  if (b->under) d->parts |= BIRD_PART_FINS;
  /* The boost that is left: a lamp a pip on each side. */
  int lit = (b->boost * PIPS + BOOST_MOST / 2) / BOOST_MOST;
  for (int i = 0; i < lit; ++i) d->lamps |= BIRD_LAMP_PIP_L1 << i | BIRD_LAMP_PIP_R1 << i;
  if (b->pushing) d->lamps |= BIRD_LAMP_BREATH_L | BIRD_LAMP_BREATH_R;
  if (!me.falling) fx_jet(f, d, b->pushing);
}

void game_draw(struct Frame* f){
  f->figures = f->glows = f->strokes = f->casts = f->flats = 0;
  f->fade = f->tint_by = f->edges = f->under = f->wobble = f->rush = f->effort_most = f->covered = 0;
  if (menu_eye(&f->cam)) ;
  else if (scene_runs()) scene_eye(&f->cam);
  else game_eye(&f->cam);
  day_light(g_time, &f->hour);
  if (mission.number && mission.storm) day_storm(&f->hour, mission.storm);
  f->time = g_beats;
  f->reset = me.cut;
  me.cut = 0;
  f->rush = fx_clamp((me.bird.speed - CRUISE) / 230, 0, 256);
  int level = land_surface(f->cam.x, f->cam.y);
  if (g_waves) level = fx_max(level, wave_surface(f->cam.x, f->cam.y));
  if (me.bird.under && f->cam.z < level) f->under = level - f->cam.z;
  int here = !menu_page() || menu_over_flight();
  if (here) bird_draw(f);
  if (here) ribbons_draw(f);
  lumps_draw(f);
  giants_draw(f);
  regions_draw(f);
  race_draw(f);
  air_draw(f);
  ground_draw(f);
  shots_draw(f);
  if (mission.number) mission_draw(f);
  folk_draw(f);
  things_draw(f);
  sparks_draw(f);
  streaks_draw(f);
  hud_draw(f);
  int light = free_flash();
  if (light){
    f->fade = light;
    f->fade_to = 0xFFF;
  }
  f->tint = 0x12F;
  f->tint_by = me.stung >> 5;
  if (fallen){
    f->fade = fallen < FALL_DARK ? fx_max(0, fallen - 24) * 16 / (FALL_DARK - 24) : fx_max(0, 16 - (fallen - FALL_DARK) * 16 / FALL_LIGHT);
    f->fade_to = 0x122;
  }
}
