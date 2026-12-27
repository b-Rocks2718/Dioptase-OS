/* The Order's signs are a promise. A guard wears the attack it will use.
 * Writers show each stroke before the blow, and leave time for an answer.
 * In the school the first writer keeps practising harmlessly. */
#include "minds.h"
#include "nightmare.h"
#include "realm.h"

#define WIND 48
#define RECOVER 84
#define MUTE 120

/* The mark remains legible when a spell clears the temporary writing fields. */
static int mark(struct Beast* b){
  if (b->thing >= 0 && thing_at(b->thing)->p[2]) return thing_at(b->thing)->p[2] - 1;
  return SIGN_PUSH;
}

/* Apply the particular consequence of a sign only to somebody caught in
 * the blow. Cold leaves a short-lived patch under the victim's feet. */
static void effect(struct Beast* b, int sign){
  int x = pl.m.x;
  int y = pl.m.y;
  int z = pl.m.z;
  if (sign == SIGN_FIRE){
    patch_new(PATCH_FIRE, x, y, z, pl.zone, CM(125), 140, BY_BEAST);
  } else if (sign == SIGN_COLD){
    /* Only a guard carries a patch. Other writers use these words for
     * their own memories, especially when answering FIRE with COLD. */
    if (b->kind == BEAST_SOLDIER){
      b->p[1] = 150;
      b->p[2] = x;
      b->p[3] = y;
    } else pl.held = 75;
    sound_at(SFX_COLD_FREEZE, x, y, z, 190);
  } else if (sign == SIGN_SLEEP) pl.asleep = 75;
  else if (sign == SIGN_WAKE){
    pl.asleep = 0;
    sound_at(SFX_WAKE_RING, x, y, z, 200);
  } else if (sign == SIGN_CLOSE) pl.held = 40;
  else if (sign == SIGN_OPEN) pl.ice = 0;
  else if (sign == SIGN_LIGHT) pl.glow = 300;
  else if (sign == SIGN_DARK) pl.glow = 0;
  else if (sign == SIGN_FALL) pl.heavy = 100;
  else if (sign == SIGN_RISE){
    pl.m.ground = 0;
    pl.m.vz = 6900;
  }
  spark_burst(x, y, z + M(1), g_sign[sign].colour, 16, 2500, 4);
}

/* PUSH and PULL share the line of the incoming blow. */
static int force(int sign){
  return sign == SIGN_PUSH ? 10500 : sign == SIGN_PULL ? -9500 : 2200;
}

/* An active patch is anchored to the place of impact even as the guard
 * moves away. Crossing it holds the feet, but leaves the staff free. */
static void frost(struct Beast* b){
  if (b->p[1] <= 0) return;
  int x = b->p[2];
  int y = b->p[3];
  --b->p[1];
  if (g_ticks % 3 == 0){
    int a = g_ticks * 7919;
    spark_new(x + fx_sin(a)*5, y + fx_cos(a)*5, b->m.z + 4000, 0, 0, 80, 24, 7, 0xFC7, SPARK_FLOAT);
  }
  if (fx_abs(pl.m.z - b->m.z) < M(1) && fx_near_hypot(pl.m.x-x, pl.m.y-y) < M(1) && !pl.burning && !pl.dash)
    pl.held = fx_max(pl.held, 2);
}

/* A march ends in a long, audible wind-up. Commit the direction during
 * its final third so a last-second sidestep always has a chance. */
