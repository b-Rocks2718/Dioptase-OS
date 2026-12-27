/* Which creature thinks where; and what several kinds do alike. */
#include "../crt/string.h"
#include "minds.h"

void beast_begin(struct Beast* b){
  /* Chance decides where in its breathing it begins, so that no two move alike. */
  b->anim_at = fx_random(&g_seed, 900);
  /* Travel can place the player far from the default start after
   * creation. A resting beast that far away never gets a turn. */
  if (b->kind == BEAST_GOODDOG && (st.flags & SAVED_DOG)) beast_mood(b, MOOD_LOOK);
  if (b->kind == BEAST_BIRD || b->kind == BEAST_MOON || b->kind == BEAST_FISH || b->kind == BEAST_GOWN) b->m.ground = 0;
}

void beast_think(struct Beast* b){
  switch (b->kind){
  case BEAST_DOG: dog_think(b); break;
  case BEAST_PORRIDGE: porridge_think(b); break;
  case BEAST_BIRD: bird_think(b); break;
  case BEAST_BIGDOG: bigdog_think(b); break;
  case BEAST_GOODDOG: gooddog_think(b); break;
  case BEAST_LAMPLIGHTER: lamplighter_think(b); break;
  case BEAST_SOLDIER: soldier_think(b); break;
  case BEAST_ANSWERER: answerer_think(b); break;
  case BEAST_PRECENTOR: precentor_think(b); break;
  case BEAST_VERGER: verger_think(b); break;
  case BEAST_FISH: fish_think(b); break;
  case BEAST_BIGFISH: bigfish_think(b); break;
  case BEAST_MOON: moon_think(b); break;
  case BEAST_TREE: tree_think(b); break;
  case BEAST_SUN: sun_think(b); break;
  case BEAST_GUEST: guest_think(b); break;
  case BEAST_GOWN: gown_think(b); break;
  case BEAST_HORSE: horse_think(b); break;
  case BEAST_MOTHER: mother_think(b); break;
  }
}

int beast_answers(struct Beast* b, int sign, int by){
  switch (b->kind){
  case BEAST_DOG: return dog_answers(b, sign, by);
  case BEAST_PORRIDGE: return porridge_answers(b, sign, by);
  case BEAST_BIRD: return bird_answers(b, sign, by);
  case BEAST_BIGDOG: return bigdog_answers(b, sign, by);
  case BEAST_GOODDOG: return gooddog_answers(b, sign, by);
  case BEAST_LAMPLIGHTER: return lamplighter_answers(b, sign, by);
  case BEAST_SOLDIER: return soldier_answers(b, sign, by);
  case BEAST_ANSWERER: return answerer_answers(b, sign, by);
  case BEAST_PRECENTOR: return precentor_answers(b, sign, by);
  case BEAST_VERGER: return verger_answers(b, sign, by);
  case BEAST_FISH: return fish_answers(b, sign, by);
  case BEAST_BIGFISH: return bigfish_answers(b, sign, by);
  case BEAST_MOON: return moon_answers(b, sign, by);
  case BEAST_TREE: return tree_answers(b, sign, by);
  case BEAST_SUN: return sun_answers(b, sign, by);
  case BEAST_GUEST: return guest_answers(b, sign, by);
  case BEAST_GOWN: return gown_answers(b, sign, by);
  case BEAST_HORSE: return horse_answers(b, sign, by);
  case BEAST_MOTHER: return mother_answers(b, sign, by);
  }
  return -1;
}

int beast_armour(struct Beast* b, int blows, int x, int y, int z){
  switch (b->kind){
  case BEAST_BIGDOG: return bigdog_armour(b, blows, x, y, z);
  case BEAST_SOLDIER: return soldier_armour(b, blows, x, y, z);
  case BEAST_PRECENTOR: return precentor_armour(b, blows, x, y, z);
  case BEAST_BIGFISH: return bigfish_armour(b, blows, x, y, z);
  case BEAST_MOON: return moon_armour(b, blows, x, y, z);
  case BEAST_SUN: return sun_armour(b, blows, x, y, z);
  case BEAST_GUEST: return guest_armour(b, blows, x, y, z);
  case BEAST_HORSE: return horse_armour(b, blows, x, y, z);
  case BEAST_MOTHER: return mother_armour(b, blows, x, y, z);
  }
  return blows;
}

void beast_silenced(struct Beast* b, int sign){
  if (b->kind == BEAST_PRECENTOR) precentor_silenced(b, sign);
  else if (b->kind == BEAST_ANSWERER) answerer_silenced(b, sign);
  else if (b->kind == BEAST_MOTHER) mother_silenced(b, sign);
  else {
    b->stunned = 150;
    beast_mood(b, MOOD_AFTER);
  }
}

