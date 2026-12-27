/* Creatures of the House: guests, gowns, the horse, and who walks about upstairs. */
#include "minds.h"

/* ---- Guests ----
 * Tall dolls of white stone, very polite. They do not move while anybody looks at them. When
 * nobody does they are up and nearer, and whoever leaves one behind their back for too long is
 * touched. A cup is heard when one gets up, stone on the floor when one comes. */
#define GUEST_SLOW 20                /* ticks out of sight before one of them stirs */
#define GUEST_TOUCH 54               /* ticks out of sight, within reach, until it touches */
#define GUESTS_UP 3                  /* so many at a time */

static int guest_wait;               /* ticks until the next one gets up */

/* Whether the player has it before their eyes. */
static int looked_at(struct Beast* b){
  int eye[3];
  int dir[3];
  int to[3];
  player_eye(eye);
  player_look(dir);
  int dx = b->m.x - eye[0];
  int dy = b->m.y - eye[1];
  int dz = b->m.z + FROM_UNITS(b->m.height) / 2 - eye[2];
  int far = fx_max(fx_hypot3(dx, dy, dz), 1);
  int along = BYDIR(dx, dir[0]) + BYDIR(dy, dir[1]) + BYDIR(dz, dir[2]);
  if (pl.asleep || along < far / 100 * 66) return 0;
  to[0] = b->m.x;
  to[1] = b->m.y;
  to[2] = b->m.z + FROM_UNITS(b->m.height) - 9000;
  if (clip_sees(eye, to)) return 1;
  to[2] = b->m.z + 60000;
  return clip_sees(eye, to);
}

/* p[0]: ticks nobody has looked, p[1]: ticks it has been within reach unseen, p[2]: 1 it is up,
 * p[3]: ticks it lets one be */
void guest_think(struct Beast* b){
  if (b->mood == MOOD_DEAD){
    if (b->timer == 1){
      sound_at(SFX_GLASS, b->m.x, b->m.y, b->m.z, 255);
      sound_at(SFX_BOWL, b->m.x, b->m.y, b->m.z, 230);
      dust_burst(b->m.x, b->m.y, b->m.z + M(1), 0xDDD, 30, 4200);
      b->burst = 1;
    }
    return;
  }
  if (b->mood == MOOD_CALM){
    /* At table again, with a cup. */
    beast_stop(b);
    if (b->p[2] == 0) beast_anim(b, (b->timer / 420 + b->thing) & 1 ? GUEST_SIT_CUP : GUEST_SIT_UPRIGHT, 0);
    return;
  }
  /* Every guest takes its share of the wait: the more of them there are, the sooner the next one gets up. */
  if (guest_wait) guest_wait -= 1;
  int far = beast_far(b);
  int same = fx_abs(pl.m.z - b->m.z) < M(5) && far < M(28);
  int seen = same && looked_at(b);
  if (b->p[3]) b->p[3] -= 1;
  if (seen || !same || pl.dead){
    b->p[0] = 0;
    b->p[1] = 0;
    b->m.vx = 0;
    b->m.vy = 0;
    return;
  }
  b->p[0] += 1;
  if (!b->p[2]){
    /* Still in its chair; its head has turned. */
    beast_anim(b, far < M(9) ? GUEST_SIT_TURN : GUEST_SIT_UPRIGHT, 0);
    int up = 0;
    for (int i = 0; i < BEASTS_MAX; ++i) up += beasts[i].kind == BEAST_GUEST && beasts[i].mood < MOOD_CALM && beasts[i].p[2];
    if (far < M(16) && b->p[0] > GUEST_SLOW && !guest_wait && up < GUESTS_UP && player_noticed()){
      guest_wait = 300;
      b->p[2] = 1;
      b->p[3] = 90;
      beast_mood(b, MOOD_HUNT);
      beast_anim(b, GUEST_STAND_CHAIR, 0);
      sound_at(SFX_GUEST_SAUCER, b->m.x, b->m.y, b->m.z, 255);
      realm_beast(b, BEAST_NOTICED);
    }
    return;
  }
  if (b->p[0] < GUEST_SLOW || b->p[3] || !player_noticed() || b->bound){
    beast_stop(b);
    return;
  }
  b->sees = 1;
  /* One at a time leans over one's shoulder; the others keep their distance. */
  int least = CM(145);
  for (int i = 0; i < BEASTS_MAX; ++i) if (&beasts[i] != b && beasts[i].kind == BEAST_GUEST && beasts[i].p[2] && beasts[i].mood < MOOD_CALM && beast_far(&beasts[i]) < far && beast_far(&beasts[i]) < CM(260)) least = CM(290);
  if (far > least){
    b->p[1] = 0;
    b->seen_x = pl.m.x;
    b->seen_y = pl.m.y;
    b->seen_z = pl.m.z;
    if (b->p[0] % 8 == 0){
      int eye[3];
      int to[3];
      eye[0] = b->m.x;
      eye[1] = b->m.y;
      eye[2] = b->m.z + M(1);
      to[0] = pl.m.x;
      to[1] = pl.m.y;
      to[2] = pl.m.z + M(1);
      b->p[4] = clip_sees(eye, to);
    }
    b->sees = b->p[4];
    beast_go(b, pl.m.x, pl.m.y, pl.m.z, g_beast[b->kind].speed);
    if (b->sees) beast_face(b, 6000);
    else beast_turn(b, fx_atan2(b->m.vy, b->m.vx), 6000);
    beast_anim(b, far > M(6) ? (b->thing & 1 ? GUEST_BOW : GUEST_STEP_NEAR) : far > M(3) ? GUEST_STEP_NEAR : GUEST_REACH, 0);
    if (b->p[0] % 26 == b->thing % 26) sound_at(SFX_GUEST_SCRAPE, b->m.x, b->m.y, b->m.z, 210);
    return;
  }
  beast_stop(b);
  beast_face(b, 6000);
  beast_anim(b, least > M(2) ? GUEST_STEP_NEAR : GUEST_BENT_NEAR, 0);
  if (least > M(2)) return;
  if (++b->p[1] == 4) sound_at(SFX_GUEST_REACH, b->m.x, b->m.y, b->m.z, 255);
  if (b->p[1] > GUEST_TOUCH){
    b->p[1] = 0;
    b->p[3] = 200;
    player_hurt(3, b->m.x, b->m.y, 2600);
    beast_anim(b, GUEST_BOW, 0);
  }
}

/* Signs on a Guest: HELLO holds it still for 5 s; GOODBYE or BEFORE sends it back to its chair. */
int guest_answers(struct Beast* b, int sign, int by){
  (void)by;
  if (b->mood == MOOD_CALM || b->mood == MOOD_DEAD) return -1;
  if (sign == SIGN_HELLO){
    /* One has manners. */
    b->p[3] = fx_max(b->p[3], 300);
    return 1;
  }
  if (sign == SIGN_GOODBYE || sign == SIGN_BEFORE){
    /* It takes its leave, and sits where it sat. */
    spark_burst(b->m.x, b->m.y, b->m.z + M(1), 0xDDD, 14, 2600, 4);
    b->m.x = b->px = b->home_x;
    b->m.y = b->py = b->home_y;
    b->m.z = b->pz = b->home_z;
    b->m.vx = 0;
    b->m.vy = 0;
    b->yaw = b->thing >= 0 ? g_region.things[b->thing].yaw << 4 : b->yaw;
    b->p[2] = 0;
    b->p[0] = 0;
    guest_wait = 420;
    beast_mood(b, MOOD_REST);
    beast_anim(b, GUEST_SIT_UPRIGHT, 0);
    sound_at(SFX_GUEST_SAUCER, b->m.x, b->m.y, b->m.z, 230);
    return 1;
  }
  return -1;
}
/* Guests take full damage from any direction. */
int guest_armour(struct Beast* b, int blows, int x, int y, int z){ (void)b; (void)x; (void)y; (void)z; return blows; }

/* ---- Gowns ----
 * They only want to hold something. They feel about for it, open their arms, rush, and do not
 * let go. What walks on the floor walks on the floor: they do not turn over. */
#define GOWN_HOLDS 16
#define GOWN_LEAVES 17
#define GOWN_WIND 50
#define GOWN_RUSHES 34

/* It lets go of whoever it holds. */
static void gown_lets_go(struct Beast* b, int wait){
  if (b->mood == GOWN_HOLDS) pl.held = 0;
  beast_mood(b, MOOD_AFTER);
  b->wait = wait;
}

