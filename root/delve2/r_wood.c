/* The Wood That Was Told (r_wood.c).
 *
 * Manages everything specific to the Wood:
 *   - Five fallen sun spikes (`sun_spike` figures) that fly home to the Clearing shell on BEFORE.
 *     Near one of them its fall can be seen again, pale, the whole way from the hill
 *   - The broken green `SunShell` coming together once all five spikes are home, waking `TheSun`
 *   - The ten-second Night <-> Day crossfade between `Moonlight` (style 4) and `Daylight` (style 5)
 *   - The small golden sun rising beneath the Clearing dome after it sets (answering LIGHT / DARK)
 *   - The hanging swing in Swing Glade, growth sparks on seeds, and layered Wood music
 */
#include "realm.h"
#include "minds.h"

/* Saved region_own() words (16 ints persisted across saves and travel). */
#define WOOD_SPIKES 0                /* bitmask 0..4 of fallen sun spikes returned home */
#define WOOD_SHELL 1                 /* 0 broken, 1 sun awake, 2 sun resolved (day unlocked) */
#define WOOD_DAY 2                   /* 0 night, 1 day */
#define WOOD_SWING 3                 /* ticks of extra swing motion */
#define WOOD_DAY_LEVEL 4             /* 0..600 (10 s crossfade from night to day) */
#define WOOD_SUN_MODE 5              /* 0 unresolved, 1 calmed (set gently), 2 shattered */

#define DAY_TICKS 600                /* 10 seconds at 60 ticks/s */
#define DAY_DARK 0x182632            /* warm golden sunlit distance haze (r=50, g=38, b=24) */
#define DAY_FOG 22                   /* crisp morning visibility across the valley */
#define SPIKE_COUNT 5
#define SPIKE_FLY_TICKS 140          /* ~2.3 s arc home to the Clearing shell */

/* Clearing Sun Shell center and ceiling sun perch (16.16 m). */
#define SHELL_X 0
#define SHELL_Y M(22)
#define SHELL_Z (M(7) + CM(50))
#define CEIL_SUN_Z (M(21) + CM(20))

/* Cached indices for the active region load (rebuilt in wood_begin). */
static int spike_fig[SPIKE_COUNT];
static int spike_goal[SPIKE_COUNT];
static int spike_home[SPIKE_COUNT][3];
static int spike_fly[SPIKE_COUNT];   /* 0 still/home, 1..SPIKE_FLY_TICKS flying home */
static int shell_thing;
static int shell_piece;
static int shell_whole;
static int shell_seq;                /* 0 idle, 1..90 shell coming together */
static int swing_thing;
static int moon_thing;
static int day_thing;
static int moon_style;
static int day_style;
/* The memory of a spike's fall. */
#define FALL_NEAR M(11)              /* from where one sees it again */
#define FALL_AGAIN 460               /* ticks between two */
#define FALL_APART 9                 /* ticks between two spikes when all of them leave the shell */
static int falls[SPIKE_COUNT];       /* ticks since it began, 0 not now; below that it is still to come */
static int fall_wait[SPIKE_COUNT];
static int touched;                  /* ticks until one that is touched rings again */
#define SPIKE_BODY CM(58)            /* how near one comes to its axle */
#define ASKED_STROKE 18
#define ASKED_TICKS 210
static int asked_spike;              /* the one somebody has spoken to */
static int asked_at;                 /* ticks since, 0 long ago */
static int gate_asked;               /* ticks since somebody spoke to the north gate, counting down */
static int hint_spike;               /* index of a missing spike to glimmer toward */
static int hint_timer;
static int last_layers;

/* Count how many of the five fallen spikes have been sent home. */
static int spikes_done(int mask){
  int n = 0;
  for (int i = 0; i < SPIKE_COUNT; ++i) if (mask >> i & 1) n += 1;
  return n;
}

/* Push current Night/Day blend onto Moonlight and Daylight styles (runs after things_tick). */
static void apply_day_lights(void){
  int* own = region_own();
  int lv = fx_clamp(own[WOOD_DAY_LEVEL], 0, DAY_TICKS);
  int day_s = (lv * 16 + DAY_TICKS / 2) / DAY_TICKS;
  int moon_s = 16 - day_s;
  if (day_style >= 0 && day_style < STYLE_MAX) g_style[day_style] = (unsigned char)day_s;
  if (moon_style >= 0 && moon_style < STYLE_MAX) g_style[moon_style] = (unsigned char)moon_s;
  if (day_thing >= 0){
    items[day_thing].level = day_s;
    items[day_thing].state = own[WOOD_DAY] ? 1 : 2;
  }
  if (moon_thing >= 0){
    items[moon_thing].level = moon_s;
    items[moon_thing].state = own[WOOD_DAY] ? 2 : 1;
  }
}

