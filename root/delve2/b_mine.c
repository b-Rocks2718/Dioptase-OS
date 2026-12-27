/* Creatures of the Workings: dogs, porridge, birds, the big dog, the good one, and the old
 * man with the lamps. */
#include "minds.h"
#include "nightmare.h"
#include "realm.h"

/* ---- Dogs ----
 * They run at whoever they see and leap at them: they want to play. What is thrown they
 * bring back, and whoever throws three times has a friend. */
#define DOG_FETCH 16
#define DOG_BRINGS 17
#define DOG_WAITS 18
#define DOG_TRUST 19                 /* can still be struck, unlike MOOD_CALM */
#define DOG_WIND 42                  /* ticks of crouching before a leap */
#define DOG_LEAPS 4                  /* m */

/* Something that somebody has just thrown and that a dog runs after: its number, or -1. */
static int thrown_near(struct Beast* b, int reach){
  for (int i = 0; i < LOOSE_MAX; ++i){
    struct Loose* l = &loose[i];
    if (!l->kind || l->held || l->life || l->by != BY_PLAYER || !l->thrown || l->kind == LOOSE_CART) continue;
    if (fx_near_hypot(l->vx, l->vy) < 1500 && l->ground) continue;
    if (fx_near_hypot(l->x - b->m.x, l->y - b->m.y) < reach && fx_abs(l->z - b->m.z) < M(4)) return i;
  }
  return -1;
}

/* A stray that follows the player downstairs sits out the larger game. */
void dog_think(struct Beast* b){
  int speed = g_beast[b->kind].speed;
  if (b->mood == MOOD_DEAD){
    mind_dead(b, DOG_DEAD, 1);
    return;
  }
  if (b->mood == MOOD_ALLY){
    mind_ally(b, DOG_RUN, DOG_BITE, 2);
    return;
  }
  if (b->mood == MOOD_CALM && b->thing >= 0 && items[b->thing].state == 2 && b->hp == b->hp_most)
    beast_mood(b, DOG_TRUST);
  if (b->mood == DOG_TRUST){
    /* A greeting ends the chase. A deliberate blow breaks the truce
     * with just this dog, even in the middle of a sit. */
    if (b->hp == b->hp_most){
      beast_stop(b);
      if (beast_far(b) < M(6)) beast_face(b, 300);
      beast_anim(b, b->timer < 240 ? DOG_SIT : b->timer < 270 ? DOG_LIE_DOWN : DOG_LIE, 16);
      return;
    }
    if (b->thing >= 0) thing_state(b->thing, 0);
    beast_mood(b, MOOD_HUNT);
    sound_at(SFX_DOG_BARK, b->m.x, b->m.y, b->m.z, 200);
  }
  if (b->mood == MOOD_CALM){
    beast_stop(b);
    if (beast_far(b) < M(5)) beast_face(b, 300);
    beast_anim(b, b->timer < 30 ? DOG_LIE_DOWN : b->timer < 500 ? DOG_LIE : DOG_ASLEEP, 16);
    return;
  }
  if (st.region == REGION_MINE && b->m.z < M(3) && pl.m.z < M(3) && fx_hypot(pl.m.x, pl.m.y) < M(19)){
    beast_stop(b);
    beast_turn(b, fx_atan2(-b->m.y, -b->m.x), 700);
    beast_anim(b, DOG_SIT, 16);
    return;
  }
  int notices = beast_notices(b);
  if (b->p[4]){
    /* The wounded dog gives a warning instead of sitting down. */
    b->p[4] -= 1;
    beast_stop(b);
    beast_face(b, 700);
    beast_anim(b, DOG_BITE, 8);
    return;
  }
  if (b->mood <= MOOD_HUNT){
    int ball = thrown_near(b, M(14));
    if (ball >= 0){
      b->p[1] = ball;
      beast_mood(b, DOG_FETCH);
      sound_at(SFX_DOG_BARK, b->m.x, b->m.y, b->m.z, 190);
    }
  }
  if (b->mood == MOOD_REST){
    beast_stop(b);
    if (!mind_walk(b, speed / 4)) beast_anim(b, (b->timer / 200 + b->thing) % 3 == 0 ? DOG_SNIFF : DOG_STAND, 12);
    else beast_anim(b, b->p[4] ? DOG_SNIFF : DOG_WALK, 16);
    if (notices){
      beast_mood(b, MOOD_LOOK);
      realm_beast(b, BEAST_NOTICED);
      sound_at(SFX_DOG_BARK, b->m.x, b->m.y, b->m.z, 230);
    }
  } else if (b->mood == MOOD_LOOK){
    beast_stop(b);
    if (b->seen_ago < 600) beast_turn(b, fx_atan2(b->seen_y - b->m.y, b->seen_x - b->m.x), 1300);
    beast_anim(b, DOG_STAND, 26);
    if (b->timer > 26 && (notices || b->seen_ago < 200)) beast_mood(b, MOOD_HUNT);
    else if (b->timer > 260) beast_mood(b, MOOD_REST);
  } else if (b->mood == MOOD_HUNT){
    int far = beast_far(b);
    beast_anim(b, DOG_RUN, 16);
    if (b->seen_ago > 420){
      if (mind_home(b, speed / 2)) beast_mood(b, MOOD_REST);
      beast_anim(b, DOG_WALK, 18);
      return;
    }
    /* Not all at once: whoever has just leapt runs round for a while. */
    if (b->wait > 20 && far < M(5)){
      int round = fx_atan2(b->m.y - pl.m.y, b->m.x - pl.m.x) + (b->thing & 1 ? 9000 : -9000);
      beast_go(b, pl.m.x + fx_cos(round) * 18, pl.m.y + fx_sin(round) * 18, pl.m.z, speed * 3 / 4);
      beast_turn(b, fx_atan2(b->m.vy, b->m.vx), 1500);
    } else {
      beast_go(b, b->seen_x, b->seen_y, b->seen_z, speed);
      if (b->sees) beast_face(b, 1700);
      else beast_turn(b, fx_atan2(b->m.vy, b->m.vx), 1500);
    }
    if (g_ticks % 14 == b->thing % 14 && b->m.ground && fx_near_hypot(b->m.vx, b->m.vy) > 1200)
      sound_at(SFX_DOG_CLAW, b->m.x, b->m.y, b->m.z, 85);
    if (b->sees && !b->wait && far < M(DOG_LEAPS) && fx_abs(beast_angle(b)) < 4000 && b->m.ground && !b->bound){
      beast_mood(b, MOOD_WIND);
      flare(b->m.x, b->m.y, b->m.z + CM(55), M(4), 260, 110, 40, DOG_WIND, b->zone);
      sound_at(SFX_DOG_CROUCH, b->m.x, b->m.y, b->m.z, 230);
    }
  } else if (b->mood == MOOD_WIND){
    beast_stop(b);
    beast_anim(b, DOG_CROUCH, 16);
    if (b->timer < DOG_WIND - 19) beast_face(b, 800);
    if (b->timer >= DOG_WIND){
      beast_mood(b, MOOD_BLOW);
      int c = fx_cos(b->yaw);
      int s = fx_sin(b->yaw);
      b->m.vx = BYDIR(13500, c);
      b->m.vy = BYDIR(13500, s);
      b->m.vz = 4700;
      b->m.ground = 0;
      b->p[2] = 0;
      sound_at(SFX_DOG_BITE, b->m.x, b->m.y, b->m.z, 200);
    }
  } else if (b->mood == MOOD_BLOW){
    beast_anim(b, DOG_LEAP, 16);
    if (!b->p[2] && beast_strikes(b, CM(45), 12000, 3, 5200)) b->p[2] = 1;
    if ((b->m.ground && b->timer > 8) || b->timer > 80){
      beast_mood(b, MOOD_AFTER);
      b->wait = 90;
    }
  } else if (b->mood == MOOD_AFTER){
    beast_stop(b);
    beast_anim(b, DOG_SHAKE, 16);
    if (b->timer > 46) beast_mood(b, MOOD_HUNT);
  } else if (b->mood == DOG_FETCH){
    struct Loose* l = &loose[b->p[1]];
    beast_anim(b, DOG_RUN, 18);
    if (!l->kind || l->held || b->timer > 480){
      beast_mood(b, MOOD_HUNT);
      return;
    }
    beast_go(b, l->x, l->y, l->z, speed * 5 / 4);
    beast_turn(b, fx_atan2(l->y - b->m.y, l->x - b->m.x), 2000);
    if (fx_near_hypot(l->x - b->m.x, l->y - b->m.y) < FROM_UNITS(b->m.radius + g_loose[l->kind].radius) + CM(35) && fx_near_hypot(l->vx, l->vy) < 6000){
      if (g_loose[l->kind].weight < 3) l->held = (short)(beast_number(b) + 1);
      beast_mood(b, DOG_BRINGS);
    }
  } else if (b->mood == DOG_BRINGS){
    struct Loose* l = &loose[b->p[1]];
    int at[3];
    int dir[3];
    beast_anim(b, DOG_BRING, 18);
    beast_go(b, pl.m.x, pl.m.y, pl.m.z, speed * 2 / 3);
    beast_face(b, 1500);
    if (l->held){
      beast_spot(b, DOG_TAG_MOUTH, at, dir);
      l->x = l->px = at[0] + BYDIR(CM(22), fx_cos(b->yaw));
      l->y = l->py = at[1] + BYDIR(CM(22), fx_sin(b->yaw));
      l->z = l->pz = at[2] - CM(25);
      l->zone = b->zone;
    }
    if (beast_far(b) < CM(260) || b->timer > 700){
      l->held = 0;
      l->asleep = 0;
      l->thrown = 0;
      l->vx = 0;
      l->vy = 0;
      l->vz = 0;
      b->p[0] += 1;
      beast_mood(b, DOG_WAITS);
      sound_at(SFX_DOG_WHINE, b->m.x, b->m.y, b->m.z, 200);
      if (b->p[0] >= 3) beast_calm(b);
    }
  } else if (b->mood == DOG_WAITS){
    /* It sits, wags, and waits for you to throw again. */
    int ball = thrown_near(b, M(16));
    beast_stop(b);
    beast_face(b, 900);
    beast_anim(b, DOG_SIT, 26);
    if (ball >= 0){
      b->p[1] = ball;
      beast_mood(b, DOG_FETCH);
    } else if (b->timer > 420) beast_mood(b, MOOD_HUNT);
  }
}