void soldier_think(struct Beast* b){
  if (b->mood == MOOD_DEAD){
    mind_dead(b, SOLDIER_DEAD, 1);
    if (b->timer == 34 && b->p[5]) b->burst = 1;
    return;
  }
  if (b->mood == MOOD_ALLY){
    mind_ally(b, SOLDIER_MARCH, SOLDIER_STRIKE, 4);
    return;
  }
  if (b->mood == MOOD_CALM){
    beast_stop(b);
    beast_anim(b, b->timer < 100 ? SOLDIER_SALUTE : SOLDIER_OFF, 16);
    return;
  }
  frost(b);
  if (b->anim == SOLDIER_OFF){
    beast_anim(b, SOLDIER_STAND_UP, 16);
    beast_mood(b, MOOD_LOOK);
  }
  if (b->anim == SOLDIER_STAND_UP && b->timer < 32) return;
  int seen = beast_notices(b);
  int far = beast_far(b);
  int sign = mark(b);
  if (b->mood == MOOD_WIND){
    beast_stop(b);
    beast_anim(b, SOLDIER_RAISE, 16);
    if (b->timer < 32) beast_face(b, 620);
    if (b->timer >= WIND){
      beast_mood(b, MOOD_BLOW);
      beast_anim(b, b->p[0] ? SOLDIER_THRUST : SOLDIER_STRIKE, 18);
      sound_at(SFX_SOLDIER_STRIKE, b->m.x, b->m.y, b->m.z, 220);
    }
    return;
  }
  if (b->mood == MOOD_BLOW){
    if (b->timer == 6 && seen && !b->bound && beast_strikes(b, b->p[0] ? CM(275) : CM(215),
        b->p[0] ? 5400 : 10400, 4, force(sign))) effect(b, sign);
    if (b->timer >= 24) beast_mood(b, MOOD_AFTER);
    return;
  }
  if (b->mood == MOOD_AFTER && b->timer < RECOVER){
    beast_stop(b);
    beast_anim(b, SOLDIER_SHIELD_AWAY, 14);
    return;
  }
  if (b->wait || b->bound){
    beast_stop(b);
    beast_anim(b, b->wait ? SOLDIER_SALUTE : SOLDIER_SHIELD_UP, 14);
    return;
  }
  if (!seen && b->seen_ago > 180){
    if (mind_home(b, 1600)){
      if (b->mood != MOOD_REST) beast_mood(b, MOOD_REST);
      beast_anim(b, SOLDIER_STAND, 12);
    } else beast_anim(b, SOLDIER_MARCH, 12);
    return;
  }
  if (b->mood != MOOD_HUNT) beast_mood(b, MOOD_HUNT);
  beast_turn(b, fx_atan2(b->seen_y-b->m.y, b->seen_x-b->m.x), 600);
  if (seen && fx_abs(beast_angle(b)) > 5200){
    beast_stop(b);
    beast_anim(b, SOLDIER_TURN, 16);
  } else if (seen && far < CM(285)){
    beast_stop(b);
    b->p[0] = far > CM(215);
    beast_mood(b, MOOD_WIND);
    beast_anim(b, SOLDIER_RAISE, 16);
    sound_at(SFX_SOLDIER_RAISE, b->m.x, b->m.y, b->m.z, 210);
    flare(b->m.x, b->m.y, b->m.z + M(2), M(5), 280, 115, 56, WIND, b->zone);
  } else {
    beast_go(b, b->seen_x, b->seen_y, b->seen_z, g_beast[b->kind].speed);
    beast_anim(b, SOLDIER_MARCH, 16);
    if (b->timer % 28 == 1) sound_at(SFX_SOLDIER_MARCH, b->m.x, b->m.y, b->m.z, 145);
  }
}

/* Relieving a sentry is distinct from silencing the sign carved on it. */
int soldier_answers(struct Beast* b, int sign, int by){
  if (by != BY_PLAYER || b->mood == MOOD_CALM || b->mood == MOOD_ALLY) return 0;
  if (sign == SIGN_GOODBYE){
    beast_calm(b);
    beast_anim(b, SOLDIER_SALUTE, 16);
    sound_at(SFX_SOLDIER_SALUTE, b->m.x, b->m.y, b->m.z, 220);
  } else if (sign == (mark(b) ^ 1)){
    b->p[5] = 1;
    b->asleep = 0;
    beast_kill(b);
    sound_at(SFX_SOLDIER_HURT, b->m.x, b->m.y, b->m.z, 220);
    ring_burst(b->m.x, b->m.y, b->m.z + M(1), g_sign[sign].colour, 340);
  } else if (sign == SIGN_HELLO){
    b->asleep = 0;
    b->wait = 60;
  } else if (sign == SIGN_SLEEP){
    beast_mood(b, MOOD_REST);
    beast_anim(b, SOLDIER_OFF, 16);
    b->asleep = 600;
    sound_at(SFX_SLEEP_HUSH, b->m.x, b->m.y, b->m.z, 175);
  } else if (sign == SIGN_WAKE){
    b->asleep = 0;
    b->stunned = 0;
    beast_mood(b, MOOD_LOOK);
    beast_anim(b, SOLDIER_STAND_UP, 16);
  } else return -1;
  return 1;
}

