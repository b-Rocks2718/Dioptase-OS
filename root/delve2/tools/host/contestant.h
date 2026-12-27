/* One player for tours and isolated trials. Read pictures and audible cues,
 * then send ordinary key and aim changes through play.c's recording path.
 * Only the referee decides when a fight has ended. */
#include "../../nightmare.h"

extern void (*stand_in_listen)(int, int, int, int, int);

/* Tours supply only the opponent and region. Trials also give the
 * starting point in metres and the direction to face. */
struct Start {
  char* name;
  int kind, region;
  double x, y, z;
  int degrees;
};
static struct Start* match;
static int boss, peaceful, care, control, tick;
static unsigned hand_seed;
static int timing, misstep, held_at, moon_cue = -1000, roll_cue = -1000, spike_cue = -1000;
static int teeth_cue = -1000;
static int heard, heading, heard_at = -1000, splash = -1000, sun_cue = -1000;

/* Listen in all directions. Keep the bearing, never the range or a hidden target. */
static void listen_to_fight(int effect, int x, int y, int z, int loud){
  int far = fx_near_hypot(fx_near_hypot(x - pl.m.x, y - pl.m.y), z - pl.m.z) >> 14;
  if (loud < 10) return;
  /* The wind-up is quieter than the strike. Compare their gains
   * after the same quarter-metre attenuation as sound_at. */
  int warning = loud == 240 * (150 - far) / 150 * (150 - far) / 150;
  if (effect == SFX_BIGFISH_RISE && far < 4) splash = tick;
  if (effect == SFX_FISH_TEETH && warning) teeth_cue = tick;
  if (effect == SFX_MOON_HUM) moon_cue = tick;
  if (effect == SFX_SUN_ROLL && warning) roll_cue = tick;
  if (effect == SFX_SUN_SPIKES && warning) spike_cue = tick;
  if (effect == SFX_SUN_OPEN && warning) sun_cue = tick;
  if (effect < SFX_DOG_CLAW || effect >= SFX_COUNT) return;
  heard = effect;
  heard_at = tick;
  heading = fx_atan2(y - pl.m.y, x - pl.m.x) & ~2047;
}

/* Motor noise must never consume a roll from the game. */
static int dice(int n){
  hand_seed = hand_seed * 1664525u + 1013904223u;
  return (int)(((hand_seed >> 8) % (unsigned)n));
}

/* A delayed observation. A sign is recognised only once its last direction is visible.
 * The aim point is the centre of the visible body, including its vertical motion. */
struct View {
  int seen, kind, pose, x, y, z, left, right, sound, yaw, wave, beam, teeth, moon, roll, spikes, glare, ring, slow;
};
static struct View history[32];
static int delay, pose_at, last_pose = -1, bad_yaw, bad_pitch, side, dodge, dodge_until;
static int writing = -1, next_stroke, due, action, rest, last_sent = -1, sent_at = -1000;
static int lifted_tide, quiet, ending, late, reserve;

/* The painted colour distinguishes a complete word from a longer one with the same prefix. */
static int recognise(struct Beast* b, int sign){
  if (sign < 0 || !b->stroke_time || !b->written) return -1;
  int n = 1 + (b->written - 1) / b->stroke_time;
  if (n < g_sign[sign].strokes) return -1;
  return sign_of(g_sign[sign].stroke, g_sign[sign].strokes);
}