/* Step an empty Gown: hovering over the floor, feeling for movement, rushing to embrace, and holding tight. */
void gown_think(struct Beast* b){
  int speed = g_beast[b->kind].speed;
  if (b->mood == MOOD_DEAD){
    if (b->timer == 1) sound_at(SFX_GOWN_FALL, b->m.x, b->m.y, b->m.z, 230);
    mind_dead(b, GOWN_FALL, 1);
    return;
  }
  /* A hand's breadth over the floor, whatever it flies over. */
  int floor = clip_floor(b->m.x, b->m.y, b->m.z + M(1), 1200);
  int over = (floor == CLIP_NONE ? b->home_z : floor) + CM(9) + (fx_sin(g_ticks * 300 + b->thing * 9000) >> 3);
  b->m.vz = fx_clamp((over - b->m.z) / 10, -2600, 2600);
  if (b->mood == MOOD_CALM){
    b->m.vx = b->m.vx * 15 / 16;
    b->m.vy = b->m.vy * 15 / 16;
    beast_anim(b, GOWN_ROCK, 12);
    if (b->timer % 400 == 60) sound_at(SFX_GOWN_HUM, b->m.x, b->m.y, b->m.z, 200);
    return;
  }
  if (b->mood == MOOD_ALLY){
    mind_ally(b, GOWN_DRIFT, GOWN_EMBRACE, 3);
    return;
  }
  int same = !pl.over && fx_abs(pl.m.z - b->m.z) < M(3);
  int notices = same && beast_notices(b);
  if (!same) b->seen_ago += 1;
  if (same && !notices && b->mood == MOOD_REST && beast_far(b) < M(7) && player_noticed()){
    /* It has no eyes; it feels that somebody is there. */
    b->seen_x = pl.m.x;
    b->seen_y = pl.m.y;
    b->seen_z = pl.m.z;
    b->seen_ago = 0;
    notices = 1;
  }
  if (b->p[4]) b->p[4] -= 1;
  if (b->mood == MOOD_REST){
    beast_stop(b);
    if (!mind_walk(b, speed / 2)) beast_anim(b, GOWN_DRIFT, 12);
    if (notices){
      beast_mood(b, MOOD_LOOK);
      sound_at(SFX_GOWN_CLOTH, b->m.x, b->m.y, b->m.z, 230);
      realm_beast(b, BEAST_NOTICED);
    }
  } else if (b->mood == MOOD_LOOK){
    /* It feels about. Above it somebody walks on the ceiling: it stretches its arms. */
    beast_anim(b, GOWN_SEARCH, 14);
    if (b->seen_ago < 400) beast_turn(b, fx_atan2(b->seen_y - b->m.y, b->seen_x - b->m.x), 700);
    beast_stop(b);
    if (notices && b->timer > 40 && !b->p[4]) beast_mood(b, MOOD_HUNT);
    else if (b->timer > 420) beast_mood(b, GOWN_LEAVES);
  } else if (b->mood == MOOD_HUNT){
    int far = beast_far(b);
    beast_anim(b, b->sees ? GOWN_DRIFT : GOWN_SEARCH, 18);
    if (!same || b->seen_ago > 300 || b->p[4]){
      beast_mood(b, MOOD_LOOK);
      return;
    }
    if (b->wait > 10 && far < M(4)){
      /* It has just been held off; it keeps away a little. */
      int a = fx_atan2(b->m.y - pl.m.y, b->m.x - pl.m.x) + 5000;
      beast_go(b, pl.m.x + fx_cos(a) * 18, pl.m.y + fx_sin(a) * 18, b->m.z, speed);
    } else beast_go(b, b->seen_x, b->seen_y, b->m.z, speed);
    b->m.vz = fx_clamp((over - b->m.z) / 10, -2600, 2600);
    if (b->sees) beast_face(b, 900);
    else beast_turn(b, fx_atan2(b->m.vy, b->m.vx), 900);
    if (g_ticks % 80 == b->thing % 80) sound_at(SFX_GOWN_CLOTH, b->m.x, b->m.y, b->m.z, 150);
    if (b->sees && !b->wait && far < CM(480) && fx_abs(beast_angle(b)) < 3500 && !b->bound && !pl.held){
      beast_mood(b, MOOD_WIND);
      sound_at(SFX_GOWN_OPEN, b->m.x, b->m.y, b->m.z, 255);
    }
  } else if (b->mood == MOOD_WIND){
    beast_stop(b);
    beast_anim(b, GOWN_SEE, 16);
    if (b->timer < GOWN_WIND - 12) beast_face(b, 700);
    if (b->timer >= GOWN_WIND){
      beast_mood(b, MOOD_BLOW);
      b->p[2] = 0;
    }
  } else if (b->mood == MOOD_BLOW){
    beast_anim(b, GOWN_RUSH, 16);
    b->m.vx = BYDIR(11500, fx_cos(b->yaw));
    b->m.vy = BYDIR(11500, fx_sin(b->yaw));
    if (same && fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y) < CM(105) && !pl.held && !pl.safe && !pl.dash && !pl.skip && !pl.dead){
      if (pl.burning) b->burning = 200;
      if (pl.ice){
        player_hurt(1, b->m.x, b->m.y, 0);
        gown_lets_go(b, 120);
        return;
      }
      beast_mood(b, GOWN_HOLDS);
      b->p[3] = 0;
      sound_at(SFX_GOWN_GRAB, b->m.x, b->m.y, b->m.z, 255);
      g_quake = fx_max(g_quake, 6);
    } else if (b->timer > GOWN_RUSHES || b->m.wall){
      beast_mood(b, MOOD_AFTER);
      b->p[3] = 1;
      b->wait = 80;
    }
  } else if (b->mood == GOWN_HOLDS){
    /* Tightly, and it means no harm; one cannot breathe. Any sign that reaches it, or its own
     * tiredness, loosens the arms. */
    beast_anim(b, b->timer < 30 ? GOWN_EMBRACE : GOWN_ROCK, 16);
    pl.held = 3;
    int away = fx_atan2(pl.m.y - b->m.y, pl.m.x - b->m.x);
    b->yaw = away;
    int x = pl.m.x - BYDIR(CM(62), fx_cos(away));
    int y = pl.m.y - BYDIR(CM(62), fx_sin(away));
    b->m.vx = (x - b->m.x) / 4;
    b->m.vy = (y - b->m.y) / 4;
    if (b->timer % 45 == 40 && !pl.dead){
      pl.safe = 0;
      player_hurt(1, b->m.x, b->m.y, 0);
      pl.safe = 0;
    }
    if (b->timer > 190 || pl.dead || !same) gown_lets_go(b, 150);
  } else if (b->mood == MOOD_AFTER){
    beast_stop(b);
    beast_anim(b, b->p[3] ? GOWN_MISS : GOWN_HIT, 16);
    if (b->timer > 60) beast_mood(b, MOOD_HUNT);
  } else if (b->mood == GOWN_LEAVES){
    beast_anim(b, GOWN_DRIFT, 14);
    if (mind_home(b, speed * 2 / 3) || b->timer > 900) beast_mood(b, MOOD_REST);
    b->m.vz = fx_clamp((over - b->m.z) / 10, -2600, 2600);
    if (notices && !b->p[4]) beast_mood(b, MOOD_HUNT);
  }
}

/* Signs on a Gown: CLOSE calms it into rocking; HELLO pauses pursuit; GOODBYE sends it home; others break a hold. */
int gown_answers(struct Beast* b, int sign, int by){
  if (b->mood == MOOD_CALM || b->mood == MOOD_DEAD || b->mood == MOOD_ALLY) return b->mood == MOOD_CALM ? 0 : -1;
  int held = b->mood == GOWN_HOLDS;
  if (sign == SIGN_CLOSE && by == BY_PLAYER){
    /* Its arms close round nothing, and that is enough. */
    if (held) pl.held = 0;
    beast_calm(b);
    /* It draws back a little, with what it has. */
    if (beast_far(b) < M(3)){
      b->m.vx = BYDIR(-9000, fx_cos(b->yaw));
      b->m.vy = BYDIR(-9000, fx_sin(b->yaw));
    }
    b->yaw = (b->yaw + 9000) & ANGLE_MASK;
    sound_at(SFX_GOWN_HUM, b->m.x, b->m.y, b->m.z, 255);
    return 1;
  }
  if (sign == SIGN_HELLO){
    b->p[4] = 240;
    if (!held){
      beast_mood(b, MOOD_LOOK);
      b->seen_x = pl.m.x;
      b->seen_y = pl.m.y;
      b->seen_ago = 0;
    }
    return 1;
  }
  if (sign == SIGN_GOODBYE){
    if (held) pl.held = 0;
    b->p[4] = 900;
    beast_mood(b, GOWN_LEAVES);
    return 1;
  }
  if (held) gown_lets_go(b, 120);
  return -1;
}