/* Calm trees and soothe moons when day comes, or let uncalmed moons stir at night. */
static void shift_wood_folk(int to_day){
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->mood == MOOD_DEAD) continue;
    if (to_day){
      if (b->kind == BEAST_TREE){
        if (b->mood != MOOD_CALM) beast_mood(b, MOOD_CALM);
        b->p[0] = 0;
        if (pl.held) pl.held = 0;
      } else if (b->kind == BEAST_MOON){
        b->asleep = 30000;
        b->p[0] = 1;
        if (b->mood < MOOD_CALM) beast_mood(b, MOOD_REST);
      }
    } else {
      if (b->kind == BEAST_MOON && b->mood < MOOD_CALM) b->asleep = 0;
    }
  }
}

/* Complete the Sun encounter (kindly or by fight): dawn breaks and the Day Path opens. */
static void sun_resolved(int kind_way){
  int* own = region_own();
  if (own[WOOD_SHELL] == 2) return;
  own[WOOD_SHELL] = 2;
  own[WOOD_DAY] = 1;
  st.flags |= SAVED_WOOD;
  own[WOOD_SUN_MODE] = kind_way ? 1 : 2;
  piece_show(shell_piece, 0);
  piece_show(shell_whole, 0);
  tell_named("DayGateLeaf", 1);
  tell_named("Exit_House", 1);
  tell_named("DaySwitch", 1);
  shift_wood_folk(1);
  realm_light(DAY_DARK, DAY_FOG, DAY_TICKS);
  audio_moment(MOMENT_DOOR_FIRST, 0);
  sound_at(SFX_SUN_SET, SHELL_X, SHELL_Y, SHELL_Z + M(3), 255);
  audio_music(MUSIC_WOOD);
  last_layers = 1 | 16;
  audio_layers(last_layers);
  save_write();
}

/* Bind Wood landmarks, pair the five fallen spikes with their goals, and restore shell and day state. */
void wood_begin(void){
  int* own = region_own();
  int n = fx_min(g_region.head->nthing, THINGS_MAX);
  int sp = 0;
  for (int i = 0; i < SPIKE_COUNT; ++i){
    spike_fig[i] = -1;
    spike_goal[i] = -1;
    spike_fly[i] = 0;
  }
  shell_thing = thing_named("SunShell");
  shell_piece = region_piece("SunShell");
  shell_whole = region_piece("SunShell_whole");
  shell_seq = 0;
  swing_thing = thing_named("swing");
  moon_thing = thing_named("Moonlight");
  day_thing = thing_named("Daylight");
  int ml = region_light("Moonlight");
  int dl = region_light("Daylight");
  moon_style = ml >= 0 ? g_region.lights[ml].style : -1;
  day_style = dl >= 0 ? g_region.lights[dl].style : -1;
  hint_spike = -1;
  hint_timer = 0;
  last_layers = -1;
  touched = 0;
  asked_at = 0;
  gate_asked = 0;
  for (int i = 0; i < SPIKE_COUNT; ++i) falls[i] = fall_wait[i] = 0;

  /* Collect all five `sun_spike` figures and pair each with its co-located goal mark. */
  for (int i = 0; i < n && sp < SPIKE_COUNT; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind != THING_FIGURE || !named(t->name, "sun_spike")) continue;
    spike_fig[sp] = i;
    spike_home[sp][0] = items[i].x;
    spike_home[sp][1] = items[i].y;
    spike_home[sp][2] = items[i].z;
    for (int j = 0; j < n; ++j){
      struct Thing* g = &g_region.things[j];
      if (g->kind != THING_GOAL) continue;
      if (fx_near_hypot(items[j].x - items[i].x, items[j].y - items[i].y) < M(2) &&
          fx_abs(items[j].z - items[i].z) < M(2)){
        spike_goal[sp] = j;
        break;
      }
    }
    if (own[WOOD_SPIKES] >> sp & 1){
      items[i].state = 1;
      items[i].z = -M(500);
      if (spike_goal[sp] >= 0) items[spike_goal[sp]].state = 1;
    }
    sp += 1;
  }

  /* Restore shell / boss / day state cleanly on region entry or reload. */
  if (own[WOOD_SHELL] == 1){
    /* Player re-entered before finishing the Sun: restore shell ready for BEFORE again. */
    own[WOOD_SHELL] = 0;
    if (shell_thing >= 0){
      items[shell_thing].state = 2;
      items[shell_thing].p[0] = 0;
      items[shell_thing].timer = 0;
    }
    piece_show(shell_piece, 1);
    piece_show(shell_whole, 0);
  } else if (own[WOOD_SHELL] == 2){
    piece_show(shell_piece, 0);
    piece_show(shell_whole, 0);
    tell_named("DayGateLeaf", 1);
    tell_named("Exit_House", 1);
    own[WOOD_DAY_LEVEL] = own[WOOD_DAY] ? DAY_TICKS : 0;
    if (own[WOOD_DAY]){
      shift_wood_folk(1);
      realm_light(DAY_DARK, DAY_FOG, 0);
    }
  } else {
    own[WOOD_DAY] = 0;
    own[WOOD_DAY_LEVEL] = 0;
  }
  apply_day_lights();
}