/* A greeting can stop a leap. Only an unhurt dog offers friendship. */
int dog_answers(struct Beast* b, int sign, int by){
  if (sign == SIGN_GOODBYE && b->mood < MOOD_CALM){
    beast_mood(b, MOOD_AFTER);
    b->wait = 175;
    sound_at(SFX_DOG_WHINE, b->m.x, b->m.y, b->m.z, 160);
    return 1;
  }
  if (sign == SIGN_HELLO){
    if (b->mood == DOG_TRUST || (b->mood >= MOOD_CALM && b->mood < MOOD_OWN)) return 0;
    /* The whole pen can hear over its low fence. Across a portal,
     * require an open sightline so the guide cannot greet through rock. */
    int eye[3], at[3] = {b->m.x, b->m.y, b->m.z + CM(60)};
    player_eye(eye);
    if (pl.zone != b->zone && !clip_sees(eye, at)) return 0;
    if (b->hp == b->hp_most){
      if (b->mood == DOG_BRINGS && loose[b->p[1]].held == beast_number(b) + 1)
        loose[b->p[1]].held = 0;
      beast_calm(b);
      beast_mood(b, DOG_TRUST);
      beast_stop(b);
      beast_anim(b, DOG_SIT, 16);
      sound_at(SFX_GOODDOG_HOWL, b->m.x, b->m.y, b->m.z, 175);
      return 1;
    }
    if (b->p[3] > g_ticks) return 0;
    b->p[3] = g_ticks + 600;
    b->p[4] = 48;
    if (b->mood == MOOD_WIND || b->mood == MOOD_BLOW) beast_mood(b, MOOD_HUNT);
    sound_at(SFX_DOG_CROUCH, b->m.x, b->m.y, b->m.z, 215);
    return 0;
  }
  (void)by;
  return -1;
}

/* Find a light left in this room. A rune stays longer than the passing
 * light of an ordinary shot, so prefer it if both are present. */
static int left_light(struct Beast* b, int reach, int* at){
  for (int i = 0; i < RUNES_MAX; ++i){
    struct Rune* r = &runes[i];
    if (r->sign != SIGN_LIGHT || r->zone != b->zone || r->left < 20) continue;
    if (fx_hypot3(r->x - b->m.x, r->y - b->m.y, r->z - b->m.z) > reach) continue;
    at[0] = r->x;
    at[1] = r->y;
    at[2] = r->z;
    return 1;
  }
  for (int i = 0; i < PATCHES_MAX; ++i){
    struct Patch* p = &patches[i];
    if (p->kind != PATCH_LIGHT || p->zone != b->zone || p->left < 20) continue;
    if (fx_hypot3(p->x - b->m.x, p->y - b->m.y, p->z - b->m.z) > reach) continue;
    at[0] = p->x;
    at[1] = p->y;
    at[2] = p->z;
    return 1;
  }
  return 0;
}

