/* How one fights in the sandbox (sand.h).
 *
 * A blow is a row in a table: how long it takes, on which tick it hits, how far and how wide,
 * and when the next one may be begun, which can be asked for before that. Every kind of weapon
 * has its own rows, and with them its own rhythm: the sword goes one, two, three; the hammer is
 * slow and nothing stands against it; the spear is long and thin. Holding the button gathers a
 * heavy blow, which each of them has one of.
 *
 * The dodge is a short dash in which nothing hits. When something would have hit, the next
 * blow is a strong one. When a blow lands, the two who are in it hold still for some ticks,
 * and nobody else: that is what gives it weight. */
#include "s_mob.h"

struct Blow {
  short time;                        /* ticks in all */
  short hit;                         /* the tick it hits */
  short next;                        /* from this tick on the next one begins */
  short half;                        /* so far to both sides, in angles */
  int reach;                         /* 16.16 */
  short share;                       /* of the weapon's harm, of 256 */
  short push;                        /* 16.16 blocks a tick */
  short step;                        /* it carries one forward so fast */
  short arc;                         /* ARC_* */
  short lean;                        /* the head goes along, in angles */
};
#define ARC_NONE 0
#define ARC_LEFT 1                   /* from the right to the left */
#define ARC_RIGHT 2
#define ARC_DOWN 3
#define ARC_ROUND 4
#define ARC_THRUST 5

#define BLOW_HAND 0                  /* and the other hand */
#define BLOW_SWORD 2                 /* three */
#define BLOW_TURN 5
#define BLOW_HAMMER 6                /* two */
#define BLOW_WAVE 8
#define BLOW_SPEAR 9                 /* two */
#define BLOW_LUNGE 11
#define BLOWS 12
static struct Blow blows[BLOWS] = {
  /* hand   */ {17, 5, 12, 360, 163840, 256, 3000, 1200, ARC_NONE, -10},
               {17, 5, 12, 360, 163840, 256, 3400, 1200, ARC_NONE, 10},
  /* sword  */ {18, 6, 12, 420, 209715, 256, 3400, 1900, ARC_LEFT, -16},
               {17, 5, 11, 420, 209715, 256, 3400, 1900, ARC_RIGHT, 16},
               {26, 9, 21, 520, 222822, 384, 9500, 3600, ARC_DOWN, -8},
  /* turn   */ {32, 8, 25, 2048, 229376, 448, 9000, 0, ARC_ROUND, 26},
  /* hammer */ {34, 14, 27, 440, 203161, 256, 7000, 1500, ARC_LEFT, -26},
               {34, 14, 27, 440, 203161, 256, 7000, 1500, ARC_RIGHT, 26},
  /* wave   */ {46, 17, 38, 2048, 262144, 320, 8000, 0, ARC_DOWN, 0},
  /* spear  */ {20, 7, 14, 130, 301465, 256, 6200, 800, ARC_THRUST, -6},
               {20, 7, 14, 130, 301465, 256, 6200, 800, ARC_THRUST, 6},
  /* lunge  */ {34, 6, 28, 200, 262144, 448, 9000, 0, ARC_THRUST, 0}};

#define GATHER_FROM 14               /* ticks the button is held before anything gathers */
#define GATHER 39                    /* and until the heavy blow is ready */
#define CHAIN 34                     /* ticks after a blow in which the next one goes on with it */
#define FIGHTS 70                    /* ticks after a blow in which one does not dig by mistake */
#define DODGE 14
#define DODGE_FROM 2                 /* nothing hits between these */
#define DODGE_TO 12
#define DODGE_AGAIN 40
#define DODGE_SPEED 13400            /* 2.5 blocks in all */
#define TAP 10                       /* ticks: a longer press is no tap */
#define SLIPPED 45                   /* ticks in which the next blow is a strong one */
#define LUNGE_TIME 13
#define LUNGE_SPEED 25000            /* five blocks */
#define BOW_FULL 20
#define ARROW_SPEED 46000            /* a full draw: 42 blocks a second, so that one sees it go */
#define THROW_REST 24