/* Compute flying spike position along a high parabolic arc to the Clearing shell. */
static void spike_arc(int k, int t, int* out){
  int p = fx_clamp(t * 65536 / SPIKE_FLY_TICKS, 0, 65536);
  int ease = fx_mul(p, p);
  int sx = spike_home[k][0];
  int sy = spike_home[k][1];
  int sz = spike_home[k][2];
  int arc = fx_mul(p, 65536 - p) * 56;  /* ~14 m apex overhead */
  out[0] = sx + fx_mul(SHELL_X - sx, ease);
  out[1] = sy + fx_mul(SHELL_Y - sy, ease);
  out[2] = sz + fx_mul(SHELL_Z + M(2) - sz, ease) + arc;
}

/* Whether one of the five still lies where it fell. */
static int spike_lies(int k){ return spike_fig[k] >= 0 && !(region_own()[WOOD_SPIKES] >> k & 1); }

/* All that are missing leave the shell once more, one after the other, each to its place. */
static void falls_begin(void){
  int n = 0;
  for (int k = 0; k < SPIKE_COUNT; ++k) if (spike_lies(k)){
    falls[k] = 1 - n * FALL_APART;
    if (falls[k] == 0) falls[k] = 1;
    n += 1;
  }
}

/* It is a thing of glass, and knows where it has come from. */
static void spike_rings(int k){
  if (touched) return;
  touched = 100;
  sound_at(SFX_GLASS, spike_home[k][0], spike_home[k][1], spike_home[k][2], 200);
  spark_burst(spike_home[k][0], spike_home[k][1], spike_home[k][2] + CM(90), 0x5FB, 8, 1500, 4);
  if (!falls[k]) falls[k] = SPIKE_FLY_TICKS / 2;
}

/* Near a fallen spike, and in answer to whoever asks the shell, the fall is seen again. */
static void falls_tick(void){
  if (touched) touched -= 1;
  if (asked_at && ++asked_at > ASKED_TICKS) asked_at = 0;
  if (asked_at && asked_at % ASKED_STROKE == 2 && asked_at / ASKED_STROKE < g_sign[SIGN_BEFORE].strokes) audio_stroke(WHO_DEEP, g_sign[SIGN_BEFORE].stroke[asked_at / ASKED_STROKE]);
  for (int k = 0; k < SPIKE_COUNT; ++k){
    if (!spike_lies(k)){
      falls[k] = 0;
      continue;
    }
    int x = spike_home[k][0];
    int y = spike_home[k][1];
    int z = spike_home[k][2];
    int far = fx_near_hypot(pl.m.x - x, pl.m.y - y);
    int level = fx_abs(pl.m.z - z) < M(6);
    if (far > M(17)) fall_wait[k] = 0;
    else if (fall_wait[k] > 0) fall_wait[k] -= 1;
    else if (!falls[k] && far < FALL_NEAR && level){
      falls[k] = 1;
      fall_wait[k] = FALL_AGAIN;
    }
    if (falls[k]){
      falls[k] += 1;
      if (falls[k] == 0) falls[k] = 1;
      if (falls[k] == SPIKE_FLY_TICKS / 2) sound_at(SFX_SUN_SPIKES, x, y, z + M(3), 70);
      if (falls[k] >= SPIKE_FLY_TICKS){
        falls[k] = 0;
        sound_at(SFX_GLASS, x, y, z, 150);
        ring_burst(x, y, z + CM(20), 0x4E9, 150);
        dust_burst(x, y, z + CM(10), 0x687, 5, 900);
      }
    }
    /* Nobody walks through it. Touched, it rings. */
    if (far >= SPIKE_BODY || fx_abs(pl.m.z - z) > CM(170)) continue;
    int nx = x + fx_mul(fx_div(pl.m.x - x, fx_max(far, 600)), SPIKE_BODY);
    int ny = y + fx_mul(fx_div(pl.m.y - y, fx_max(far, 600)), SPIKE_BODY);
    if (clip_free(nx, ny, player_low() + CM(8), PLAYER_RADIUS, pl.m.height - 16, CLIP_WORLD)){
      pl.m.x = nx;
      pl.m.y = ny;
    }
    spike_rings(k);
  }
}

/* What flies or is thrown at a spike does not go through it (shot.c). */
int wood_meets(int* at){
  for (int k = 0; k < SPIKE_COUNT; ++k)
    if (spike_lies(k) && figure_met(FIG_SUN_SPIKE, spike_home[k][0], spike_home[k][1], spike_home[k][2], at)) return 1;
  return 0;
}

/* A spark that has hit one makes it ring. */
void wood_struck(int x, int y, int z){
  for (int k = 0; k < SPIKE_COUNT; ++k)
    if (spike_lies(k) && fx_near_hypot(x - spike_home[k][0], y - spike_home[k][1]) < CM(90) && fx_abs(z - spike_home[k][2]) < M(3)) spike_rings(k);
}

/* The pale spikes on their way down, each with a thread behind it, and what one that was spoken
 * to would like to hear. */