/* In the haulage road, a lit lamp is a refuge. */
static int lit(struct Beast* b){
  int at[3];
  if (left_light(b, M(6), at) || (pl.glow && beast_far(b) < M(5))) return 1;
  if (st.region != REGION_MINE) return 0;
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i){
    struct Thing* t = thing_at(i);
    if (t->kind != THING_LAMP || items[i].state != 1) continue;
    if (fx_abs(items[i].z - b->m.z) > M(3)) continue;
    if (fx_near_hypot(items[i].x - b->m.x, items[i].y - b->m.y) < M(5)) return 1;
  }
  return 0;
}

/* ---- Porridge ----
 * Creeps, draws itself up, throws itself. Fire makes it boil over; cold makes it pudding. */
#define PORRIDGE_BOILS 16
#define PORRIDGE_WIND 44
#define PORRIDGE_FLAT 160            /* where in PORRIDGE_SPLASH it is flattest: third pose of five ticks */

/* Only the dark is hospitable. Heat and cold override the lamp. */
void porridge_think(struct Beast* b){
  int speed = g_beast[b->kind].speed;
  if (b->mood == MOOD_DEAD){
    /* It runs out flat and dries to a stain: what still stands up is alive. */
    mind_dead(b, PORRIDGE_SPLASH, 1);
    if (b->anim_at > PORRIDGE_FLAT) b->anim_at = PORRIDGE_FLAT;
    if (b->timer < 150) b->scale = (short)(256 - b->timer / 2);
    return;
  }
  if (b->mood == MOOD_CALM){
    beast_stop(b);
    beast_anim(b, PORRIDGE_CRUST, 16);
    return;
  }
  if (b->mood == MOOD_ALLY){
    mind_ally(b, PORRIDGE_CRAWL, PORRIDGE_THROW, 1);
    return;
  }
  if ((g_ticks + b->thing) % 23 == 0) b->p[0] = lit(b);
  if ((b->p[0] || b->p[1] > g_ticks) && b->mood != PORRIDGE_BOILS){
    if (b->mood != MOOD_REST) beast_mood(b, MOOD_REST);
    beast_stop(b);
    beast_anim(b, PORRIDGE_REST, 8);
    return;
  }
  int notices = beast_notices(b);
  if (g_ticks % 40 == b->thing % 40 && b->mood != MOOD_REST) spark_new(b->m.x, b->m.y, b->m.z + CM(60), 0, 0, 500, 50, 40, 0x222, SPARK_FLOAT);
  if (b->mood == MOOD_REST || b->mood == MOOD_LOOK){
    beast_stop(b);
    beast_anim(b, PORRIDGE_REST, 12);
    if (notices || b->seen_ago < 60) beast_mood(b, MOOD_HUNT);
  } else if (b->mood == MOOD_HUNT){
    beast_anim(b, PORRIDGE_CRAWL, 16);
    beast_go(b, b->seen_x, b->seen_y, b->seen_z, speed);
    beast_turn(b, fx_atan2(b->m.vy, b->m.vx), 600);
    if (g_ticks % 70 == b->thing % 70) sound_at(SFX_PORRIDGE_BLUB, b->m.x, b->m.y, b->m.z, 150);
    if (b->seen_ago > 500) beast_mood(b, MOOD_REST);
    if (b->sees && !b->wait && beast_far(b) < CM(330) && !b->bound){
      beast_mood(b, MOOD_WIND);
      flare(b->m.x, b->m.y, b->m.z + CM(66), M(4), 240, 170, 60, PORRIDGE_WIND, b->zone);
      sound_at(SFX_PORRIDGE_SWELL, b->m.x, b->m.y, b->m.z, 210);
    }
  } else if (b->mood == MOOD_WIND){
    beast_stop(b);
    beast_face(b, 700);
    beast_anim(b, PORRIDGE_DRAW_UP, 16);
    if (b->timer >= PORRIDGE_WIND){
      beast_mood(b, MOOD_BLOW);
      b->m.vx = BYDIR(9000, fx_cos(b->yaw));
      b->m.vy = BYDIR(9000, fx_sin(b->yaw));
      b->m.vz = 5200;
      b->m.ground = 0;
      b->p[2] = 0;
    }
  } else if (b->mood == MOOD_BLOW){
    beast_anim(b, PORRIDGE_THROW, 16);
    if (!b->p[2] && beast_strikes(b, CM(30), 32768, 3, 3000)) b->p[2] = 1;
    if ((b->m.ground && b->timer > 6) || b->timer > 90){
      beast_mood(b, MOOD_AFTER);
      b->wait = 80;
      sound_at(SFX_PORRIDGE_SPLASH, b->m.x, b->m.y, b->m.z, 220);
      dust_burst(b->m.x, b->m.y, b->m.z + 9000, 0x6AC, 14, 3200);
    }
  } else if (b->mood == MOOD_AFTER){
    beast_stop(b);
    beast_anim(b, PORRIDGE_SPLASH, 16);
    if (b->timer > 60) beast_mood(b, MOOD_HUNT);
  } else if (b->mood == PORRIDGE_BOILS){
    beast_stop(b);
    beast_anim(b, PORRIDGE_BOIL, 24);
    b->scale = (short)(256 + b->timer * 2);
    hum_at(HUM_PORRIDGE, b->m.x, b->m.y, b->m.z, 255);
    if (b->timer > 84){
      /* Over it goes: hot, in all directions. */
      sound_at(SFX_PORRIDGE_SPLASH, b->m.x, b->m.y, b->m.z, 255);
      dust_burst(b->m.x, b->m.y, b->m.z + 30000, 0x6AC, 40, 7000);
      flare(b->m.x, b->m.y, b->m.z + 40000, M(5), 300, 190, 90, 24, b->zone);
      if (beast_far(b) < CM(270)) player_hurt(4, b->m.x, b->m.y, 6500);
      for (int i = 0; i < BEASTS_MAX; ++i){
        struct Beast* o = &beasts[i];
        if (o->kind && o != b && o->mood < MOOD_CALM && fx_near_hypot(o->m.x - b->m.x, o->m.y - b->m.y) < CM(300)) beast_hurt(o, 5, b->m.x, b->m.y, b->m.z);
      }
      beast_kill(b);
      b->burst = 1;
    }
  }
}