/* A sign that somebody says to themselves in the arms of one of them reaches it, too. */
int arms_hear(int sign){
  if (!pl.held) return 0;
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if ((b->kind == BEAST_GOWN && b->mood == GOWN_HOLDS) || (b->kind == BEAST_MOTHER && b->mood == 20)) return beast_sign(b, sign, BY_PLAYER, b->m.x, b->m.y, b->m.z);
  }
  return 0;
}

/* ---- The horse ----
 * It has waited so long to be ridden. It rocks backwards, further and further, and rides
 * straight at one; what is in its way stops it. Whoever gets on its back rides. */
#define HORSE_GALLOPS 16
#define HORSE_STICKS 17
#define HORSE_CARRIES 18
#define HORSE_OFFERS 19
#define HORSE_WIND 66
#define HORSE_SPEED 17000

/* Somebody comes down on its back. */
static int horse_mounted(struct Beast* b){
  int up = pl.m.z - b->m.z;
  if (pl.over || pl.dead || pl.held || b->mood == MOOD_BLOW) return 0;
  return up > CM(85) && up < CM(270) && pl.m.vz <= 600 && !pl.m.ground && fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y) < CM(130);
}

/* Whether its head has come to a wall: that is a good way before its middle, which is all that
 * the world stops. */
static int horse_nose(struct Beast* b){
  int from[3];
  int to[3];
  struct Sweep s;
  from[0] = b->m.x;
  from[1] = b->m.y;
  from[2] = to[2] = b->m.z + CM(130);
  to[0] = from[0] + BYDIR(CM(140), fx_cos(b->yaw));
  to[1] = from[1] + BYDIR(CM(140), fx_sin(b->yaw));
  clip_ray(&s, from, to, CLIP_BODY | CLIP_WORLD);
  return s.hit == HIT_WORLD || s.hit == HIT_PIECE;
}

/* Step the rocking Horse: offering its saddle when greeted, carrying a mounted rider, or winding up a charge. */
void horse_think(struct Beast* b){
  if (b->mood == MOOD_DEAD){
    if (b->timer == 1) sound_at(SFX_HORSE_END, b->m.x, b->m.y, b->m.z, 255);
    mind_dead(b, HORSE_DEAD, 0);
    return;
  }
  if (b->mood == MOOD_CALM){
    beast_stop(b);
    beast_anim(b, HORSE_ASLEEP, 12);
    return;
  }
  if (b->mood == HORSE_CARRIES){
    int at[3];
    int dir[3];
    int speed = b->timer < 60 ? b->timer * 200 : b->timer > 780 ? fx_max(12000 - (b->timer - 780) * 100, 0) : 12000;
    beast_turn(b, pl.yaw, 420);
    b->m.vx = BYDIR(speed, fx_cos(b->yaw));
    b->m.vy = BYDIR(speed, fx_sin(b->yaw));
    beast_anim(b, HORSE_RIDDEN, speed > 6000 ? 18 : 10);
    if (beast_event(b, 0) || b->timer % 24 == 1) sound_at(SFX_HORSE_ROCK, b->m.x, b->m.y, b->m.z, 190);
    beast_spot(b, HORSE_TAG_RIDE, at, dir);
    pl.m.x = b->m.x;
    pl.m.y = b->m.y;
    pl.m.z = at[2] - CM(25);
    pl.m.vz = 0;
    pl.held = 2;
    pl.safe = 3;
    if (b->m.wall && b->timer > 80) b->yaw = (b->yaw + 1500) & ANGLE_MASK;
    if (b->timer == 1) audio_layers(1 | 2);
    if (b->timer > 900){
      /* It has had enough at last. */
      pl.held = 0;
      pl.m.vz = 3600;
      pl.m.vx = BYDIR(3000, -fx_sin(b->yaw));
      pl.m.vy = BYDIR(3000, fx_cos(b->yaw));
      pl.m.ground = 0;
      sound_at(SFX_HORSE_END, b->m.x, b->m.y, b->m.z, 255);
      beast_calm(b);
    }
    return;
  }
  if (horse_mounted(b)){
    sound_at(SFX_HORSE_WINDUP, b->m.x, b->m.y, b->m.z, 200);
    beast_mood(b, HORSE_CARRIES);
    return;
  }
  int notices = beast_notices(b);
  if (b->mood == MOOD_REST || b->mood == MOOD_LOOK){
    beast_stop(b);
    beast_anim(b, HORSE_STAND, b->mood == MOOD_REST ? 10 : 20);
    if (b->mood == MOOD_REST){
      if (notices && beast_far(b) < M(20)){
        beast_mood(b, MOOD_LOOK);
        sound_at(SFX_HORSE_ROCK, b->m.x, b->m.y, b->m.z, 255);
        realm_beast(b, BEAST_NOTICED);
      }
    } else {
      beast_face(b, 420);
      if (b->timer > 70) beast_mood(b, notices ? MOOD_HUNT : MOOD_REST);
    }
  } else if (b->mood == MOOD_HUNT){
    beast_stop(b);
    beast_anim(b, HORSE_STAND, 20);
    if (!b->sees && b->seen_ago > 30){
      /* Out of sight: back to the middle of its riding school. */
      if (mind_home(b, 3600)) beast_mood(b, MOOD_REST);
      return;
    }
    beast_face(b, 700);
    if (b->seen_ago > 300) beast_mood(b, MOOD_REST);
    else if (!b->wait && b->sees && fx_abs(beast_angle(b)) < 3000 && !b->bound){
      beast_mood(b, MOOD_WIND);
      b->anim = -1;
      sound_at(SFX_HORSE_WINDUP, b->m.x, b->m.y, b->m.z, 255);
    }
  } else if (b->mood == MOOD_WIND){
    beast_anim(b, HORSE_WIND_UP, 16);
    /* Backwards, further and further; near the end it no longer turns. */
    b->m.vx = BYDIR(-1100, fx_cos(b->yaw));
    b->m.vy = BYDIR(-1100, fx_sin(b->yaw));
    if (b->timer < HORSE_WIND - 16) beast_face(b, 520);
    if (b->timer >= HORSE_WIND){
      beast_mood(b, HORSE_GALLOPS);
      b->p[2] = 0;
      sound_at(SFX_HORSE_CHARGE, b->m.x, b->m.y, b->m.z, 255);
    }
  } else if (b->mood == HORSE_GALLOPS){
    beast_anim(b, HORSE_CHARGE, 18);
    b->m.vx = BYDIR(HORSE_SPEED, fx_cos(b->yaw));
    b->m.vy = BYDIR(HORSE_SPEED, fx_sin(b->yaw));
    if (b->timer % 4 == 0) dust_burst(b->m.x, b->m.y, b->m.z, 0x579, 2, 1800);
    if (b->timer % 32 == 8) sound_at(SFX_HORSE_CHARGE, b->m.x, b->m.y, b->m.z, 220);
    if (!b->p[2] && beast_strikes(b, CM(45), 16000, 5, 9000)) b->p[2] = 1;
    if (b->timer > 4 && (b->m.wall || horse_nose(b))){
      /* Whoever stood between its head and the wall has been struck all the same. */
      if (!b->p[2]) beast_strikes(b, CM(110), 9000, 5, 9000);
      beast_mood(b, HORSE_STICKS);
      g_quake = fx_max(g_quake, 16);
      sound_at(SFX_FALL_SHOCK, b->m.x, b->m.y, b->m.z, 255);
      sound_at(SFX_HORSE_HURT, b->m.x, b->m.y, b->m.z, 255);
      dust_burst(b->m.x + BYDIR(CM(120), fx_cos(b->yaw)), b->m.y + BYDIR(CM(120), fx_sin(b->yaw)), b->m.z + M(1), 0x9BD, 26, 4200);
      beast_hurt(b, 1, b->m.x, b->m.y, b->m.z);
    } else if (b->timer > 78){
      beast_mood(b, MOOD_AFTER);
      b->wait = 50;
    }
  } else if (b->mood == HORSE_STICKS){
    /* It hangs in what it ran into, and cannot get out for a while. */
    b->m.vx = 0;
    b->m.vy = 0;
    beast_anim(b, HORSE_STUCK, 16);
    if (b->timer % 32 == 10) sound_at(SFX_HORSE_ROCK, b->m.x, b->m.y, b->m.z, 200);
    if (b->timer > 200){
      beast_mood(b, MOOD_AFTER);
      b->m.vx = BYDIR(-7000, fx_cos(b->yaw));
      b->m.vy = BYDIR(-7000, fx_sin(b->yaw));
      b->wait = 40;
    }
  } else if (b->mood == MOOD_AFTER){
    b->m.vx = b->m.vx * 14 / 16;
    b->m.vy = b->m.vy * 14 / 16;
    beast_anim(b, HORSE_SKID, 16);
    if (b->timer > 50) beast_mood(b, MOOD_HUNT);
  } else if (b->mood == HORSE_OFFERS){
    /* Greeted, it stands across one's way and shows its saddle. */
    beast_stop(b);
    beast_anim(b, HORSE_STAND, 14);
    beast_turn(b, fx_atan2(pl.m.y - b->m.y, pl.m.x - b->m.x) + ANGLE_QUARTER, 500);
    if (b->timer > 900) beast_mood(b, MOOD_HUNT);
  }
}