static void falls_draw(struct Frame* f){
  for (int k = 0; k < SPIKE_COUNT; ++k){
    if (falls[k] <= 0) continue;
    int t = SPIKE_FLY_TICKS - falls[k];
    int pos[3];
    int last[3];
    spike_arc(k, t, pos);
    int yaw = fx_atan2(SHELL_Y - spike_home[k][1], SHELL_X - spike_home[k][0]);
    int zone = region_zone(pos[0], pos[1], pos[2], pl.zone, 0);
    if (zone < 0) zone = pl.zone;
    struct FigureDraw* d = draw_figure(f, FIG_SUN_SPIKE, SUN_SPIKE_RISE, t, pos[0], pos[1], pos[2], yaw, zone);
    if (d){
      d->look = LOOK_GHOST;
      d->much = 200;
      d->tint = 120u << 1 | 250u << 11 | 190u << 21;
    }
    for (int i = 0; i < 3; ++i) last[i] = pos[i];
    for (int i = 1; i <= 7 && f->strokes < STROKES_MAX; ++i){
      spike_arc(k, t + i * 5, pos);
      struct Stroke* w = &f->stroke[f->strokes++];
      w->x0 = last[0];
      w->y0 = last[1];
      w->z0 = last[2] + CM(60);
      w->x1 = pos[0];
      w->y1 = pos[1];
      w->z1 = pos[2] + CM(60);
      w->size = 13;
      w->colour = (short)dimmed_colour(0xAEB, 16 - i * 2);
      w->over = 0;
      for (int q = 0; q < 3; ++q) last[q] = pos[q];
    }
  }
  if (!asked_at || !spike_lies(asked_spike)) return;
  int at[3];
  int fade = fx_min(fx_min(asked_at, ASKED_TICKS - asked_at), 15);
  /* Before it, on the side from which one looks. */
  int dx = pl.m.x - spike_home[asked_spike][0];
  int dy = pl.m.y - spike_home[asked_spike][1];
  int far = fx_max(fx_near_hypot(dx, dy), M(1));
  at[0] = spike_home[asked_spike][0] + fx_mul(fx_div(dx, far), CM(80));
  at[1] = spike_home[asked_spike][1] + fx_mul(fx_div(dy, far), CM(80));
  at[2] = spike_home[asked_spike][2] + CM(115);
  sign_draw(f, SIGN_BEFORE, at, g_eye_right, g_eye_up, CM(75), asked_at * 256 / ASKED_STROKE, dimmed_colour(g_sign[SIGN_BEFORE].colour, fade), 0);
  glim_add(f, at[0], at[1], at[2] - CM(80), M(5), g_sign[SIGN_BEFORE].r * fade / 20, g_sign[SIGN_BEFORE].g * fade / 20, g_sign[SIGN_BEFORE].b * fade / 20, pl.zone);
}

/* The gate to the north waits for the day. Round the window in it somebody has drawn five rays in
 * chalk, one for each spike: gold is what has come home. Spoken to, it shows what is missing. */
#define GATE_Y CM(3569)
#define GATE_WINDOW CM(1010)         /* the middle of the window, which is 1.3 m square */
static void gate_draw(struct Frame* f){
  int* own = region_own();
  if (gate_asked) gate_asked -= 1;
  if (own[WOOD_SHELL] == 2 || fx_abs(pl.m.x) > M(20) || pl.m.y < M(12) || pl.m.y > M(36) || pl.m.z < M(4)) return;
  for (int k = 0; k < SPIKE_COUNT; ++k){
    int home = own[WOOD_SPIKES] >> k & 1;
    int a = ANGLE_QUARTER + k * 13107;
    int c = fx_cos(a);
    int s = fx_sin(a);
    int colour = home ? 0x4CF : gate_asked ? dimmed_colour(0xEEE, 8 + fx_abs(gate_asked % 50 - 25) / 3) : 0x867;
    int px[3];
    int pz[3];
    /* A slim triangle that stands on the rim. */
    for (int i = 0; i < 3; ++i){
      int out = i == 1 ? CM(162) : CM(94);
      int aside = i == 1 ? 0 : i ? CM(13) : -CM(13);
      px[i] = BYDIR(out, c) - BYDIR(aside, s);
      pz[i] = GATE_WINDOW + BYDIR(out, s) + BYDIR(aside, c);
    }
    for (int i = 0; i < 3 && f->strokes < STROKES_MAX; ++i){
      struct Stroke* w = &f->stroke[f->strokes++];
      w->x0 = px[i];
      w->z0 = pz[i];
      w->x1 = px[(i + 1) % 3];
      w->z1 = pz[(i + 1) % 3];
      w->y0 = w->y1 = GATE_Y;
      w->size = home ? 11 : 7;
      w->colour = (short)colour;
      w->over = 0;
    }
    if (home) glow_add(f, BYDIR(CM(125), c), GATE_Y - CM(10), GATE_WINDOW + BYDIR(CM(125), s), 90, 0x135, GLOW_ROUND, 0);
  }
}

