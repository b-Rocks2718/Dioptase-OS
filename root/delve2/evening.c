/* The evening game (evening.c): post-ending standalone call-and-response rhythm game
 * in the small cave over the bed.
 *
 * Played inside the ordinary game loop (game_beat / game_draw) using genuine sign writing
 * (sign_beat, g_staff.loaded, writing_draw, player_draw). The deep writes signs on the
 * beat; the player answers with the opposite sign (or the same sign when written in gold)
 * before the next round begins. Letting go of the write button submits immediately for
 * swift rhythm play, and pressing send/self/set also works.
 *
 * Progression (each new rule is introduced slowly and alone for two rounds):
 *   0..9   : single sign -> opposite
 *   10+    : two signs in sequence -> opposites in the same order
 *   22+    : two signs in sequence -> opposites in reversed order (right -> left arc)
 *   36+    : both hands (two at once, left & right) -> both opposites in one breath
 *   52+    : gold sign -> answer the SAME sign (begins with SLEEP in gold)
 *   68+    : hidden last stroke (unambiguous signs only) -> answer the opposite
 *
 * Tempo rises steadily and falls back slightly after every 8 right answers (rhythm of
 * tension and rest). The lantern on the table holds 3 steps of life; 5 right answers in
 * a row restore a step. Every 10 right answers a creature sits along the cave wall and
 * moves in time with the beat. When the lantern goes out, everybody falls asleep softly,
 * SLEEP and GOODBYE are written over the bed, and the count + saved best appear in chalk
 * five-bundles on the cave wall. */
#include "evening.h"
#include "realm.h"
#include "figures.h"
#include "plat.h"

#define EVENING_FILE "/delve2/evening.dat"
#define EVENING_MAGIC 0x4E455645     /* "EVEN" */

/* Cave coordinates matching tools/regions/small.py. */
#define CAVE_STAND_X 0
#define CAVE_STAND_Y (-CM(145))
#define CAVE_STAND_Z 0
#define OVER_Y CM(236)               /* floating sign plane over the foot of the bed */
#define OVER_Z CM(192)
#define LANTERN_X (-CM(114))
#define LANTERN_Y CM(275)
#define LANTERN_Z CM(36)

/* Phases of one evening game. */
#define EV_OFF 0
#define EV_INTRO 1                   /* warm settle as the lantern lights up */
#define EV_WRITE 2                   /* deep writing its prompt on the beat */
#define EV_WAIT 3                    /* waiting for the player's answer */
#define EV_GOOD 4                    /* brief celebratory glow before next round */
#define EV_MISS 5                    /* soft sigh as the lantern sinks by a third */
#define EV_SLEEP 6                   /* lantern out: everybody asleep, chalk tallies */

/* Round rule kinds. */
#define RULE_ONE 0                   /* 1 sign -> opposite */
#define RULE_SEQ 1                   /* 2 signs in sequence -> same order */
#define RULE_REV 2                   /* 2 signs in sequence -> reversed order */
#define RULE_BOTH 3                  /* 2 signs simultaneously -> both in one breath */
#define RULE_GOLD 4                  /* 1 gold sign -> same sign */
#define RULE_HIDE 5                  /* 1 sign with last stroke hidden -> opposite */

/* Music beat period: MUSIC_END_GAME is 900 ms/beat = exact 54 ticks at 60 Hz (3/4 bar = 162). */
#define MUSIC_BEAT_TICKS 54
#define ON_BEAT_TOL 7                /* +-115 ms counts as on the beat */

/* Saved best record on disk. */
struct EveningSave {
  int magic;
  int best_answers;
  int best_score;
  unsigned sum;
};

/* Visitor seated along the curved cave wall (scales match r_small.c). */
struct Visitor {
  short fig;
  short anim_awake;
  short anim_sleep;
  short scale;
  short x_cm;
  short y_cm;
  short z_cm;
  short yaw_deg;
};

#define VISITORS_MAX 14
static struct Visitor visitor_of[VISITORS_MAX] = {
  {FIG_GOODDOG,  GOODDOG_WAG,    GOODDOG_ASLEEP, 218,  115, 210,  0, 145},
  {FIG_BIRD,     BIRD_FOLD,      BIRD_FOLD,      192, -168, 208,  3,  38},
  {FIG_DOG,      DOG_SIT,        DOG_ASLEEP,     215,  192, 180,  0, 152},
  {FIG_MOON,     MOON_DREAM,     MOON_DREAM,     134, -205, 160, 76,  24},
  {FIG_PORRIDGE, PORRIDGE_CRUST, PORRIDGE_CRUST, 178,  218, 122,  0, 166},
  {FIG_GUEST,    GUEST_SIT_CUP,  GUEST_BOW,      192, -222, 112,  0,  18},
  {FIG_TREE,     TREE_WAVE,      TREE_SHUT,       42,  156, 246,  0, 132},
  {FIG_SOLDIER,  SOLDIER_SALUTE, SOLDIER_OFF,    172, -162, 246,  0,  46},
  {FIG_FISH,     FISH_SWIM,      FISH_FLOAT,     118,  208, 168, 86, 160},
  {FIG_HORSE,    HORSE_STAND,    HORSE_ASLEEP,   152, -230,  68,  0,   8},
  {FIG_ANSWERER, ANSWERER_PRAY,  ANSWERER_KNEEL, 186,  232,  72,  0, 172},
  {FIG_GOWN,     GOWN_ROCK,      GOWN_FALL,      174, -196, 224,  0,  34},
  {FIG_BIRD,     BIRD_FOLD,      BIRD_FOLD,      170, -134, 228,  3,  56},
  {FIG_DOG,      DOG_LIE,        DOG_ASLEEP,     192,   78, 250,  0, 128},
};

/* Unambiguous signs for RULE_HIDE (first n-1 strokes uniquely identify the sign). */
#define HIDE_SIGNS 7
static char hide_pool[HIDE_SIGNS] = {
  SIGN_DARK, SIGN_CLOSE, SIGN_RISE, SIGN_FALL, SIGN_WAKE, SIGN_AFTER, SIGN_BEFORE
};

/* Easy 1- and 2-stroke opening signs for the first rounds and slow rule introductions. */
#define EASY_SIGNS 6
static char easy_pool[EASY_SIGNS] = {
  SIGN_LIGHT, SIGN_DARK, SIGN_PUSH, SIGN_PULL, SIGN_HELLO, SIGN_GOODBYE
};

/* Active session state (all static so stack usage stays tiny for bcc). */
static int ev_active;
static int ev_phase;
static int ev_ticks;                 /* ticks since evening began */
static int ev_timer;                 /* ticks in current phase */
static unsigned ev_rng;

static int ev_answered;              /* total right answers this evening */
static int ev_score;                 /* points including on-beat bonuses */
static int ev_best_answers;          /* best right answers ever saved */
static int ev_best_score;
static int ev_lantern;               /* 0..3 (3 = full, 0 = asleep) */
static int ev_streak;                /* 0..4 consecutive right toward restoring lantern */
static int ev_beat_streak;           /* consecutive on-beat strokes */
static int ev_round_beats;           /* on-beat strokes in the current round */