/* A voice stills it briefly. Cold lets it rest for good. */
int porridge_answers(struct Beast* b, int sign, int by){
  if (b->mood == MOOD_DEAD || b->mood == MOOD_CALM) return b->mood == MOOD_CALM ? 0 : -1;
  if (sign == SIGN_HELLO || sign == SIGN_GOODBYE){
    b->p[1] = g_ticks + (sign == SIGN_HELLO ? 60 : 160);
    sound_at(SFX_PORRIDGE_BLUB, b->m.x, b->m.y, b->m.z, 200);
    return 1;
  }
  if (sign == SIGN_COLD || sign == SIGN_AFTER){
    /* It was always too hot. */
    b->scale = 256;
    if (sign == SIGN_COLD && by == BY_PLAYER) beast_calm(b);
    else beast_kill(b);
    sound_at(SFX_PORRIDGE_CRUST, b->m.x, b->m.y, b->m.z, 220);
    return 1;
  }
  if (sign == SIGN_FIRE){
    if (b->mood != PORRIDGE_BOILS) beast_mood(b, PORRIDGE_BOILS);
    sound_at(SFX_PORRIDGE_SWELL, b->m.x, b->m.y, b->m.z, 230);
    return 1;
  }
  return -1;
}

/* A fold of slate apiece. Five consecutive roosts share a clock,
 * so two dives never start at once. The approaching whistle gives a
 * full second to get clear of the line between bird and lamp. */
#define CIRCUIT 500
#define DIVE_WIND 60
#define ROOST 16

/* Bank into the turn, and level off again on the straight. */
static void fly(struct Beast* b, int x, int y, int z, int speed){
  int a = fx_atan2(y - b->m.y, x - b->m.x);
  b->lean = (short)fx_clamp(fx_turn(b->yaw, a) / 2, -5200, 5200);
  beast_turn(b, a, 1900);
  beast_go(b, x, y, z, speed);
  if ((g_ticks + b->thing * 13) % 64 == 0) sound_at(SFX_BIRD_FLAP, b->m.x, b->m.y, b->m.z, 118);
}

/* Each bird takes a different place at the light. A wall lamp or a
 * cage bar can obstruct one of those places, so settle nearby too. */
static void roost(struct Beast* b, int a){
  int x = b->p[0] + BYDIR(CM(89), fx_cos(a));
  int y = b->p[1] + BYDIR(CM(89), fx_sin(a));
  int z = b->p[2] + CM(12);
  beast_anim(b, BIRD_GLIDE, 15);
  fly(b, x, y, z, 5500);
  if (fx_near_hypot(b->m.x - x, b->m.y - y) < CM(52) || b->timer > 240){
    b->m.vx = b->m.vy = 0;
    b->lean = 0;
    beast_calm(b);
    sound_at(SFX_BIRD_FOLD, b->m.x, b->m.y, b->m.z, 155);
  }
}

/* Seek a light on the ground before pursuing one that moves. */
void bird_think(struct Beast* b){
  if (b->mood == MOOD_DEAD){
    mind_dead(b, BIRD_DEAD, 1);
    return;
  }
  if (b->mood == MOOD_ALLY){
    mind_ally(b, BIRD_FLY, BIRD_DIVE, 1);
    return;
  }
  if (b->mood == MOOD_CALM){
    beast_stop(b);
    b->m.vz = -2300;
    beast_anim(b, BIRD_FOLD, 12);
    return;
  }
  int slot = beast_number(b) % 5;
  int a = slot * 13107;
  if (b->mood != ROOST && (g_ticks + slot) % 9 == 0 && left_light(b, M(21), b->p))
    beast_mood(b, ROOST);
  if (b->mood == ROOST){
    roost(b, a);
    return;
  }
  if (b->mood == MOOD_WIND){
    beast_stop(b);
    beast_face(b, 1100);
    beast_anim(b, BIRD_TURN, 14);
    if (b->timer >= DIVE_WIND){
      int far = fx_max(1, fx_hypot3(b->p[0], b->p[1], b->p[2]));
      b->m.vx = fx_mul(12800, fx_div(b->p[0], far));
      b->m.vy = fx_mul(12800, fx_div(b->p[1], far));
      b->m.vz = fx_mul(12800, fx_div(b->p[2], far));
      b->p[3] = 0;
      beast_mood(b, MOOD_BLOW);
    } else if (b->timer <= 36){
      b->p[0] = pl.m.x - b->m.x;
      b->p[1] = pl.m.y - b->m.y;
      b->p[2] = player_z(FIX_ONE) - b->m.z;
    }
    return;
  }
  if (b->mood == MOOD_BLOW){
    beast_anim(b, BIRD_DIVE, 20);
    if (!b->p[3] && beast_strikes(b, CM(37), 26000, 3, 3400)) b->p[3] = 1;
    if (b->timer > 35 || b->m.ground || b->m.wall){
      b->m.vz = 4200;
      beast_mood(b, MOOD_AFTER);
      sound_at(SFX_BIRD_CLAP, b->m.x, b->m.y, b->m.z, 190);
    }
    return;
  }
  if (b->mood == MOOD_AFTER && b->timer < 20) return;
  if (b->wait || !(pl.glow || pl.zone == b->zone) || !beast_notices(b)){
    if (b->mood != MOOD_REST) beast_mood(b, MOOD_REST);
    beast_anim(b, BIRD_GLIDE, 10);
    fly(b, b->home_x, b->home_y, b->home_z, 3400);
    return;
  }
  if (b->mood != MOOD_HUNT) beast_mood(b, MOOD_HUNT);
  a += g_ticks * 159;
  beast_anim(b, BIRD_FLY, 16);
  fly(b, pl.m.x + fx_cos(a) * 17, pl.m.y + fx_sin(a) * 17,
      pl.m.z + M(4) + fx_sin(a * 2) * 3, 5900);
  if (g_ticks % CIRCUIT == slot * 100 && beast_far(b) < M(6) && !b->bound){
    beast_mood(b, MOOD_WIND);
    sound_at(SFX_BIRD_DIVE, b->m.x, b->m.y, b->m.z, 235);
    flare(b->m.x, b->m.y, b->m.z, M(4), 130, 255, 345, DIVE_WIND, b->zone);
  }
}