/* Update Wood music layers according to Day, location, and danger. */
static void update_music(void){
  int* own = region_own();
  if (g_ticks % 16) return;
  if (own[WOOD_SHELL] == 1){
    struct Beast* sun = beast_find(BEAST_SUN);
    if (sun && sun->mood < MOOD_CALM){
      int mask = sun->hp <= 33 ? (1 | 2 | 4) : sun->hp <= 66 ? (1 | 2) : 1;
      if (mask != last_layers){
        last_layers = mask;
        audio_layers(mask);
      }
    }
    return;
  }
  int mask = 1;
  if (own[WOOD_DAY]){
    mask = 1 | 16;                   /* layer 0 + layer 4: F major "sun stands" */
  } else {
    if (pl.m.y > -M(13)) mask |= 2;  /* past the Fence: wrong-time claps */
    if (pl.m.x < -M(20) || pl.m.z < 0) mask |= 4;  /* Moon Grove / Pond / Vault: shadows */
    for (int i = 0; i < BEASTS_MAX; ++i){
      struct Beast* b = &beasts[i];
      if (!b->kind || b->mood < MOOD_HUNT || b->mood >= MOOD_CALM) continue;
      if (beast_far(b) < M(16)){
        mask |= 8;
        break;
      }
    }
  }
  if (mask != last_layers){
    last_layers = mask;
    audio_layers(mask);
  }
}

/* Step flying spikes, shell assembly, ten-second night/day fades, swing motion, growing seeds, and music layers. */
void wood_tick(void){
  int* own = region_own();

  /* Guard SunShell against premature THING_RUIN mend before all five spikes are home. */
  if (shell_thing >= 0 && own[WOOD_SHELL] == 0 && spikes_done(own[WOOD_SPIKES]) < SPIKE_COUNT){
    if (items[shell_thing].p[0] == 1){
      items[shell_thing].p[0] = 0;
      items[shell_thing].timer = 0;
    }
  }

  /* Animate any spikes currently flying home to the Clearing shell. */
  for (int k = 0; k < SPIKE_COUNT; ++k){
    if (!spike_fly[k]) continue;
    int pos[3];
    spike_fly[k] += 1;
    spike_arc(k, spike_fly[k], pos);
    if (spike_fly[k] % 3 == 0){
      spark_new(pos[0], pos[1], pos[2], 0, 0, 400, 26, 10, 0x5FB, SPARK_LIGHT);
    }
    if (spike_fly[k] >= SPIKE_FLY_TICKS){
      spike_fly[k] = 0;
      sound_at(SFX_SUN_SPIKES, SHELL_X, SHELL_Y, SHELL_Z + M(2), 230);
      ring_burst(SHELL_X, SHELL_Y, SHELL_Z + M(2), 0x5FA, 600);
      spark_burst(SHELL_X, SHELL_Y, SHELL_Z + M(2), 0x5FA, 24, 3600, 5);
      if (spikes_done(own[WOOD_SPIKES]) >= SPIKE_COUNT){
        audio_moment(MOMENT_DOOR_FIRST, 0);
        g_quake = fx_max(g_quake, 14);
      }
    }
  }

  /* Shell coming together sequence (BEFORE cast with all 5 spikes home). */
  if (shell_seq > 0){
    shell_seq += 1;
    if (shell_seq % 4 == 0){
      int a = shell_seq * 3700;
      spark_new(SHELL_X + BYDIR(M(4), fx_cos(a)), SHELL_Y + BYDIR(M(4), fx_sin(a)),
                SHELL_Z + M(1), -BYDIR(900, fx_cos(a)), -BYDIR(900, fx_sin(a)), 1800, 34, 14, 0x5FB, SPARK_FLOAT);
    }
    if (shell_seq == 45){
      piece_show(shell_piece, 0);
      piece_show(shell_whole, 1);
      sound_at(SFX_BEFORE_MEND, SHELL_X, SHELL_Y, SHELL_Z + M(3), 240);
      g_quake = fx_max(g_quake, 16);
    }
    if (shell_seq >= 90){
      shell_seq = 0;
      own[WOOD_SHELL] = 1;
      piece_show(shell_piece, 0);
      piece_show(shell_whole, 0);
      ring_burst(SHELL_X, SHELL_Y, SHELL_Z + M(4), 0x4FE, 900);
      spark_burst(SHELL_X, SHELL_Y, SHELL_Z + M(4), 0x4FE, 40, 5200, 6);
      flare(SHELL_X, SHELL_Y, SHELL_Z + M(4), M(18), 160, 480, 220, 45, pl.zone);
      sound_at(SFX_SUN_OPEN, SHELL_X, SHELL_Y, SHELL_Z + M(4), 255);
      g_quake = fx_max(g_quake, 24);
      tell_named("TheSun", 1);
      audio_music(MUSIC_BOSS_SUN);
      last_layers = 1;
      audio_layers(1);
    }
  }

  /* Ten-second Night <-> Day light transition. */
  int want = own[WOOD_DAY] ? DAY_TICKS : 0;
  if (own[WOOD_DAY_LEVEL] != want){
    own[WOOD_DAY_LEVEL] = fx_toward(own[WOOD_DAY_LEVEL], want, 1);
  }
  apply_day_lights();

  /* Missing-spike hint timer. */
  if (hint_timer > 0) hint_timer -= 1;
  falls_tick();

  /* Swing decay. */
  if (own[WOOD_SWING] > 0){
    own[WOOD_SWING] -= 1;
    if (swing_thing >= 0 && own[WOOD_SWING] % 48 == 0){
      sound_at(SFX_TREE_SWAY, items[swing_thing].x, items[swing_thing].y, items[swing_thing].z + M(2), 110);
    }
  }

  /* Gentle emerald sparks around any actively growing seed. */
  if (g_ticks % 6 == 0){
    int n = fx_min(g_region.head->nthing, THINGS_MAX);
    for (int i = 0; i < n; ++i){
      if (g_region.things[i].kind != THING_SEED) continue;
      if (items[i].level > 0 && items[i].level < 256){
        spark_new(items[i].x, items[i].y, items[i].z + CM(40), 0, 0, 1400, 26, 12, 0x5F6, SPARK_FLOAT);
      }
    }
  }

  update_music();
}