/* Current prompt & expected answer(s). */
static int ev_rule;
static int ev_prompt_n;              /* 1 or 2 signs shown by the deep */
static int ev_prompt[2];             /* sign indices written by the deep */
static int ev_want_n;                /* 1 or 2 answers expected */
static int ev_want[2];               /* expected player answer signs */
static int ev_done;                  /* how many answers in this round already matched (0..2) */
static int ev_both_mask;             /* bitmask for RULE_BOTH unordered matching (0..3) */
static int ev_last_sign;             /* avoid repeating the same sign back-to-back */

/* Round timing (all in 60 Hz ticks). */
static int ev_stroke_t;              /* ticks per stroke of the deep */
static int ev_write_t;               /* total ticks for deep to finish writing prompt */
static int ev_window_t;              /* ticks allowed after writing before next sign */
static int ev_wait_left;             /* countdown during EV_WAIT */
static int ev_last_sound_k;          /* last deep stroke index sounded */
static int ev_pulse_origin;          /* music-clock anchor for current round's beat grid */

/* Feedback visuals & light interpolation. */
static int ev_echo_sign[2];          /* last answered sign(s) blooming over the bed */
static int ev_echo_n;
static int ev_echo_t;                /* ticks left on echo glow */
static int ev_echo_bright;           /* 1 if answered with on-beat strokes */
static int ev_beat_flash;            /* ticks left on on-beat stroke shimmer */
static int ev_prev_count;            /* track g_staff.count to detect each new player stroke */
static int ev_prev_sent;             /* track g_staff.sent for HELLO/GOODBYE immediate cast */
static int ev_light_heart;
static int ev_light_warm;
static int ev_heart;                 /* 0..256 smoothed lantern emerald light */
static int ev_warm;                  /* 0..256 smoothed lantern warm light */
static int ev_visitors;              /* visitors currently invited (ev_answered / 10) */
static int ev_arrive_t[VISITORS_MAX]; /* arrival glide timer per visitor (0..90) */
static int ev_saved_done;            /* 1 once end-of-evening best has been written */
static int ev_sleep_said;            /* 0..2 soft SLEEP / GOODBYE farewell steps */

/* ---- Persistent best record (/delve2/evening.dat) ---- */

static unsigned save_sum(struct EveningSave* s){
  return (unsigned)s->magic ^ ((unsigned)s->best_answers * 2654435761u) ^ ((unsigned)s->best_score * 2246822519u) ^ 0x5A3C9617u;
}

/* Read and checksum-verify the saved personal best answers and score from EVENING_FILE. */
static void best_load(void){
  struct EveningSave s;
  if (plat_read_file(EVENING_FILE, &s, sizeof(struct EveningSave)) == (int)sizeof(struct EveningSave) &&
      s.magic == EVENING_MAGIC && s.sum == save_sum(&s)){
    ev_best_answers = fx_max(s.best_answers, 0);
    ev_best_score = fx_max(s.best_score, 0);
  }
}

/* Update in-memory personal bests and write the checksummed record to EVENING_FILE. */
static void best_save(void){
  if (ev_answered > ev_best_answers) ev_best_answers = ev_answered;
  if (ev_score > ev_best_score) ev_best_score = ev_score;
  struct EveningSave s;
  s.magic = EVENING_MAGIC;
  s.best_answers = ev_best_answers;
  s.best_score = ev_best_score;
  s.sum = save_sum(&s);
  plat_write_file(EVENING_FILE, &s, sizeof(struct EveningSave));
}

int evening_best(void){
  if (!ev_best_answers) best_load();
  return ev_best_answers;
}

/* ---- Music clock & beat helpers ---- */

/* Current musical time in 60 Hz ticks (audio_music_time when sound runs, else ev_ticks). */
static int music_now(void){
  int t = audio_music_time();
  return t >= 0 ? t : ev_ticks;
}

/* Pulse amplitude 0..256 that peaks cleanly on every 54-tick beat of MUSIC_END_GAME. */
static int music_pulse(void){
  int in_beat = music_now() % MUSIC_BEAT_TICKS;
  int dist = fx_min(in_beat, MUSIC_BEAT_TICKS - in_beat);
  int half = MUSIC_BEAT_TICKS / 2;
  int p = 256 - dist * 256 / fx_max(half, 1);
  return fx_mul(p << 8, p << 8) >> 8;
}

/* Whether the current moment falls near the round's rhythmic beat pulse or the 54-tick music beat. */
static int stroke_on_beat(void){
  int period = fx_clamp(ev_stroke_t, 18, MUSIC_BEAT_TICKS);
  int rel = music_now() - ev_pulse_origin;
  if (rel < 0) rel = -rel;
  int mod = rel % period;
  int dist = fx_min(mod, period - mod);
  /* Also accept landing cleanly on the underlying 54-tick MUSIC_END_GAME beat (or half-beat). */
  int m = music_now() % MUSIC_BEAT_TICKS;
  int mdist = fx_min(m, MUSIC_BEAT_TICKS - m);
  int h = music_now() % (MUSIC_BEAT_TICKS / 2);
  int hdist = fx_min(h, (MUSIC_BEAT_TICKS / 2) - h);
  return dist <= ON_BEAT_TOL || mdist <= ON_BEAT_TOL || (ev_stroke_t <= 28 && hdist <= ON_BEAT_TOL - 1);
}

/* Stack MUSIC_END_GAME's synced C-major layers cumulatively as visitors gather, resolving to
 * bit 4 alone when everybody sleeps. */
static void update_music_layers(void){
  if (ev_phase == EV_SLEEP){
    audio_layers(16);
    return;
  }
  int v = ev_visitors;
  int mask = 1;
  if (v >= 1) mask |= 2;             /* + dusty music box */
  if (v >= 2) mask |= 4;             /* + hollow wooden flute */
  if (v >= 4) mask |= 8;             /* + warm solo string harmony */
  if (v >= 7) mask |= 16;            /* + full gentle C cradle */
  audio_layers(mask);
}

/* ---- Round generator & tempo curve ---- */

/* Pick a random sign from 0..max_sign avoiding avoid_a and avoid_b. */
static int pick_sign(int max_sign, int avoid_a, int avoid_b){
  for (int tries = 0; tries < 24; ++tries){
    int s = fx_random(&ev_rng, max_sign);
    if (s != avoid_a && s != avoid_b && s != (avoid_a ^ 1)) return s;
  }
  return (avoid_a + 2) % SIGN_COUNT;
}