/* A call turns their heads. A farewell sends them up to the rafters. */
int bird_answers(struct Beast* b, int sign, int by){
  (void)by;
  if (b->mood == MOOD_CALM) return 0;
  if (sign != SIGN_HELLO && sign != SIGN_GOODBYE) return -1;
  sound_at(SFX_BIRD_CLAP, b->m.x, b->m.y, b->m.z, 160);
  b->wait = sign == SIGN_GOODBYE ? 240 : 0;
  if (sign == SIGN_HELLO) beast_face(b, 32768);
  if (b->mood != ROOST) beast_mood(b, b->wait ? MOOD_REST : MOOD_HUNT);
  return 1;
}

/* The turning hall. The wheel has just one owner at a time. In the
 * mouth the same PUSH that would strike the dog strikes the wheel.
 * p[0] is its body slot plus one, p[1] the unbroken run of returns,
 * p[2] the pace, p[3] a single hit latch, p[4] a throw still to fetch,
 * p[5] the gate signal, p[6] leaps left before the next offer, p[7] steps
 * out of a corner. Keep the fetch moods outside the range in which
 * a loose body can itself injure the creature chasing it. */
#define FIND_WHEEL 16
#define CARRY 17
#define OFFER 18
#define TOSS 19
#define CHASE 20
#define EXPOSED 21
#define LAP 22
#define RETURNS 7
#define CORE_ARC 21845               /* 120 degrees from the nose, either way */

/* A quick leading leap and a deliberate return. On the last laps
 * the dog may hesitate before the first leap. Keep that choice
 * in the hit latch until takeoff so the flare lasts exactly as long. */
static int paw_wind(struct Beast* b){
  if (!g_harder) return 59;
  if (b->p[6] != 2) return 70;
  return b->p[2] == 2 ? b->p[3] : 36;
}

/* A warning call, with light on the floor before the blow. */
static void warning(struct Beast* b, int sound, int ticks){
  sound_at(sound, b->m.x, b->m.y, b->m.z, 245);
  flare(b->m.x, b->m.y, b->m.z + FIX_ONE, M(6), 355, 125, 40, ticks, b->zone);
}

/* The wag moves the load too. Hide the jump from the floor to the mouth. */
static void carry(struct Beast* b, struct Loose* l){
  int at[3];
  int dir[3];
  beast_spot(b, BIGDOG_TAG_MOUTH, at, dir);
  l->held = (short)(beast_number(b) + 1);
  l->zone = b->zone;
  l->x = l->px = at[0] + BYDIR(CM(28), fx_cos(b->yaw));
  l->y = l->py = at[1] + BYDIR(CM(28), fx_sin(b->yaw));
  l->z = l->pz = fx_max(b->m.z, at[2] - CM(63));
  l->yaw = b->yaw + 16384;
  l->roll = 0;
  l->vx = l->vy = l->vz = 0;
  l->ground = l->lifted = l->frozen = l->thrown = 0;
}

/* A wheel this heavy needs a clean bounce off the great dog's nose.
 * The throw travels away from the player even when met in midair. */
static void throw_wheel(struct Beast* b, struct Loose* l, int back){
  int a = fx_atan2(pl.m.y - l->y, pl.m.x - l->x);
  if (back) a += 32768;
  int speed = back ? 17800 : 9300 + b->p[2] * 1450;
  l->held = l->asleep = l->ground = 0;
  l->by = back ? BY_PLAYER : BY_BEAST;
  l->thrown = 90;
  l->vx = BYDIR(speed, fx_cos(a));
  l->vy = BYDIR(speed, fx_sin(a));
  l->vz = back ? 6600 : 1300;
  l->yaw = a & ANGLE_MASK;
  sound_at(SFX_WHEEL_ROLL, l->x, l->y, l->z, 240);
  if (back){
    b->p[4] = 1;
    beast_mood(b, CHASE);
    sound_at(SFX_BIGDOG_BARK, b->m.x, b->m.y, b->m.z, 235);
  } else beast_mood(b, MOOD_HUNT);
}

/* The route across the drum becomes a gallop and finally a victory lap. */
static void pace(struct Beast* b){
  int fast = b->hp <= 30 || b->p[1] >= 5 ? 2 : b->hp <= 60 || b->p[1] >= 3 ? 1 : 0;
  if (fast <= b->p[2]) return;
  b->p[2] = fast;
  audio_layers(fast == 1 ? 3 : 7);
  g_quake = 26;
  sound_at(SFX_BIGDOG_BARK, b->m.x, b->m.y, b->m.z, 255);
}

/* Shoulder-high footfalls send dust up from the rails. */
static void lumber(struct Beast* b, int x, int y, int speed){
  /* A post and the octagonal rim can form a pocket. Step across
   * the line to the player until there is a clear way out of it. */
  if (b->m.wall && !b->p[7] && fx_hypot(b->m.vx,b->m.vy) < speed / 3) b->p[7] = 38;
  if (b->p[7]){
    --b->p[7];
    int a = fx_atan2(-b->m.y, -b->m.x) + 9300;
    x = b->m.x + BYDIR(M(5),fx_cos(a));
    y = b->m.y + BYDIR(M(5),fx_sin(a));
  }
  beast_turn(b, fx_atan2(y - b->m.y, x - b->m.x), 1150);
  beast_go(b, x, y, 0, speed);
  if (b->m.ground && b->timer % (28 - b->p[2] * 4) == 0){
    sound_at(SFX_BIGDOG_STEP, b->m.x, b->m.y, b->m.z, 205);
    dust_burst(b->m.x, b->m.y, b->m.z, 0x678, 7, 2300);
    if (beast_far(b) < M(10)) g_quake = 6;
  }
}

/* At the rim a wheel can go down a side passage or behind a prop.
 * After a fruitless chase call it back onto the rails, in sight. */
static void fetch(struct Beast* b, struct Loose* l, int speed){
  if (b->timer > 330 || fx_hypot(l->x, l->y) > M(18) || l->z < -FIX_ONE){
    /* Recall at the paws. A fixed point across the drum can leave
     * both dog and wheel permanently on opposite sides of a prop. */
    l->x = l->px = b->m.x;
    l->y = l->py = b->m.y;
    l->z = l->pz = M(2);
    l->vx = l->vy = l->vz = l->asleep = l->lifted = l->frozen = 0;
    b->timer = 72;
    sound_at(SFX_WHEEL_ROLL, l->x, l->y, l->z, 230);
  }
  beast_anim(b, BIGDOG_CHASE, 14 + b->p[2] * 3);
  lumber(b, l->x, l->y, speed);
  if (b->mood == CHASE && b->timer < 72) return;
  if (fx_near_hypot(l->x - b->m.x, l->y - b->m.y) > CM(255) || l->z > M(3)) return;
  if (b->mood == CHASE){
    beast_mood(b, EXPOSED);
    sound_at(SFX_BIGDOG_STEP, b->m.x, b->m.y, b->m.z, 245);
    g_quake = 15;
  } else {
    carry(b, l);
    beast_mood(b, CARRY);
  }
}