/* Signs on the Horse: HELLO makes it turn sideways and offer its saddle; ignores signs while carrying a rider. */
int horse_answers(struct Beast* b, int sign, int by){
  (void)by;
  if (b->mood == HORSE_CARRIES) return 0;
  if (sign == SIGN_HELLO && b->mood < MOOD_CALM && b->p[3] < g_ticks){
    b->p[3] = g_ticks + 1500;
    beast_mood(b, HORSE_OFFERS);
    sound_at(SFX_HORSE_ROCK, b->m.x, b->m.y, b->m.z, 255);
    return 1;
  }
  return -1;
}

/* Painted wood in front; what is stuck, or struck from behind, feels it. */
int horse_armour(struct Beast* b, int blows, int x, int y, int z){
  (void)z;
  if (b->mood == HORSE_CARRIES) return 0;
  if (b->mood == HORSE_STICKS) return blows * 2;
  int from = fx_abs(fx_turn(b->yaw, fx_atan2(y - b->m.y, x - b->m.x)));
  return from < 11000 ? blows / 2 : blows;
}

/* ---- Mother ----
 * She has no eyes. She hears: signs, and steps on boards; not steps on a carpet, and not
 * whoever stands still. She looks for somebody who is so high, very carefully, and holds
 * what she finds. She means nobody any harm.
 *
 * Three stages, and with each of them it gets quieter: at the end of each she puts out one of
 * the three lamps, as one does in the evening. In the first she reaches and sweeps and says one
 * word at a time. In the second she says two at once, words of the evening game in the wrong
 * order. In the third they come in the right order, one after the other, slowly, and she
 * waits for the answers; after WAKE she does not know how it goes on. SLEEP: then she sits
 * down by the door. Every answer brings the end nearer as well as a wound does. */
#define MOTHER_RISES 16
#define MOTHER_REACHES 17
#define MOTHER_SWEEPS 18
#define MOTHER_CLOSES 19             /* both hands */
#define MOTHER_HAS 20                /* somebody in her arms */
#define MOTHER_BENDS 21              /* over somebody she has not heard */
#define MOTHER_DIMS 22               /* puts out a lamp */
#define MOTHER_WAITS 23              /* for an answer */
#define MOTHER_GOES 24               /* back to her chair, to sleep */
#define MOTHER_OPEN 25               /* answered: she has let her hands sink */

/* Her own numbers. */
#define P_STAGE 0
#define P_WORD 1                     /* how far she has got in the evening */
#define P_TURN 2                     /* counts her blows, so that they change */
#define P_DONE 3                     /* the blow has been struck */
#define P_HEARD 4                    /* ticks since she heard anything */
#define P_REST 5                     /* ticks until she writes again */
#define P_HELD 6                     /* how much holding has hurt */
#define P_FELT 7                     /* parts of blows, 64 to one */

#define LANDING_Z M(15)

/* On the carpet of the landing nobody hears one walk. */
static int on_carpet(int x, int y){ return x > M(17) && x < M(36) && y > M(103) && y < M(115); }

/* Set a named landing lamp style to brightness k (0..16) if present in the region. */
static void lamp_dims(char* name, int k){
  int l = region_light(name);
  if (l >= 0) g_style[g_region.lights[l].style] = (unsigned char)k;
}

/* What reaches her ears in this tick. Returns 1 if she knows now where the player is. */
static int mother_hears(struct Beast* b){
  b->p[P_HEARD] += 1;
  if (pl.dead || pl.skip || fx_abs(pl.m.z - b->m.z) > M(7)) return 0;
  int far = fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y);
  int went = fx_near_hypot(pl.m.x - pl.px, pl.m.y - pl.py);
  int loud = 0;
  if (g_staff.sent == 1 || pl.spark_wait > 8) loud = M(60);
  else if (g_staff.writing && g_staff.count) loud = M(30);
  else if (pl.m.ground && !pl.unseen && went > 1200){
    loud = pl.crouch ? M(3) : on_carpet(pl.m.x, pl.m.y) ? M(10) : M(18);
  }
  else if (pl.dash == 6 || (pl.m.ground && pl.fell)) loud = M(9);
  if (far > loud) return 0;
  b->p[P_HEARD] = 0;
  b->seen_x = pl.m.x;
  b->seen_y = pl.m.y;
  b->seen_z = pl.m.z;
  return 1;
}

/* Whether nothing she could not reach round stands between her breast and the player. */
static int mother_reaches(struct Beast* b){
  int from[3];
  int to[3];
  from[0] = b->m.x + BYDIR(M(1), fx_cos(b->yaw));
  from[1] = b->m.y + BYDIR(M(1), fx_sin(b->yaw));
  from[2] = b->m.z + CM(260);
  to[0] = pl.m.x;
  to[1] = pl.m.y;
  to[2] = player_z(CM(70));
  return clip_sees(from, to);
}

/* The player is within a circle before her. */
static int mother_has_before(struct Beast* b, int ahead, int reach){
  int x = b->m.x + BYDIR(ahead, fx_cos(b->yaw));
  int y = b->m.y + BYDIR(ahead, fx_sin(b->yaw));
  return fx_near_hypot(pl.m.x - x, pl.m.y - y) < reach && fx_abs(pl.m.z - b->m.z) < M(3) && mother_reaches(b);
}

/* A walk with heavy soft steps, never off the landing. */
static void mother_goes(struct Beast* b, int x, int y, int speed){
  x = fx_clamp(x, M(16), M(36));
  y = fx_clamp(y, M(98), M(120));
  int dx = x - b->m.x;
  int dy = y - b->m.y;
  if (fx_near_hypot(dx, dy) < CM(60)){
    beast_stop(b);
    return;
  }
  int yaw = fx_atan2(dy, dx);
  beast_turn(b, yaw, 330);
  /* Round corners of furniture: a little to the side when something is in her way. */
  if (b->m.wall) yaw += b->p[P_TURN] & 1 ? 12000 : -12000;
  b->m.vx += (BYDIR(speed, fx_cos(yaw)) - b->m.vx) / 12;
  b->m.vy += (BYDIR(speed, fx_sin(yaw)) - b->m.vy) / 12;
}

/* Play a heavy footstep and light floor tremor whenever a walk animation step event fires. */
static void mother_steps(struct Beast* b){
  if (beast_event(b, 0) || beast_event(b, 1)){
    sound_at(SFX_MOTHER_STEP, b->m.x, b->m.y, b->m.z, 255);
    g_quake = fx_max(g_quake, 3);
  }
}

/* Match the three landing lamps to the current fight stage and the dimming transition between stages. */
static void mother_lamps(struct Beast* b){
  int stage = b->p[P_STAGE];
  int dims = b->mood == MOTHER_DIMS ? fx_max(16 - b->timer / 6, 0) : 16;
  lamp_dims("LampStairs", stage == 0 ? (b->mood == MOTHER_DIMS ? dims : 16) : 0);
  lamp_dims("LampMiddle", stage == 1 ? (b->mood == MOTHER_DIMS ? dims : 16) : stage < 1 ? 16 : 0);
  lamp_dims("LampChair", stage < 3 ? 16 : 0);
}

/* She begins to write: in the first stage one word, in the second two, in the third the one
 * that is next in the evening. */
static void mother_writes(struct Beast* b){
  static int first[6] = {SIGN_LIGHT, SIGN_OPEN, SIGN_WAKE, SIGN_LIGHT, SIGN_CLOSE, SIGN_WAKE};
  static int other[6] = {SIGN_CLOSE, SIGN_DARK, SIGN_OPEN, SIGN_WAKE, SIGN_LIGHT, SIGN_DARK};
  static int evening[3] = {SIGN_LIGHT, SIGN_OPEN, SIGN_WAKE};
  int stage = b->p[P_STAGE];
  int k = b->p[P_TURN] % 6;
  b->p[P_TURN] += 1;
  if (stage >= 2) beast_write(b, evening[b->p[P_WORD] % 3], 50);
  else beast_write(b, first[k], stage ? 40 : 44);
  if (stage == 1) b->sign2 = (short)other[k];
  sound_at(SFX_MOTHER_HUM, b->m.x, b->m.y, b->m.z + M(3), 200);
  b->p[P_DONE] = 0;
}

