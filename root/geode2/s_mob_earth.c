/* Those that stand up out of the ground (s_mob.h): clodders.
 *
 * A clodder is made of the blocks of the place where it stands: two for the legs, two for the
 * trunk, two for the arms, one for the head, and what sits on its shoulders is what one gets.
 * It lifts both arms and slams the ground: the ground answers with a ring of blocks that runs
 * outwards, and one jumps over it. From afar it takes off its own head and throws that. Every
 * hard blow knocks off a block, the one that is aimed at; without its head it is blind and
 * goes after what it hears; without arms it jumps, and slams with all that is left. */
#include "s_mob.h"

#define CL_RISES MS_OWN
#define CL_THROWS 9                  /* the sign for the head */
#define CL_RISE_TIME 74
#define CL_THROW_TIME 46
#define CL_FROM 245000               /* 3.7 blocks: so near it slams */
#define CL_FAR 420000                /* and between these it throws */
#define CL_FARTHEST (15 << FIX_SHIFT)
#define CL_IMPACT 5                  /* ticks into the blow the arms are down */
#define CL_RING 9600                 /* so fast the ring runs, 16.16 blocks a tick */
#define CL_RING_FAR 440000
#define CL_BLOW_TIME 50
#define CL_OPEN 44
#define CL_NO_HEAD 330               /* ticks until it has picked up another one */
#define CL_HEARS 5                   /* blocks: whoever moves so near is heard */

#define PART_ARM_L 1
#define PART_ARM_R 2
#define PART_HEAD 4
#define PART_LEG_L 8
#define PART_LEG_R 16
#define PARTS_ALL 31

/* a: the blocks it is made of, legs | trunk << 8 | head << 16; b: how far the ring is, or 0;
 * c: ticks without a head; d: parts it has lost. */
#define LEG_BLOCK(m) ((m)->a & 255)
#define TRUNK_BLOCK(m) ((m)->a >> 8 & 255)
#define HEAD_BLOCK(m) ((m)->a >> 16 & 255)

/* What lies there makes it. */
static void gather(struct Mob* m){
  int x = m->x >> FIX_SHIFT;
  int y = m->y >> FIX_SHIFT;
  int z = m->z >> FIX_SHIFT;
  static unsigned char ores[4] = {BLOCK_COAL_ORE, BLOCK_COPPER_ORE, BLOCK_COPPER_ORE, BLOCK_IRON_ORE};
  int legs = world_get(x, y - 1, z);
  int trunk = world_get(x, y - 2, z);
  int head = world_get(x, y - 5, z);
  if (!(g_blocks[legs].flags & BF_SOLID) || (g_blocks[legs].flags & BF_SHAPE)) legs = BLOCK_DIRT;
  if (!(g_blocks[trunk].flags & BF_SOLID)) trunk = legs;
  if (!(g_blocks[head].flags & BF_SOLID)) head = BLOCK_STONE;
  if (mob_random(3) == 0) head = ores[mob_random(4)];
  m->a = legs | trunk << 8 | head << 16;
}

static int blind(struct Mob* m){ return m->c > 0 || (m->d & PART_HEAD); }

/* The ring that runs outwards: whoever stands on the ground when it comes is hit. */
static void ring(struct Mob* m){
  if (!m->b) return;
  m->b += CL_RING;
  if (m->b > CL_RING_FAR){
    m->b = 0;
    return;
  }
  int far = mob_far(m);
  if (fx_abs(far - m->b) > 34000 || pl.lost || pl.y > m->y + 22000 || pl.y < m->y - FIX_ONE) return;
  if (!mob_reaches(m, 30000)) return;                                    /* it breaks against a wall */
  if (fight_dodges()) fight_slipped();
  else if (sand_hurt(mob_kinds[MOB_CLODDER].harm - 1, m->x, m->z, 7000)) g_quake = fx_max(g_quake, 20);
}

static void heavy_step(struct Mob* m){
  if (m->time % 26 != 9 || fx_abs(m->vx) + fx_abs(m->vz) < 500) return;
  sound_at(SFX_LAND, m->x, m->y, m->z, 210);
  if (mob_far(m) < 9 << FIX_SHIFT) g_quake = fx_max(g_quake, 7);
}