/* Compute round stroke interval and fair mouse answer window with 8-answer tension/rest waves. */
static void compute_tempo(int intro_slow){
  int wave = ev_answered / 8;
  int step = ev_answered % 8;
  /* Tension rises across 8 right answers, then relaxes by 2 steps on every 8th answer! */
  int level = wave * 5 + step;

  /* Deep stroke pace: starts unhurried (38 ticks = 0.63 s), tightens to 14 ticks (0.23 s). */
  int st_t = fx_max(38 - level / 4, 14);
  /* Player recall/think pad after prompt:
   *   level 0..16  (ans 0..24):   82 -> 50 ticks (welcoming start -> beginner wall at 15..25)
   *   level 16..55 (ans 24..88):  50 -> 26 ticks (good player wall around ~80)
   *   level 55..130 (ans 88..208): 26 -> 12 ticks (master razor's edge around ~200) */
  int think;
  if (level <= 16) think = 82 - level * 2;
  else if (level <= 55) think = 50 - (level - 16) * 24 / 39;
  else think = fx_max(26 - (level - 55) * 14 / 75, 12);

  /* Per-stroke mouse pad:
   *   level 0..16:  27 -> 20 ticks (0.45 -> 0.33 s/stroke)
   *   level 16..55: 20 -> 14 ticks (0.33 -> 0.23 s/stroke)
   *   level 55+:    14 -> 12 ticks (0.23 -> 0.20 s/stroke, fair floor for mouse!) */
  int per_s;
  if (level <= 16) per_s = 27 - level * 7 / 16;
  else if (level <= 55) per_s = 20 - (level - 16) * 6 / 39;
  else per_s = fx_max(14 - (level - 55) / 28, 12);

  if (intro_slow){
    st_t += 10;
    think += 32;
    per_s += 4;
  }
  /* First 4 answers ever are extra welcoming so anyone understands in five seconds. */
  if (ev_answered < 4){
    st_t += 6;
    think += 36;
  }

  int total_strokes = g_sign[ev_want[0]].strokes + (ev_want_n > 1 ? g_sign[ev_want[1]].strokes : 0);
  /* Small extra margin for two-sign hand reset & cognitive flip, shrinking as mastery grows. */
  int extra = 0;
  if (ev_want_n > 1) extra += fx_max(16 - level / 12, 6);
  if (ev_rule == RULE_REV) extra += fx_max(10 - level / 16, 3);
  if (ev_rule == RULE_BOTH) extra += fx_max(12 - level / 14, 5);
  if (ev_rule == RULE_HIDE) extra += fx_max(10 - level / 18, 4);

  ev_stroke_t = st_t;
  ev_window_t = think + total_strokes * per_s + extra;
}

/* Build the next call-and-response round according to progression & variety. */
static void next_round(void){
  int a = ev_answered;
  int intro = 0;
  int rule = RULE_ONE;

  /* Introduce each new rule slowly and alone for two rounds. */
  if (a == 10 || a == 11){ rule = RULE_SEQ; intro = 1; }
  else if (a == 22 || a == 23){ rule = RULE_REV; intro = 1; }
  else if (a == 36 || a == 37){ rule = RULE_BOTH; intro = 1; }
  else if (a == 52 || a == 53){ rule = RULE_GOLD; intro = 1; }
  else if (a == 68 || a == 69){ rule = RULE_HIDE; intro = 1; }
  else if (a >= 12){
    int roll = fx_random(&ev_rng, 100);
    if (a < 22){
      rule = roll < 38 ? RULE_SEQ : RULE_ONE;
    } else if (a < 36){
      rule = roll < 26 ? RULE_REV : roll < 50 ? RULE_SEQ : RULE_ONE;
    } else if (a < 52){
      rule = roll < 24 ? RULE_BOTH : roll < 44 ? RULE_REV : roll < 62 ? RULE_SEQ : RULE_ONE;
    } else if (a < 68){
      rule = roll < 20 ? RULE_GOLD : roll < 38 ? RULE_BOTH : roll < 54 ? RULE_REV : roll < 68 ? RULE_SEQ : RULE_ONE;
    } else {
      rule = roll < 17 ? RULE_HIDE : roll < 33 ? RULE_GOLD : roll < 49 ? RULE_BOTH : roll < 64 ? RULE_REV : roll < 76 ? RULE_SEQ : RULE_ONE;
    }
  }

  ev_rule = rule;
  ev_done = 0;
  ev_both_mask = 0;
  ev_round_beats = 0;
  ev_last_sound_k = -1;

  /* Choose signs cleanly by rule and progression. */
  int max_s = a < 4 ? 4 : a < 8 ? 12 : SIGN_COUNT;
  if (rule == RULE_ONE){
    ev_prompt_n = 1;
    ev_want_n = 1;
    if (a < 4) ev_prompt[0] = easy_pool[fx_random(&ev_rng, 4)];
    else ev_prompt[0] = pick_sign(max_s, ev_last_sign, -1);
    if (ev_prompt[0] == ev_last_sign) ev_prompt[0] = (ev_prompt[0] + 2) % max_s;
    ev_want[0] = ev_prompt[0] ^ 1;
    ev_last_sign = ev_prompt[0];
  } else if (rule == RULE_SEQ || rule == RULE_REV || rule == RULE_BOTH){
    ev_prompt_n = 2;
    ev_want_n = 2;
    if (intro){
      int i0 = fx_random(&ev_rng, 4);
      int i1 = (i0 + 2) % 4;
      ev_prompt[0] = easy_pool[i0];
      ev_prompt[1] = easy_pool[i1];
    } else {
      /* For RULE_BOTH avoid HELLO/GOODBYE (1-stroke immediate cast bypasses loaded[0]). */
      int cap = rule == RULE_BOTH ? 14 : SIGN_COUNT;
      ev_prompt[0] = pick_sign(cap, ev_last_sign, -1);
      ev_prompt[1] = pick_sign(cap, ev_prompt[0], ev_prompt[0] ^ 1);
    }
    ev_last_sign = ev_prompt[1];
    if (rule == RULE_REV){
      ev_want[0] = ev_prompt[1] ^ 1;
      ev_want[1] = ev_prompt[0] ^ 1;
    } else {
      ev_want[0] = ev_prompt[0] ^ 1;
      ev_want[1] = ev_prompt[1] ^ 1;
    }
  } else if (rule == RULE_GOLD){
    ev_prompt_n = 1;
    ev_want_n = 1;
    /* First gold sign is always SLEEP ("that is what happened once"). */
    if (a == 52) ev_prompt[0] = SIGN_SLEEP;
    else ev_prompt[0] = pick_sign(SIGN_COUNT, ev_last_sign, -1);
    ev_want[0] = ev_prompt[0];
    ev_last_sign = ev_prompt[0];
  } else {
    /* RULE_HIDE: only pick from unambiguous signs whose prefix uniquely tells the sign. */
    ev_prompt_n = 1;
    ev_want_n = 1;
    int s = hide_pool[fx_random(&ev_rng, HIDE_SIGNS)];
    if (s == ev_last_sign) s = hide_pool[(fx_random(&ev_rng, HIDE_SIGNS - 1) + 1) % HIDE_SIGNS];
    ev_prompt[0] = s;
    ev_want[0] = s ^ 1;
    ev_last_sign = s;
  }

  compute_tempo(intro);

  /* Compute how many ticks the deep takes to write this prompt. */
  if (ev_rule == RULE_BOTH){
    int nmax = fx_max(g_sign[ev_prompt[0]].strokes, g_sign[ev_prompt[1]].strokes);
    ev_write_t = nmax * ev_stroke_t + ev_stroke_t / 2;
  } else if (ev_prompt_n == 2){
    int n0 = g_sign[ev_prompt[0]].strokes;
    int n1 = g_sign[ev_prompt[1]].strokes;
    ev_write_t = (n0 + n1) * ev_stroke_t + ev_stroke_t;
  } else {
    int n0 = g_sign[ev_prompt[0]].strokes;
    ev_write_t = n0 * ev_stroke_t;
  }
  ev_wait_left = ev_window_t;
  ev_pulse_origin = music_now();

  /* Clear any leftover loaded signs cleanly before the new prompt starts. */
  g_staff.loaded[0] = SIGN_NONE;
  g_staff.loaded[1] = SIGN_NONE;
  ev_phase = EV_WRITE;
  ev_timer = 0;
  update_music_layers();
}