/* A shield covers the forward half until the swing or an OPEN. */
int soldier_armour(struct Beast* b, int blows, int x, int y, int z){
  (void)z;
  if (b->opened || b->mood == MOOD_AFTER || b->mood == MOOD_BLOW) return blows;
  int front = BYDIR(x-b->m.x, fx_cos(b->yaw)) + BYDIR(y-b->m.y, fx_sin(b->yaw));
  return front > 0 ? 0 : blows;
}

/* Draw on the tag so that the inscription follows the breast as it tilts. */
void soldier_adorn(struct Frame* f, struct Beast* b, int x, int y, int z){
  if (b->mood >= MOOD_CALM || beast_far(b) > M(26)) return;
  int at[3];
  int dir[3];
  int up[3];
  int right[3];
  int sign = mark(b);
  beast_spot(b, SOLDIER_TAG_SIGN, at, dir);
  up[0] = up[1] = right[2] = 0;
  up[2] = DIR_ONE;
  right[0] = -fx_sin(b->yaw);
  right[1] = fx_cos(b->yaw);
  at[0] += x-b->m.x + BYDIR(CM(9), right[1]);
  at[1] += y-b->m.y - BYDIR(CM(9), right[0]);
  at[2] += z-b->m.z;
  int raising = b->mood == MOOD_WIND;
  sign_draw(f, sign, at, right, up, raising ? CM(42) : CM(29), 1024, g_sign[sign].colour, 0);
  if (raising) glow_add(f, at[0], at[1], at[2], 85+b->timer, g_sign[sign].colour, GLOW_RING, 0);
}

/* The figure files order their poses U D L R, unlike the audio alphabet. */
static int hand(struct Beast* b, int sign){
  int k = fx_min(b->written / b->stroke_time, g_sign[sign].strokes-1);
  int d = g_sign[sign].stroke[k];
  return d == STROKE_U ? 0 : d+1;
}

/* A finished word strikes only along an unobstructed sightline. Distance,
 * cover, a dash, darkness and a timely reply are all ways to avoid it. */
static void cast(struct Beast* b, int sign, int damage){
  if (sign < 0) return;
  audio_sign(g_beast[b->kind].great ? WHO_GREAT : WHO_ORDER, sign);
  if (!beast_notices(b) || beast_far(b) > M(21)) return;
  int at[3];
  int eye[3];
  at[0] = b->m.x;
  at[1] = b->m.y;
  at[2] = b->m.z + FROM_UNITS(b->m.height) * 2 / 3;
  player_eye(eye);
  if (!clip_sees(at, eye)) return;
  ring_burst(at[0], at[1], at[2], g_sign[sign].colour, 400);
  if (damage && player_hurt(damage, at[0], at[1], force(sign))) effect(b, sign);
}

/* Schoolroom writers cannot be removed for good by hitting them. A fresh
 * slate appears at the same desk until the player learns the response. */
static int pupil(struct Beast* b){
  return st.region == REGION_HALLS && b->thing >= 0 && thing_at(b->thing)->p[5];
}

/* A scribe at a desk waits for its pupil. The others retreat if crowded,
 * then write deliberately, pointing each stroke to its own animation. */