void clodder_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_CLODDER];
  int far = mob_far(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int legs = !(m->d & PART_LEG_L) + !(m->d & PART_LEG_R);
  int arms = !(m->d & PART_ARM_L) + !(m->d & PART_ARM_R);
  int speed = legs == 2 ? k->speed : legs ? k->speed * 2 / 3 : k->speed / 2;
  if (!m->a){
    gather(m);
    mob_state(m, CL_RISES);
    m->yaw = aim;
  }
  int after = mob_minds(m);
  if (m->c > 0) m->c -= 1;
  /* Without a head it goes by its ears: what stands still or treads softly is not there. */
  if (after && blind(m) && far > FIX_ONE * 2 && (far > CL_HEARS << FIX_SHIFT || pl.soft || fx_abs(pl.vx) + fx_abs(pl.vz) < 1200)) after = 0;
  ring(m);
  switch (m->state){
  case CL_RISES: {
    int x = m->x >> FIX_SHIFT;
    int y = m->y >> FIX_SHIFT;
    int z = m->z >> FIX_SHIFT;
    if (m->time % 5 == 0){
      int at[3];
      mob_about(x, y, z, 1, 0, at);
      dust(at[0], at[1], at[2], LEG_BLOCK(m), 4);
    }
    if (m->time == 1) sound_at(SFX_CLOD_RISE, m->x, m->y, m->z, 255);
    if (m->time % 24 == 1){
      if (far < 12 << FIX_SHIFT) g_quake = fx_max(g_quake, 14);
    }
    if (m->time > CL_RISE_TIME){
      mob_state(m, MS_HUNT);
      m->time = 18;                                                    /* it has had time to think */
    }
    return;
  }
  case MS_ROAM:
    if (after) mob_state(m, MS_HUNT);
    mob_roam(m, speed / 2);
    heavy_step(m);
    break;
  case MS_HUNT:
    if (!after){
      mob_state(m, MS_ROAM);
      break;
    }
    mob_toward(m, speed);
    heavy_step(m);
    if (m->time < 18) break;
    if (far < CL_FROM && mob_may(m)){
      mob_sign(m);
      sound_at(SFX_CLOD_ARMS, m->x, m->y, m->z, 255);
    } else if (far > CL_FAR && far < CL_FARTHEST && !blind(m) && arms && m->time > 90 && mob_may(m)){
      m->sign = CL_THROW_TIME;
      m->waits = 0;
      mob_state(m, CL_THROWS);
      sound_at(SFX_CLOD_ARMS, m->x, m->y, m->z, 255);
    }
    break;
  case MS_SIGN:
    mob_go(m, m->yaw, 0);
    if (m->time < m->sign - 9) mob_turn(m, aim, k->turn);
    if (m->time >= m->sign){
      mob_state(m, MS_BLOW);
      if (!arms) m->vy = 5400;
    }
    break;
  case CL_THROWS:
    mob_go(m, m->yaw, 0);
    mob_turn(m, aim, k->turn);
    if (m->time >= m->sign){
      int v[3];
      int y = m->y + 3 * FIX_ONE;
      shot_aim(m->x, y, m->z, pl.x, pl.y + 40000, pl.z, 26 + (far >> FIX_SHIFT) * 3, v);
      shot_new(SHOT_BLOCK, m->x, y, m->z, v[0], v[1], v[2], k->harm, 0, HEAD_BLOCK(m));
      m->c = CL_NO_HEAD;
      sound_at(SFX_MOTH_WING, m->x, m->y, m->z, 255);
      mob_state(m, MS_OPEN);
    }
    break;
  case MS_BLOW:
    mob_go(m, m->yaw, 0);
    if (arms ? m->time == CL_IMPACT : m->ground && m->time > 4 && m->time < 100){
      m->b = 1;
      m->time = arms ? CL_IMPACT : 100;
      sound_at(SFX_CLOD_SLAM, m->x, m->y, m->z, 255);
      sound_at(SFX_BREAK_SOFT + hand_voice(LEG_BLOCK(m)), m->x, m->y, m->z, 255);
      g_quake = fx_max(g_quake, far < 10 << FIX_SHIFT ? 40 : 8);
      /* Whoever stands under the arms feels all of it. */
      if (far < 170000 && fx_abs(((aim - m->yaw + 2048) & ANGLE_MASK) - 2048) < 700) mob_touch(m, 170000, k->harm + 1, 9000);
    }
    if (m->time > (arms ? CL_BLOW_TIME : 144)) mob_state(m, MS_OPEN);
    break;
  case MS_OPEN:
  case MS_REEL:
    mob_go(m, m->yaw, 0);
    m->waits = 0;
    if (m->state == MS_OPEN && m->time > CL_OPEN) mob_state(m, MS_HUNT);
    break;
  }
  mob_move(m);
  mob_beside(m);
}