/* ---- Answering & lantern life ---- */

/* Enter the soft sleep ending when the lantern goes out (never harsh, never WAKE). */
static void begin_sleep(void){
  ev_phase = EV_SLEEP;
  ev_timer = 0;
  ev_sleep_said = 0;
  g_staff.loaded[0] = SIGN_NONE;
  g_staff.loaded[1] = SIGN_NONE;
  g_staff.writing = 0;
  g_staff.count = 0;
  if (!ev_saved_done){
    ev_saved_done = 1;
    best_save();
  }
  audio_layers(1 << 4);
  audio_effect(SFX_SLEEP_HUSH, 150);
}

/* Record a wrong or missed answer: lantern sinks gently by a third. */
static void round_miss(void){
  ev_streak = 0;
  ev_beat_streak = 0;
  if (ev_lantern > 0) ev_lantern -= 1;
  g_staff.loaded[0] = SIGN_NONE;
  g_staff.loaded[1] = SIGN_NONE;
  audio_effect(SFX_DARK_OUT, 140);
  if (ev_lantern <= 0){
    begin_sleep();
    return;
  }
  ev_phase = EV_MISS;
  ev_timer = 0;
}

/* Complete a round successfully: score, lantern recovery, visitor arrivals! */
static void round_good(void){
  ev_answered += 1;
  int pts = 10 + ev_round_beats * 3;
  if (ev_rule == RULE_SEQ || ev_rule == RULE_REV) pts += 6;
  if (ev_rule == RULE_BOTH || ev_rule == RULE_GOLD || ev_rule == RULE_HIDE) pts += 10;
  if (ev_round_beats >= g_sign[ev_want[0]].strokes) pts += 5;
  ev_score += pts;

  ev_echo_n = ev_want_n;
  ev_echo_sign[0] = ev_want[0];
  ev_echo_sign[1] = ev_want_n > 1 ? ev_want[1] : SIGN_NONE;
  ev_echo_t = 34;
  ev_echo_bright = ev_round_beats > 0;

  /* 5 right answers in a row bring the lantern back a step. */
  ev_streak += 1;
  if (ev_streak >= 5){
    ev_streak = 0;
    if (ev_lantern < 3){
      ev_lantern += 1;
      audio_moment(MOMENT_FLAME, 0);
      spark_burst(LANTERN_X, LANTERN_Y, LANTERN_Z + CM(18), 0x5FB, 18, 2200, 4);
    }
  }

  /* Every 10 right answers, a new visitor enters and sits along the cave wall. */
  int want_v = ev_answered / 10;
  if (want_v > ev_visitors){
    ev_visitors = want_v;
    if (ev_visitors <= VISITORS_MAX){
      ev_arrive_t[ev_visitors - 1] = 1;
    }
    audio_moment(MOMENT_KIND, 0);
  }

  /* Soft harmonic confirmation chime (brighter when strokes fell on the beat). */
  if (ev_round_beats > 0){
    audio_moment(MOMENT_CRYSTAL_0 + (ev_answered % 5), 0);
    spark_burst(0, OVER_Y, OVER_Z, 0x5EF, 14, 2400, 4);
  } else {
    spark_burst(0, OVER_Y, OVER_Z, 0x5B8, 8, 1600, 3);
  }

  /* Gentle rest breath every 8 answers: slightly longer calm pause before the next wave. */
  ev_phase = EV_GOOD;
  ev_timer = 0;
  update_music_layers();
}

/* Handle one sign spoken by the player during EV_WRITE or EV_WAIT. */
static void accept_sign(int sign){
  if (sign == SIGN_NONE) return;
  if (ev_phase != EV_WRITE && ev_phase != EV_WAIT) return;

  if (ev_rule == RULE_BOTH){
    /* Both hands: match either of the two expected signs; both must be answered. */
    if (!(ev_both_mask & 1) && sign == ev_want[0]){
      ev_both_mask |= 1;
      ev_done += 1;
      audio_effect(SFX_LIGHT_ON, 130);
      if (ev_done >= 2) round_good();
      return;
    }
    if (!(ev_both_mask & 2) && sign == ev_want[1]){
      ev_both_mask |= 2;
      ev_done += 1;
      audio_effect(SFX_LIGHT_ON, 130);
      if (ev_done >= 2) round_good();
      return;
    }
    round_miss();
    return;
  }

  if (sign == ev_want[ev_done]){
    ev_done += 1;
    if (ev_done >= ev_want_n){
      round_good();
    } else {
      /* First of two sequential signs matched: gentle spark & keep waiting for the second. */
      audio_effect(SFX_LIGHT_ON, 120);
      spark_burst(ev_rule == RULE_REV ? CM(56) : -CM(56), OVER_Y, OVER_Z, 0x6EF, 10, 1800, 3);
    }
  } else {
    round_miss();
  }
}

/* Check for newly completed player strokes (on-beat bonus) and submitted signs. */
static void poll_player_signs(struct Input* in){
  struct Staff* w = &g_staff;

  /* Detect every individual stroke written by the player for on-beat glow and music feel. */
  if (w->writing && w->count > ev_prev_count){
    if (stroke_on_beat()){
      ev_beat_flash = 16;
      ev_beat_streak += 1;
      ev_round_beats += 1;
      audio_effect(SFX_MENU_PICK, 70);
    } else {
      ev_beat_streak = 0;
    }
  }
  ev_prev_count = w->writing ? w->count : 0;

  /* 1. HELLO / GOODBYE fire immediately on release inside sign_beat() via w->sent == 1. */
  if (w->sent == 1 && ev_prev_sent != 1 && w->said >= SIGN_HELLO){
    ev_prev_sent = 1;
    accept_sign(w->said);
    return;
  }
  ev_prev_sent = w->sent;

  /* 2. Two-handed (RULE_BOTH): wait for both rings loaded (or explicit send/self/set). */
  if (ev_rule == RULE_BOTH){
    int forced = (in->pressed & (IN_SEND | IN_SELF | IN_SET)) != 0;
    if (w->loaded[0] != SIGN_NONE && w->loaded[1] != SIGN_NONE){
      int a = w->loaded[0];
      int b = w->loaded[1];
      w->loaded[0] = SIGN_NONE;
      w->loaded[1] = SIGN_NONE;
      w->said = a;
      w->sent = 1;
      w->how = SAY_SEND;
      audio_effect(SFX_SIGN_SEND, 160);
      accept_sign(a);
      if (ev_phase == EV_WRITE || ev_phase == EV_WAIT) accept_sign(b);
      return;
    }
    if (forced && w->loaded[0] != SIGN_NONE){
      int a = w->loaded[0];
      w->loaded[0] = SIGN_NONE;
      w->said = a;
      w->sent = 1;
      w->how = SAY_SEND;
      audio_effect(SFX_SIGN_SEND, 150);
      accept_sign(a);
    }
    return;
  }

  /* 3. All other rules: releasing IN_WRITE submits immediately (quickest rhythm feel!),
   *    and explicit IN_SEND / IN_SELF / IN_SET also works naturally. */
  if (w->loaded[0] != SIGN_NONE && !w->writing){
    int a = w->loaded[0];
    w->loaded[0] = SIGN_NONE;
    w->loaded[1] = SIGN_NONE;
    w->said = a;
    w->sent = 1;
    w->how = (in->pressed & IN_SELF) ? SAY_SELF : (in->pressed & IN_SET) ? SAY_SET : SAY_SEND;
    audio_effect(SFX_SIGN_SEND, 140);
    accept_sign(a);
  }
}