void answerer_think(struct Beast* b){
  int desk = pupil(b);
  if (b->mood == MOOD_DEAD){
    mind_dead(b, ANSWERER_FALL, !desk);
    if (desk && b->timer >= 155){
      b->hp = b->hp_most;
      b->m.x = b->home_x;
      b->m.y = b->home_y;
      b->m.z = b->home_z;
      b->burning = 0;
      beast_mood(b, MOOD_REST);
      ring_burst(b->m.x, b->m.y, b->m.z+M(1), 0xFA7, 330);
    }
    return;
  }
  if (b->mood == MOOD_ALLY){
    mind_ally(b, ANSWERER_DRIFT, ANSWERER_CAST, 2);
    if (desk) b->burst = 0; /* A raised teacher must still return to the desk. */
    return;
  }
  if (b->mood == MOOD_CALM){
    beast_stop(b);
    beast_anim(b, b->timer <= MUTE ? ANSWERER_MUTE : ANSWERER_PRAY, 16);
    return;
  }
  int first = desk && named(thing_at(b->thing)->name, "Writer1");
  int seen = beast_notices(b);
  int far = beast_far(b);
  beast_stop(b);
  if (b->mood == MOOD_WRITE){
    beast_face(b, 660);
    beast_anim(b, ANSWERER_WRITE_U + hand(b, b->sign), 15);
    if (beast_writing_over(b)){
      cast(b, b->sign, first ? 0 : 3);
      b->sign = SIGN_NONE;
      beast_mood(b, MOOD_AFTER);
      beast_anim(b, ANSWERER_CAST, 16);
      b->wait = 115;
    }
    return;
  }
  if (b->wait || b->bound){
    if (b->timer > 28) beast_anim(b, ANSWERER_STAND, 12);
    return;
  }
  if (!seen || far > (desk ? M(11) : M(15))){
    if (b->mood != MOOD_REST) beast_mood(b, MOOD_REST);
    beast_anim(b, ANSWERER_STAND, 13);
    return;
  }
  if (b->mood != MOOD_LOOK) beast_mood(b, MOOD_LOOK);
  beast_face(b, 800);
  if (!desk && far < M(5)){
    beast_go(b, b->m.x - fx_cos(b->yaw)*8, b->m.y - fx_sin(b->yaw)*8, b->m.z, 2100);
    beast_anim(b, ANSWERER_DRIFT, 15);
  }
  if (b->timer >= 40){
    beast_write(b, mark(b), first ? 55 : desk ? 32 : 23);
    sound_at(SFX_ORDER_DRIFT, b->m.x, b->m.y, b->m.z, 180);
  }
}

/* A greeting asks for a demonstration. A farewell lets a wandering
 * writer rest, but the lesson at a desk still calls for the right shape. */
int answerer_answers(struct Beast* b, int sign, int by){
  if (by != BY_PLAYER || b->mood == MOOD_CALM) return 0;
  if (sign == SIGN_HELLO){
    b->wait = 0;
    if (b->mood != MOOD_WRITE) beast_mood(b, MOOD_LOOK);
    beast_face(b, ANGLE_HALF);
    return 1;
  }
  if (sign == SIGN_GOODBYE){
    if (!pupil(b)) beast_calm(b);
    else b->wait = 70;
    return 1;
  }
  return -1;
}

/* Two seconds of silence. Desk writers retire after their answered word. */
void answerer_silenced(struct Beast* b, int sign){
  (void)sign;
  beast_mood(b, MOOD_AFTER);
  beast_anim(b, ANSWERER_MUTE, 16);
  sound_at(SFX_ORDER_MUTE, b->m.x, b->m.y, b->m.z, 180);
  if (pupil(b)) beast_calm(b);
  else b->stunned = MUTE;
}

/* The verger always answers with the reverse path, never with its effect. */
void verger_think(struct Beast* b){
  beast_stop(b);
  if (b->mood == MOOD_WRITE){
    beast_face(b, 750);
    beast_anim(b, VERGER_WRITE_U + hand(b, b->sign), 16);
    if (beast_writing_over(b)){
      audio_sign(WHO_ORDER, b->sign);
      b->sign = SIGN_NONE;
      beast_mood(b, MOOD_AFTER);
    }
  } else if (b->mood == MOOD_AFTER && b->timer < 65) beast_anim(b, VERGER_NOD, 16);
  else if (beast_far(b) < M(5)){
    beast_face(b, 600);
    beast_anim(b, VERGER_LISTEN, 14);
  } else beast_anim(b, VERGER_SWEEP, 14);
}

/* A sign can interrupt sweeping or the nod at any time. */
int verger_answers(struct Beast* b, int sign, int by){
  if (by != BY_PLAYER) return 0;
  beast_write(b, sign ^ 1, 29);
  beast_anim(b, VERGER_LISTEN, 16);
  return 1;
}

/* The cantor keeps his place at the head of the circle. The first three
 * words form the lesson. Next a pair must be answered in either order.
 * Finally the last answer itself determines the next call. */
#define STAGE 0
#define BROKEN 1
#define REPLY 2
#define FIRST 3
#define SECOND 4
#define ECHO 5
#define RETRY 6                      /* 0 fresh call, -1 both hands, else remaining sign + 1 */
#define BARE MOOD_HURT
#define KNEEL MOOD_WIND
#define REPEAT 156
#define EXPOSED 690
#define CALL_INTERVAL (g_harder ? 308 : 315)            /* wait for the echo and let breath recover */

/* Limit each opening to one third of the fight. Leave room to lower
 * the staff after the last crack, even under continuous fire. */