/* A miss leaves time to get behind the paw. The last part of the
 * crouch fixes the direction so a sidestep always works. */
static void pounce(struct Beast* b){
  if (b->mood == MOOD_WIND){
    int wind = paw_wind(b);
    beast_anim(b, BIGDOG_CROUCH, g_harder && wind < 59 ? 20 : 15);
    beast_stop(b);
    if (b->timer < (g_harder ? 32 : wind - 15)) beast_face(b, g_harder ? 1280 : 820);
    if (b->timer < wind) return;
    beast_mood(b, MOOD_BLOW);
    b->p[3] = 0;
    b->m.ground = 0;
    b->m.vz = b->p[6] ? 4550 : 6200;
    int speed = g_harder ? 20900 : 15400;
    b->m.vx = BYDIR(speed, fx_cos(b->yaw));
    b->m.vy = BYDIR(speed, fx_sin(b->yaw));
  } else if (b->mood == MOOD_BLOW){
    beast_anim(b, BIGDOG_POUNCE, 16);
    if (!b->p[3] && beast_strikes(b, CM(145), 11000, b->p[2] == 2 ? 8 : 7, 3800)) b->p[3] = 1;
    if (b->m.ground || b->timer > 55){
      beast_mood(b, MOOD_AFTER);
      sound_at(SFX_BIGDOG_STEP, b->m.x, b->m.y, b->m.z, 255);
      dust_burst(b->m.x, b->m.y, b->m.z, 0x678, 35, 6900);
      g_quake = 24;
    }
  } else {
    beast_stop(b);
    beast_anim(b, b->timer < 40 ? BIGDOG_LAND : BIGDOG_PANT, 15);
    if (b->timer > (g_harder ? 58 : 72)){
      if (b->p[6]){
        --b->p[6];
        beast_mood(b, CARRY);
      } else beast_mood(b, FIND_WHEEL);
    }
  }
}

/* Wake to the sound of the gate. Wait for feet on the lower floor. */
void bigdog_think(struct Beast* b){
  if (b->mood == MOOD_DEAD){
    mind_dead(b, BIGDOG_FALL, 1);
    return;
  }
  if (b->mood == MOOD_CALM){
    beast_stop(b);
    beast_anim(b, b->timer < 90 ? BIGDOG_LIE_DOWN : BIGDOG_ASLEEP, 13);
    return;
  }
  if (!b->p[5] || b->thing < 0){
    b->asleep = 30000;
    return;
  }
  if (pl.zone != thing_at(b->thing)->zone || pl.m.z > M(4) || pl.m.z < M(-2)){
    beast_stop(b);
    beast_anim(b, BIGDOG_PANT, 10);
    return;
  }
  if (!b->p[0]){
    int t = thing_named("toywheel");
    for (int i = 0; i < LOOSE_MAX; ++i)
      if (loose[i].kind == LOOSE_WHEEL && loose[i].thing == t) b->p[0] = i + 1;
    if (!b->p[0]) return;
    tell_named("crown", 1);
    audio_music(MUSIC_BOSS_DOG);
    audio_layers(1);
    sound_at(SFX_BIGDOG_BARK, b->m.x, b->m.y, b->m.z, 255);
    beast_mood(b, MOOD_LOOK);
  }
  struct Loose* l = &loose[b->p[0] - 1];
  b->sees = 1;
  int speed = 6100 + 1250 * b->p[2];
  if (!l->held && l->thrown && l->by == BY_PLAYER && !b->p[4] &&
      (b->mood == FIND_WHEEL || b->mood == MOOD_HUNT || b->mood == MOOD_WIND))
    throw_wheel(b, l, 1);
  if (b->mood == MOOD_LOOK){
    beast_anim(b, BIGDOG_STAND, 16);
    beast_face(b, 520);
    if (b->timer >= 90) beast_mood(b, FIND_WHEEL);
  } else if (b->mood == FIND_WHEEL || b->mood == CHASE){
    fetch(b, l, speed);
  } else if (b->mood == EXPOSED){
    beast_stop(b);
    beast_turn(b, fx_atan2(b->m.y - pl.m.y, b->m.x - pl.m.x), 980);
    beast_anim(b, b->timer < 40 ? BIGDOG_STUMBLE : BIGDOG_BACK_TURNED, 14);
    if (b->timer >= (g_harder ? 120 : 260)){
      if (b->p[4]) ++b->p[1];
      b->p[4] = 0;
      if (b->p[1] == RETURNS){
        beast_calm(b);
        return;
      }
      pace(b);
      carry(b, l);
      beast_mood(b, LAP);
    }
  } else if (b->mood == LAP){
    /* Shake the stones out, then wheel round the drum. The first
     * circuit is a canter. The last, faster one leads into two leaps. */
    if (b->timer <= 48){
      beast_stop(b);
      beast_anim(b, BIGDOG_SHAKE_OFF, 12);
      carry(b, l);
      if (b->timer == 12) dust_burst(b->m.x, b->m.y, b->m.z + M(3), 0x789, 25, 4100);
      return;
    }
    int side = (b->p[1] + b->p[2]) & 1 ? 1 : -1;
    int a = fx_atan2(b->m.y, b->m.x) + side * 6400;
    beast_anim(b, BIGDOG_RUN, 16 + b->p[2] * 3);
    lumber(b, BYDIR(M(12), fx_cos(a)), BYDIR(M(12), fx_sin(a)), speed);
    carry(b, l);
    /* At point blank the player sees only legs. Pass them before
     * sinking into the crouch so both paws fit in the picture. */
    if (b->timer > (g_harder ? 411 : 430) - 50 * b->p[2] && (beast_far(b) > M(6) || b->timer > 540)){
      /* A second, separately announced leap follows the first landing. */
      b->p[6] = g_harder ? 2 : b->p[2] == 2 ? 2 : 1;
      beast_mood(b, CARRY);
    }
  } else if (b->mood == CARRY){
    beast_anim(b, BIGDOG_BRING, 16);
    lumber(b, pl.m.x, pl.m.y, speed);
    carry(b, l);
    if (beast_far(b) < (g_harder && b->p[6] == 2 ? CM(345) : M(8)) || b->timer > 240){
      if (b->p[6]){
        if (g_harder && b->p[6] == 2 && b->p[2] == 2) b->p[3] = fx_random(&g_seed, 2) ? 43 : 65;
        beast_mood(b, MOOD_WIND);
        warning(b, SFX_BIGDOG_POUNCE, paw_wind(b));
      } else beast_mood(b, OFFER);
    }
  } else if (b->mood == OFFER || b->mood == TOSS){
    beast_stop(b);
    beast_face(b, 830);
    beast_anim(b, b->mood == OFFER ? BIGDOG_DROP_IT : BIGDOG_TOSS, 14);
    carry(b, l);
    if (b->mood == OFFER){
      if (b->timer % 42 == 1){
        g_quake = 7;
        sound_at(SFX_BIGDOG_STEP, b->m.x, b->m.y, b->m.z, 170);
      }
      if (b->timer >= (g_harder ? 55 : 80) - 15 * b->p[2]){
        beast_mood(b, TOSS);
        warning(b, SFX_BIGDOG_BARK, 65);
      }
    } else if (b->timer >= 65) throw_wheel(b, l, 0);
  } else if (b->mood == MOOD_HUNT){
    beast_anim(b, BIGDOG_PAW, 16);
    if (b->timer > (g_harder ? 58 : 72)){
      beast_mood(b, MOOD_WIND);
      warning(b, SFX_BIGDOG_POUNCE, paw_wind(b));
    }
  } else {
    if (b->p[6]) carry(b, l);
    pounce(b);
  }
}