/* ---- Deep stroke audio during EV_WRITE ---- */

static void deep_stroke_sound(void){
  if (ev_rule == RULE_BOTH){
    int k = ev_timer / fx_max(ev_stroke_t, 1);
    if (k == ev_last_sound_k) return;
    int n0 = g_sign[ev_prompt[0]].strokes;
    int n1 = g_sign[ev_prompt[1]].strokes;
    if (k < n0 || k < n1){
      ev_last_sound_k = k;
      if (k < n0) audio_stroke(WHO_DEEP, g_sign[ev_prompt[0]].stroke[k]);
      if (k < n1) audio_stroke(WHO_VERGER, g_sign[ev_prompt[1]].stroke[k]);
    }
    return;
  }
  int k = ev_timer / fx_max(ev_stroke_t, 1);
  if (k == ev_last_sound_k) return;
  int n0 = g_sign[ev_prompt[0]].strokes;
  if (k < n0){
    ev_last_sound_k = k;
    if (ev_rule == RULE_HIDE && k == n0 - 1){
      /* Hidden last stroke: a faint breathy tap instead of the note. */
      audio_effect(SFX_MENU_MOVE, 55);
    } else if (ev_rule == RULE_GOLD){
      audio_stroke(WHO_DEEP, g_sign[ev_prompt[0]].stroke[k]);
      audio_stroke(WHO_VERGER, g_sign[ev_prompt[0]].stroke[k]);
    } else {
      audio_stroke(WHO_DEEP, g_sign[ev_prompt[0]].stroke[k]);
    }
  } else if (ev_prompt_n == 2){
    int gap = 1;
    int k1 = k - n0 - gap;
    int n1 = g_sign[ev_prompt[1]].strokes;
    if (k1 >= 0 && k1 < n1){
      ev_last_sound_k = k;
      audio_stroke(WHO_DEEP, g_sign[ev_prompt[1]].stroke[k1]);
    } else if (ev_rule == RULE_REV && k1 == n1){
      ev_last_sound_k = k;
      audio_effect(SFX_WAKE_RING, 110);
    }
  }
}

/* ---- Public lifecycle ---- */

int evening_active(void){ return ev_active; }

void evening_stop(void){
  ev_active = 0;
  ev_phase = EV_OFF;
}

int evening_begin(void){
  best_load();
  /* Ensure all 16 signs and both rings are available without touching the story save file. */
  st.flags |= SAVED_STAFF | SAVED_RING | SAVED_DOG;
  st.known = 255;
  if (realm_enter(REGION_SMALL, -1)) return -1;

  player_place(CAVE_STAND_X, CAVE_STAND_Y, CAVE_STAND_Z, ANGLE_QUARTER);
  pl.crouch = 0;
  pl.eye = CM(122);
  pl.pitch = 2200;
  pl.flames = flames_most();
  pl.breath = breath_most();

  int l = region_light("Heart");
  ev_light_heart = l < 0 ? -1 : g_region.lights[l].style;
  l = region_light("Warm");
  ev_light_warm = l < 0 ? -1 : g_region.lights[l].style;

  g_staff.bare = 0;
  g_staff.loaded[0] = SIGN_NONE;
  g_staff.loaded[1] = SIGN_NONE;
  g_staff.writing = 0;
  g_staff.count = 0;
  g_staff.sent = 0;
  g_staff.dust = 0;

  ev_active = 1;
  ev_phase = EV_INTRO;
  ev_ticks = 0;
  ev_timer = 0;
  ev_rng = g_seed ^ 0x4556454Eu;
  if (!ev_rng) ev_rng = 1337u;

  ev_answered = 0;
  ev_score = 0;
  ev_lantern = 3;
  ev_streak = 0;
  ev_beat_streak = 0;
  ev_round_beats = 0;
  ev_rule = RULE_ONE;
  ev_prompt_n = 0;
  ev_want_n = 0;
  ev_done = 0;
  ev_both_mask = 0;
  ev_last_sign = -1;
  ev_echo_n = 0;
  ev_echo_t = 0;
  ev_beat_flash = 0;
  ev_prev_count = 0;
  ev_prev_sent = 0;
  ev_heart = 64;
  ev_warm = 64;
  ev_visitors = 0;
  ev_saved_done = 0;
  ev_sleep_said = 0;
  for (int i = 0; i < VISITORS_MAX; ++i) ev_arrive_t[i] = 0;

  audio_room(ROOM_SMALL_PLACE);
  audio_music(MUSIC_END_GAME);
  audio_layers(1);
  audio_slow(0);
  return 0;
}