/* Where its blocks are: out[0..6] in the order legs, trunk, arms, head; side and ahead of the
 * middle, and height, 16.16. */
struct Limb {
  int side;
  int ahead;
  int up;
};
static struct Limb limbs[7];
static void stand(struct Mob* m){
  int moves = fx_abs(m->vx) + fx_abs(m->vz) > 500;
  int step = moves ? fx_sin((g_ticks * 80) & ANGLE_MASK) : 0;
  int low = (m->d & (PART_LEG_L | PART_LEG_R)) == (PART_LEG_L | PART_LEG_R);
  int base = low ? 0 : FIX_ONE;
  int bob = moves ? fx_abs(step) >> 3 : fx_sin((g_ticks * 24 + m->me * 300) & ANGLE_MASK) >> 5;
  for (int i = 0; i < 2; ++i){
    int sign = i ? 1 : -1;
    limbs[i].side = sign * 36000;
    limbs[i].ahead = sign * step / 3;
    limbs[i].up = fx_max(sign * step >> 2, 0);
    limbs[2 + i].side = sign * 33000;
    limbs[2 + i].ahead = 0;
    limbs[2 + i].up = base + bob;
    limbs[4 + i].side = sign * 104000;
    limbs[4 + i].ahead = -sign * step / 3 + 6000;
    limbs[4 + i].up = base + bob - 14000;
  }
  limbs[6].side = 0;
  limbs[6].ahead = 6000;
  limbs[6].up = base + FIX_ONE + bob;
  int up = 0;                        /* of 256: how high the arms are over the head */
  int out = 0;                       /* and how far down before it */
  if (m->state == MS_SIGN || m->state == CL_THROWS) up = fx_min(m->time * 256 / 22, 256);
  if (m->state == MS_SIGN && m->time > m->sign - 9 && (g_ticks & 1)) up += 12;
  if (m->state == MS_BLOW){
    up = fx_max(256 - m->time * 256 / CL_IMPACT, 0);
    out = 256 - up;
  }
  if (m->state == MS_OPEN && !m->c) out = fx_max(256 - m->time * 6, 0);
  if (m->state == MS_REEL){
    limbs[6].side = fx_sin((m->time * 130) & ANGLE_MASK) >> 2;
    out = 90;
  }
  for (int i = 4; i < 6; ++i){
    limbs[i].side -= limbs[i].side * (up + out / 2) / 520;
    limbs[i].up += (base * 2 - limbs[i].up + 38000) / 256 * up - limbs[i].up / 256 * out;
    limbs[i].ahead += 220 * up + 420 * out;
  }
  if (out) for (int i = 2; i < 7; ++i) if (i < 4 || i == 6) limbs[i].ahead += out * 90;
  if (m->state == CL_THROWS) limbs[6].up += up * 40;
  /* Without arms it ducks before it jumps. */
  if (m->state == MS_SIGN && (m->d & PART_ARM_L) && (m->d & PART_ARM_R)) for (int i = 2; i < 7; ++i) limbs[i].up -= up * (i == 6 ? 90 : low ? 0 : 70);
}

/* The place of one of them in the world. */
static void limb_at(struct Mob* m, struct Limb* l, int* x, int* y, int* z){
  int c = fx_cos(m->yaw);
  int s = fx_sin(m->yaw);
  *x = m->x + fx_mul(c, l->ahead) - fx_mul(s, l->side);
  *y = m->y + l->up;
  *z = m->z + fx_mul(s, l->ahead) + fx_mul(c, l->side);
}

/* Is a block of it still there? */
static int has(struct Mob* m, int i){
  static unsigned char parts[7] = {PART_LEG_L, PART_LEG_R, 0, 0, PART_ARM_L, PART_ARM_R, PART_HEAD};
  return !(m->d & parts[i]) && !(i == 6 && m->c > 40);
}
static int block_of(struct Mob* m, int i){ return i < 2 || i > 3 && i < 6 ? LEG_BLOCK(m) : i < 4 ? TRUNK_BLOCK(m) : HEAD_BLOCK(m); }

/* One of its blocks comes off and flies. */
static void loses(struct Mob* m, int i, int yaw, int push){
  int x;
  int y;
  int z;
  stand(m);
  limb_at(m, &limbs[i], &x, &y, &z);
  int v[3];
  mob_about(fx_mul(fx_cos(yaw), push), 4400, fx_mul(fx_sin(yaw), push), 1500, 800, v);
  lump_new(block_of(m, i), x, y, z, v[0], v[1], v[2]);
  dust((x - FIX_HALF) >> FIX_SHIFT, y >> FIX_SHIFT, (z - FIX_HALF) >> FIX_SHIFT, block_of(m, i), 6);
  sound_at(SFX_BREAK_SOFT + hand_voice(block_of(m, i)), x, y, z, 230);
}