static int limit(struct Beast* b){
  return b->p[STAGE] == 0 ? 60 : b->p[STAGE] == 1 ? 30 : 6;
}

/* A new voice joins at each change of tempo. */
static void conduct(struct Beast* b){
  beast_mood(b, MOOD_LOOK);
  beast_anim(b, b->p[STAGE] ? PRECENTOR_ARMS_OPEN : PRECENTOR_CONDUCT, 16);
  audio_music(MUSIC_BOSS_PRECENTOR);
  audio_layers((2 << b->p[STAGE]) - 1);
  sound_at(SFX_ORDER_DRIFT, b->m.x, b->m.y, b->m.z, 220);
}

/* Preserve both calls for the echo, even when the player cuts one short.
 * The two hands never ask for the same answer. */
static void calls_out(struct Beast* b){
  int n = b->p[BROKEN];
  int stage = b->p[STAGE];
  int a = n == 0 ? SIGN_LIGHT : n == 1 ? SIGN_OPEN : SIGN_FIRE;
  int c = SIGN_NONE;
  int speed = 47;
  if (stage == 1){
    c = n == 0 ? SIGN_PUSH : n == 1 ? SIGN_SLEEP : SIGN_OPEN;
    /* Allow time to see the turn of both short shapes, then send two
     * replies across the circle before the second hand comes down. */
    speed = n == 0 ? 83 : 65;
  } else if (stage == 2){
    a = b->p[REPLY] - 1;
    if (a < 0) a = SIGN_FIRE;
    c = a == SIGN_FIRE ? SIGN_OPEN : a == SIGN_OPEN ? SIGN_SLEEP : SIGN_FIRE;
    speed = 51;
  }
  /* Both hands join from the first call. The second movement
   * compresses three pairs into a quick run. It ends with a choice
   * of two cadences, so listen for the last reply in the finale. */
  if (g_harder){
    if (c < 0) c = n == 0 ? SIGN_PUSH : n == 1 ? SIGN_SLEEP : SIGN_OPEN;
    if (n == 3){
      a = SIGN_LIGHT;
      c = stage && !b->p[RETRY] && fx_random(&g_seed, 3) ? SIGN_OPEN : SIGN_PUSH;
    }
    if (n == 2 && stage < 2){ a = SIGN_OPEN; c = SIGN_FIRE; }
    speed = n == 0 || n == 2 || (n == 1 && stage == 1) ? 25 + n : 84;
    /* Give a missed call a full echo. An answered hand stays silent. */
    if (b->p[RETRY] > 0){
      a = b->p[RETRY] - 1;
      c = SIGN_NONE;
    }
    if (b->p[RETRY] < 0){
      a = b->p[FIRST];
      c = b->p[SECOND];
    }
    if (b->p[RETRY]) speed = 83;
    b->p[RETRY] = 0;
  }
  sound_at(SFX_ORDER_DRIFT, b->m.x, b->m.y, b->m.z + M(3), 240);
  beast_write(b, a, speed);
  b->sign2 = c;
  b->p[FIRST] = a;
  b->p[SECOND] = c;
  b->p[ECHO] = 1;
  flare(b->m.x, b->m.y, b->m.z + M(3), M(9), g_sign[a].r, g_sign[a].g, g_sign[a].b, 55, b->zone);
}

/* The stalls sing the strokes a beat late, staggering the second hand by half
 * a stroke to match the cantor's alternating voices. Echoes carry no damage. */
static void echo(struct Beast* b){
  int step = fx_max(b->stroke_time, 2);
  int t = b->p[ECHO]++ - 19;
  if (t < 0) return;
  int k = t / step;
  if (k >= 4){
    b->p[ECHO] = 0;
    return;
  }
  int rem = t % step;
  if (rem == 0 && b->p[FIRST] >= 0 && k < g_sign[b->p[FIRST]].strokes)
    audio_stroke(WHO_ORDER, g_sign[b->p[FIRST]].stroke[k]);
  if (rem == step / 2 && b->p[SECOND] >= 0 && k < g_sign[b->p[SECOND]].strokes)
    audio_stroke(WHO_ORDER, g_sign[b->p[SECOND]].stroke[k]);
}

/* Once either hand is silent, follow the remaining one. Only an
 * unbroken word can land, and only while the pupil is still in sight. */