void evening_beat(struct Input* in){
  if (!ev_active) return;
  g_ticks += 1;
  ev_ticks += 1;
  ev_timer += 1;
  fx_rand(&g_seed);
  pl.breath = breath_most();
  pl.flames = flames_most();
  pl.px = pl.m.x;
  pl.py = pl.m.y;
  pl.pz = pl.m.z;

  /* Allow gentle head-look around the cozy cave while staying seated by the bed. */
  if (!g_staff.writing && ev_phase != EV_SLEEP){
    pl.yaw = (pl.yaw - in->turn) & ANGLE_MASK;
    int off = fx_turn(ANGLE_QUARTER, pl.yaw);
    if (off > 12000) pl.yaw = (ANGLE_QUARTER + 12000) & ANGLE_MASK;
    if (off < -12000) pl.yaw = (ANGLE_QUARTER - 12000) & ANGLE_MASK;
    pl.pitch = fx_clamp(pl.pitch + in->look, -6000, 9000);
  } else if (ev_phase == EV_SLEEP){
    /* Drift the gaze gently toward the bed and chalk tally wall as sleep comes. */
    int want_yaw = (ANGLE_QUARTER - 1600) & ANGLE_MASK;
    pl.yaw = (pl.yaw + fx_clamp(fx_turn(pl.yaw, want_yaw), -180, 180)) & ANGLE_MASK;
    pl.pitch += (1400 - pl.pitch) / 24;
  }

  /* Run genuine game sign writing without slowing down the music or world clock. */
  if (ev_phase != EV_SLEEP){
    sign_beat(in);
    audio_slow(0);
  }
  sparks_tick();

  if (ev_echo_t > 0) ev_echo_t -= 1;
  if (ev_beat_flash > 0) ev_beat_flash -= 1;
  for (int i = 0; i < VISITORS_MAX; ++i){
    if (ev_arrive_t[i] > 0 && ev_arrive_t[i] < 90) ev_arrive_t[i] += 1;
  }

  /* Smooth lantern lights toward cozy evening steps (3 -> 10/8, 2 -> 6/5, 1 -> 3/3, 0 -> 0/1)
   * so signs gleam brightly over the bed while each missed step noticeably dims the cave. */
  int want_h = ev_lantern == 3 ? 164 : ev_lantern == 2 ? 102 : ev_lantern == 1 ? 52 : 0;
  int want_w = ev_lantern == 3 ? 132 : ev_lantern == 2 ? 84 : ev_lantern == 1 ? 46 : (ev_timer < 260 ? 20 : 10);
  ev_heart = fx_toward(ev_heart, want_h, 3);
  ev_warm = fx_toward(ev_warm, want_w, 3);
  int pulse = ev_lantern > 0 ? (music_pulse() >> 7) : 0;
  int h = fx_clamp((ev_heart >> 4) + pulse, 0, 16);
  int w = fx_clamp(ev_warm >> 4, 0, 16);
  if (ev_light_heart >= 0) g_style[ev_light_heart] = (unsigned char)h;
  if (ev_light_warm >= 0) g_style[ev_light_warm] = (unsigned char)w;

  /* State machine. */
  if (ev_phase == EV_INTRO){
    if (ev_timer == 20) audio_effect(SFX_LIGHT_ON, 150);
    if (ev_timer >= 96) next_round();
  } else if (ev_phase == EV_WRITE){
    deep_stroke_sound();
    poll_player_signs(in);
    if (ev_phase == EV_WRITE && ev_timer >= ev_write_t){
      ev_phase = EV_WAIT;
      ev_timer = 0;
    }
  } else if (ev_phase == EV_WAIT){
    poll_player_signs(in);
    if (ev_phase == EV_WAIT){
      if (ev_wait_left > 0) ev_wait_left -= 1;
      if (ev_wait_left <= 0) round_miss();
    }
  } else if (ev_phase == EV_GOOD){
    /* Short breath between rounds; slightly calmer rest after every 8th right answer! */
    int pause = (ev_answered % 8 == 0) ? 54 : fx_max(28 - ev_answered / 12, 14);
    if (ev_timer >= pause) next_round();
  } else if (ev_phase == EV_MISS){
    if (ev_timer >= 68) next_round();
  } else if (ev_phase == EV_SLEEP){
    if (ev_timer == 40){
      ev_sleep_said = 1;
      audio_call(CALL_SLEEP_SAME, 175);
    }
    if (ev_timer == 170){
      ev_sleep_said = 2;
      audio_call(CALL_GOODBYE_FAR, 165);
    }
    /* After the farewell settles, pressing send/jump starts a new evening cleanly. */
    if (ev_timer > 220 && (in->pressed & (IN_SEND | IN_JUMP))){
      evening_begin();
    }
  }
}

/* ---- Drawing: lantern, prompts, visitors, and chalk tally wall ---- */

static void draw_stroke_3d(struct Frame* f, int* a, int* b, int size, int colour){
  if (f->strokes >= STROKES_MAX) return;
  struct Stroke* s = &f->stroke[f->strokes++];
  s->x0 = a[0];
  s->y0 = a[1];
  s->z0 = a[2];
  s->x1 = b[0];
  s->y1 = b[1];
  s->z1 = b[2];
  s->size = (short)size;
  s->colour = (short)colour;
  s->over = 0;
  s->spare = 0;
}

/* Draw the lantern crystal on the stone table: life is visible at a glance without HUD. */
static void draw_lantern(struct Frame* f){
  int p[3];
  p[0] = LANTERN_X;
  p[1] = LANTERN_Y;
  p[2] = LANTERN_Z;
  struct FigureDraw* d = draw_figure(f, FIG_CRYSTAL_SMALL, 0, 0, p[0], p[1], p[2], ev_ticks * 80, pl.zone);
  int bright = ev_heart >> 4;
  if (d){
    d->scale = 122;
    int lv = fx_clamp(40 + bright * 28, 40, 500);
    d->light = (unsigned)(lv / 2) << 1 | (unsigned)lv << 11 | (unsigned)(lv * 3 / 5) << 21;
  }
  if (bright > 0){
    int pulse = music_pulse();
    int r = 18 + bright * 2 + (pulse >> 5);
    glow_add(f, p[0], p[1], p[2] + CM(10), r, dimmed_colour(0x4D6, fx_min(bright, 14)), GLOW_ROUND, 0);
    /* Subtle breathing beat ring around the lantern so you see the beat as well as hear it. */
    int ring_r = 22 + (pulse >> 4);
    glow_add(f, p[0], p[1], p[2] + CM(10), ring_r, dimmed_colour(0x6FA, 3 + (pulse >> 6)), GLOW_RING, 0);
  }
  /* Tiny pips of warm spark orbiting the lantern for streak 1..4 when lantern < 3. */
  if (ev_lantern > 0 && ev_lantern < 3 && ev_streak > 0){
    for (int i = 0; i < ev_streak; ++i){
      int ang = ev_ticks * 520 + i * (65536 / 5);
      glow_add(f, p[0] + BYDIR(CM(20), fx_cos(ang)), p[1] + BYDIR(CM(20), fx_sin(ang)),
               p[2] + CM(14) + (fx_sin(ang * 2) >> 5), 10, 0x5EF, GLOW_ROUND, 0);
    }
  }
}

/* Draw the seated visitors along the curved cave walls, swaying gently in time with the beat. */
static void draw_visitors(struct Frame* f){
  int shown = fx_min(ev_visitors, VISITORS_MAX);
  int pulse = music_pulse();
  int sway = (fx_sin(music_now() * 590) >> 6);
  for (int i = 0; i < shown; ++i){
    struct Visitor* v = &visitor_of[i];
    int tx = CM(v->x_cm);
    int ty = CM(v->y_cm);
    int tz = CM(v->z_cm);
    int yaw = (v->yaw_deg * 65536 / 360) & ANGLE_MASK;

    /* Smoothly walk/glide in from the passage doorway over 90 ticks when first invited. */
    int arr = ev_arrive_t[i];
    if (arr > 0 && arr < 90){
      int part = arr * 65536 / 90;
      int ease = fx_mul(part, 131072 - part);
      int sx = 0;
      int sy = -CM(280);
      tx = sx + fx_mul(tx - sx, ease);
      ty = sy + fx_mul(ty - sy, ease);
      yaw = fx_atan2(CM(v->y_cm) - sy, CM(v->x_cm) - sx);
    }

    int anim = ev_phase == EV_SLEEP ? v->anim_sleep : v->anim_awake;
    int at = ev_phase == EV_SLEEP ? fx_min(ev_timer, 60) : (ev_ticks + i * 23);
    if (v->fig == FIG_FISH && ev_phase != EV_SLEEP){
      int a = ev_ticks * 180 + i * 9000;
      tx += BYDIR(CM(22), fx_cos(a));
      ty += BYDIR(CM(22), fx_sin(a));
      yaw = (a + ANGLE_QUARTER) & ANGLE_MASK;
    } else if (v->fig == FIG_MOON && ev_phase != EV_SLEEP){
      tz += (pulse >> 4) * 32;
    }

    struct FigureDraw* d = draw_figure(f, v->fig, anim, at, tx, ty, tz, yaw, pl.zone);
    if (!d) continue;
    d->scale = v->scale;
    if (ev_phase != EV_SLEEP){
      /* Subtle nod and lean in rhythm with the evening beat. */
      d->tip = (short)((pulse >> 3) * ((i & 1) ? 1 : -1) * 4);
      d->lean = (short)(sway * ((i & 1) ? 1 : -1));
    }
  }
  /* Past 140 answers (every 10): small glowing moths/fireflies dancing beneath the cave vault. */
  int extra = fx_clamp(ev_visitors - VISITORS_MAX, 0, 10);
  for (int i = 0; i < extra; ++i){
    int ang = ev_ticks * (220 + i * 35) + i * 6553;
    int mx = BYDIR(CM(140 + (i & 1) * 45), fx_cos(ang));
    int my = CM(120) + BYDIR(CM(90), fx_sin(ang));
    int mz = CM(215) + (fx_sin(ang * 2) >> 3);
    glow_add(f, mx, my, mz, 14 + (pulse >> 6), i & 1 ? 0x5EF : 0xAEF, GLOW_ROUND, 0);
  }
}

