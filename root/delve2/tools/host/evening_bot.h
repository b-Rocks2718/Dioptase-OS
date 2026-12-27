/* Human-timing Evening Game bot for tools/host/play.c.
 *
 * Drives the Evening Game purely through genuine game_beat() inputs (holding IN_WRITE,
 * tracing each stroke at realistic mouse speed 0.18..0.30 s/stroke, releasing to submit).
 * Used to tune the difficulty curve across three player profiles:
 *   skill 0 = beginner (target: 15..25 answers)
 *   skill 1 = good     (target: ~80 answers)
 *   skill 2 = master   (target: ~200 answers)
 */
#include "../../evening.h"

/* Small deterministic PRNG for human timing jitter and slips. */
static unsigned bot_rand(unsigned* s){
  *s = *s * 1664525u + 1013904223u;
  return *s >> 16;
}

/* Write one sign through genuine IN_WRITE + stroke keys at stroke_t ticks per stroke. */
static void bot_write_sign(int sign, int stroke_t, unsigned* rng){
  int n = g_sign[sign].strokes;
  /* Brief button-down settle (2..3 beats). */
  for (int i = 0; i < 2; ++i) beat(IN_WRITE, 0, 0);
  for (int k = 0; k < n; ++k){
    int st_dir = g_sign[sign].stroke[k];
    int key = st_dir == STROKE_U ? IN_UP : st_dir == STROKE_D ? IN_DOWN : st_dir == STROKE_L ? IN_WEST : IN_EAST;
    int jitter = (int)(bot_rand(rng) % 5) - 2;
    int dur = fx_max(stroke_t + jitter, 6);
    beat(IN_WRITE | key, 0, 0);
    for (int j = 1; j < dur; ++j) beat(IN_WRITE, 0, 0);
  }
  /* Release IN_WRITE -> evening.c submits (or loads ring 1 for RULE_BOTH). */
  beat(0, 0, 0);
}

/* Play one full Evening Game until sleep with realistic human timing.
 * If capture != 0, saves 12 milestone screenshots into pics/ev_*.png.
 * Returns total right answers reached before everybody fell asleep. */