int clodder_hit(struct Mob* m, int harm, int yaw, int how){
  static unsigned char order[3][5] = {{6, 4, 5, 0, 1}, {4, 5, 6, 0, 1}, {0, 1, 4, 5, 6}};
  static unsigned char parts[7] = {PART_LEG_L, PART_LEG_R, 0, 0, PART_ARM_L, PART_ARM_R, PART_HEAD};
  /* A blow is a block, whatever it is made with; a hammer or a very strong blow takes two. The
   * first is the one that is aimed at. */
  harm = how == HOW_HAMMER || harm >= 14 ? 6 : 3;
  if (m->state == CL_RISES) return -1;
  int before = (m->life + 2) / 3;
  int after = (fx_max(m->life - harm, 0) + 2) / 3;
  int row = look_y > 9000 ? 0 : look_y > -17000 ? 1 : 2;
  if (m->state == MS_SIGN && row == 1) row = 2;                        /* its arms are out of reach */
  for (int n = before - after; n > 0; --n){
    for (int k = 0; k < 5; ++k){
      int i = order[row][k];
      if (m->d & parts[i]) continue;
      if (has(m, i)) loses(m, i, yaw, 6000);
      m->d |= parts[i];
      break;
    }
  }
  return harm;
}

/* It falls apart into what it was made of. */
void clodder_falls(struct Mob* m){
  for (int i = 0; i < 7; ++i) if (has(m, i)) loses(m, i, mob_random(ANGLE_COUNT), 3400);
  g_quake = fx_max(g_quake, 16);
  mob_leaves(m, LEG_BLOCK(m), 2, 4, 256);
  mob_leaves(m, TRUNK_BLOCK(m), 1, 3, 256);
  int head = HEAD_BLOCK(m);
  if (head == BLOCK_COAL_ORE) mob_leaves(m, ITEM_COAL, 2, 4, 256);
  else mob_leaves(m, head, 1, 1, 256);
  mob_leaves(m, ITEM_COAL, 1, 2, 120);
}

void clodder_draw(struct Frame* f, struct Mob* m, int x, int z){
  int dx = x - m->x;
  int dz = z - m->z;
  stand(m);
  for (int i = 0; i < 7; ++i){
    int cx;
    int cy;
    int cz;
    if (!has(m, i)) continue;
    limb_at(m, &limbs[i], &cx, &cy, &cz);
    if (m->state == CL_RISES){
      /* One after the other out of the ground: head first. */
      int late = i == 6 ? 0 : i > 1 ? 14 : 30;
      int deep = (cy - m->y) + FIX_ONE + 9000;
      cy -= fx_max(deep - fx_max(m->time - late, 0) * (deep / 40), 0);
    }
    if (i == 6 && m->c > 0) cy -= m->c * 3000;                         /* it picks up another one */
    mob_cube(f, block_of(m, i), cx + dx, cy, cz + dz, m->yaw, m->flash > 0);
  }
  /* Its eyes: two lights in the head. */
  if (!blind(m) && m->state != CL_RISES) for (int i = 0; i < 2; ++i){
    struct Limb eye;
    int ex;
    int ey;
    int ez;
    eye.side = limbs[6].side + (i ? 15000 : -15000);
    eye.ahead = limbs[6].ahead + 35000;
    eye.up = limbs[6].up + 36000;
    limb_at(m, &eye, &ex, &ey, &ez);
    mob_spot(f, ex, ey, ez, 3, m->state == MS_SIGN || m->state == CL_THROWS ? 0x5BF : 0x5DF, 0);
  }
  if (!m->b) return;
  /* The ring: blocks of the ground that rise and sink again. */
  for (int i = 0; i < 18; ++i){
    int a = i * 227 + m->me * 50;
    int rx = m->x + fx_mul(fx_cos(a & ANGLE_MASK), m->b);
    int rz = m->z + fx_mul(fx_sin(a & ANGLE_MASK), m->b);
    int type = world_get(rx >> FIX_SHIFT, (m->y - 9000) >> FIX_SHIFT, rz >> FIX_SHIFT);
    if (!(g_blocks[type].flags & BF_SOLID)) continue;
    mob_cube(f, type, rx, m->y - 40000 + (i % 3) * 5000, rz, a & ANGLE_MASK, 0);
  }
}