/* Draw the deep's current prompt signs over the bed, plus reverse/both/gold/hidden cues. */
static void draw_prompt(struct Frame* f){
  int right[3];
  int up[3];
  right[0] = 16384;
  right[1] = 0;
  right[2] = 0;
  up[0] = 0;
  up[1] = -2000;
  up[2] = 16260;

  /* Celebratory echo of what the player just answered. */
  if (ev_echo_t > 0 && ev_echo_n > 0){
    int k = fx_clamp(ev_echo_t * 16 / 34, 1, 16);
    int rise = (34 - ev_echo_t) * 320;
    for (int i = 0; i < ev_echo_n; ++i){
      int at[3];
      at[0] = ev_echo_n == 2 ? (i == 0 ? -CM(56) : CM(56)) : 0;
      at[1] = OVER_Y - CM(12);
      at[2] = OVER_Z + rise;
      int col = ev_echo_bright ? 0x8FF : g_sign[ev_echo_sign[i]].colour;
      sign_draw(f, ev_echo_sign[i], at, right, up, ev_echo_n == 2 ? CM(44) : CM(54), 5 * 256, dimmed_colour(col, k), 0);
    }
  }

  /* Soft on-beat shimmer ring on the writing nib when a player stroke hits the beat! */
  if (ev_beat_flash > 0){
    int k = fx_clamp(ev_beat_flash, 1, 14);
    glow_add(f, 45000, 0, 0, 16 + (16 - ev_beat_flash) * 3, dimmed_colour(0x7FF, k), GLOW_RING, 2);
  }

  if (ev_phase != EV_WRITE && ev_phase != EV_WAIT && ev_phase != EV_MISS) return;

  /* Gentle sinking & dimming in the final 35% of the answer window (natural, wordless clock). */
  int sink = 0;
  int fade = 16;
  if (ev_phase == EV_WAIT && ev_window_t > 0){
    int warn = ev_window_t * 35 / 100;
    if (ev_wait_left < warn){
      int u = (warn - ev_wait_left) * 256 / fx_max(warn, 1);
      sink = u * 90;
      fade = fx_max(16 - u * 7 / 256, 6);
    }
  } else if (ev_phase == EV_MISS){
    sink = ev_timer * 180;
    fade = fx_max(12 - ev_timer / 5, 0);
    if (!fade) return;
  }

  int pulse = music_pulse();
  int size = ev_prompt_n == 2 ? CM(44) : CM(54);

  for (int i = 0; i < ev_prompt_n; ++i){
    int sign = ev_prompt[i];
    int n = g_sign[sign].strokes;
    int shown = 5 * 256;

    if (ev_phase == EV_WRITE){
      if (ev_rule == RULE_BOTH){
        shown = ev_timer * 256 / fx_max(ev_stroke_t, 1);
      } else if (i == 0){
        shown = ev_timer * 256 / fx_max(ev_stroke_t, 1);
      } else {
        int start = (g_sign[ev_prompt[0]].strokes + 1) * ev_stroke_t;
        shown = ev_timer > start ? (ev_timer - start) * 256 / fx_max(ev_stroke_t, 1) : 0;
      }
    }
    if (shown <= 0) continue;

    /* RULE_HIDE: stop one stroke short and pulse a pale question glint at the end! */
    int max_shown = ev_rule == RULE_HIDE ? (n - 1) * 256 : n * 256;
    if (shown > max_shown) shown = max_shown;

    /* Determine whether this slot is already answered or currently active. */
    int is_done = 0;
    int is_active = 1;
    if (ev_rule == RULE_BOTH){
      is_done = (ev_both_mask >> i) & 1;
      is_active = !is_done;
    } else if (ev_rule == RULE_SEQ){
      is_done = i < ev_done;
      is_active = i == ev_done;
    } else if (ev_rule == RULE_REV){
      /* Reversed: slot 1 (right) is answered first (ev_done == 0), then slot 0 (left). */
      int order = 1 - i;
      is_done = order < ev_done;
      is_active = order == ev_done;
    }

    int at[3];
    at[0] = ev_prompt_n == 2 ? (i == 0 ? -CM(56) : CM(56)) : 0;
    at[1] = OVER_Y;
    at[2] = OVER_Z - sink + (is_active ? (pulse >> 5) * 40 : 0);

    int col = ev_rule == RULE_GOLD ? 0x3DF : g_sign[sign].colour;
    int k = is_done ? 4 : (is_active ? fade : fx_max(fade * 9 / 16, 5));
    sign_draw(f, sign, at, right, up, size, shown, dimmed_colour(col, k), 0);

    /* Extra gold sparkles for RULE_GOLD ("that is what happened once"). */
    if (ev_rule == RULE_GOLD && !is_done){
      glow_add(f, at[0], at[1] - CM(8), at[2], 38 + (pulse >> 5), dimmed_colour(0x3DF, 6), GLOW_ROUND, 0);
      glim_add(f, at[0], at[1] - CM(30), at[2], M(5), 340, 270, 90, pl.zone);
    } else if (is_active){
      glim_add(f, at[0], at[1] - CM(30), at[2], M(4), g_sign[sign].r * k >> 6, g_sign[sign].g * k >> 6, g_sign[sign].b * k >> 6, pl.zone);
    }

    /* Hidden-last-stroke cue: pulsing pale question glint right where the final stroke starts. */
    if (ev_rule == RULE_HIDE && shown >= max_shown){
      int cx;
      int cy;
      sign_corner(sign, n - 1, &cx, &cy);
      int hx = at[0] + (cx * (size >> 4) >> 4);
      int hz = at[2] + (cy * (size >> 4) >> 4);
      glow_add(f, hx, at[1] - CM(4), hz, 22 + (pulse >> 4), 0xCEF, GLOW_RING, 0);
    }
  }

  /* Visual cue for RULE_REV (sweeping return arrow right -> left) and RULE_BOTH (double-ring bridge). */
  if (ev_rule == RULE_REV && ev_phase != EV_MISS){
    int a[3];
    int b[3];
    int c[3];
    int z_arc = OVER_Z - CM(58) - sink;
    a[0] = CM(42);  a[1] = OVER_Y; a[2] = z_arc;
    b[0] = -CM(42); b[1] = OVER_Y; b[2] = z_arc;
    c[0] = -CM(28); c[1] = OVER_Y; c[2] = z_arc + CM(11);
    draw_stroke_3d(f, a, b, 5, dimmed_colour(0xE8F, 11));
    draw_stroke_3d(f, b, c, 5, dimmed_colour(0xE8F, 11));
    c[2] = z_arc - CM(11);
    draw_stroke_3d(f, b, c, 5, dimmed_colour(0xE8F, 11));
    /* Traveling glint gliding right -> left so reversed order reads in one glance. */
    int sweep = (ev_ticks * 3) % 60;
    int gx = CM(42) - CM(84) * sweep / 60;
    glow_add(f, gx, OVER_Y - CM(6), z_arc, 16, 0xFBF, GLOW_ROUND, 0);
  } else if (ev_rule == RULE_BOTH && ev_phase != EV_MISS){
    glow_add(f, 0, OVER_Y - CM(6), OVER_Z - sink, 24 + (pulse >> 5), dimmed_colour(0x7FE, 9), GLOW_RING, 0);
    glow_add(f, 0, OVER_Y - CM(6), OVER_Z - sink, 14, dimmed_colour(0x7FE, 12), GLOW_ROUND, 0);
  }
}