static int evening_bot_run(int skill, int seed_val, int capture){
  unsigned rng = (unsigned)(seed_val * 2654435761u + 17u);
  g_seed = (unsigned)(seed_val * 7919 + 123);
  if (evening_begin()) return -1;

  /* Human profile parameters (all in 60 Hz ticks, 1 s = 60 ticks):
   *   Beginner: 0.30 s/stroke, ~0.95 s recall, higher slip on complex/new rules.
   *   Good:     0.225 s/stroke, ~0.48 s recall, moderate slip on complex rules.
   *   Master:   0.18 s/stroke, ~0.25 s recall, rare slip, fast between rings. */
  int think_base = skill == 0 ? 58 : skill == 1 ? 28 : 14;
  int stroke_base = skill == 0 ? 18 : skill == 1 ? 13 : 10;
  int gap_between = skill == 0 ? 15 : skill == 1 ? 9 : 5;
  int slip_base = skill == 0 ? 35 : skill == 1 ? 10 : 3;      /* per 1000 */
  int slip_hard = skill == 0 ? 150 : skill == 1 ? 36 : 12;    /* per 1000 on rev/both/gold/hide */

  int info[12];
  int shots_taken = 0;
  int max_ticks = 60 * 60 * 12;      /* 12-minute safety cap */
  int t = 0;

  while (t < max_ticks){
    evening_info(info);
    int phase = info[0];
    int ans = info[1];
    int lantern = info[3];
    int rule = info[5];
    int want_n = info[6];
    int want0 = info[7];
    int want1 = info[8];
    int done = info[9];
    int ready = info[10];

    /* Optional milestone captures during a showcase run. */
    if (capture){
      if (!(shots_taken & 1) && phase == 1 && t > 40){
        char p[600]; sprintf(p, "%s/01_intro.png", pics); shoot(p, 1); shots_taken |= 1;
      } else if (!(shots_taken & 2) && ready && ans == 0){
        char p[600]; sprintf(p, "%s/02_single.png", pics); shoot(p, 1); shots_taken |= 2;
      } else if (!(shots_taken & 4) && ready && ans == 10 && rule == 1){
        char p[600]; sprintf(p, "%s/03_seq_dog.png", pics); shoot(p, 1); shots_taken |= 4;
      } else if (!(shots_taken & 8) && ready && ans == 22 && rule == 2){
        char p[600]; sprintf(p, "%s/04_rev_22.png", pics); shoot(p, 1); shots_taken |= 8;
      } else if (!(shots_taken & 16) && ready && ans == 36 && rule == 3){
        char p[600]; sprintf(p, "%s/05_both_36.png", pics); shoot(p, 1); shots_taken |= 16;
      } else if (!(shots_taken & 32) && ready && ans == 52 && rule == 4){
        char p[600]; sprintf(p, "%s/06_gold_sleep.png", pics); shoot(p, 1); shots_taken |= 32;
      } else if (!(shots_taken & 64) && ready && ans == 68 && rule == 5){
        char p[600]; sprintf(p, "%s/07_hidden_68.png", pics); shoot(p, 1); shots_taken |= 64;
      } else if (!(shots_taken & 128) && ready && ans >= 100){
        char p[600]; sprintf(p, "%s/08_crowd_100.png", pics); shoot(p, 1); shots_taken |= 128;
      } else if (!(shots_taken & 256) && ready && lantern == 1){
        char p[600]; sprintf(p, "%s/09_dim_lantern.png", pics); shoot(p, 1); shots_taken |= 256;
      }
    }

    if (phase == 6){
      /* Let the soft sleep farewell and chalk tally finish revealing. */
      for (int k = 0; k < 240; ++k){
        beat(0, 0, 0);
        if (capture && k == 80 && !(shots_taken & 512)){
          char p[600]; sprintf(p, "%s/10_goodnight.png", pics); shoot(p, 1); shots_taken |= 512;
        }
        if (capture && k == 215 && !(shots_taken & 1024)){
          char p[600]; sprintf(p, "%s/11_chalk_tally.png", pics); shoot(p, 1); shots_taken |= 1024;
        }
      }
      evening_info(info);
      printf("evening_bot skill=%d seed=%d -> answers=%d score=%d best=%d visitors=%d\n",
        skill, seed_val, info[1], info[2], evening_best(), info[1] / 10);
      evening_stop();
      return info[1];
    }

    if (ready && want_n > 0 && done < want_n){
      /* Human reaction + rule recall delay before starting the first stroke. */
      int extra_rule = (rule == 2 || rule == 3 || rule == 4 || rule == 5) ? (skill == 0 ? 22 : skill == 1 ? 10 : 4) : 0;
      int jitter = (int)(bot_rand(&rng) % 13) - 6;
      int wait_t = fx_max(think_base + extra_rule + jitter, 5);
      if (done > 0) wait_t = fx_max(gap_between + (int)(bot_rand(&rng) % 5) - 2, 3);
      for (int w = 0; w < wait_t; ++w){
        beat(0, 0, 0);
        t += 1;
        evening_info(info);
        if (info[0] != 3) break;
      }
      evening_info(info);
      if (info[0] != 3) continue;

      /* Decide if a realistic human slip happens on this sign. */
      int slip_p = (rule >= 2) ? slip_hard : slip_base;
      /* Mild fatigue/rush pressure at very high counts so master converges around ~200. */
      if (ans > 140) slip_p += (ans - 140) / 8;
      int sign = done == 0 ? want0 : want1;
      if ((int)(bot_rand(&rng) % 1000) < slip_p){
        sign = sign ^ 1;             /* classic human slip: forgot to flip or flipped gold! */
      }
      bot_write_sign(sign, stroke_base, &rng);
      t += g_sign[sign].strokes * stroke_base + 3;

      /* If RULE_BOTH, immediately draw the second sign into ring 2 after a brief hand reset. */
      if (rule == 3 && done == 0){
        evening_info(info);
        if (info[0] == 3){
          for (int w = 0; w < gap_between; ++w){
            beat(0, 0, 0);
            t += 1;
            evening_info(info);
            if (info[0] != 3) break;
          }
          evening_info(info);
          if (info[0] == 3){
            int s2 = want1;
            if ((int)(bot_rand(&rng) % 1000) < slip_p) s2 = s2 ^ 1;
            bot_write_sign(s2, stroke_base, &rng);
            t += g_sign[s2].strokes * stroke_base + 3;
          }
        }
      }
      continue;
    }

    beat(0, 0, 0);
    t += 1;
  }
  evening_stop();
  return info[1];
}