/* Select the closest visible foe. The dead and resting figures have their own poses. */
static struct View observe(void){
  struct View v = {0};
  int eye[3], best = M(32);
  player_eye(eye);
  v.left = v.right = -1;
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->mood == MOOD_DEAD || b->mood == MOOD_CALM || b->kind > BEAST_MOTHER) continue;
    if (boss ? b->kind != match->kind : b->kind >= BEAST_BIGDOG || b->kind == BEAST_TREE) continue;
    int x = b->m.x, y = b->m.y, z = b->m.z + FROM_UNITS(b->m.height) / 2;
    int dx = x - eye[0], dy = y - eye[1], dz = z - eye[2];
    int flat = fx_hypot(dx, dy), far = fx_hypot(flat, dz);
    if (far >= best || fx_abs(fx_turn(pl.yaw, fx_atan2(dy,dx))) > 9800 ||
        fx_abs(pl.pitch - fx_turn(0,fx_atan2(dz,flat))) > 7400) continue;
    int at[3] = {x,y,z};
    if (!clip_sees(eye, at)) continue;
    best = far;
    v.seen = 1;
    v.kind = b->kind;
    v.pose = b->anim;
    v.slow = b->anim_rate <= 8;
    v.x = x; v.y = y; v.z = z;
    v.left = recognise(b,b->sign);
    v.right = recognise(b,b->sign2);
  }
  v.sound = tick - heard_at < 45 ? heard : 0;
  v.yaw = heading;
  v.roll = tick - roll_cue;
  v.spikes = tick - spike_cue;
  v.teeth = tick - teeth_cue;
  v.moon = tick - moon_cue;
  v.wave = tick - splash;
  v.beam = tick - sun_cue;
  v.glare = mother_glare[0] && fx_near_hypot(pl.m.x - mother_glare[1], pl.m.y - mother_glare[2]) < M(3);
  v.ring = mother_glare[3] && v.seen && fx_abs(best - mother_glare[3]) < M(5);
  return v;
}

/* Downstroke and release are separate edges. Add the fractional beats stochastically. */
static int fingers(void){
  static int arrows[] = {IN_DOWN, IN_WEST, IN_EAST, IN_UP};
  static int hundredths[] = {34,24,17,10}, errors[] = {18,8,2,0};
  if (tick < due) return IN_WRITE;
  if (next_stroke < g_sign[writing].strokes){
    int k = g_sign[writing].stroke[next_stroke++];
    if (dice(100) < errors[care]) k = (k + 1 + dice(3)) % 4;
    due = tick + (hundredths[care] * 60 + dice(100)) / 100;
    return IN_WRITE | arrows[k];
  }
  if (g_staff.writing) return 0;
  int good = writing >= SIGN_HELLO ? g_staff.said == writing && g_staff.sent == 1 : g_staff.loaded[0] == writing;
  if (good){
    last_sent = writing;
    sent_at = tick;
    if (writing == SIGN_RISE && match->kind == BEAST_BIGFISH) lifted_tide = tick;
  }
  writing = -1;
  rest = tick + (good ? 8 : delay);
  return good && last_sent < SIGN_HELLO ? action : 0;
}

/* Allow a second try after seeing a miss. A held staff cannot send another edge. */
static int say_word(int sign, int how){
  if (!sign_known(sign) || g_sign[sign].cost > pl.breath || (last_sent == sign && tick - sent_at < delay + 34)) return 0;
  writing = sign;
  action = how;
  next_stroke = 0;
  due = tick + 3;
  return IN_WRITE;
}

/* Move off a marked spot, leaving room for the second dodge. Prefer the centre
 * over a wall. A greedy player keeps firing through one more spark interval. */