/* Draw airborne spikes, fallen-spike beacons, shell rim sockets, missing-spike trails, and the ceiling sun. */
void wood_draw(struct Frame* f){
  int* own = region_own();

  /* Draw spikes currently flying home to the Clearing shell. */
  for (int k = 0; k < SPIKE_COUNT; ++k){
    if (!spike_fly[k]) continue;
    int pos[3];
    spike_arc(k, spike_fly[k], pos);
    int yaw = fx_atan2(SHELL_Y - spike_home[k][1], SHELL_X - spike_home[k][0]);
    int zone = region_zone(pos[0], pos[1], pos[2], pl.zone, 0);
    if (zone < 0) zone = pl.zone;
    draw_figure(f, FIG_SUN_SPIKE, SUN_SPIKE_RISE, spike_fly[k], pos[0], pos[1], pos[2], yaw, zone);
    glow_add(f, pos[0], pos[1], pos[2] + CM(50), 90, 0x5FB, GLOW_ROUND, 0);
    glim_add(f, pos[0], pos[1], pos[2], M(7), 120, 380, 180, zone);
  }

  /* Subtle pulsing emerald glow on remaining fallen spikes so they catch the eye from afar. */
  for (int k = 0; k < SPIKE_COUNT; ++k){
    if (spike_fig[k] < 0 || (own[WOOD_SPIKES] >> k & 1)) continue;
    int x = spike_home[k][0];
    int y = spike_home[k][1];
    int z = spike_home[k][2] + CM(90);
    if (fx_near_hypot(x - pl.m.x, y - pl.m.y) > M(36)) continue;
    int pulse = 55 + ((fx_sin(g_ticks * 700 + k * 11000) + 16384) >> 10);
    glow_add(f, x, y, z, pulse, 0x4E8, GLOW_ROUND, 0);
  }

  falls_draw(f);
  gate_draw(f);

  /* Five socket beacons around the broken SunShell rim: lit emerald-gold for returned spikes,
   * dim hollow amber for missing ones — tells progress 0..5 at a glance without any text. */
  if (own[WOOD_SHELL] == 0 && !shell_seq && fx_near_hypot(pl.m.x - SHELL_X, pl.m.y - SHELL_Y) < M(32)){
    for (int k = 0; k < SPIKE_COUNT; ++k){
      int ang = (k * 13107 + 6554) & ANGLE_MASK;
      int sx = SHELL_X + BYDIR(CM(460), fx_cos(ang));
      int sy = SHELL_Y + BYDIR(CM(460), fx_sin(ang));
      int sz = SHELL_Z + CM(220) + (k == 1 || k == 2 ? CM(80) : 0);
      if (own[WOOD_SPIKES] >> k & 1){
        int pulse = 52 + ((fx_sin(g_ticks * 650 + k * 9000) + 16384) >> 10);
        glow_add(f, sx, sy, sz, pulse, 0x5FE, GLOW_ROUND, 0);
      } else {
        glow_add(f, sx, sy, sz, 20, 0x246, GLOW_ROUND, 0);
      }
    }
  }

  /* Clear golden-emerald spark trail pointing toward a missing spike when SunShell answers early. */
  if (hint_timer > 0 && hint_spike >= 0 && hint_spike < SPIKE_COUNT){
    int tx = spike_home[hint_spike][0];
    int ty = spike_home[hint_spike][1];
    int dx = tx - SHELL_X;
    int dy = ty - SHELL_Y;
    int len = fx_max(fx_hypot(dx, dy), 1);
    for (int s = 1; s <= 6; ++s){
      int d = M(s * 2) + ((g_ticks * 400) & 32767);
      int gx = SHELL_X + fx_mul(fx_div(dx, len), d);
      int gy = SHELL_Y + fx_mul(fx_div(dy, len), d);
      int gz = SHELL_Z + M(2) + s * CM(42);
      glow_add(f, gx, gy, gz, 32, dimmed_colour(0x5FB, fx_min(hint_timer / 6, 15)), GLOW_ROUND, 0);
    }
  }

  /* Once the Sun has set, draw the small golden sun glowing peacefully under the Clearing dome. */
  if (own[WOOD_SHELL] == 2){
    int lv = fx_clamp(own[WOOD_DAY_LEVEL], 0, DAY_TICKS);
    int sz = SHELL_Z + M(4) + (CEIL_SUN_Z - (SHELL_Z + M(4))) * lv / DAY_TICKS;
    int bob = fx_sin(g_ticks * 320) >> 3;
    int zone = region_zone(SHELL_X, SHELL_Y, sz, pl.zone, 0);
    if (zone < 0) zone = pl.zone;
    struct FigureDraw* d = draw_figure(f, FIG_SUN, SUN_ASLEEP, g_ticks, SHELL_X, SHELL_Y, sz + bob, g_ticks * 90, zone);
    if (d){
      d->scale = 92;
      d->look = LOOK_TINTED;
      d->much = 248;
      d->tint = 500u << 1 | 360u << 11 | 40u << 21;
    }
    int k = 10 + lv * 6 / DAY_TICKS;
    glow_add(f, SHELL_X, SHELL_Y, sz + bob + CM(110), 320 + lv / 3, dimmed_colour(0x1BF, k), GLOW_ROUND, 0);
    glow_add(f, SHELL_X, SHELL_Y, sz + bob + CM(110), 130, dimmed_colour(0x7FF, k), GLOW_ROUND, 0);
    if (lv > 60){
      glim_add(f, SHELL_X, SHELL_Y, sz + bob, M(22), 380 * lv / DAY_TICKS, 280 * lv / DAY_TICKS, 100 * lv / DAY_TICKS, zone);
    }
  }
}