static int blow = -1;                /* the row, or -1 */
static int blow_time;
static int held;                     /* the kind of weapon it is made with: KIND_* or 0, bare hands */
static int held_grade;               /* at the start of the stroke, even if the belt changes */
static int bow_grade;                /* kept through the release */
static int queued;
static int chain;
static int chain_left;
static int stopped;
static int gathered;                 /* ticks the button has been down since a blow began */
static int fights;
static int dodge;                    /* ticks into it, 0: none */
static int dodge_x;
static int dodge_z;
static int dodge_rest;
static int shade;                    /* ticks left of the way through a wall; the black heart */
static int shade_x;                  /* what of it is still to go */
static int shade_z;
static int shade_y;                  /* and where the floor is behind it */
#define SHADE 7
#define SHADE_FAR 16                 /* half blocks that it reaches */
#define SHADE_NEAR 5                 /* and so near the wall has to be */
static int down_for;                 /* ticks the key for it has been down */
static int slipped;
static int drawn;                    /* ticks the bow has been drawn */
static int loosed;                   /* ticks since an arrow has gone, for the picture */
static int throw_rest;
static int lean;

void fight_stop(int ticks){ stopped = fx_max(stopped, ticks); }
int fight_lean(void){ return lean >> 4; }
int fight_dodges(void){ return dodge >= DODGE_FROM && dodge <= DODGE_TO; }

void fight_slipped(void){
  if (slipped) return;
  slipped = SLIPPED;
  /* A ring of light on the ground where one stood. */
  for (int i = 0; i < 12; ++i){
    int a = i * 341;
    spark(pl.x, pl.y + 9000, pl.z, fx_mul(fx_cos(a), 7000), 500, fx_mul(fx_sin(a), 7000), 0xFFA, 26, 4);
  }
  audio_effect(SFX_BELL_4, 130);
}

void fight_shift(int dx, int dz){ if (dx == dz) return; }

/* ---- what one strikes with ---- */

/* The weapon in the hand if it is one, else the best one has; its kind, and its harm. */
static int weapon(int* harm, int* grade){
  *grade = 0;
  struct Stack* s = pack_hand();
  int kind = s->count ? item_info(s->item)->kind : 0;
  if (kind == KIND_SWORD || kind == KIND_HAMMER || kind == KIND_SPEAR){
    *grade = item_info(s->item)->grade;
    *harm = item_info(s->item)->value;
    return kind;
  }
  kind = 0;
  *harm = sb.mode == SB_CREATIVE ? 10 : 1 + sb.tools / 2;
  for (int i = 0; i < PACK; ++i){
    struct ItemInfo* it = item_info(sb.pack[i].item);
    if (!sb.pack[i].count || (it->kind != KIND_SWORD && it->kind != KIND_HAMMER && it->kind != KIND_SPEAR)) continue;
    /* A hammer's harm is twice that of a sword, for a blow that takes twice as long. */
    int worth = it->kind == KIND_HAMMER ? it->value / 2 : it->value;
    if (worth <= *harm && kind) continue;
    if (worth < *harm) continue;
    kind = it->kind;
    *grade = it->grade;
    *harm = it->value;
  }
  return kind;
}

/* Is there somebody before one whom a blow could reach, nearer than the wall? */
static int foe_ahead(int reach){
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind || m->state == MS_DIES || mob_hidden(m)) continue;
    int dx = m->x - pl.x;
    int dz = m->z - pl.z;
    int half = mob_kinds[m->kind].half;
    if (fx_abs(dx) > reach + half || fx_abs(dz) > reach + half || fx_abs(m->y - pl.y) > 3 * FIX_ONE) continue;
    int far = fx_near_hypot(dx, dz);
    if (far - half > reach) continue;
    /* Peaceful ones only if one looks at them. */
    int ahead = fx_mul(dx, fx_cos(pl.yaw >> 4)) + fx_mul(dz, fx_sin(pl.yaw >> 4));
    int least = mob_kinds[m->kind].flags & MF_PEACE ? far * 15 / 16 : far * 5 / 8;
    if (ahead > least || far < FIX_ONE) return 1;
  }
  return 0;
}

/* Is anybody near who is after the player? Only then does a fight go on after a blow: whoever has
 * beaten the last one, or struck into the air, wants the button for digging again. */