/* Draw one row of chalk tally marks (five to a bundle ||||/) on the cave wall.
 * Counts of 60+ group completed fifties as a neat chalk diamond (4 strokes = 50) followed
 * by five-bundles so even a master score of 200+ fits cleanly inside STROKES_MAX. */
static void draw_chalk_tally(struct Frame* f, int count, int x0, int y0, int z0, int col, int reveal){
  int x = x0;
  int col_i = 0;
  int shown = fx_min(count, reveal);
  int fifties = shown >= 60 ? shown / 50 : 0;
  int rem = shown - fifties * 50;
  int col_dim = dimmed_colour(col, 13);

  /* Completed fifties: crisp small chalk diamond (4 strokes = 50). */
  for (int q = 0; q < fifties; ++q){
    int p0[3];
    int p1[3];
    int p2[3];
    int p3[3];
    int cx = x + CM(8);
    int cz = z0 + CM(8);
    p0[0] = cx;         p0[1] = y0; p0[2] = cz + CM(9);
    p1[0] = cx + CM(7); p1[1] = y0; p1[2] = cz;
    p2[0] = cx;         p2[1] = y0; p2[2] = cz - CM(9);
    p3[0] = cx - CM(7); p3[1] = y0; p3[2] = cz;
    draw_stroke_3d(f, p0, p1, 3, col);
    draw_stroke_3d(f, p1, p2, 3, col);
    draw_stroke_3d(f, p2, p3, 3, col);
    draw_stroke_3d(f, p3, p0, 3, col);
    x += CM(24);
    col_i += 1;
  }

  /* Five-to-a-bundle chalk strokes (four uprights + diagonal fifth slash). */
  int bundles = rem / 5;
  int singles = rem % 5;
  for (int b = 0; b < bundles; ++b){
    if (col_i >= 6){
      x = x0;
      z0 -= CM(24);
      col_i = 0;
    }
    int a[3];
    int d[3];
    for (int s = 0; s < 4; ++s){
      int sx = x + s * CM(5);
      a[0] = sx; a[1] = y0; a[2] = z0;
      d[0] = sx + CM(1); d[1] = y0; d[2] = z0 + CM(15);
      draw_stroke_3d(f, a, d, 3, col_dim);
    }
    a[0] = x - CM(2);  a[1] = y0; a[2] = z0 + CM(2);
    d[0] = x + CM(18); d[1] = y0; d[2] = z0 + CM(13);
    draw_stroke_3d(f, a, d, 3, col);
    x += CM(27);
    col_i += 1;
  }
  if (singles > 0 && col_i >= 6){
    x = x0;
    z0 -= CM(24);
  }
  for (int s = 0; s < singles; ++s){
    int a[3];
    int d[3];
    int sx = x + s * CM(5);
    a[0] = sx; a[1] = y0; a[2] = z0;
    d[0] = sx + CM(1); d[1] = y0; d[2] = z0 + CM(15);
    draw_stroke_3d(f, a, d, 3, col_dim);
  }
}

/* Soft sleep farewell: SLEEP -> GOODBYE over the bed, and chalk five-bundles + best on the wall. */
static void draw_sleep_end(struct Frame* f){
  int right[3];
  int up[3];
  right[0] = 16384;
  right[1] = 0;
  right[2] = 0;
  up[0] = 0;
  up[1] = -2000;
  up[2] = 16260;

  /* "Good night" in signs high over the bed: SLEEP (soft) then GOODBYE (soft). */
  if (ev_timer >= 40 && ev_timer < 240){
    int at[3];
    at[0] = -CM(42);
    at[1] = OVER_Y;
    at[2] = OVER_Z + CM(18);
    int t = ev_timer - 40;
    int k = t < 30 ? t * 14 / 30 : t > 160 ? fx_max((240 - ev_timer) * 14 / 80, 0) : 14;
    if (k > 0) sign_draw(f, SIGN_SLEEP, at, right, up, CM(44), t * 256 / 26, dimmed_colour(g_sign[SIGN_SLEEP].colour, k), 0);
  }
  if (ev_timer >= 170){
    int at[3];
    at[0] = CM(42);
    at[1] = OVER_Y;
    at[2] = OVER_Z + CM(18);
    int t = ev_timer - 170;
    int k = t < 30 ? t * 14 / 30 : 12;
    sign_draw(f, SIGN_GOODBYE, at, right, up, CM(44), t * 256 / 28, dimmed_colour(g_sign[SIGN_GOODBYE].colour, k), 0);
  }

  /* Chalk tally strokes on the wall below the farewell signs: tonight's count, a chalk rule,
   * and the best evening so far underneath. */
  if (ev_timer >= 110){
    int reveal = (ev_timer - 110) * 2;
    int wx = -CM(55);
    int wy = CM(255);
    int wz = CM(128);
    draw_chalk_tally(f, ev_answered, wx, wy, wz, 0xCEF, reveal);
    int la[3];
    int lb[3];
    la[0] = wx - CM(4);   la[1] = wy; la[2] = wz - CM(32);
    lb[0] = wx + CM(150); lb[1] = wy; lb[2] = wz - CM(32);
    draw_stroke_3d(f, la, lb, 2, dimmed_colour(0x9AB, 10));
    draw_chalk_tally(f, ev_best_answers, wx, wy, wz - CM(56), 0x8DF, reveal);
  }
}

void evening_draw(struct Frame* f){
  if (!ev_active) return;
  draw_lantern(f);
  draw_visitors(f);
  if (ev_phase == EV_SLEEP) draw_sleep_end(f);
  else draw_prompt(f);
}

void evening_info(int* out){
  out[0] = ev_phase;
  out[1] = ev_answered;
  out[2] = ev_score;
  out[3] = ev_lantern;
  out[4] = ev_streak;
  out[5] = ev_rule;
  out[6] = ev_want_n;
  out[7] = ev_want_n > 0 ? ev_want[0] : SIGN_NONE;
  out[8] = ev_want_n > 1 ? ev_want[1] : SIGN_NONE;
  out[9] = ev_done;
  out[10] = ev_phase == EV_WAIT ? 1 : 0;
  out[11] = ev_wait_left;
}