/* Light that gathers on the floor where somebody stands, and then burns; and a ring that runs
 * out over the floor from her feet. */
static int glare_x;
static int glare_y;
static int glare;                    /* ticks until it burns, 0 none */
static int glares;                   /* that are still to come after it */
static int ring_x;
static int ring_y;
static int ring;                     /* how far it has got, 16.16 m, 0 none */
#define GLARE_TICKS 46
#define GLARE_REACH CM(240)
#define RING_SPEED 13000
#define RING_MOST M(17)

int mother_glare[4];
static int dark_left;                /* ticks until the dark she said is over */
static int struck = -10000;          /* the tick of the last blow */

/* The darkness of the landing gets deeper with each lamp that is out. */
static void gloom(struct Beast* b, int ticks){
  int stage = b->p[P_STAGE];
  if (stage == 0) realm_light(-1, -1, ticks);
  else realm_light(stage == 1 ? 0x0B0D14 : 0x0C0B0E, stage == 1 ? 34 : 40, ticks);
}

/* Advance active floor glare sequences, darkness recovery, and expanding floor rings, updating mother_glare[]. */
static void words_work(struct Beast* b){
  if (dark_left && --dark_left == 0) gloom(b, 90);
  if (glare){
    if (--glare == 0){
      flare(glare_x, glare_y, LANDING_Z + M(1), M(9), 480, 440, 330, 40, b->zone);
      spark_burst(glare_x, glare_y, LANDING_Z + 20000, 0x8DF, 24, 5200, 5);
      sound_at(SFX_MOON_BEAM, glare_x, glare_y, LANDING_Z, 220);
      if (fx_near_hypot(pl.m.x - glare_x, pl.m.y - glare_y) < GLARE_REACH && fx_abs(pl.m.z - LANDING_Z) < M(3)) player_hurt(4, glare_x, glare_y, 3600);
      if (glares > 0){
        glares -= 1;
        glare = GLARE_TICKS;
        glare_x = pl.m.x;
        glare_y = pl.m.y;
        sound_at(SFX_LIGHT_ON, glare_x, glare_y, LANDING_Z, 200);
      }
    }
  }
  /* For script players, who cannot see them. */
  mother_glare[0] = glare;
  mother_glare[1] = glare_x;
  mother_glare[2] = glare_y;
  mother_glare[3] = ring;
  if (ring){
    int before = ring;
    int far = fx_near_hypot(pl.m.x - ring_x, pl.m.y - ring_y);
    ring += RING_SPEED;
    if (far >= before && far < ring && pl.m.ground && fx_abs(pl.m.z - LANDING_Z) < M(1)) player_hurt(3, ring_x, ring_y, 4600);
    if (ring > RING_MOST) ring = 0;
  }
}

/* Draw the active floor glare circle and the expanding radial ring as world-space strokes and glows. */
static void words_draw(struct Frame* f, struct Beast* b){
  if (glare){
    int k = 16 - glare * 12 / GLARE_TICKS;
    glow_add(f, glare_x, glare_y, LANDING_Z + 3000, 120 + (GLARE_TICKS - glare) * 6, dimmed_colour(0x7CF, k), GLOW_ROUND, 0);
    glow_add(f, glare_x, glare_y, LANDING_Z + 3000, 600, dimmed_colour(0x7CF, k / 2), GLOW_RING, 0);
    glim_add(f, glare_x, glare_y, LANDING_Z + 50000, M(4), 330 * k / 16, 300 * k / 16, 200 * k / 16, b->zone);
    /* Its edge on the floor. */
    for (int i = 0; i < 12 && f->strokes < STROKES_MAX; ++i){
      struct Stroke* w = &f->stroke[f->strokes++];
      w->x0 = glare_x + BYDIR(GLARE_REACH, fx_cos(i * 5461));
      w->y0 = glare_y + BYDIR(GLARE_REACH, fx_sin(i * 5461));
      w->z0 = w->z1 = LANDING_Z + 2600;
      w->x1 = glare_x + BYDIR(GLARE_REACH, fx_cos((i + 1) * 5461));
      w->y1 = glare_y + BYDIR(GLARE_REACH, fx_sin((i + 1) * 5461));
      w->size = 5;
      w->colour = (short)dimmed_colour(0x7CF, k);
      w->over = 0;
    }
  }
  if (ring) for (int i = 0; i < 24 && f->strokes < STROKES_MAX; ++i){
    struct Stroke* w = &f->stroke[f->strokes++];
    w->x0 = ring_x + BYDIR(ring, fx_cos(i * 2731));
    w->y0 = ring_y + BYDIR(ring, fx_sin(i * 2731));
    w->z0 = w->z1 = LANDING_Z + 9000;
    w->x1 = ring_x + BYDIR(ring, fx_cos((i + 1) * 2731));
    w->y1 = ring_y + BYDIR(ring, fx_sin((i + 1) * 2731));
    w->size = 14;
    w->colour = (short)dimmed_colour(g_sign[SIGN_WAKE].colour, 14);
    w->over = 0;
  }
}

/* What one of her words does to whoever has not answered it, where she heard them last. */
static void mother_said(struct Beast* b, int sign){
  int x = b->seen_x;
  int y = b->seen_y;
  int z = b->seen_z;
  int far = fx_near_hypot(pl.m.x - x, pl.m.y - y);
  struct SignKind* s = &g_sign[sign];
  audio_sign(WHO_GREAT, sign);
  if (sign == SIGN_LIGHT){
    glare = GLARE_TICKS;
    glares = b->p[P_STAGE] ? 3 : 2;
    glare_x = b->p[P_HEARD] < 120 ? pl.m.x : x;
    glare_y = b->p[P_HEARD] < 120 ? pl.m.y : y;
    sound_at(SFX_MOON_HUM, glare_x, glare_y, z, 230);
  } else if (sign == SIGN_DARK){
    pl.glow = 0;
    realm_light(0x070608, 260, 40);
    dark_left = 420;
  } else if (sign == SIGN_OPEN){
    /* One of the painted doors stands open; one of the first tries comes out. */
    int gowns = 0;
    for (int i = 0; i < BEASTS_MAX; ++i) gowns += beasts[i].kind == BEAST_GOWN && beasts[i].mood < MOOD_CALM && fx_abs(beasts[i].m.z - LANDING_Z) < M(2);
    if (gowns < 2 && b->p[P_STAGE] < 2){
      int south = pl.m.y > M(109);
      struct Beast* g = beast_new(BEAST_GOWN, south ? CM(3500) : CM(3300), south ? M(97) : M(121), LANDING_Z, south ? ANGLE_QUARTER : ANGLE_QUARTER * 3, -1);
      if (g){
        beast_mood(g, MOOD_LOOK);
        spark_burst(g->m.x, g->m.y, g->m.z + M(1), 0x4CF, 20, 2600, 5);
        sound_at(SFX_DOOR_WOOD_OPEN, g->m.x, g->m.y, g->m.z, 255);
      }
    }
  } else if (sign == SIGN_CLOSE){
    ring_burst(x, y, z + M(1), s->colour, 300);
    if ((far < CM(300) || b->p[P_HEARD] < 60) && !pl.dead && !pl.dash && !pl.skip){
      /* Bound where one stands, and she comes. */
      pl.held = fx_max(pl.held, 90);
      ring_burst(pl.m.x, pl.m.y, pl.m.z + M(1), s->colour, 300);
      sound_at(SFX_CLOSE_BIND, pl.m.x, pl.m.y, pl.m.z, 255);
      b->seen_x = pl.m.x;
      b->seen_y = pl.m.y;
      b->p[P_HEARD] = 0;
      b->p[P_TURN] = 2;
    }
  } else if (sign == SIGN_WAKE){
    /* It rings along the floor; whoever is in the air does not feel it. */
    ring = M(1);
    ring_x = b->m.x;
    ring_y = b->m.y;
    g_quake = fx_max(g_quake, 14);
    sound_at(SFX_WAKE_RING, b->m.x, b->m.y, b->m.z, 255);
  }
}

/* Somebody has answered, or has hurt her enough: the next stage, or the end. */
static void mother_nearer(struct Beast* b){
  int stage = b->p[P_STAGE];
  if ((stage == 0 && b->hp <= 80) || (stage == 1 && b->hp <= 40)){
    if (b->mood == MOTHER_HAS) pl.held = 0;
    b->sign = SIGN_NONE;
    b->sign2 = SIGN_NONE;
    b->opened = 0;
    b->stunned = 0;
    beast_mood(b, MOTHER_DIMS);
  }
}