/* HELLO holds the offer a little longer. GOODBYE breaks off a leap. */
int bigdog_answers(struct Beast* b, int sign, int by){
  if (!b->p[0] || b->mood == MOOD_CALM || by != BY_PLAYER) return 0;
  if (sign == SIGN_PUSH && (b->mood == OFFER || b->mood == TOSS)){
    throw_wheel(b, &loose[b->p[0] - 1], 1);
    return 1;
  }
  if (sign == SIGN_HELLO || sign == SIGN_GOODBYE){
    if (sign == SIGN_HELLO && b->mood == OFFER) b->timer = 0;
    if (sign == SIGN_GOODBYE && b->mood == MOOD_WIND) beast_mood(b, MOOD_AFTER);
    sound_at(SFX_BIGDOG_BARK, b->m.x, b->m.y, b->m.z, 180);
    return 1;
  }
  if (sign == SIGN_FIRE || sign == SIGN_COLD) return -1;
  return 0;
}

/* A glancing hit on stone is harmless. A hit between the shoulders
 * starts the count of consecutive friendly throws over. */
int bigdog_armour(struct Beast* b, int blows, int x, int y, int z){
  (void)x; (void)y; (void)z;
  if (b->mood != EXPOSED || fx_abs(beast_angle(b)) < CORE_ARC) return 0;
  if (!b->flash) sound_at(SFX_BIGDOG_HURT, b->m.x, b->m.y, b->m.z, 210);
  b->p[1] = b->p[4] = 0;
  return blows;
}

/* Lead the eye from the load to the seam as the dog turns. */
void bigdog_adorn(struct Frame* f, struct Beast* b, int x, int y, int z){
  if (!b->p[0] || b->mood == MOOD_DEAD || b->mood == MOOD_CALM) return;
  int at[3];
  int dir[3];
  int open = b->mood == EXPOSED;
  beast_spot(b, open ? BIGDOG_TAG_CORE : BIGDOG_TAG_EYES, at, dir);
  if (open && b->zone == pl.zone && fx_abs(beast_angle(b)) >= CORE_ARC){
    /* The wagging limb crosses the crystal. Let the pulse shine
     * through it but never through a wall or pillar. */
    int eye[3];
    player_eye(eye);
    if (clip_sees(eye, at)){
      int radius = 276 + (fx_sin(b->timer * 1750) >> 8);
      glow_add(f, at[0], at[1], at[2], fx_min(radius, beast_far(b) >> 11), 0xFD5, GLOW_ROUND, 1);
    }
  } else glow_add(f, at[0], at[1], at[2], 70, 0x4AF, GLOW_ROUND, 0);
  glim_add(f, x, y, z + M(3), M(8), open ? 45 : 174, open ? 260 : 125, open ? 350 : 65, b->zone);
  if (b->mood == MOOD_WIND){
    for (int i = -1; i <= 1; i += 2){
      int a = b->yaw + i * 5700;
      glow_add(f, x + BYDIR(CM(160),fx_cos(a)), y + BYDIR(CM(160),fx_sin(a)),
               z + CM(48), 42 + b->timer, 0x38F, GLOW_RING, 0);
    }
  }
  if (b->mood == OFFER || b->mood == TOSS){
    struct Loose* l = &loose[b->p[0] - 1];
    glim_add(f, l->x, l->y, l->z + FIX_ONE, M(5), 65, 330, 269, b->zone);
  }
}

/* One friend follows the player from region to region. A short private
 * copy of the next stretch survives subsequent uses of way_find by the
 * trail and by others. p[0] leads, p[1..2] bound the remaining steps,
 * p[3] counts fruitless steps, p[4] points to a find, p[5] times repair. */
#define GUIDE_STEPS 24
static int guide[72];                /* GUIDE_STEPS triples, literal for bcc */

/* Take the way from the dog's feet. At the end, point directly at the
 * goal even when the nearest stand stops short of a switch or wall. */
static void next_leg(struct Beast* b){
  int x;
  int y;
  int z;
  b->p[1] = b->p[2] = 0;
  if (!realm_goal(&x, &y, &z)){
    b->p[0] = 0;
    return;
  }
  int n = way_find(way_node(b->m.x, b->m.y, b->m.z), way_node(x, y, z));
  for (int i = 0; i < n && i < GUIDE_STEPS; ++i){
    int* to = &guide[i * 3];
    if (way_step(i + 1, to, to + 1, to + 2)) ++b->p[2];
  }
  if (b->p[2] < GUIDE_STEPS){
    int* end = &guide[b->p[2] * 3];
    end[0] = x;
    end[1] = y;
    end[2] = z;
    ++b->p[2];
  }
}

/* Only point at a find one could see from here, on this storey. */
static int overlooked(struct Beast* b){
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i){
    struct Thing* t = thing_at(i);
    if (t->zone != b->zone || items[i].state == 1) continue;
    if (t->kind == THING_SIGN){
      if (sign_known(t->p[0])) continue;
    } else if (t->kind != THING_CHEST && t->kind != THING_CRYSTAL) continue;
    int eye[3];
    int at[3];
    eye[0] = b->m.x;
    eye[1] = b->m.y;
    eye[2] = b->m.z + CM(80);
    at[0] = items[i].x;
    at[1] = items[i].y;
    at[2] = items[i].z;
    if (fx_hypot3(at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]) < M(5) && clip_sees(eye, at)) return i + 1;
  }
  return 0;
}