#define ABOUT (9 << FIX_SHIFT)
static int foe_about(void){
  if (guard_awake()) return 1;
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (m->kind && m->hunts && m->state != MS_DIES && !(mob_kinds[m->kind].flags & MF_PEACE) && mob_far(m) < ABOUT) return 1;
  }
  return 0;
}

/* ---- blows ---- */

static void begin(int heavy){
  int harm;
  held = weapon(&harm, &held_grade);
  int first = held == KIND_SWORD ? BLOW_SWORD : held == KIND_HAMMER ? BLOW_HAMMER : held == KIND_SPEAR ? BLOW_SPEAR : BLOW_HAND;
  int many = held == KIND_SWORD ? 3 : 2;
  if (heavy) blow = held == KIND_SWORD ? BLOW_TURN : held == KIND_HAMMER ? BLOW_WAVE : held == KIND_SPEAR ? BLOW_LUNGE : BLOW_HAND;
  else {
    if (!chain_left) chain = 0;
    blow = first + chain % many;
    chain = (chain + 1) % many;
    gathered = 0;
  }
  blow_time = 0;
  queued = 0;
  fights = FIGHTS;
  pl.dig = 0;
}

/* Lightning goes from one who has been hit to the next, three times. */
static void lightning(int harm){
  int x = pl.x + look_x;
  int y = pl.y + FIX_ONE;
  int z = pl.z + look_z;
  int done[3] = {-1, -1, -1};
  for (int k = 0; k < 3; ++k){
    int best = -1;
    int least = 7 << FIX_SHIFT;
    for (int i = 0; i < MOBS; ++i){
      struct Mob* m = &mobs[i];
      if (!m->kind || m->state == MS_DIES || mob_hidden(m) || (mob_kinds[m->kind].flags & MF_PEACE) || i == done[0] || i == done[1]) continue;
      int far = fx_near_hypot(fx_near_hypot(m->x - x, m->z - z), m->y - y);
      if (far >= least) continue;
      least = far;
      best = i;
    }
    if (best < 0) return;
    struct Mob* m = &mobs[best];
    int to_y = m->y + mob_kinds[m->kind].height / 2;
    for (int i = 0; i < 9; ++i){
      int at[3];
      mob_about(x + (m->x - x) / 8 * i, y + (to_y - y) / 8 * i, z + (m->z - z) / 8 * i, 8000, 8000, at);
      spark(at[0], at[1], at[2], 0, 0, 0, 0xAEF, 12, 6);
    }
    x = m->x;
    y = to_y;
    z = m->z;
    done[k] = best;
    mob_hurt(m, harm, fx_random(&g_seed, ANGLE_COUNT), 0, HOW_SPARK);
  }
}

/* What a weapon of its own kind, or a heart, does to everybody whom a blow has just hit: they are
 * white in this very tick. */
static void afterwards(int item){
  int frost = item == ITEM_ICE_ANTLER;
  int fire = item == ITEM_CINDER_BLADE || (power(HEART_RED) && sb.mode == SB_SURVIVAL);
  int rings = item == ITEM_BELL_HAMMER && blow == BLOW_WAVE;
  if (rings) audio_effect(SFX_BELL_2, 220);
  if (!frost && !fire && !rings) return;
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind || m->flash != MOB_WHITE || m->state == MS_DIES) continue;
    if (frost) m->slow = 180;
    if (fire) mob_burn(m);
    if (rings) mob_reel(m, 80);
  }
}

/* A heavy hammer on the ground: a ring of what lies there leaps up around one. */
static void wave_dust(void){
  int y = (pl.y - 4000) >> FIX_SHIFT;
  for (int i = 0; i < 28; ++i){
    int a = i * 146;
    int far = 90000 + (i & 3) * 52000;
    int x = (pl.x + fx_mul(fx_cos(a), far)) >> FIX_SHIFT;
    int z = (pl.z + fx_mul(fx_sin(a), far)) >> FIX_SHIFT;
    int type = world_get(x, y, z);
    if (type != BLOCK_AIR) dust(x, y + 1, z, type, 2);
  }
}