/* She has somebody in her arms, rocks them, and says CLOSE. */
static void mother_holds(struct Beast* b){
  beast_stop(b);
  beast_anim(b, b->timer < 40 ? MOTHER_HOLDS : MOTHER_ROCKS, 14);
  int x = b->m.x + BYDIR(CM(172), fx_cos(b->yaw));
  int y = b->m.y + BYDIR(CM(172), fx_sin(b->yaw)) + BYDIR(fx_sin(b->timer * 700) >> 1, fx_cos(b->yaw));
  int z = b->m.z + CM(235);
  int k = b->timer < 30 ? 8 : 3;
  pl.held = 3;
  pl.m.x += (x - pl.m.x) / k;
  pl.m.y += (y - pl.m.y) / k;
  pl.m.z += (z - pl.m.z) / k;
  if (b->timer == 50 || b->timer == 74 || b->timer == 98) audio_stroke(WHO_GREAT, g_sign[SIGN_CLOSE].stroke[(b->timer - 50) / 24]);
  if (b->timer == 130) sound_at(SFX_MOTHER_HUM, b->m.x, b->m.y, b->m.z, 230);
  /* For two breaths it is only warm. Then one cannot breathe. */
  if (b->timer >= 150 && b->timer % 50 == 0){
    b->p[P_HELD] += 1;
    pl.safe = 0;
    player_hurt(1, b->m.x, b->m.y, 0);
    pl.safe = 0;
  }
  if (b->p[P_HELD] >= 6 || pl.dead){
    pl.held = 0;
    beast_mood(b, MOTHER_OPEN);
    b->p[P_DONE] = 90;
    beast_anim(b, MOTHER_LETS_GO, 16);
  }
}

/* She sits by the door and sleeps, as she did once. */
static void mother_rests(struct Beast* b){
  static int down;
  int far = fx_near_hypot(b->home_x - b->m.x, b->home_y - b->m.y);
  if (b->timer == 1) down = 0;
  if (far > CM(50) && !down && b->timer < 1500){
    b->m.mind = MOVES_FREE;
    int yaw = fx_atan2(b->home_y - b->m.y, b->home_x - b->m.x);
    beast_turn(b, yaw, 300);
    b->m.vx = BYDIR(1500, fx_cos(yaw));
    b->m.vy = BYDIR(1500, fx_sin(yaw));
    b->m.vz = 0;
    beast_anim(b, MOTHER_WALK, 12);
    mother_steps(b);
    return;
  }
  b->m.vx = 0;
  b->m.vy = 0;
  b->m.vz = 0;
  beast_turn(b, 0, 300);
  if (!down || far > CM(50)){
    b->m.x = b->px = b->home_x;
    b->m.y = b->py = b->home_y;
    down = g_ticks;
  }
  int at = g_ticks - down;
  if (fx_abs(fx_turn(b->yaw, 0)) > 600 && at < 200) beast_anim(b, MOTHER_STAND, 12);
  else if (b->anim != MOTHER_SITS_DOWN && b->anim != MOTHER_ASLEEP) beast_anim(b, MOTHER_SITS_DOWN, 12);
  else if (b->anim == MOTHER_SITS_DOWN && beast_anim_over(b)) beast_anim(b, MOTHER_ASLEEP, 9);
}