static int footwork(struct View v, int age, int far){
  if (!care) return 0;
  int k = match->kind;
  int walk = 0, danger = 0, dx = 0, dy = 0;
  if (k == BEAST_BIGDOG){
    dx = -pl.m.x; dy = -pl.m.y;
    if (fx_hypot(dx,dy) > M(11)) walk = keys_to(0, M(6));
    if (v.seen && (v.pose == BIGDOG_CROUCH || v.pose == BIGDOG_TOSS) && age >= (g_harder ? 35 : 45) + timing) danger = 1;
  } else if (k == BEAST_PRECENTOR){
    walk = keys_to(0,M(47));
  } else if (k == BEAST_BIGFISH){
    if (pl.m.z < M(-8) || (peaceful && !lifted_tide)) return 0;
    if (v.wave < 75 && v.wave >= (g_harder ? 32 : 29) + timing) danger = 1;
    dy = M(52) - pl.m.y;
    if (v.wave > 200) walk = keys_to(M(13),M(52));
  } else if (k == BEAST_SUN){
    dx = -pl.m.x;
    dy = M(21) - pl.m.y;
    if (v.beam < 85 && v.beam >= 40 + timing) danger = 1;
    else if (v.roll < 84 && v.roll >= 40 + timing) danger = 1;
    else if (v.spikes < 84 && v.spikes >= 38 + timing && far < M(6)) danger = 1;
    else if (v.beam > 207 && v.roll > 186 && v.spikes > 126) walk = keys_to(0,M(15));
  } else if (k == BEAST_MOTHER){
    dx = M(27) - pl.m.x;
    dy = M(109) - pl.m.y;
    if (fx_abs(dx) > M(7) || fx_abs(dy) > M(4)) walk = keys_to(M(27),M(109));
    else if (far < M(7)) walk = IN_BACK;
    else if (far > M(11)) walk = IN_FORWARD;
    if (v.ring && !misstep) walk |= IN_JUMP;
    if (!misstep && v.seen && v.pose == MOTHER_SWEEP && age < 65) return IN_CROUCH;
    if (v.glare || (v.seen && v.pose >= MOTHER_REACH_LOW && v.pose <= MOTHER_BOTH_HANDS_CLOSE && far < M(7) && age >= 25-delay/2)) danger = 1;
  } else {
    if (far < M(3)) walk = IN_BACK;
    if (quiet > 60) walk = keys_to((int)(match->x*65536),(int)(match->y*65536));
    if (care == 3 && v.sound == SFX_DOG_CROUCH) walk = IN_BACK;
    if (match->kind == BEAST_FISH && v.seen && v.pose == FISH_BITE && age >= 16) danger = 1;
    /* In a mixed group the grinding may come from behind the player. */
    if (k == BEAST_MOON && care >= 2 && v.teeth >= 18 && v.teeth < 35) danger = 1;
    if (v.moon >= 42 + timing && v.moon < 90 && care >= 2) danger = 1;
    if (k == BEAST_PORRIDGE && match->region == REGION_MINE && quiet > 35){
      if (pl.m.x > M(-10) && pl.m.y < M(-31)) walk = keys_to(M(-11), M(-35));
      else walk = pl.m.y < M(-30) ? keys_to(M(-11),M(-29)) : keys_to(0,M(-29));
    }
    if (v.seen && v.kind == BEAST_HORSE && v.pose == HORSE_WIND_UP && age > 45 + timing) danger = 1;
    if (v.seen && far < M(5) && age >= 24 && ((v.kind == BEAST_DOG && v.pose == DOG_CROUCH) ||
        (v.kind == BEAST_PORRIDGE && v.pose == PORRIDGE_DRAW_UP))) danger = 1;
  }
  if (danger && !pl.dash_wait && tick >= dodge_until && !late){
    int cross = BYDIR(dy, fx_cos(pl.yaw)) - BYDIR(dx, fx_sin(pl.yaw));
    if (fx_abs(cross) > M(1)) side = cross < 0 ? IN_RIGHT : IN_LEFT;
    dodge = side;
    if (k == BEAST_BIGFISH) dodge = keys_to(M(13), pl.m.y < M(53) ? M(59) : M(47));
    if (k == BEAST_BIGDOG && far < M(4)) dodge |= IN_BACK;
    dodge_until = tick + 24;
    return misstep ? 0 : dodge | IN_DASH;
  }
  return tick < dodge_until ? (k == BEAST_BIGFISH ? 0 : dodge) : walk;
}

/* Choose an action from the delayed pose and visible light. The kind and force
 * routes share their approach until the creature offers a choice. */