static void hits(struct Blow* b){
  echo_struck();
  int harm;
  int grade;
  weapon(&harm, &grade);
  if (sb.boon[BOON_STRONG]) harm += 2;
  harm = harm * b->share >> 8;
  if (slipped) harm = harm * 3 / 2;
  int yaw = pl.yaw >> 4;
  int how = held == KIND_HAMMER ? HOW_HAMMER : held == KIND_SPEAR ? HOW_SPEAR : HOW_SWORD;
  int n = 0;
  if (blow != BLOW_WAVE || pl.ground) n = mob_strike(pl.x, pl.y + pl.eye, pl.z, yaw, b->half, b->reach, fx_max(harm, 1), b->push, how);
  n += shot_strike(yaw, b->half, b->reach);
  if (blow == BLOW_WAVE){
    wave_dust();
    audio_effect(SFX_THUMP, 230);
    g_quake = fx_max(g_quake, 34);
    noise(pl.x, pl.y, pl.z, 200);
  }
  if (!n) return;
  slipped = 0;
  struct Stack* s = pack_hand();
  afterwards(s->count ? s->item : 0);
  if ((blow == BLOW_TURN || blow == BLOW_WAVE || blow == BLOW_LUNGE) && power(HEART_YELLOW) && sb.mode == SB_SURVIVAL){
    lightning(fx_max(harm / 2, 2));
    audio_effect(SFX_SPARK, 230);
  }
}

static void blow_tick(void){
  if (chain_left > 0) chain_left -= 1;
  if (blow < 0) return;
  struct Blow* b = &blows[blow];
  if (stopped > 0){
    stopped -= 1;
    pl.vx -= pl.vx >> 2;
    pl.vz -= pl.vz >> 2;
    return;
  }
  blow_time += 1;
  if (blow_time == fx_max(b->hit - 4, 1)) audio_effect(held == KIND_HAMMER || blow == BLOW_TURN ? SFX_SWISH_HEAVY : held == KIND_SPEAR ? SFX_SPEAR_THRUST : SFX_SWISH, 180);
  if (blow == BLOW_LUNGE && blow_time >= 4 && blow_time < 4 + LUNGE_TIME){
    pl.vx = fx_mul(fx_cos(pl.yaw >> 4), LUNGE_SPEED);
    pl.vz = fx_mul(fx_sin(pl.yaw >> 4), LUNGE_SPEED);
    /* Its point is out all the way. */
    if (blow_time > b->hit && blow_time % 4 == 0) hits(b);
  } else if (b->step && blow_time == b->hit - 3 && pl.ground && foe_ahead(b->reach + FIX_ONE) && !foe_ahead(FIX_ONE + 20000)){
    pl.vx += fx_mul(fx_cos(pl.yaw >> 4), b->step);
    pl.vz += fx_mul(fx_sin(pl.yaw >> 4), b->step);
  }
  /* The head leans along and swings back. */
  if (blow_time <= b->hit) lean += ((-b->lean << 4) / 2 - lean) >> 2;
  else if (blow_time < b->hit + 4) lean += ((b->lean << 4) - lean) >> 1;
  if (blow_time == b->hit) hits(b);
  if (blow_time >= b->next && queued){
    chain_left = CHAIN;
    begin(0);
    return;
  }
  if (blow_time >= b->time){
    chain_left = CHAIN;
    blow = -1;
  }
}

/* ---- the dodge ---- */

/* With the black heart a dodge goes through what stands in its way, to the first free place behind
 * it: 1 if there is a wall close by and such a place. */
static int shade_begins(void){
  int wall = 0;
  if (!power(HEART_BLACK)) return 0;
  for (int k = 1; k <= SHADE_FAR; ++k){
    int x = pl.x + dodge_x / 2 * k;
    int z = pl.z + dodge_z / 2 * k;
    int up = 0;
    while (up < 2 && !body_fits(x, pl.y + 600 + (up << FIX_SHIFT), z, BODY_HALF, BODY_HEIGHT)) up += 1;
    if (up == 2 || (up && wall)){
      if (!wall && k > SHADE_NEAR) return 0;
      wall = 1;
    } else if (wall){
      if (!guard_lets(x, z)) return 0;
      shade = SHADE;
      shade_x = x - pl.x;
      shade_z = z - pl.z;
      shade_y = pl.y;
      return 1;
    }
  }
  return 0;
}