/* Step the three-stage upstairs encounter: sound-based tracking, floor sweeps, holds, sign writing, and lamp dimming. */
void mother_think(struct Beast* b){
  int stage = b->p[P_STAGE];
  if (b->mood == MOOD_DEAD){
    /* On her knees. All lamps at once; nothing else. */
    if (b->timer == 1){
      sound_at(SFX_MOTHER_KNEEL, b->m.x, b->m.y, b->m.z, 255);
      audio_music(MUSIC_NONE);
      pl.held = 0;
    }
    lamp_dims("LampStairs", 0);
    lamp_dims("LampMiddle", 0);
    lamp_dims("LampChair", fx_max(16 - b->timer / 4, 0));
    beast_stop(b);
    beast_anim(b, MOTHER_KNEELS, 9);
    return;
  }
  if (b->mood == MOOD_CALM){
    if (b->timer == 2) audio_music(MUSIC_NONE);
    lamp_dims("LampStairs", 0);
    lamp_dims("LampMiddle", 0);
    lamp_dims("LampChair", fx_max(16 - b->timer / 40, 5));
    if (b->timer == 700){
      audio_music(MUSIC_HOUSE);
      audio_layers(4);
    }
    mother_rests(b);
    return;
  }
  int heard = mother_hears(b);
  words_work(b);
  /* What she does not feel does not show. */
  if (b->flash && b->mood != MOTHER_OPEN && b->mood != MOOD_AFTER) b->flash = 0;
  int far = fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y);
  if (b->p[P_REST]) b->p[P_REST] -= 1;
  mother_lamps(b);
  if (b->mood == MOOD_REST){
    /* In her chair, humming. */
    beast_stop(b);
    beast_anim(b, MOTHER_SITS_ASLEEP, 12);
    glare = 0;
    ring = 0;
    struck = g_ticks - 10000;
    if (pl.m.z < M(13) || pl.m.y < M(97) || pl.m.x > M(43)){
      b->p[P_HEARD] = 1000;
      return;
    }
    hum_at(HUM_LULLABY_FAR, b->m.x, b->m.y, b->m.z, 255);
    /* Whoever comes up the stairs sees her sit there first. */
    if ((heard && (pl.m.x < M(35) || g_staff.sent)) || far < M(6) || (b->p[P_HEARD] > 480 && pl.m.x < M(35))){
      beast_mood(b, MOTHER_RISES);
      b->seen_x = pl.m.x;
      b->seen_y = pl.m.y;
      b->seen_z = pl.m.z;
      sound_at(SFX_MOTHER_CLOTH, b->m.x, b->m.y, b->m.z, 255);
      realm_beast(b, BEAST_NOTICED);
    }
  } else if (b->mood == MOTHER_RISES){
    /* The humming has stopped. She lifts her head. She gets up, and up. */
    beast_anim(b, b->timer < 90 ? MOTHER_WAKES : b->timer < 190 ? MOTHER_GETS_UP : MOTHER_STAND, b->timer < 90 ? 9 : 11);
    if (b->timer == 100) sound_at(SFX_MOTHER_CLOTH, b->m.x, b->m.y, b->m.z, 255);
    if (b->timer == 190){
      audio_music(MUSIC_BOSS_MOTHER);
      audio_layers(7);
      sound_at(SFX_MOTHER_STEP, b->m.x, b->m.y, b->m.z, 255);
    }
    if (b->timer > 230) beast_mood(b, MOOD_HUNT);
  } else if (b->mood == MOOD_HUNT){
    int to = fx_near_hypot(b->seen_x - b->m.x, b->seen_y - b->m.y);
    int fresh = b->p[P_HEARD] < 170;
    int angle = fx_abs(fx_turn(b->yaw, fx_atan2(b->seen_y - b->m.y, b->seen_x - b->m.x)));
    if (stage >= 2){
      /* She stands still and begins the evening. */
      beast_stop(b);
      beast_anim(b, MOTHER_HUMS, 14);
      beast_turn(b, fx_atan2(b->seen_y - b->m.y, b->seen_x - b->m.x), 260);
      if (b->timer > 100) mother_writes(b);
      return;
    }
    if (to > CM(330)){
      beast_anim(b, b->p[P_HEARD] > 200 ? MOTHER_FEELS_ABOUT : MOTHER_WALK, stage ? 18 : 16);
      if (b->anim == MOTHER_WALK) mother_steps(b);
      mother_goes(b, b->seen_x, b->seen_y, b->p[P_HEARD] > 200 ? 1500 : pl.held ? 4200 : stage ? 3900 : 2900);
    } else {
      beast_stop(b);
      beast_turn(b, fx_atan2(b->seen_y - b->m.y, b->seen_x - b->m.x), 420);
      beast_anim(b, MOTHER_FEELS_ABOUT, 14);
      if (g_ticks % 100 == 20) sound_at(SFX_MOTHER_CLOTH, b->m.x, b->m.y, b->m.z, 190);
    }
    if (b->wait || b->bound) return;
    if (fresh && to < CM(540) && angle < 6500 && b->timer > 30){
      int k = b->p[P_TURN]++ % 4;
      b->p[P_DONE] = 0;
      if (k == 0){
        beast_mood(b, MOTHER_REACHES);
        sound_at(SFX_MOTHER_CLOTH, b->m.x, b->m.y, b->m.z, 255);
      } else if (k == 2 || k == 3){
        beast_mood(b, MOTHER_CLOSES);
        sound_at(SFX_MOTHER_REACH, b->m.x, b->m.y, b->m.z, 255);
      } else {
        beast_mood(b, MOTHER_SWEEPS);
        sound_at(SFX_MOTHER_CLOTH, b->m.x, b->m.y, b->m.z, 255);
      }
      b->anim = -1;
    } else if (!fresh && far < CM(430) && b->timer > 90 && mother_reaches(b)){
      /* Somebody is there who makes no sound. */
      beast_mood(b, MOTHER_BENDS);
      b->anim = -1;
      sound_at(SFX_MOTHER_CLOTH, b->m.x, b->m.y, b->m.z, 200);
    } else if ((fresh || b->p[P_HEARD] > 240) && to > CM(540) && !b->p[P_REST] && b->timer > 40) mother_writes(b);
    else if (b->p[P_HEARD] > 700 && b->timer > 200){
      /* Nothing. She goes to where she has not felt yet. */
      b->seen_x = M(18) + fx_random(&g_seed, 17) * 65536;
      b->seen_y = M(100) + fx_random(&g_seed, 19) * 65536;
      b->seen_z = LANDING_Z;
      b->p[P_HEARD] = 300;
      b->timer = 0;
    }
  } else if (b->mood == MOTHER_REACHES){
    /* She bends down, one hand low along the floor, as if for a child under a table. */
    beast_stop(b);
    if (b->timer == 1) flare(b->m.x, b->m.y, LANDING_Z + M(1), M(7), 320, 210, 130, 50, b->zone);
    if (b->timer < 34) beast_turn(b, fx_atan2(b->seen_y - b->m.y, b->seen_x - b->m.x), 420);
    if (b->timer < 48){
      /* A long step with it. */
      b->m.vx = BYDIR(2600, fx_cos(b->yaw));
      b->m.vy = BYDIR(2600, fx_sin(b->yaw));
    }
    beast_anim(b, MOTHER_REACH_LOW, b->timer < 46 ? 11 : 20);
    if (b->timer == 50){
      sound_at(SFX_MOTHER_REACH, b->m.x, b->m.y, b->m.z, 200);
      if (mother_has_before(b, CM(260), CM(200))) player_hurt(5, b->m.x, b->m.y, 6500);
      dust_burst(b->m.x + BYDIR(CM(290), fx_cos(b->yaw)), b->m.y + BYDIR(CM(290), fx_sin(b->yaw)), b->m.z + 9000, 0x799, 12, 2200);
    }
    if (b->timer > 96){
      beast_mood(b, MOOD_HUNT);
      b->wait = stage ? 40 : 60;
    }
  } else if (b->mood == MOTHER_SWEEPS){
    /* A wide slow arm, at the height of a grown person's breast. Children it goes over. */
    beast_stop(b);
    if (b->timer == 1) flare(b->m.x, b->m.y, LANDING_Z + M(2), M(7), 320, 210, 130, 46, b->zone);
    beast_anim(b, MOTHER_SWEEP, b->timer < 46 ? 6 : 18);
    if (b->timer < 30) beast_turn(b, fx_atan2(b->seen_y - b->m.y, b->seen_x - b->m.x), 420);
    if (b->timer >= 46 && b->timer < 62 && !b->p[P_DONE]){
      int near = fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y);
      int side = fx_abs(beast_angle(b));
      if (near < CM(470) && side < 15000 && !pl.crouch && fx_abs(pl.m.z - b->m.z) < CM(230) && mother_reaches(b)){
        b->p[P_DONE] = 1;
        player_hurt(5, b->m.x, b->m.y, 8500);
      }
    }
    if (b->timer == 48) sound_at(SFX_GOWN_CLOTH, b->m.x, b->m.y, b->m.z, 255);
    if (b->timer > 104){
      beast_mood(b, MOOD_HUNT);
      b->wait = stage ? 40 : 60;
    }
  } else if (b->mood == MOTHER_CLOSES){
    /* Both arms open wide, and close, slowly. */
    beast_stop(b);
    if (b->timer == 1) flare(b->m.x, b->m.y, LANDING_Z + M(2), M(7), 320, 210, 130, 68, b->zone);
    beast_anim(b, MOTHER_BOTH_HANDS_CLOSE, 15);
    if (b->timer < 48){
      beast_turn(b, fx_atan2(b->seen_y - b->m.y, b->seen_x - b->m.x), 380);
      b->m.vx = BYDIR(2200, fx_cos(b->yaw));
      b->m.vy = BYDIR(2200, fx_sin(b->yaw));
    }
    if (b->timer == 68){
      if (mother_has_before(b, CM(235), CM(240)) && !pl.dash && !pl.skip && !pl.dead && !pl.held){
        beast_mood(b, MOTHER_HAS);
        b->p[P_HELD] = 0;
        pl.over = 0;
        pl.dash = 0;
        sound_at(SFX_GOWN_GRAB, b->m.x, b->m.y, b->m.z, 200);
        return;
      }
      sound_at(SFX_MOTHER_CLOTH, b->m.x, b->m.y, b->m.z, 200);
    }
    if (b->timer > 110){
      beast_mood(b, MOOD_HUNT);
      b->wait = 60;
    }
  } else if (b->mood == MOTHER_HAS) mother_holds(b);
  else if (b->mood == MOTHER_BENDS){
    /* Her face, which is none, comes down to one's own. Whoever moves now is found. */
    beast_stop(b);
    beast_turn(b, fx_atan2(pl.m.y - b->m.y, pl.m.x - b->m.x), 260);
    beast_anim(b, MOTHER_BENDS_LOOKS, 9);
    if (b->timer == 60) sound_at(SFX_MOTHER_HUM, b->m.x, b->m.y, b->m.z, 150);
    if (heard || (b->timer > 40 && fx_near_hypot(pl.m.x - pl.px, pl.m.y - pl.py) > 900)){
      b->seen_x = pl.m.x;
      b->seen_y = pl.m.y;
      b->seen_z = pl.m.z;
      b->p[P_HEARD] = 0;
      b->p[P_DONE] = 0;
      beast_mood(b, stage ? MOTHER_CLOSES : MOTHER_REACHES);
      b->anim = -1;
    } else if (b->timer > 170){
      /* Nobody. She feels about somewhere else. */
      b->seen_x = b->m.x - BYDIR(M(9), fx_cos(b->yaw));
      b->seen_y = b->m.y - BYDIR(M(9), fx_sin(b->yaw));
      b->p[P_HEARD] = 300;
      beast_mood(b, MOOD_HUNT);
      b->wait = 200;
    }
  } else if (b->mood == MOOD_WRITE){
    static int left_hand[4] = {MOTHER_WRITE_LD, MOTHER_WRITE_LL, MOTHER_WRITE_LR, MOTHER_WRITE_LU};
    static int right_hand[4] = {MOTHER_WRITE_RD, MOTHER_WRITE_RL, MOTHER_WRITE_RR, MOTHER_WRITE_RU};
    int k = b->written / fx_max(b->stroke_time, 1);
    beast_stop(b);
    beast_turn(b, fx_atan2(b->seen_y - b->m.y, b->seen_x - b->m.x), 260);
    int right = b->sign2 != SIGN_NONE && b->written % b->stroke_time >= b->stroke_time / 2;
    int sign = right || b->sign == SIGN_NONE ? b->sign2 : b->sign;
    if (sign != SIGN_NONE && k < g_sign[sign].strokes) beast_anim(b, sign == b->sign && !right ? left_hand[(int)g_sign[sign].stroke[k]] : right_hand[(int)g_sign[sign].stroke[k]], right || b->sign2 != SIGN_NONE ? 18 : 10);
    if (beast_writing_over(b)){
      int longer = stage >= 2 ? 145 : 21;
      b->p[P_DONE] += 1;
      if (stage >= 2 && b->p[P_DONE] == 30){
        /* She has said it, and listens. After WAKE her head sinks: how does it go on? */
        beast_anim(b, b->sign == SIGN_WAKE ? MOTHER_HUMS : MOTHER_STAND, 10);
        sound_at(SFX_MOTHER_HUM, b->m.x, b->m.y, b->m.z, 200);
      }
      if (b->p[P_DONE] > longer){
        int a = b->sign;
        int c = b->sign2;
        b->sign = SIGN_NONE;
        b->sign2 = SIGN_NONE;
        b->p[P_DONE] = 0;
        beast_mood(b, MOOD_HUNT);
        /* An unanswered voice tells her where to walk next. */
        b->p[P_REST] = stage ? 210 : 240;
        b->p[P_TURN] = b->p[P_TURN] / 4 * 4 + 2;
        b->wait = 40;
        if (stage >= 2){
          /* Nobody has answered: from the beginning. */
          b->p[P_WORD] = 0;
          if (a != SIGN_NONE) mother_said(b, a);
          if (fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y) < M(5) && mother_reaches(b)){
            beast_mood(b, MOTHER_CLOSES);
            b->anim = -1;
            sound_at(SFX_MOTHER_REACH, b->m.x, b->m.y, b->m.z, 255);
          }
          return;
        }
        if (a != SIGN_NONE) mother_said(b, a);
        if (c != SIGN_NONE) mother_said(b, c);
      }
    }
  } else if (b->mood == MOTHER_OPEN || b->mood == MOOD_AFTER){
    /* Answered. Her hands sink; for a while she only stands there. */
    beast_stop(b);
    if (b->timer > 3 && b->anim != MOTHER_LETS_GO) beast_anim(b, MOTHER_KNEELS, 12);
    if (b->timer > fx_max(b->p[P_DONE], 60)){
      beast_mood(b, MOOD_HUNT);
      b->p[P_DONE] = 0;
      b->p[P_REST] = 90;
    }
  } else if (b->mood == MOTHER_DIMS){
    /* She puts a lamp out, as one does. */
    beast_stop(b);
    beast_anim(b, b->timer < 50 ? MOTHER_HUMS : MOTHER_WRITE_LD, 8);
    if (b->timer == 30) sound_at(SFX_MOTHER_HUM, b->m.x, b->m.y, b->m.z, 255);
    if (b->timer == 90) sound_at(SFX_DARK_OUT, b->m.x, b->m.y, b->m.z, 255);
    if (b->timer > 130){
      b->p[P_STAGE] = stage + 1;
      b->p[P_WORD] = 0;
      b->p[P_REST] = 60;
      audio_layers(stage == 0 ? 3 : 1);
      dark_left = 0;
      gloom(b, 120);
      beast_mood(b, MOOD_HUNT);
      for (int i = 0; i < BEASTS_MAX; ++i) if (stage == 1 && beasts[i].kind == BEAST_GOWN && beasts[i].mood < MOOD_CALM && beasts[i].thing < 0) beast_mood(&beasts[i], MOOD_CALM);
    }
  }
}

