/* The shared list of things that can be hit. A slot belongs to its creator
 * until explicitly released, even after the last hit. This lets the owner
 * finish a fall or display a wreck without risking a second award. */
#include "target.h"
#include "air.h"

struct Target g_target[TARGETS];
struct Event g_event[EVENTS];
int g_events;
static int cursor;
static int air_losses;
static int assists;

/* Copy every field needed by the mission before the owner can recycle a slot. */
void event_new(int what, int a, int by, int how){
  if (g_events >= EVENTS) return;
  struct Event* e = &g_event[g_events++];
  e->what = what;
  e->a = a;
  e->by = by;
  e->how = how;
  struct Target* t = (unsigned)a < TARGETS ? &g_target[a] : NULL;
  e->kind = t ? t->kind : KIND_NONE;
  e->name = t ? t->name : 0;
  e->x = t ? t->x : 0;
  e->y = t ? t->y : 0;
  e->z = t ? t->z : 0;
}

/* Initialise even the optional fields so a reused slot cannot keep a lock. */
static void prepare(struct Target* t, int kind, int side, int owner, int hull, int reach, int worth){
  t->x = t->y = t->z = t->vx = t->vy = t->vz = 0;
  t->reach = reach;
  t->hull = t->hull_most = hull;
  t->worth = worth;
  t->owner = owner;
  t->lock = t->flash = t->name = 0;
  t->side = side;
  t->kind = kind;
  t->bits = TARGET_LOCKS;
  ++t->generation;
}

/* Search cyclically to avoid assigning a recently released number twice. */
int target_new(int kind, int side, int owner, int hull, int reach, int worth){
  if (hull <= 0 || hull > 32767 || reach < 0) return NONE;
  for (int i = 1; i < TARGETS; ++i){
    if (++cursor >= TARGETS) cursor = 1;
    if (g_target[cursor].hull_most) continue;
    prepare(&g_target[cursor], kind, side, owner, hull, reach, worth);
    return cursor;
  }
  return NONE;
}

/* The player keeps slot zero for the whole mission. */
void target_gone(int t){
  if (t <= TARGET_ME || t >= TARGETS) return;
  g_target[t].hull = g_target[t].hull_most = 0;
  g_target[t].kind = KIND_NONE;
  g_target[t].lock = g_target[t].bits = 0;
}

/* Publish our plane's path in the same coordinates as the other targets. */
static void track_me(void){
  struct Bird* b = &me.bird;
  struct Target* t = &g_target[TARGET_ME];
  t->x = b->x;
  t->y = b->y;
  t->z = b->z;
  t->vx = BYDIR(b->speed, b->nose_x);
  t->vy = BYDIR(b->speed, b->nose_y);
  t->vz = BYDIR(b->speed, b->nose_z) + b->lift;
}

/* Start a fresh roster including the player, with no inherited events. */
void targets_open(void){
  for (int i = 1; i < TARGETS; ++i) target_gone(i);
  cursor = g_events = air_losses = assists = 0;
  prepare(&g_target[TARGET_ME], KIND_ME, SIDE_US, NONE, 100, M(9), 0);
  track_me();
}

/* Start the event list before the first object moves or applies damage. */
void targets_beat(void){
  g_events = 0;
  track_me();
  for (int i = 0; i < TARGETS; ++i) if (g_target[i].flash) --g_target[i].flash;
}

struct Target g_slayer;
int g_slain_how;

/* He may be gone before anybody asks for his name. */
static void remember(int by, int how){
  g_slain_how = how;
  if (by > TARGET_ME && by < TARGETS) g_slayer = g_target[by];
  else {
    g_slayer.kind = KIND_NONE;
    g_slayer.name = 0;
  }
}

/* Only the hit that takes the last point emits a down event. */
int target_hurt(int t, int much, int by, int how){
  if ((unsigned)t >= TARGETS || much <= 0) return 0;
  struct Target* p = &g_target[t];
  if (!p->hull) return 0;
  int hard = (p->bits & TARGET_CLOSED) || (how == HOW_GUN && (p->bits & TARGET_HARD));
  if (by == TARGET_ME){
    audio_shot(hard ? SFX_HIT_ARMOUR : SFX_HIT_TIN,0,0);
    if (!hard) arms.kick = 7;
    else if (how == HOW_GUN && !(p->bits & TARGET_CLOSED)) arms.pinged = 45;
  }
  if (hard) return 0;
  /* The great ones are ours alone: a wingman shoots at them, but takes nothing. */
  if (p->kind == KIND_GIANT && (unsigned)by < TARGETS && by != TARGET_ME && g_target[by].side == SIDE_US) return 0;
  if (t == TARGET_ME && (me.falling || me.hurt || me.leads || ((me.bird.rolling || me.bird.looping) && (how == HOW_GUN || how == HOW_MISSILE)))) return 0;
  /* Magpie helps strip hull, but leaves the last plane to us and
   * never claims more than one kill per four enemy aircraft lost. */
  if (p->side == SIDE_FOE && p->kind >= KIND_SPARROW && p->kind <= KIND_ACE && much >= p->hull){
    int help = (unsigned)by < TARGETS && g_target[by].name == NAME_MAGPIE;
    if (help && (p->kind == KIND_ACE || (assists+1)*4 > air_losses+1 || flyers_left(SIDE_FOE) <= 1)){
      much = p->hull-1;
      if (!much) return 0;
    } else {
      ++air_losses;
      if (help) ++assists;
    }
  }
  p->flash = 7;
  /* The difficulty is felt in the hull, too, whatever has hit it. */
  if (t == TARGET_ME) much = g_skill < 110 ? fx_max(much*2/3,1) : g_skill > 160 ? much*9/8 : much;
  if (t == TARGET_ME && by > TARGET_ME){
    arms.foe = by;
    arms.foe_at = g_ticks;
  }
  if (t == TARGET_ME && me.armour) much = fx_max(much * 256 / me.armour, 1);
  p->hull = fx_max(0, p->hull - much);
  if (!p->hull && t == TARGET_ME) remember(by, how);
  if (!p->hull) event_new(EVENT_DOWN, t, by, how);
  else if (p->name || p->side == SIDE_US) event_new(EVENT_HURT, t, by, how);
  return !p->hull;
}

/* Use the cosine of the requested half angle so the test also works
 * behind the observer for cones wider than a hemisphere. */
int target_find(int side, int x, int y, int z, int* ahead, int angle, int far){
  int found = NONE, limit = fx_cos(angle);
  for (int i = 0; i < TARGETS; ++i){
    struct Target* p = &g_target[i];
    if (!p->hull || p->side != side || (p->bits & TARGET_HIDDEN)) continue;
    int dx = p->x - x, dy = p->y - y, dz = p->z - z;
    if (fx_abs(dx) > far || fx_abs(dy) > far || fx_abs(dz) > far) continue;
    int range = fx_hypot3(dx, dy, dz);
    if (range > far) continue;
    if (ahead && BYDIR(dx, ahead[0]) + BYDIR(dy, ahead[1]) + BYDIR(dz, ahead[2]) < BYDIR(range, limit)) continue;
    found = i;
    far = range;
  }
  return found;
}

/* Count only living targets that carry all the requested flags. */
int targets_left(int kind, int side, int bits){
  int n = 0;
  for (int i = 0; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (t->hull && (!kind || t->kind == kind) && t->side == side && (t->bits & bits) == bits) ++n;
  }
  return n;
}