void beast_adorn(struct Frame* f, struct Beast* b, int x, int y, int z){
  if (b->kind == BEAST_SOLDIER) soldier_adorn(f, b, x, y, z);
  else if (b->kind == BEAST_BIGDOG) bigdog_adorn(f, b, x, y, z);
  else if (b->kind == BEAST_PRECENTOR) precentor_adorn(f, b, x, y, z);
  else if (b->kind == BEAST_BIGFISH) bigfish_adorn(f, b, x, y, z);
  else if (b->kind == BEAST_MOON) moon_adorn(f, b, x, y, z);
  else if (b->kind == BEAST_SUN) sun_adorn(f, b, x, y, z);
  else if (b->kind == BEAST_MOTHER) mother_adorn(f, b, x, y, z);
}

/* ---- What several do alike ---- */

void mind_dead(struct Beast* b, int anim, int fades){
  if (b->timer == 1) b->anim = -1;
  beast_anim(b, anim, 16);
  beast_stop(b);
  if (fades && b->timer > 1500 && beast_far(b) > M(8)) b->kind = BEAST_NONE;
}

struct Beast* mind_ally(struct Beast* b, int go, int strike, int blows){
  struct Beast* to = NULL;
  int nearest = M(16);
  if (--b->p[7] <= 0){
    b->p[7] = 0;
    beast_kill(b);
    b->burst = 1;
    return NULL;
  }
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* o = &beasts[i];
    if (!o->kind || o->mood >= MOOD_CALM || o == b || o->kind >= BEAST_GOODDOG) continue;
    int far = fx_near_hypot(o->m.x - b->m.x, o->m.y - b->m.y);
    if (far < nearest){
      nearest = far;
      to = o;
    }
  }
  if (!to){
    /* Nobody to fight: with the player. */
    if (beast_far(b) > M(4)){
      beast_go(b, pl.m.x, pl.m.y, pl.m.z, g_beast[b->kind].speed);
      beast_face(b, 1200);
      beast_anim(b, go, 16);
    } else beast_stop(b);
    return NULL;
  }
  int yaw = fx_atan2(to->m.y - b->m.y, to->m.x - b->m.x);
  beast_turn(b, yaw, 1400);
  if (nearest > FROM_UNITS(b->m.radius + to->m.radius) + CM(60)){
    beast_go(b, to->m.x, to->m.y, to->m.z, g_beast[b->kind].speed);
    beast_anim(b, go, 16);
  } else {
    beast_stop(b);
    if (!b->wait){
      b->wait = 60;
      b->anim = -1;
      beast_anim(b, strike, 16);
      beast_hurt(to, blows, b->m.x, b->m.y, b->m.z);
    }
  }
  return to;
}

int mind_home(struct Beast* b, int speed){
  int far = fx_near_hypot(b->home_x - b->m.x, b->home_y - b->m.y);
  if (far < CM(80)) return 1;
  beast_go(b, b->home_x, b->home_y, b->home_z, speed);
  beast_turn(b, fx_atan2(b->m.vy, b->m.vx), 900);
  return 0;
}

int mind_walk(struct Beast* b, int speed){
  /* p[5]: number of the place it goes to, p[4]: ticks it rests there. */
  char name[64];
  int n = 0;
  if (b->thing < 0) return 0;
  struct Thing* t = &g_region.things[b->thing];
  if (t->kind != THING_BEAST || t->p[1] != 2 || t->name < 0) return 0;
  if (b->p[5] == 0) b->p[5] = 1;
  if (b->p[4] > 0){
    b->p[4] -= 1;
    beast_stop(b);
    return 1;
  }
  for (char* s = region_name(t->name); *s && n < 50; ++s) name[n++] = *s;
  name[n++] = '_';
  if (b->p[5] > 9) name[n++] = (char)('0' + b->p[5] / 10);
  name[n++] = (char)('0' + b->p[5] % 10);
  name[n] = 0;
  int to = region_thing(name);
  if (to < 0){
    if (b->p[5] == 1) return 0;
    b->p[5] = 1;
    return 1;
  }
  int x = FROM_UNITS(g_region.things[to].x);
  int y = FROM_UNITS(g_region.things[to].y);
  if (fx_near_hypot(x - b->m.x, y - b->m.y) < CM(60)){
    b->p[5] += 1;
    b->p[4] = 90;
    return 1;
  }
  beast_go(b, x, y, FROM_UNITS(g_region.things[to].z), speed);
  beast_turn(b, fx_atan2(y - b->m.y, x - b->m.x), 700);
  return 1;
}