static void dodge_begin(struct Input* in){
  int ahead = ((in->held & IN_FORWARD) != 0) - ((in->held & IN_BACK) != 0);
  int aside = ((in->held & IN_RIGHT) != 0) - ((in->held & IN_LEFT) != 0);
  if ((!ahead && !aside) || dodge || dodge_rest || !pl.ground || pl.wet || pl.flying || pl.climbing) return;
  int c = fx_cos(pl.yaw >> 4);
  int s = fx_sin(pl.yaw >> 4);
  int part = ahead && aside ? 181 : 256;
  dodge_x = (c * ahead - s * aside) * part >> 8;
  dodge_z = (s * ahead + c * aside) * part >> 8;
  dodge = 1;
  dodge_rest = DODGE_AGAIN;
  /* It gets one out of a blow that has not hit yet. */
  if (blow >= 0 && blow_time < blows[blow].hit) blow = -1;
  queued = 0;
  gathered = 0;
  lean = -aside * 260;
  audio_effect(SFX_DODGE, 200);
  if (!shade_begins()) return;
  audio_effect(SFX_CALL_OUT, 150);
  spark_burst(pl.x, pl.y + FIX_ONE, pl.z, 0x518, 26, 3600, 3);
}

static void dodge_tick(struct Input* in){
  int x;
  int y;
  int z;
  if (dodge_rest > 0) dodge_rest -= 1;
  if (slipped > 0) slipped -= 1;
  /* With somebody about it comes at once; else the key may mean to tread softly, and only a
   * short tap is a dodge. */
  if (in->pressed & IN_DOWN){
    down_for = 1;
    if (mob_near(12, &x, &y, &z) >= 0) dodge_begin(in);
  } else if (in->held & IN_DOWN) down_for += down_for > 0;
  else {
    if (down_for && down_for < TAP && !dodge_rest) dodge_begin(in);
    down_for = 0;
  }
  if (!dodge) return;
  dodge += 1;
  if (shade){
    /* It is nowhere for as long as that takes. */
    int dx = shade_x / shade;
    int dz = shade_z / shade;
    pl.x += dx;
    pl.z += dz;
    pl.y = shade_y;
    pl.vx = 0;
    pl.vy = 0;
    pl.vz = 0;
    shade_x -= dx;
    shade_z -= dz;
    shade -= 1;
    if (!shade) spark_burst(pl.x, pl.y + FIX_ONE, pl.z, 0x718, 26, 3600, 4);
    else for (int i = 0; i < 3; ++i) spark(pl.x, pl.y + 24000 + i * 24000, pl.z, 0, 300, 0, 0x415, 26, 3);
    return;
  }
  pl.vx = fx_mul(dodge_x, DODGE_SPEED);
  pl.vz = fx_mul(dodge_z, DODGE_SPEED);
  if (dodge & 1) spark(pl.x, pl.y + 12000, pl.z, 0, 300, 0, 0xCDE, 18, 3);
  if (dodge > DODGE){
    dodge = 0;
    pl.vx >>= 1;
    pl.vz >>= 1;
  }
}

/* ---- the bow, and what is thrown ---- */

/* The best arrows one has: those that lie farthest to the left. */
static int arrow_have(void){
  for (int i = 0; i < PACK; ++i) if (sb.pack[i].count && item_info(sb.pack[i].item)->kind == KIND_ARROW) return sb.pack[i].item;
  return sb.mode == SB_CREATIVE ? ITEM_ARROW : 0;
}