static int hands(struct View v, int age){
  if (writing >= 0) return fingers();
  if (g_staff.loaded[0] != SIGN_NONE) return g_staff.writing ? 0 : IN_WRITE;
  if (tick < rest || tick < delay) return 0;
  if (control) return IN_SEND;
  int k = match->kind, a = v.pose;
  if (k == BEAST_MOTHER && a == MOTHER_HUMS && !v.slow && age >= 15) ending = 1;
  if (k == BEAST_BIGFISH && pl.m.z < M(-8)) return say_word(SIGN_LIGHT,IN_SELF);
  if (k == BEAST_BIGFISH && !peaceful && !pl.glow && v.wave > 180) return say_word(SIGN_LIGHT,IN_SELF);
  if (k == BEAST_BIGFISH && peaceful){
    if (!lifted_tide) return say_word(SIGN_RISE, IN_SEND);
    if (tick - lifted_tide > 240 && !pl.glow) return say_word(SIGN_LIGHT, IN_SELF);
    return 0;
  }
  /* A hum from out of sight gives enough time to hide, even when
   * the nearest visible body belongs to a different attacker. */
  if (k == BEAST_MOON && care >= 2 && v.moon < 36 && !pl.unseen && v.kind != BEAST_MOON)
    return say_word(SIGN_DARK,IN_SELF);
  if (!boss && k == BEAST_FISH && !pl.glow && care >= 2 && tick - sent_at > 90)
    return say_word(SIGN_LIGHT, IN_SELF);
  if (!v.seen) return 0;
  if (pl.held){
    /* Wait for the last stroke of the word in the hold, then answer it. */
    if (!held_at) held_at = tick;
    if (k == BEAST_MOTHER && tick - held_at < 98 + delay) return 0;
    return say_word(SIGN_OPEN, IN_SEND);
  }
  held_at = 0;

  for (int j = 0; j < 2; ++j){
    int s = j ? v.right : v.left;
    if (s < 0 || (!care && !peaceful && !ending && k == BEAST_MOTHER) || (ending && !peaceful && s == SIGN_WAKE)) continue;
    if (care == 1 && tick - sent_at > 45 && !late && !reserve && (last_keys & IN_SEND)){
      late = 10;
      reserve = 1;
      return IN_SEND;
    }
    if (late) return IN_SEND;
    int keys = say_word(s^1,IN_SEND);
    if (keys) return keys;
  }
  if (k == BEAST_BIGDOG){
    if (a == BIGDOG_DROP_IT || a == BIGDOG_TOSS) return say_word(SIGN_PUSH,IN_SEND);
    if (!peaceful && (a == BIGDOG_BACK_TURNED || a == BIGDOG_STUMBLE || care < 2)) return IN_SEND;
  } else if (k == BEAST_PRECENTOR){
    if (a == PRECENTOR_KNEEL) return peaceful ? say_word(SIGN_OPEN,IN_SEND) : IN_SEND;
    if (a == PRECENTOR_BREAK_4 || a == PRECENTOR_HIT || a == PRECENTOR_MUTE || care < 2) return IN_SEND;
  } else if (k == BEAST_BIGFISH){
    if (a == BIGFISH_OPEN) return say_word(SIGN_LIGHT,IN_SEND);
    if (v.wave > 105 && v.wave < 265 && a != BIGFISH_DIVE && a != BIGFISH_STRANDED && tick - sent_at > 45) return say_word(SIGN_OPEN,IN_SEND);
    return IN_SEND;
  } else if (k == BEAST_SUN){
    if (peaceful){
      if (a == SUN_LOOK && v.slow && tick - sent_at > 40) return say_word(SIGN_SLEEP,IN_SEND);
    } else {
      if ((a == SUN_TURN || a == SUN_LOOK) && tick - sent_at > 185) return say_word(SIGN_OPEN,IN_SEND);
      if (a == SUN_LOOK || a == SUN_EYE_OPENS || care < 2 || tick - sent_at < 120) return IN_SEND;
    }
  } else if (k == BEAST_MOTHER){
    if (!peaceful && (ending || care < 2 || a == MOTHER_KNEELS || a == MOTHER_BENDS_LOOKS)) return IN_SEND;
  } else {
    /* In the narrow dog runs there may be no floor for a second sidestep. */
    if (care >= 2 && k == BEAST_DOG && v.kind == BEAST_DOG && a == DOG_CROUCH)
      return say_word(SIGN_GOODBYE,IN_SEND);
    if (v.kind == BEAST_SOLDIER && tick - sent_at > 75) return say_word(SIGN_GOODBYE, IN_SEND);
    if (v.kind == BEAST_MOON && tick - sent_at > 80) return say_word(SIGN_DARK, IN_SEND);
    if (v.kind == BEAST_ANSWERER && v.left < 0 && tick - sent_at > 180) return say_word(SIGN_GOODBYE, IN_SEND);
    return IN_SEND;
  }
  return 0;
}

/* Feed one frame of actual controls. History is measured in real beats, including
 * slow writing. Aim drift lasts several frames so errors don't average to zero. */