static void duet(struct Beast* b){
  int a = b->sign;
  int c = b->sign2;
  if (a >= 0 && c >= 0) beast_anim(b, PRECENTOR_WRITE_BACK, 16);
  else if (a >= 0) beast_anim(b, PRECENTOR_WRITE_RU + hand(b, a), 16);
  else if (c >= 0) beast_anim(b, PRECENTOR_WRITE_LU + hand(b, c), 16);
  /* A sent answer still has to cross the circle. Count from the last
   * stroke of the original pair even if the longer word has broken. */
  int duration = g_sign[b->p[FIRST]].strokes;
  if (b->p[SECOND] >= 0) duration = fx_max(duration, g_sign[b->p[SECOND]].strokes);
  if (b->written < duration * b->stroke_time + (b->p[STAGE] == 2 ? 35 : 26)) return;
  if (g_harder) b->p[RETRY] = a >= 0 && c >= 0 ? -1 : (a >= 0 ? a : c) + 1;
  cast(b, a, 4);
  cast(b, c, 4);
  b->sign = b->sign2 = SIGN_NONE;
  beast_mood(b, MOOD_AFTER);
  beast_anim(b, PRECENTOR_CAST, 16);
}

/* Kneeling is a request without a blow. A stray last spark should not
 * settle the choice before the first repetition has been heard. */
static void plead(struct Beast* b){
  int t = b->timer % REPEAT;
  beast_anim(b, PRECENTOR_KNEEL, 16);
  if (t % 42 == 1 && t / 42 < 3) audio_stroke(WHO_GREAT, g_sign[SIGN_CLOSE].stroke[t / 42]);
  if (t == 126) audio_sign(WHO_GREAT, SIGN_CLOSE);
}

/* The final successful exchange leaves the slate open for a time.
 * Stopping short of the threshold requires another round of answers. */
static void opening(struct Beast* b){
  if (b->hp <= limit(b)){
    b->p[BROKEN] = 0;
    b->p[ECHO] = 0;
    b->burning = 0;
    b->opened = 0;
    if (b->p[STAGE] == 2){
      beast_mood(b, KNEEL);
      audio_layers(1);
      sound_at(SFX_ORDER_MUTE, b->m.x, b->m.y, b->m.z, 235);
    } else {
      ++b->p[STAGE];
      conduct(b);
    }
  } else if (b->timer >= EXPOSED){
    b->p[BROKEN] = 0;
    conduct(b);
  } else if (b->timer > 36){
    beast_anim(b, b->flash > 2 ? PRECENTOR_HIT : PRECENTOR_MUTE, 16);
  }
}

/* Leave the circle to take cover or catch breath. The presiding figure
 * waits, keeping its place and the number of words already broken. */
void precentor_think(struct Beast* b){
  beast_stop(b);
  if (b->mood == MOOD_DEAD){
    mind_dead(b, PRECENTOR_FALL, 0);
    return;
  }
  if (b->mood == MOOD_CALM){
    beast_anim(b, PRECENTOR_KNEEL, 16);
    return;
  }
  if (b->p[ECHO]) echo(b);
  if (b->mood == KNEEL){
    plead(b);
    return;
  }
  if (b->mood == BARE){
    opening(b);
    return;
  }
  beast_face(b, 520);
  if (b->mood == MOOD_WRITE){
    duet(b);
    return;
  }
  if (b->mood == MOOD_AFTER && b->timer < CALL_INTERVAL){
    if (b->timer == 40) beast_anim(b, PRECENTOR_CONDUCT, 15);
    return;
  }
  if (beast_far(b) > M(19) || !beast_notices(b)){
    if (b->mood != MOOD_REST){
      beast_mood(b, MOOD_REST);
      beast_anim(b, PRECENTOR_STAND, 16);
      audio_music(MUSIC_HALLS);
    }
    return;
  }
  if (b->mood == MOOD_REST) conduct(b);
  if (!b->wait && b->timer >= CALL_INTERVAL) calls_out(b);
  else if (b->timer == 44) beast_anim(b, PRECENTOR_CONDUCT, 16);
}

/* The common writing code has already tested both hands. In the final
 * movement a different word can be offered to change the next question. */