/* Put down, softly. */
static void mother_lets_go(struct Beast* b, int open){
  pl.held = 0;
  pl.safe = fx_max(pl.safe, 40);
  pl.m.vx = BYDIR(3600, fx_cos(b->yaw));
  pl.m.vy = BYDIR(3600, fx_sin(b->yaw));
  beast_mood(b, MOTHER_OPEN);
  b->p[P_DONE] = open;
  b->anim = -1;
  beast_anim(b, MOTHER_LETS_GO, 16);
  sound_at(SFX_MOTHER_CLOTH, b->m.x, b->m.y, b->m.z, 230);
}

/* Signs on the upstairs boss: OPEN/GOODBYE break a hold, HELLO briefly pauses pursuit, eye-based signs have no effect. */
int mother_answers(struct Beast* b, int sign, int by){
  if (b->mood == MOOD_CALM || b->mood == MOOD_DEAD) return 0;
  if (by != BY_PLAYER) return 0;
  if (b->mood == MOTHER_HAS){
    if (sign == SIGN_OPEN || sign == SIGN_GOODBYE){
      /* The answer to what she says. */
      mother_lets_go(b, 200);
      b->opened = 200;
      /* Freeing oneself is always possible. It advances the exchange
       * less than interrupting both her hands from a distance. */
      b->hp = fx_max(b->hp - 6, 1);
      audio_moment(MOMENT_BREAK_SIGN, 0);
      mother_nearer(b);
      return 1;
    }
    if (sign == SIGN_PUSH || sign == SIGN_FIRE || sign == SIGN_COLD || sign == SIGN_FALL || sign == SIGN_AFTER){
      mother_lets_go(b, 60);
      return -1;
    }
    return 0;
  }
  if (b->mood == MOTHER_DIMS || b->mood == MOTHER_RISES) return 0;
  if (b->mood == MOOD_REST){
    b->p[P_HEARD] = 0;
    return 1;
  }
  if (sign == SIGN_HELLO){
    /* She tilts her head. Is it? */
    if (b->mood == MOOD_HUNT && !b->p[P_REST]){
      b->p[P_REST] = 300;
      b->wait = fx_max(b->wait, 240);
      sound_at(SFX_MOTHER_HUM, b->m.x, b->m.y, b->m.z, 230);
    }
    return 1;
  }
  if (sign == SIGN_SLEEP){
    /* Too early: she only sways. */
    b->stunned = 40;
    return 1;
  }
  if (sign == SIGN_DARK || sign == SIGN_LIGHT) return 0;                  /* she has no eyes */
  if (sign == SIGN_WAKE || sign == SIGN_CLOSE) return 0;
  return -1;
}

/* Accumulate fractional damage (64ths per blow, boosted when open) and cap each stage at its health floor. */
int mother_armour(struct Beast* b, int blows, int x, int y, int z){
  (void)x;
  (void)y;
  (void)z;
  if (b->mood == MOOD_REST || b->mood == MOTHER_RISES || b->mood == MOTHER_DIMS) return 0;
  /* From where a blow came she knows. */
  b->p[P_HEARD] = fx_min(b->p[P_HEARD], 40);
  struck = g_ticks;
  int stage = b->p[P_STAGE];
  /* No blow carries her over the end of a stage. */
  int floor = stage == 0 ? 80 : stage == 1 ? 40 : 0;
  int open = b->mood == MOTHER_OPEN || b->mood == MOOD_AFTER;
  /* Pale stone, folded thickly: most of it she hardly feels, least of all while she is not open.
   * What is left of a blow is kept for the next one. */
  /* A reply lifts the fold. Sparks alone barely touch the outer stone. */
  b->p[P_FELT] += blows * (open ? 11 : stage == 2 && b->p[P_WORD] ? 13 : 1);
  if (open || (stage == 2 && b->p[P_WORD])) g_hit_felt = 1;
  blows = b->p[P_FELT] / 64;
  b->p[P_FELT] %= 64;
  if (b->hp - blows <= floor && floor){
    /* The stage goes by what is left of her, which beast_hurt takes away only afterwards. */
    blows = b->hp - floor;
    b->hp = floor;
    mother_nearer(b);
    b->hp += blows;
  }
  return blows;
}

/* Respond when the player counters a written sign: open a damage window in stages 0..1 or advance the stage-2 sequence. */
void mother_silenced(struct Beast* b, int sign){
  b->p[P_DONE] = b->p[P_STAGE] ? 150 : 190;
  if (b->p[P_STAGE] >= 2){
    if (sign == SIGN_SLEEP && b->p[P_WORD] >= 2){
      /* That is how it goes on. */
      audio_call(CALL_SLEEP_SAME, 255);
      beast_calm(b);
      return;
    }
    b->p[P_WORD] += 1;
    b->p[P_DONE] = 0;
    beast_mood(b, MOOD_HUNT);
    b->timer = 40;
    beast_anim(b, MOTHER_HUMS, 14);
    return;
  }
  beast_mood(b, MOTHER_OPEN);
  b->anim = -1;
  b->opened = 0;
  /* Said gently, by somebody who has not struck her for a while, it does more. */
  b->hp = fx_max(b->hp - (g_ticks - struck > 600 ? 8 : 5), 1);
  sound_at(SFX_MOTHER_KNEEL, b->m.x, b->m.y, b->m.z, 230);
  mother_nearer(b);
}

/* Draw active floor-glare and ring effects plus the overhead CLOSE sign traced while holding the player. */
void mother_adorn(struct Frame* f, struct Beast* b, int x, int y, int z){
  words_draw(f, b);
  /* What she says while she holds somebody hangs over their heads. */
  if (b->mood != MOTHER_HAS || b->timer < 50) return;
  int at[3];
  int right[3];
  int up[3];
  int yaw = pl.yaw;
  at[0] = x + BYDIR(CM(75), fx_cos(b->yaw));
  at[1] = y + BYDIR(CM(75), fx_sin(b->yaw));
  at[2] = z + CM(505);
  right[0] = fx_sin(yaw);
  right[1] = -fx_cos(yaw);
  right[2] = 0;
  up[0] = 0;
  up[1] = 0;
  up[2] = 16384;
  sign_draw(f, SIGN_CLOSE, at, right, up, CM(48), (b->timer - 50) * 256 / 24, g_sign[SIGN_CLOSE].colour, 0);
  glim_add(f, at[0], at[1], at[2], M(4), 260, 40, 60, b->zone);
}