static void bow_tick(struct Input* in, struct Stack* s){
  int arrow = arrow_have();
  if (in->held & IN_PUT){
    if (!arrow){
      if (in->pressed & IN_PUT) audio_effect(SFX_PLATE_UP, 90);
      drawn = 0;
      return;
    }
    if (!drawn && loosed) return;
    bow_grade = item_info(s->item)->grade;
    drawn += 1;
    pl.vx -= pl.vx >> 4;
    pl.vz -= pl.vz >> 4;
    if (drawn == 2) audio_effect(SFX_BOW_DRAW, 170);
    if (drawn == BOW_FULL) audio_effect(SFX_PLATE_DOWN, 90);
    return;
  }
  if (drawn < 6 || !arrow){
    drawn = 0;
    return;
  }
  int part = fx_min(drawn, BOW_FULL) * 256 / BOW_FULL;
  int many = s->item == ITEM_WEB_BOW ? 3 : 1;
  int harm = fx_max(item_info(s->item)->value * (64 + part * 3 / 4) >> 8, 1);
  int speed = ARROW_SPEED * (96 + part * 5 / 8) >> 8;
  if (sb.mode != SB_CREATIVE) pack_take(arrow, 1);
  for (int i = 0; i < many; ++i){
    int off = many == 1 ? 0 : (i - 1) * 90;
    int c = fx_cos(off & ANGLE_MASK);
    int n = fx_sin(off & ANGLE_MASK);
    int dx = fx_mul(look_x, c) - fx_mul(look_z, n);
    int dz = fx_mul(look_z, c) + fx_mul(look_x, n);
    shot_new(SHOT_ARROW + arrow - ITEM_ARROW, pl.x + dx / 2, pl.y + pl.eye - 8000 + look_y / 2, pl.z + dz / 2, fx_mul(dx, speed), fx_mul(look_y, speed) + 900, fx_mul(dz, speed), harm, 1, 0);
  }
  drawn = 0;
  loosed = 14;
  fights = FIGHTS;
  audio_effect(SFX_BOW_LOOSE, 220);
}

/* ---- a tick ---- */

int fight_tick(struct Input* in){
  struct Stack* s = pack_hand();
  struct ItemInfo* it = item_info(s->count ? s->item : 0);
  dodge_tick(in);
  if (fights > 0 && --fights > 12 && !foe_about()) fights = 12;
  if (loosed > 0) loosed -= 1;
  if (throw_rest > 0) throw_rest -= 1;
  lean -= lean >> 3;
  if (world_get(pl.x >> FIX_SHIFT, (pl.y + 9000) >> FIX_SHIFT, pl.z >> FIX_SHIFT) == BLOCK_WEB && !dodge){
    pl.vx -= pl.vx >> 3;
    pl.vz -= pl.vz >> 3;
  }
  if (s->count && it->kind == KIND_BOW) bow_tick(in, s);
  else drawn = 0;
  if (s->count && it->kind == KIND_THROWN && (in->pressed & IN_PUT) && !throw_rest){
    shot_new(SHOT_SPORE, pl.x + look_x / 2, pl.y + pl.eye, pl.z + look_z / 2, fx_mul(look_x, 26000), fx_mul(look_y, 26000) + 1800, fx_mul(look_z, 26000), 4, 1, 0);
    if (sb.mode != SB_CREATIVE) pack_take(s->item, 1);
    throw_rest = THROW_REST;
    audio_effect(SFX_JUMP, 130);
  }
  int armed = s->count && (it->kind == KIND_SWORD || it->kind == KIND_HAMMER || it->kind == KIND_SPEAR);
  if (in->pressed & IN_DIG){
    if (blow >= 0) queued = 1;
    else if (foe_ahead(294912) || fights || (armed && (!pl.aim || guard_awake()))) begin(0);
  }
  if ((in->held & IN_DIG) && (blow >= 0 || gathered)){
    gathered += 1;
    if (gathered == GATHER){
      audio_effect(SFX_GATHERED, 190);
      spark_burst(pl.x + look_x - (look_z >> 1), pl.y + pl.eye - 14000 + look_y, pl.z + look_z + (look_x >> 1), 0xBFF, 10, 2600, 6);
    }
    if (gathered > GATHER_FROM && blow < 0){
      pl.vx -= pl.vx >> 4;
      pl.vz -= pl.vz >> 4;
    }
  } else {
    if (gathered >= GATHER && blow < 0) begin(1);
    gathered = 0;
  }
  int was = blow >= 0;
  blow_tick();
  /* While one fights the button is not for digging. */
  return was || blow >= 0 || gathered || (fights && (in->held & IN_DIG));
}

/* ---- the picture ---- */

/* A loose arrow keeps the bow in view for a few ticks. */
int fight_grade(void){ return drawn || loosed ? bow_grade : held_grade; }

/* What the hands do: which weapon (KIND_*, 0 nothing), and how far: 0 at rest, 1 and 2 drawn back,
 * 3 and 4 the blow, 5 and 6 after it; for the bow 1 to 3 drawn, 4 let go. */