int precentor_answers(struct Beast* b, int sign, int by){
  if (by != BY_PLAYER || b->mood == MOOD_CALM) return 0;
  if (b->mood == KNEEL){
    if (sign == SIGN_OPEN){
      beast_calm(b);
      sound_at(SFX_ORDER_FALL, b->m.x, b->m.y, b->m.z, 160);
    } else audio_sign(WHO_GREAT, SIGN_CLOSE);
    return 1;
  }
  if (sign == SIGN_HELLO || sign == SIGN_GOODBYE){
    audio_sign(WHO_GREAT, sign ^ 1);
    if (sign == SIGN_GOODBYE && b->mood != MOOD_WRITE) b->wait = 120;
    return 1;
  }
  if (b->mood == BARE){
    if (sign == SIGN_FIRE || sign == SIGN_COLD || sign == SIGN_PUSH || sign == SIGN_PULL){
      beast_hurt(b, 5, pl.m.x, pl.m.y, pl.m.z);
      return 1;
    }
    if (sign == SIGN_OPEN) b->opened = 160;
  } else if (b->p[STAGE] == 2){
    b->p[REPLY] = (sign ^ 1) + 1;
    audio_sign(WHO_GREAT, sign ^ 1);
  }
  return 1;
}

/* Until the last answer, stone takes every blow. */
int precentor_armour(struct Beast* b, int blows, int x, int y, int z){
  (void)x;
  (void)y;
  (void)z;
  if (b->mood == KNEEL && b->timer > REPEAT) return blows;
  if (b->mood != BARE) return 0;
  return fx_min(blows, b->hp - limit(b));
}

/* A pair breaks only when both replies have arrived. */
void precentor_silenced(struct Beast* b, int sign){
  int n = ++b->p[BROKEN];
  /* The first two movements return to the opening shape. */
  int open = n == (g_harder && b->p[STAGE] < 2 ? 4 : 3);
  b->p[REPLY] = (sign ^ 1) + 1;
  beast_mood(b, open ? BARE : MOOD_AFTER);
  beast_anim(b, open ? PRECENTOR_BREAK_4 : PRECENTOR_BREAK_1 + n - 1, 16);
  sound_at(SFX_PRECENTOR_SLATE, b->m.x, b->m.y, b->m.z + M(3), 240);
  dust_burst(b->m.x, b->m.y, b->m.z + M(4), 0x6CF, 30, 3500);
  if (open){
    g_quake = 22;
    flare(b->m.x, b->m.y, b->m.z + M(3), M(14), 470, 360, 210, 100, b->zone);
  }
}

/* Stalls alternate voices around the ring. A circle of gold on the
 * exposed chest distinguishes a broken defence from an interrupted call. */
void precentor_adorn(struct Frame* f, struct Beast* b, int x, int y, int z){
  if (b->mood == MOOD_DEAD || b->mood == MOOD_CALM || beast_far(b) > M(25)) return;
  int at[3];
  int right[3];
  int up[3];
  up[0] = up[1] = right[2] = 0;
  up[2] = DIR_ONE;
  if (b->mood == KNEEL){
    right[0] = -fx_sin(b->yaw);
    right[1] = fx_cos(b->yaw);
    at[0] = x + BYDIR(CM(145), fx_cos(b->yaw));
    at[1] = y + BYDIR(CM(145), fx_sin(b->yaw));
    at[2] = z + CM(165);
    sign_draw(f, SIGN_CLOSE, at, right, up, CM(76), b->timer % REPEAT * 256 / 42, 0x69F, 0);
  }
  if (b->mood == BARE){
    glow_add(f, x, y, z + CM(255), 180, 0x6DF, GLOW_RING, 0);
    glim_add(f, x, y, z + M(3), M(8), 420, 220, 65, b->zone);
  }
  if (b->p[ECHO] <= 19 || st.region != REGION_HALLS) return;
  /* Same eight occupied seats and radius as stalls() in the region. */
  for (int i = 0; i < 8; ++i){
    int a = (i / 2 * 4 + 1 + i % 2) * 4096 + 2048;
    int s = b->p[SECOND] >= 0 && i % 2 ? b->p[SECOND] : b->p[FIRST];
    at[0] = BYDIR(CM(1050), fx_cos(a));
    at[1] = M(48) + BYDIR(CM(1050), fx_sin(a));
    at[2] = M(4);
    right[0] = fx_sin(a);
    right[1] = -fx_cos(a);
    sign_draw(f, s, at, right, up, CM(60), (b->p[ECHO] - 19) * 256 / b->stroke_time, g_sign[s].colour, 0);
  }
}