/* A companion caught on the wrong side of a lift, a deep drop or
 * a moving door rejoins at the player's feet after falling out of sight. */
static void rejoin(struct Beast* b){
  b->m.x = b->px = pl.m.x;
  b->m.y = b->py = pl.m.y;
  b->m.z = b->pz = pl.m.z;
  b->m.vx = b->m.vy = b->m.vz = 0;
  b->m.ground = 0;
  b->zone = (short)pl.zone;
  b->p[2] = b->p[3] = b->p[4] = 0;
  b->yaw = pl.yaw;
}

/* Stop short of the player and step aside when approached. */
static void trot(struct Beast* b, int x, int y, int z, int speed){
  beast_go(b, x, y, z, speed);
  beast_turn(b, fx_atan2(b->m.vy, b->m.vx), 1800);
  beast_anim(b, speed > 3800 ? GOODDOG_RUN : GOODDOG_WALK, 18);
  if (b->m.wall) ++b->p[3];
  else b->p[3] = 0;
  if (g_ticks % 19 == 0 && b->m.ground) sound_at(SFX_DOG_CLAW, b->m.x, b->m.y, b->m.z, 58);
}

/* Wait at bends. Refresh the path when the player reaches a goal or
 * when a full stretch has been walked. */
static void lead(struct Beast* b, int far){
  if (far > M(6)){
    beast_stop(b);
    beast_face(b, 1350);
    beast_anim(b, GOODDOG_SIT, 14);
    return;
  }
  if (!b->p[2] || (b->p[1] >= b->p[2] && (b->p[2] == GUIDE_STEPS || g_ticks % 60 == 0))) next_leg(b);
  while (b->p[1] < b->p[2]){
    int* to = &guide[3 * b->p[1]];
    if (fx_near_hypot(to[0] - b->m.x, to[1] - b->m.y) > CM(63)){
      b->sees = 1;
      trot(b, to[0], to[1], to[2], 3560);
      return;
    }
    ++b->p[1];
  }
  beast_stop(b);
  beast_anim(b, GOODDOG_POINT, 17);
}

/* HELLO starts the walk. Otherwise trot along, sit down, point or wag.
 * The broken figure plays backwards before the shake. */
void gooddog_think(struct Beast* b){
  /* The net guarantees clearance for the player's cylinder. The dog
   * must fit through the same gap, even at the very edge of a post. */
  b->m.radius = PLAYER_RADIUS;
  int far = beast_far(b);
  if (b->burst || b->p[5]){
    int age = ++b->p[5];
    beast_stop(b);
    b->burst = (short)fx_max(0, 36 - fx_abs(36 - age));
    if (age > 72) beast_anim(b, GOODDOG_SHAKE, 17);
    if (age > 122) b->p[5] = 0;
    return;
  }
  if (!(st.flags & SAVED_DOG) && st.region == REGION_MINE && b->thing >= 0){
    beast_stop(b);
    beast_anim(b, GOODDOG_LIE, 14);
    if (far < M(13) && b->timer % 232 == 1) sound_at(SFX_DOG_WHINE, b->m.x, b->m.y, b->m.z, 205);
    return;
  }
  if (b->mood == MOOD_REST) beast_mood(b, MOOD_LOOK);
  if (pl.m.ground && (far > M(17) || (b->p[3] > 145 && far > M(3)))){
    rejoin(b);
    far = 0;
  }
  if (b->wait){
    beast_stop(b);
    beast_face(b, 1200);
    beast_anim(b, b->wait > 50 ? GOODDOG_GET_UP : GOODDOG_HOWL, 15);
  } else if (b->p[0] && far < M(10)){
    lead(b, far);
  } else if (far > CM(255)){
    b->sees = 0;
    b->p[4] = 0;
    trot(b, pl.m.x, pl.m.y, pl.m.z, far > M(5) ? 5900 : 3440);
  } else if (far < CM(105)){
    int side = pl.yaw + 16384;
    b->sees = 1;
    trot(b, pl.m.x + fx_cos(side) * 6, pl.m.y + fx_sin(side) * 6, pl.m.z, 2750);
  } else {
    beast_stop(b);
    if (g_ticks % 60 == 0) b->p[4] = overlooked(b);
    if (b->p[4]){
      struct Item* it = &items[b->p[4] - 1];
      beast_turn(b, fx_atan2(it->y - b->m.y, it->x - b->m.x), 1200);
      beast_anim(b, GOODDOG_POINT, 17);
    } else {
      beast_face(b, 750);
      beast_anim(b, b->timer % 310 < 160 ? GOODDOG_WAG : GOODDOG_SIT, 15);
    }
  }
}

/* Answer the call even when the cart has not been moved yet. */
int gooddog_answers(struct Beast* b, int sign, int by){
  (void)by;
  if (sign != SIGN_HELLO && sign != SIGN_GOODBYE) return 0;
  if (st.flags & SAVED_DOG){
    b->p[0] = sign == SIGN_HELLO;
    b->p[2] = b->p[3] = 0;
    b->wait = 45;
  }
  sound_at(sign == SIGN_HELLO ? SFX_GOODDOG_HOWL : SFX_DOG_WHINE, b->m.x, b->m.y, b->m.z, 220);
  return 1;
}

/* Greet a visitor once at the fire. The talk marks time the gestures. */
void lamplighter_think(struct Beast* b){
  if (b->p[1]){
    --b->p[1];
    beast_face(b, 470);
    beast_anim(b, b->p[1] > 37 ? LAMPLIGHTER_RAISE_HAND : LAMPLIGHTER_NOD, 14);
  } else beast_anim(b, beast_far(b) < M(6) ? LAMPLIGHTER_LOOK_UP : LAMPLIGHTER_SIT, 12);
}

/* A second greeting invites a few more words. */
int lamplighter_answers(struct Beast* b, int sign, int by){
  (void)by;
  if (sign != SIGN_HELLO && sign != SIGN_GOODBYE) return 0;
  if (sign == SIGN_HELLO) b->p[0] = 1;
  b->p[1] = 95;
  sound_at(SFX_LAMPLIGHTER_POLE, b->m.x, b->m.y, b->m.z, 140);
  return 1;
}