int fight_pose(int* shape, int* frame){
  if (drawn || loosed){
    *shape = KIND_BOW;
    *frame = loosed ? 4 : fx_min(1 + drawn * 3 / BOW_FULL, 3);
    return 1;
  }
  if (blow < 0){
    if (throw_rest > THROW_REST - 9){
      *shape = KIND_THROWN;
      *frame = 0;
      return 1;
    }
    if (gathered <= GATHER_FROM) return 0;
    *shape = held;
    *frame = gathered < GATHER ? 1 : 2;
    return 1;
  }
  struct Blow* b = &blows[blow];
  *shape = held;
  *frame = blow_time < b->hit / 2 ? 1 : blow_time < b->hit - 1 ? 2 : blow_time <= b->hit ? 3 : blow_time < b->hit + 4 ? 4 : blow_time < (b->hit + b->time) / 2 ? 5 : 6;
  return 1;
}

static void box(struct Frame* f, int x, int y, int w, int h, int colour, int fade){
  if (f->flats >= FLATS_MAX - 60) return;
  hud_box(f, x, y, w, h, colour, fade);
}

/* The light that follows a blade: a crescent that is thickest a little behind the blade and runs
 * out into a thin tail. `part` 0 .. 256 is how far the blow has come. */
#define ARC_BITS 34
static void draw_arc(struct Frame* f, struct Blow* b, int part, int fading){
  int strong = slipped || b->share > 300;
  int colour = strong ? 0x7DF : 0xFFE;
  for (int i = 0; i < ARC_BITS; ++i){
    int t = part - i * 5;                                              /* where along the blow this bit is */
    if (t < 0) break;
    int x;
    int y;
    int body = i < 5 ? i + 1 : (ARC_BITS - i) * 6 / (ARC_BITS - 5);    /* 0 .. 6: how thick */
    int wide = 9;
    int high = 1 + body * (strong ? 9 : 7) / 4;
    if (b->arc == ARC_LEFT || b->arc == ARC_RIGHT || b->arc == ARC_ROUND){
      int a = t * 1500 / 256 + 274;                                    /* half a turn, seen from above */
      int side = fx_cos(a) * 150 >> 16;
      x = VIEW_W / 2 + (b->arc == ARC_LEFT ? side : -side);
      y = 112 + (fx_sin(a) * 46 >> 16) - side / 4;
    } else if (b->arc == ARC_DOWN){
      int a = t * 1150 / 256 - 760;
      x = 200 - (fx_cos(a & ANGLE_MASK) * 44 >> 16) - t / 12;
      y = 116 + (fx_sin(a & ANGLE_MASK) * 96 >> 16);
      wide = 2 + body * 2;
      high = 7;
    } else {
      x = 216 - t * 52 / 256;
      y = 172 - t * 52 / 256;
      wide = 3;
      high = 2 + body / 3;
    }
    int fade = fading + i * 5 / ARC_BITS;
    if (fade >= 8) break;
    box(f, x - wide / 2, y - high / 2, wide, high, colour, fade);
  }
}

int fight_on(void){ return blow >= 0 || fights || gathered || drawn; }

void fight_draw(struct Frame* f){
  if (pl.lost || pack_open()) return;
  if (blow >= 0 && blows[blow].arc != ARC_NONE){
    struct Blow* b = &blows[blow];
    int from = b->hit - 3;
    int part = (blow_time - from) * 256 / 5;
    if (part > 0 && part < 700) draw_arc(f, b, fx_min(part, 256), part > 256 ? (part - 256) * 8 / 444 : 0);
  }
  if (drawn){
    /* The nearer to a full draw, the closer the two marks at the cross. */
    int gap = 4 + (BOW_FULL - fx_min(drawn, BOW_FULL)) / 2;
    box(f, VIEW_W / 2 - gap - 4, VIEW_H / 2, 4, 1, 0xFFF, drawn >= BOW_FULL ? 0 : 3);
    box(f, VIEW_W / 2 + gap + 1, VIEW_H / 2, 4, 1, 0xFFF, drawn >= BOW_FULL ? 0 : 3);
  }
}