static void move_hand(void){
  static int spread[] = {1100,650,280,0};
  history[tick % 32] = observe();
  struct View v = history[(tick + 32 - delay) % 32];
  int turn = 0, pitch = 0, far = M(12);
  if (late) --late;
  if (v.left < 0 && v.right < 0) reserve = 0;
  if (match->kind == BEAST_BIGFISH && v.wave >= 57 && v.wave <= 162 && !v.seen){
    turn = fx_turn(pl.yaw,fx_atan2(M(52) - pl.m.y,M(13) - pl.m.x));
    pitch = -pl.pitch;
  } else if (match->kind == BEAST_BIGFISH && peaceful && !lifted_tide){
    turn = fx_turn(pl.yaw,32768);
    pitch = -6000 - pl.pitch;
  } else if (v.seen){
    if (last_pose != v.pose){
      last_pose = v.pose;
      pose_at = tick;
      /* Jitter about the intended beat. Greed costs one spark period. */
      timing = care == 3 ? 0 : care == 2 ? dice(11) - 12 : dice(21) - 3;
      misstep = care < 3 && dice(100) < (care == 1 ? 8 : 2);
    }
    int eye[3];
    player_eye(eye);
    int dx = v.x - eye[0], dy = v.y - eye[1], dz = v.z - eye[2];
    far = fx_hypot(dx,dy);
    if (!(tick % 20)){
      bad_yaw = dice(2 * spread[care] + 1) - spread[care];
      bad_pitch = dice(2 * spread[care] + 1) - spread[care];
    }
    turn = fx_turn(pl.yaw, fx_atan2(dy,dx) + bad_yaw);
    pitch = fx_turn(0,fx_atan2(dz,far)) + bad_pitch - pl.pitch;
    quiet = 0;
  } else if (tick > delay){
    ++quiet;
    if (v.sound) turn = fx_turn(pl.yaw,v.yaw);
    else if (quiet > 15) turn = 3400;
    pitch = (match->kind == BEAST_SUN ? 5100 : match->kind == BEAST_MOON ? 7200 : 0) - pl.pitch;
  }
  int age = tick - pose_at;
  int keys = footwork(v,age,far) | hands(v,age);
  int rate = care == 3 ? 3000 : 1050 + 260*care;
  beat(keys, -fx_clamp(turn/3,-rate,rate),fx_clamp(pitch/3,-rate,rate));
}

/* Reset observations and unfinished gestures between consecutive duels.
 * Motor noise has its own seed. Never rewind the game generator in a tour. */
static void start_hand(int seed){
  static int lag[] = {30,20,13,0};
  memset(history, 0, sizeof(history));
  timing = misstep = held_at = tick = heard = heading = 0;
  teeth_cue = moon_cue = roll_cue = spike_cue = heard_at = splash = sun_cue = -1000;
  pose_at = bad_yaw = bad_pitch = dodge = dodge_until = 0;
  last_pose = writing = last_sent = -1;
  next_stroke = due = action = rest = lifted_tide = quiet = ending = late = reserve = 0;
  sent_at = -1000;
  hand_seed = seed * 747796405u;
  delay = lag[care];
  side = dice(2) ? IN_LEFT : IN_RIGHT;
  stand_in_listen = listen_to_fight;
}

/* Pick up the encounter where the walk left it. No setup, refill,
 * teleport or simulated outcome. Only the requested ending counts. */
static int play_duel(int opponent, int skill, int gentle){
  struct Beast* target = beast_find(opponent);
  if (!target || skill < 0 || skill > 3 || (gentle != 0 && gentle != 1)){
    printf("duel %s in %s needs a present opponent, care 0..3 and gentle 0 or 1 (got %d, %d)\n",
           beast_names[opponent], region_names[st.region], skill, gentle);
    return 0;
  }
  static struct Start here;
  here.kind = opponent;
  here.region = st.region;
  match = &here;
  boss = 1;
  control = 0;
  care = skill;
  peaceful = gentle;
  /* Use a repeatable hand independent of the world seed, like the House. */
  start_hand(1);
  for (tick = 1; tick <= 18000 && !pl.dead && pl.flames; ++tick){
    if (target->kind != opponent || target->mood == MOOD_CALM || target->mood == MOOD_DEAD) break;
    move_hand();
  }
  stand_in_listen = 0;
  int won = !pl.dead && pl.flames && target->kind == opponent &&
            target->mood == (gentle ? MOOD_CALM : MOOD_DEAD);
  if (!won) printf("duel %s ended at beat %d with %d quarters, mood %d, wanted %s\n",
                   beast_names[opponent], tick, pl.flames, target->mood, gentle ? "calm" : "death");
  beat(0, 0, 0);
  return won;
}