/* Handle signs cast on fallen spikes, the Clearing shell, the day gate, the ceiling sun, and the swing. */
int wood_sign(int sign, int x, int y, int z){
  int* own = region_own();

  /* 1. BEFORE sends any of the five fallen sun spikes flying home to the Clearing shell. */
  if (sign == SIGN_BEFORE){
    for (int k = 0; k < SPIKE_COUNT; ++k){
      if (spike_fig[k] < 0 || (own[WOOD_SPIKES] >> k & 1)) continue;
      if (fx_near_hypot(x - spike_home[k][0], y - spike_home[k][1]) < M(4) &&
          fx_abs(z - spike_home[k][2]) < M(4)){
        own[WOOD_SPIKES] |= 1 << k;
        thing_state(spike_fig[k], 1);
        items[spike_fig[k]].z = -M(500);
        if (spike_goal[k] >= 0) thing_state(spike_goal[k], 1);
        spike_fly[k] = 1;
        sound_at(SFX_BEFORE_MEND, spike_home[k][0], spike_home[k][1], spike_home[k][2], 230);
        audio_moment(MOMENT_SECRET, 0);
        spark_burst(spike_home[k][0], spike_home[k][1], spike_home[k][2] + CM(80), 0x5FB, 26, 3800, 5);
        /* Signal SunLogic only once all five spikes are home so HELLO guides to each remaining spike. */
        if (spikes_done(own[WOOD_SPIKES]) >= SPIKE_COUNT){
          for (int q = 0; q < SPIKE_COUNT; ++q) tell_named("SunLogic", 1);
        }
        save_write();
        return 1;
      }
    }

    /* BEFORE on the broken SunShell in the Clearing. */
    if (own[WOOD_SHELL] == 0 && !shell_seq &&
        fx_near_hypot(x - SHELL_X, y - SHELL_Y) < M(8) &&
        fx_abs(z - SHELL_Z) < M(6)){
      if (spikes_done(own[WOOD_SPIKES]) < SPIKE_COUNT){
        /* Cancel any partial ruin mend and hint toward the next missing spike. */
        if (shell_thing >= 0){
          items[shell_thing].p[0] = 0;
          items[shell_thing].timer = 0;
        }
        hint_spike = -1;
        for (int k = 0; k < SPIKE_COUNT; ++k){
          if (!(own[WOOD_SPIKES] >> k & 1)){
            hint_spike = k;
            break;
          }
        }
        hint_timer = 150;
        falls_begin();
        sound_at(SFX_SUN_OPEN, SHELL_X, SHELL_Y, SHELL_Z + M(2), 140);
        spark_burst(SHELL_X, SHELL_Y, SHELL_Z + M(2), 0x4E9, 16, 2600, 4);
        return 1;
      }
      /* All five spikes are home: bring the green shell together and wake TheSun! */
      shell_seq = 1;
      if (shell_thing >= 0){
        items[shell_thing].p[0] = 0;
        items[shell_thing].timer = 0;
      }
      sound_at(SFX_BEFORE_MEND, SHELL_X, SHELL_Y, SHELL_Z + M(2), 230);
      return 1;
    }
  }

  /* Any other word to a fallen spike: its fall once more, and it writes what would help. */
  if (sign != SIGN_BEFORE) for (int k = 0; k < SPIKE_COUNT; ++k){
    if (!spike_lies(k) || fx_near_hypot(x - spike_home[k][0], y - spike_home[k][1]) > M(3) || fx_abs(z - spike_home[k][2]) > M(4)) continue;
    if (!asked_at){
      asked_spike = k;
      asked_at = 1;
      sound_at(SFX_GLASS, spike_home[k][0], spike_home[k][1], spike_home[k][2], 210);
      if (!falls[k]) falls[k] = SPIKE_FLY_TICKS / 2;
    }
    return 1;
  }

  /* 1b. Whatever else is said to the SunShell before all 5 spikes are home: it rattles, the missing
   * ones fly out of it as they once did, and a trail points towards the first of them. */
  if (own[WOOD_SHELL] == 0 && !shell_seq && fx_near_hypot(x - SHELL_X, y - SHELL_Y) < M(7) && fx_abs(z - SHELL_Z) < M(6)){
    falls_begin();
    hint_spike = -1;
    for (int k = 0; k < SPIKE_COUNT; ++k){
      if (!(own[WOOD_SPIKES] >> k & 1)){
        hint_spike = k;
        break;
      }
    }
    hint_timer = 240;
    sound_at(SFX_SUN_OPEN, SHELL_X, SHELL_Y, SHELL_Z + M(2), 140);
    dust_burst(x, y, z, 0x567, 10, 1600);
    spark_burst(SHELL_X, SHELL_Y, SHELL_Z + M(2), 0x4E9, 14, 2400, 4);
    return 1;
  }

  /* 1c. Locked DayGateLeaf before Day: rattles with dust and sends a golden spark arc back to SunShell! */
  if (own[WOOD_SHELL] < 2 && (sign == SIGN_OPEN || sign == SIGN_PUSH || sign == SIGN_LIGHT || sign == SIGN_WAKE || sign == SIGN_FIRE || sign == SIGN_HELLO) &&
      fx_near_hypot(x - SHELL_X, y - M(36)) < M(4) && fx_abs(z - SHELL_Z) < M(5)){
    gate_asked = 200;
    sound_at(SFX_TREE_KNUCKLE, SHELL_X, M(36), SHELL_Z + M(2), 190);
    dust_burst(x, y, z, 0x567, 12, 1800);
    for (int s = 0; s < 6; ++s){
      spark_new(SHELL_X, M(35) - s * M(1), SHELL_Z + M(2) + s * CM(25), 0, -2400, 400, 32, 14, 0x3BF, SPARK_LIGHT);
    }
    return 1;
  }

  /* 2. Once the sun has set, LIGHT and DARK spoken to the ceiling sun switch Day and Night. */
  if (own[WOOD_SHELL] == 2 && (sign == SIGN_LIGHT || sign == SIGN_DARK)){
    int near_clearing = fx_near_hypot(pl.m.x - SHELL_X, pl.m.y - SHELL_Y) < M(18) && pl.m.z > M(5);
    int high_aim = fx_near_hypot(x - SHELL_X, y - SHELL_Y) < M(16) && z > M(12);
    if (near_clearing && high_aim){
      int to_day = sign == SIGN_LIGHT;
      if (own[WOOD_DAY] != to_day){
        own[WOOD_DAY] = to_day;
        shift_wood_folk(to_day);
        realm_light(to_day ? DAY_DARK : -1, to_day ? DAY_FOG : -1, DAY_TICKS);
        sound_at(to_day ? SFX_SUN_OPEN : SFX_SUN_SET, SHELL_X, SHELL_Y, CEIL_SUN_Z, 220);
        ring_burst(SHELL_X, SHELL_Y, CEIL_SUN_Z, to_day ? 0x3BF : 0xB64, 700);
        save_write();
      }
      return 1;
    }
  }

  /* 3. Swing in Swing Glade responds warmly to PUSH, WAKE, or HELLO. */
  if (swing_thing >= 0 && (sign == SIGN_PUSH || sign == SIGN_WAKE || sign == SIGN_HELLO)){
    if (fx_near_hypot(x - items[swing_thing].x, y - items[swing_thing].y) < M(4) &&
        fx_abs(z - items[swing_thing].z) < M(4)){
      own[WOOD_SWING] = 360;
      sound_at(SFX_TREE_SWAY, items[swing_thing].x, items[swing_thing].y, items[swing_thing].z + M(2), 180);
      spark_burst(items[swing_thing].x, items[swing_thing].y, items[swing_thing].z + M(1), 0x8EF, 10, 1800, 4);
      return 1;
    }
  }

  return 0;
}

/* Respond to SunWake and DaySwitch logic signals from region mechanisms. */
void wood_signal(int name, int on){
  int* own = region_own();
  if (!on) return;
  if (named(name, "SunWake") && own[WOOD_SHELL] == 0 && !shell_seq){
    if (spikes_done(own[WOOD_SPIKES]) >= SPIKE_COUNT){
      shell_seq = 1;
    } else if (shell_thing >= 0){
      items[shell_thing].state = 2;
      piece_show(shell_piece, 1);
      piece_show(shell_whole, 0);
    }
  } else if (named(name, "DaySwitch")){
    sun_resolved(own[WOOD_SUN_MODE] != 2);
  }
}

/* Trigger day resolution when the Sun is either calmed or defeated. */
void wood_beast(struct Beast* b, int what){
  if (b->kind == BEAST_SUN && (what == BEAST_CALMED || what == BEAST_DIED)){
    sun_resolved(what == BEAST_CALMED);
  }
}
