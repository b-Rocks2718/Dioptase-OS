/* THE CITY: dynamic city life, Pass 3 meetings, post-duel patrol life, tram, helicopter, and mirror.
 *
 * Drives the interactive sights and meetings unique to the city:
 *   1. The Circles on Park Tower Roof: eight dark rooftop lamps around black tyre marks; drifting
 *      anywhere on the roof lights the first lamp almost by accident and each next lamp in turn;
 *      lighting all eight locks them on, opens the secret rooftop sky-ramp gate, and lights all the
 *      windows of the opposite dark tower in a giant glowing "7".
 *   2. The Last Bus on Signal Street: two old people with a suitcase wait under a warm lit stop
 *      shelter, looking up when we approach and sitting back; once the pass bus has been freed
 *      (met(MET_BUS)), the bus waits with its door open, boards them, pulls out into the night,
 *      and switches the stop light off permanently.
 *   3. Signal Street in Time: gantry 0's amber beacon pulses on the 120 BPM beat; flashing on the
 *      beat at the foot of Signal Street starts a green wave ahead of us all the way up, and at the
 *      sixth signal all the street's neon signs drop dark for a breath and sweep back from behind us.
 *   4. Later in the night (once Bram is beaten): Bram stands at his old Signal Street spot with his
 *      bonnet propped open and coffee cup on it, saluting and running his blue roof beacon when we
 *      flash; further up Signal Street one of his old roadblocks stands wide open with an attendant
 *      waving us through.
 *   5. Ongoing city life: six-storey answering house, oncoming three-car tunnel tram with flash
 *      bell, waving station attendants, pursuit helicopter with searchlight, and rear-view mirror. */
#include "../crt/string.h"
#include "region.h"
#include "night.h"
#include "radio.h"
#include "figures.h"
#include "icons.h"

#define SIG_COUNT 6
#define NEON_BANDS 6
#define HOUSE_FLOORS 6
#define CIRCLE_COUNT 8
#define SEVEN_TIERS 6
#define TRAM_CARS 3
#define TRAM_SPEED SPEED(19)
#define TRAM_CAR_GAP M(11)
#define TRAM_HALF CM(460)

#define STYLE_SIG_BEAT 48
#define STYLE_NEON_WAVE_0 80

/* Signal Street in Time state. */
static int sig_green[SIG_COUNT];     /* 1 once each Signal Street gantry has turned green */
static int sig_thing[SIG_COUNT];     /* thing index of each gantry's red light, or NONE */
static int sig_wave;                 /* 0 waiting for beat flash, 1 riding green wave, 2 neon finale */
static int sig_next;                 /* next gantry index to flip green during wave */
static int sig_finale;               /* beat counter during the blackout and neon return wave */
static int sig_miss;                 /* brief amber blink feedback after an off-beat flash */

/* Six-storey Signal Street answering house state. */
static int house_step;               /* 0..HOUSE_FLOORS: floors lit so far */
static int house_timer;              /* beats until the next floor switches on */

/* Park Tower Roof Circles state. */
static int circle_thing[CIRCLE_COUNT];
static int circle_lit[CIRCLE_COUNT]; /* remaining beats before an incomplete lamp dims out */
static int circles_done;             /* 1 once all eight lamps have been lit permanently */
static int circles_wave;             /* >0: beats since the giant "7" tower cascade began */
static int circles_tier;             /* 0..SEVEN_TIERS: lit tiers of the giant "7" so far */

/* The Last Bus state on Signal Street. */
static int bus_stop_thing;           /* thing index of bus_stop_light, or NONE */
static struct Spot bus_stop_spot;    /* road spot of the bus stop shelter */
static int bus_gone;                 /* 1 once the couple have boarded and left */
static int bus_waiting;              /* 1 when met(MET_BUS) && !bus_gone */
static int bus_scene;                /* 0 waiting for us, >0 boarding and departure timer */
static struct Car bus_car;           /* the arriving / departing pass bus */
static int couple_state;             /* 0 sit, 1 look up, 2 sit back */
static int couple_timer;

/* Post-duel Bram and open roadblock state. */
static int bram_thing;               /* thing index of rival bram on Signal_St.0, or NONE */
static struct Spot bram_spot;        /* where Bram parked on Signal_St.0 */
static int bram_salute;              /* beats left of salute, lamp blink, and blue roof beacon */
static int bram_bonnet_shown;        /* cached visibility of the raised bonnet gate */
static struct Spot open_rb_spot;     /* Signal Street spot of the open post-duel roadblock */

/* Tunnel tram, station attendants, and pursuit helicopter state. */
static int tram_edge;                /* edge index of Tram_Tunnel, or NONE */
static struct Car tram;              /* lead car of the three-car tunnel tram */
static int tram_bell;                /* beats left of bright headlamp flash after bell */
static int tram_active;              /* 1 when tram_edge exists */
static int st2_thing;                /* Station 2 & 3 indices for extra waving attendants */
static int st3_thing;
static int heli_x;                   /* pursuit helicopter world position, 16.16 m */
static int heli_y;
static int heli_z;
static int heli_active;
static int skirt_boards_open;        /* cached state of River_Skirt PART_SKIRT boards */
static int chev_phase;               /* 0..2: active chasing chevron style at avenue dead ends */
static int bridge_under_edge;        /* edge index of Bridge_under for overhead ship horn */
static int ship_hooted;              /* 1 once the overhead harbour ship has hooted on this pass */

/* Build a numbered thing name like "sig_red_3" without snprintf (bcc-safe). */
static void numbered_name(char* out, char* prefix, int n){
  while (*prefix) *out++ = *prefix++;
  *out++ = (char)('0' + (n % 10));
  *out = 0;
}

/* Return 1 when the player flashed this beat while facing within `max_m` metres of (tx, ty). */
static int flashed_at(int tx, int ty, int max_m){
  if (me.flash != 25) return 0;
  int dx = tx - me.car.lie.x;
  int dy = ty - me.car.lie.y;
  int far = M(max_m);
  if (fx_abs(dx) > far || fx_abs(dy) > far) return 0;
  int a[3];
  int r[3];
  lie_axes(&me.car.lie, me.car.at.yaw, a, r);
  int ahead = BYDIR(dx, a[0]) + BYDIR(dy, a[1]);
  int aside = BYDIR(dx, r[0]) + BYDIR(dy, r[1]);
  return ahead >= -M(6) && fx_abs(aside) <= ahead / 2 + M(16);
}

/* Place the tunnel tram at the far end of Tram_Tunnel heading towards the player. */
static void tram_reset(int from_far){
  if (tram_edge < 0) return;
  int len = edge_length(tram_edge);
  int start = from_far ? len - M(40) : M(40);
  car_place(&tram, tram_edge, start, from_far ? -CM(240) : CM(240), from_far);
  tram.v = TRAM_SPEED;
}

/* Widen atmospheric haze high on the south hillside and Lantern Hill so the sea of lights shines clearly. */
static void vista_haze_beat(void){
  int hr = night_hour();
  if (hr == HOUR_RAIN || hr == HOUR_SNOW) return;
  int base_near = hr == HOUR_DAY ? 60 : 24;
  int base_far = hr == HOUR_DAY ? 560 : 360;
  int z = me.car.lie.z;
  int want_near = base_near;
  int want_far = base_far;
  if (z > M(24)){
    int k = fx_clamp((z - M(24)) >> 10, 0, 56 * 64);
    want_near = base_near + (180 - base_near) * k / (56 * 64);
    want_far = base_far + (1850 - base_far) * k / (56 * 64);
  }
  g_hour.haze_near = want_near;
  g_hour.haze_far = want_far;
}

/* ---- Meeting 1: The Circles on Park Tower Roof ---- */

/* Initialise rooftop circle lamps and the opposite tower's giant glowing "7" from saved state. */
static void circles_open(void){
  char buf[24];
  circles_done = thing_open("circles_done");
  circles_wave = 0;
  circles_tier = circles_done ? SEVEN_TIERS : 0;
  for (int i = 0; i < CIRCLE_COUNT; ++i){
    numbered_name(buf, "circle_lamp_", i);
    circle_thing[i] = region_thing(buf);
    circle_lit[i] = circles_done ? 1 : 0;
    thing_tell(buf, circles_done ? 1 : 0);
  }
  for (int i = 0; i < SEVEN_TIERS; ++i){
    numbered_name(buf, "circles_seven_", i);
    thing_tell(buf, circles_done ? 1 : 0);
  }
  if (circles_done) thing_tell("circles_gate", 1);
}

/* Light rooftop circle lamps as the player drifts around Park_Roof; all eight open the gate and "7". */
static void circles_beat(void){
  char buf[24];
  /* Cascade the opposite dark tower's giant glowing "7" tiers from bottom to top once triggered. */
  if (circles_wave > 0 && circles_tier < SEVEN_TIERS){
    circles_wave += 1;
    if (circles_wave >= circles_tier * 12 + 4){
      numbered_name(buf, "circles_seven_", circles_tier);
      thing_tell(buf, 1);
      audio_effect(circles_tier == SEVEN_TIERS - 1 ? SFX_DUEL_WIN : SFX_TUBES, 210);
      circles_tier += 1;
    }
  }
  if (circles_done) return;

  int count_lit = 0;
  for (int i = 0; i < CIRCLE_COUNT; ++i){
    if (circle_lit[i] > 0){
      circle_lit[i] -= 1;
      if (circle_lit[i] == 0){
        numbered_name(buf, "circle_lamp_", i);
        thing_tell(buf, 0);
      } else count_lit += 1;
    }
  }

  /* Only check drifting while the car is up on the Park Tower rooftop deck (z > 30 m). */
  if (me.car.lie.z < M(30) || fx_abs(me.car.lie.x + M(505)) > M(64) || fx_abs(me.car.lie.y - M(230)) > M(64)) return;
  /* First lamp lights almost by accident on any brisk curve/slide; subsequent lamps reward clear drifting. */
  int sliding = me.car.slide || fx_abs(me.car.slip) > (count_lit == 0 ? DEGREES(4) : DEGREES(6))
                || (count_lit == 0 && me.car.v > SPEED(20) && fx_abs(me.car.wheel) > 90);
  if (!sliding || me.car.v < SPEED(10)) return;

  int best = -1;
  int best_d = M(44);
  for (int i = 0; i < CIRCLE_COUNT; ++i){
    if (circle_lit[i] > 0 || circle_thing[i] < 0) continue;
    struct Thing* t = &g_region.things[circle_thing[i]];
    int d = fx_near_hypot(FROM_UNITS(t->x) - me.car.lie.x, FROM_UNITS(t->y) - me.car.lie.y);
    if (d < best_d){
      best_d = d;
      best = i;
    }
  }
  if (best < 0) return;

  circle_lit[best] = 1600;
  numbered_name(buf, "circle_lamp_", best);
  thing_tell(buf, 1);
  /* Refresh timers on already-lit lamps so a steady drift around the circle never times out early. */
  count_lit = 0;
  for (int i = 0; i < CIRCLE_COUNT; ++i){
    if (circle_lit[i] > 0){
      if (circle_lit[i] < 1200) circle_lit[i] = 1200;
      count_lit += 1;
    }
  }
  audio_effect(count_lit == 1 ? SFX_FLASH_ANSWER : SFX_TUBES, 210);

  if (count_lit >= CIRCLE_COUNT){
    circles_done = 1;
    circles_wave = 1;
    circles_tier = 0;
    thing_tell("circles_done", 1);
    thing_tell("circles_gate", 1);
    audio_effect(SFX_SWITCH, 235);
    radio_tell("city_circles");
    me_mend();
    me.car.bar = 65536;
  }
}

/* Draw subtle cold pilot glints on dark circle lamps so the eight-lamp ring reads from afar. */
static void circles_draw(struct Frame* f){
  if (circles_done) return;
  for (int i = 0; i < CIRCLE_COUNT; ++i){
    if (circle_thing[i] < 0 || circle_lit[i] > 0) continue;
    struct Thing* t = &g_region.things[circle_thing[i]];
    int far = fx_near_hypot(FROM_UNITS(t->x) - me.car.lie.x, FROM_UNITS(t->y) - me.car.lie.y);
    if (far > M(170)) continue;
    int glint = (i == 0 && g_beats % 80 < 14) ? 62 : 34;
    glow_add(f, FROM_UNITS(t->x), FROM_UNITS(t->y), FROM_UNITS(t->z) + CM(490), glint, i == 0 ? 0x69C : 0x456, GLOW_ROUND, 0);
  }
}

/* ---- Meeting 2: The Last Bus on Signal Street ---- */

/* Initialise the Signal Street bus stop shelter, couple state, and arriving pass bus. */
static void bus_open(void){
  bus_stop_thing = region_thing("bus_stop_light");
  bus_gone = thing_open("last_bus_gone");
  bus_waiting = met(MET_BUS) && !bus_gone;
  bus_scene = 0;
  couple_state = 0;
  couple_timer = 0;
  if (bus_stop_thing >= 0){
    thing_spot(bus_stop_thing, &bus_stop_spot);
    bus_stop_spot.yaw = 0;
    thing_tell("bus_stop_light", bus_gone ? 0 : 1);
    if (bus_waiting){
      car_place(&bus_car, bus_stop_spot.edge, bus_stop_spot.along, CM(460), 0);
      bus_car.v = 0;
    }
  }
}

/* Animate the waiting couple looking up and sitting back, or boarding the freed pass bus. */
static void bus_beat(void){
  if (bus_stop_thing < 0 || bus_gone) return;
  int side;
  int gap = road_gap(&me.car.at, &bus_stop_spot, &side);
  int near = gap != ROAD_FAR && fx_abs(gap) < M(82);

  if (!bus_waiting){
    /* Check if met(MET_BUS) became active (rare mid-session) or animate the waiting couple. */
    if (met(MET_BUS)){
      bus_waiting = 1;
      car_place(&bus_car, bus_stop_spot.edge, bus_stop_spot.along, CM(460), 0);
      bus_car.v = 0;
      return;
    }
    if (couple_state == 0){
      if (near && gap > -M(12)){
        couple_state = 1;
        couple_timer = 0;
      }
    } else if (couple_state == 1){
      couple_timer += 1;
      if (couple_timer > 100 || (gap != ROAD_FAR && gap < -M(14)) || !near){
        couple_state = 2;
        couple_timer = 0;
      }
    } else {
      couple_timer += 1;
      if (couple_timer > 56){
        couple_state = 0;
        couple_timer = 0;
      }
    }
    return;
  }

  /* The pass bus has arrived and stands with its doors open; board the couple when we come close. */
  if (bus_scene == 0){
    if (near) bus_scene = 1;
    return;
  }
  bus_scene += 1;
  if (bus_scene == 55) audio_effect(SFX_BUS_DOOR, 235);
  if (bus_scene == 88){
    audio_effect(SFX_BUS_HORN, 235);
    thing_tell("bus_stop_light", 0);
    thing_tell("last_bus_gone", 1);
    radio_tell("city_bus");
  }
  if (bus_scene >= 88 && bus_scene < 360){
    bus_car.v = fx_toward(bus_car.v, SPEED(16), SPEED(1) / 3);
    bus_car.at.along += bus_car.v;
    bus_car.at.across = fx_toward(bus_car.at.across, CM(260), SPEED(2));
    if (road_cross(&bus_car.at) < 0) bus_scene = 360;
    else road_lie(&bus_car.lie, &bus_car.at);
  }
  if (bus_scene >= 360){
    bus_gone = 1;
    bus_waiting = 0;
  }
}

/* Draw the waiting couple on the shelter bench and, once met(MET_BUS), the warm lit pass bus. */
static void bus_draw(struct Frame* f){
  if (bus_stop_thing < 0 || bus_gone) return;
  struct Thing* t = &g_region.things[bus_stop_thing];
  int far = fx_near_hypot(FROM_UNITS(t->x) - me.car.lie.x, FROM_UNITS(t->y) - me.car.lie.y);
  if (far > M(210)) return;

  /* Couple sits on the shelter bench until the bus doors close at bus_scene == 55. */
  if (!bus_waiting || bus_scene < 55){
    struct Spot cs = bus_stop_spot;
    cs.across = CM(795);
    cs.over = CM(10);
    cs.yaw = ANGLE_QUARTER * 3;
    int pose;
    if (bus_waiting) pose = figure_pose(FIG_COUPLE, COUPLE_LOOK);
    else if (couple_state == 1) pose = figure_pose(FIG_COUPLE, COUPLE_LOOK);
    else if (couple_state == 2) pose = figure_pose(FIG_COUPLE, COUPLE_BACK);
    else pose = figure_wave(FIG_COUPLE, COUPLE_SIT, g_beats >> 5);
    road_draw(f, FIG_COUPLE, pose, &cs, 0);
  }

  /* Draw the waiting / departing bus with warm cabin light and blinking door-side indicator. */
  if (bus_waiting && bus_scene < 360){
    unsigned lamps = BUS_LAMP_CABIN | BUS_LAMP_HEAD_L | BUS_LAMP_HEAD_R | BUS_LAMP_TAIL_L
                   | BUS_LAMP_TAIL_R | BUS_LAMP_ROOF_TAIL_L | BUS_LAMP_ROOF_TAIL_R;
    if (bus_scene < 88 && (g_beats >> 4 & 1)) lamps |= BUS_LAMP_BLINK_FR | BUS_LAMP_BLINK_RR;
    struct FigureDraw* bd = car_draw(f, &bus_car, FIG_BUS, lamps, -1);
    if (bd) bd->shine = 130;
    if (bus_scene < 55){
      /* Warm pool of open-door light spilling onto the wet kerb between bus and couple. */
      int dx = bus_car.lie.x + BYDIR(CM(140), bus_car.lie.ahead[0]) + BYDIR(CM(155), bus_car.lie.right[0]);
      int dy = bus_car.lie.y + BYDIR(CM(140), bus_car.lie.ahead[1]) + BYDIR(CM(155), bus_car.lie.right[1]);
      glow_add(f, dx, dy, bus_car.lie.z + CM(110), 150, 0x8DF, GLOW_ROUND, 1);
    }
  }
}

/* ---- Meeting 3: Signal Street in Time ---- */

/* Return 0..29 beat phase at 120 BPM (synced to music when playing, g_beats otherwise). */
static int signal_beat_phase(void){
  int t = audio_music_time();
  if (t < 0) t = g_beats;
  return t % 30;
}

/* Reset all six Signal Street traffic lights to red and ensure all six neon bands burn. */
static void signals_reset(void){
  char buf[24];
  sig_wave = 0;
  sig_next = 0;
  sig_finale = 0;
  sig_miss = 0;
  for (int i = 0; i < SIG_COUNT; ++i){
    sig_green[i] = 0;
    numbered_name(buf, "sig_red_", i);
    thing_tell(buf, 1);
    numbered_name(buf, "sig_grn_", i);
    thing_tell(buf, 0);
  }
  for (int i = 0; i < NEON_BANDS; ++i){
    numbered_name(buf, "sig_neon_", i);
    thing_tell(buf, 1);
    g_style[STYLE_NEON_WAVE_0 + i] = 16;
  }
}

/* Pulse gantry 0 on the 120 BPM beat; a timed flash starts a green wave and a neon blackout wave. */
static void signals_beat(void){
  char buf[24];
  if (sig_thing[0] < 0) return;
  if (sig_miss > 0) sig_miss -= 1;

  int phase = signal_beat_phase();

  if (sig_wave == 0){
    /* Crisp rhythmic amber beacon at the foot of Signal Street. */
    g_style[STYLE_SIG_BEAT] = (phase < 7 || (sig_miss > 0 && (sig_miss >> 2 & 1))) ? 16 : 0;
    struct Thing* g0 = &g_region.things[sig_thing[0]];
    if (flashed_at(FROM_UNITS(g0->x), FROM_UNITS(g0->y), 165)){
      if (phase <= 9 || phase >= 21){
        /* Flashed on the beat: launch the green wave up Signal Street! */
        sig_wave = 1;
        sig_next = 1;
        sig_green[0] = 1;
        g_style[STYLE_SIG_BEAT] = 0;
        thing_tell("sig_red_0", 0);
        thing_tell("sig_grn_0", 1);
        audio_effect(SFX_SWITCH, 215);
        audio_effect(SFX_FLASH_ANSWER, 200);
      } else {
        /* Off-beat flash: brief double flicker hints to catch the rhythm. */
        sig_miss = 18;
      }
    }
    return;
  }

  g_style[STYLE_SIG_BEAT] = 0;

  if (sig_wave == 1){
    /* Flip each gantry green just ahead of us as we fly up Signal Street. */
    while (sig_next < SIG_COUNT && sig_thing[sig_next] >= 0){
      struct Thing* t = &g_region.things[sig_thing[sig_next]];
      int d = fx_abs(FROM_UNITS(t->x) - me.car.lie.x) + fx_abs(FROM_UNITS(t->y) - me.car.lie.y);
      if (d > M(130)) break;
      sig_green[sig_next] = 1;
      numbered_name(buf, "sig_red_", sig_next);
      thing_tell(buf, 0);
      numbered_name(buf, "sig_grn_", sig_next);
      thing_tell(buf, 1);
      audio_effect(SFX_FLASH_ANSWER, 185);
      sig_next += 1;
    }
    /* At the sixth green signal: launch the breath of darkness and return wave from behind us! */
    if (sig_next >= SIG_COUNT && sig_thing[SIG_COUNT - 1] >= 0){
      struct Thing* last = &g_region.things[sig_thing[SIG_COUNT - 1]];
      int d = fx_abs(FROM_UNITS(last->x) - me.car.lie.x) + fx_abs(FROM_UNITS(last->y) - me.car.lie.y);
      if (d < M(42) || me.car.lie.y > FROM_UNITS(last->y) - M(8)){
        sig_wave = 2;
        sig_finale = 0;
      }
    }
    /* If the player turned off Signal Street mid-wave, reset cleanly once far away. */
    if (sig_thing[2] >= 0){
      struct Thing* mid = &g_region.things[sig_thing[2]];
      if (fx_abs(FROM_UNITS(mid->x) - me.car.lie.x) + fx_abs(FROM_UNITS(mid->y) - me.car.lie.y) > M(480)) signals_reset();
    }
    return;
  }

  /* sig_wave == 2: all neon signs go dark for a breath, then sweep back from south to north! */
  sig_finale += 1;
  if (sig_finale == 1){
    for (int i = 0; i < NEON_BANDS; ++i){
      numbered_name(buf, "sig_neon_", i);
      thing_tell(buf, 0);
      g_style[STYLE_NEON_WAVE_0 + i] = 0;
    }
    audio_effect(SFX_SWITCH, 230);
  } else if (sig_finale >= 44 && sig_finale <= 44 + (NEON_BANDS - 1) * 12){
    int off = sig_finale - 44;
    if (off % 12 == 0){
      int band = off / 12;
      numbered_name(buf, "sig_neon_", band);
      thing_tell(buf, 1);
      g_style[STYLE_NEON_WAVE_0 + band] = 16;
      audio_effect(SFX_TUBES, 195);
    }
  } else if (sig_finale == 125){
    thing_tell("signal_wave_done", 1);
    audio_effect(SFX_FLASH_ANSWER, 210);
    radio_tell("city_signals");
  }
  /* Once we leave Signal Street after the finale, arm the street cleanly for the next run. */
  if (sig_finale > 180 && sig_thing[2] >= 0){
    struct Thing* mid = &g_region.things[sig_thing[2]];
    if (fx_abs(FROM_UNITS(mid->x) - me.car.lie.x) + fx_abs(FROM_UNITS(mid->y) - me.car.lie.y) > M(460)) signals_reset();
  }
}

/* Reinforce gantry 0's rhythmic amber beat pulse with a sharp crisp glow on the beat. */
static void signals_draw(struct Frame* f){
  if (sig_wave != 0 || sig_thing[0] < 0) return;
  int phase = signal_beat_phase();
  if (phase >= 7 && !(sig_miss > 0 && (sig_miss >> 2 & 1))) return;
  struct Thing* g0 = &g_region.things[sig_thing[0]];
  int far = fx_near_hypot(FROM_UNITS(g0->x) - me.car.lie.x, FROM_UNITS(g0->y) - me.car.lie.y);
  if (far > M(240)) return;
  glow_add(f, FROM_UNITS(g0->x), FROM_UNITS(g0->y), FROM_UNITS(g0->z) + CM(645), 145, sig_miss ? 0x35F : 0x4CF, GLOW_ROUND, 1);
}

/* ---- Later in the Night: Post-Duel Bram & Open Old Roadblock ---- */

/* Locate Bram's old Signal Street spot and an old roadblock spot further up Signal Street. */
static void post_bram_open(void){
  bram_thing = region_thing("bram");
  bram_salute = 0;
  bram_bonnet_shown = -1;
  if (bram_thing >= 0){
    thing_spot(bram_thing, &bram_spot);
    bram_spot.yaw = 0;
  }
  open_rb_spot.edge = region_edge("Signal_St.2");
  if (open_rb_spot.edge < 0) open_rb_spot.edge = bram_thing >= 0 ? bram_spot.edge : 0;
  open_rb_spot.along = M(195);
  open_rb_spot.across = 0;
  open_rb_spot.over = 0;
  open_rb_spot.yaw = 0;
}

/* Toggle Bram's raised bonnet gate and listen for a headlight salute once Bram is beaten. */
static void post_bram_beat(void){
  int beaten = ((st.rivals >> RIVAL_BRAM) & 1) && !rival_duel();
  if (beaten != bram_bonnet_shown){
    bram_bonnet_shown = beaten;
    /* bram_bonnet is a visual-only gate: open=1 hides it before the duel, open=0 reveals it after. */
    thing_tell("bram_bonnet", beaten ? 0 : 1);
  }
  if (bram_salute > 0) bram_salute -= 1;
  if (!beaten || bram_thing < 0) return;

  struct Thing* t = &g_region.things[bram_thing];
  if (flashed_at(FROM_UNITS(t->x), FROM_UNITS(t->y), 60)){
    bram_salute = 180;
    audio_effect(SFX_FLASH_ANSWER, 210);
    audio_effect(SFX_HORN_PATROL, 150);
    radio_tell("bram_after");
  }
}

/* Draw post-duel Bram with open bonnet, coffee cup, flash salute, and an open roadblock with attendant. */
static void post_bram_draw(struct Frame* f){
  int beaten = ((st.rivals >> RIVAL_BRAM) & 1) && !rival_duel();
  if (!beaten) return;

  if (bram_thing >= 0){
    struct Thing* t = &g_region.things[bram_thing];
    int far = fx_near_hypot(FROM_UNITS(t->x) - me.car.lie.x, FROM_UNITS(t->y) - me.car.lie.y);
    if (far < M(220) && in_sight(f, FROM_UNITS(t->x), FROM_UNITS(t->y), far)){
      struct Lie l;
      road_lie(&l, &bram_spot);
      unsigned lamps = BRAM_LAMP_TAIL_L | BRAM_LAMP_TAIL_R;
      if (bram_salute > 0){
        if ((bram_salute / 11 & 1) == 0) lamps |= BRAM_LAMP_HEAD_L | BRAM_LAMP_HEAD_R | BRAM_LAMP_FOG_L | BRAM_LAMP_FOG_R;
        lamps |= (bram_salute >> 3 & 1) ? BRAM_LAMP_BEACON_L : BRAM_LAMP_BEACON_R;
      }
      struct FigureDraw* bd = road_draw(f, FIG_BRAM, BRAM_STAND, &bram_spot, lamps);
      if (bd) bd->shine = 160;

      /* Blue roof beacon sweep for a moment after we flash. */
      if (bram_salute > 0){
        int ang = (g_beats * 620) & ANGLE_MASK;
        int ca = fx_cos(ang);
        int sa = fx_sin(ang);
        int bx = l.x - BYDIR(CM(24), l.ahead[0]) + BYDIR(CM(154), l.up[0]);
        int by = l.y - BYDIR(CM(24), l.ahead[1]) + BYDIR(CM(154), l.up[1]);
        int bz = l.z - BYDIR(CM(24), l.ahead[2]) + BYDIR(CM(154), l.up[2]);
        int rx = BYDIR(ca, l.ahead[0]) + BYDIR(sa, l.right[0]);
        int ry = BYDIR(ca, l.ahead[1]) + BYDIR(sa, l.right[1]);
        int rz = BYDIR(ca, l.ahead[2]) + BYDIR(sa, l.right[2]);
        int a[3];
        int b[3];
        a[0] = bx;
        a[1] = by;
        a[2] = bz;
        b[0] = bx + BYDIR(CM(360), rx);
        b[1] = by + BYDIR(CM(360), ry);
        b[2] = bz + BYDIR(CM(360), rz);
        stroke_add(f, a, b, 26, 0xF83);
        glow_add(f, bx, by, bz, 155, 0xF83, GLOW_ROUND, 1);
      }

      /* Paper coffee cup resting on the front fender beside the raised bonnet, with rising steam. */
      if (f->figures < DRAWN_FIGURES){
        struct FigureDraw* cup = &f->figure[f->figures++];
        int cx = l.x + BYDIR(CM(148), l.ahead[0]) + BYDIR(CM(64), l.right[0]) + BYDIR(CM(92), l.up[0]);
        int cy = l.y + BYDIR(CM(148), l.ahead[1]) + BYDIR(CM(64), l.right[1]) + BYDIR(CM(92), l.up[1]);
        int cz = l.z + BYDIR(CM(148), l.ahead[2]) + BYDIR(CM(64), l.right[2]) + BYDIR(CM(92), l.up[2]);
        cup->fig = FIG_TIN;
        cup->pose = cup->pose2 = TIN_STAND;
        cup->mix = 0;
        cup->x = cx;
        cup->y = cy;
        cup->z = cz;
        for (int j = 0; j < 3; ++j){
          cup->ahead[j] = (short)l.ahead[j];
          cup->right[j] = (short)l.right[j];
          cup->up[j] = (short)l.up[j];
        }
        cup->scale = 112;
        cup->light.r = cup->light.g = cup->light.b = 260;
        cup->paint = 0xEEF;
        cup->look = LOOK_PLAIN;
        cup->much = 0;
        cup->tint = 0;
        cup->shine = 40;
        cup->lamps = 0;
        cup->parts = 0;
        int sa[3];
        int sb[3];
        sa[0] = cx;
        sa[1] = cy;
        sa[2] = cz + CM(26);
        sb[0] = cx + BYDIR(CM(10), fx_sin(g_beats * 300));
        sb[1] = cy + BYDIR(CM(10), fx_cos(g_beats * 300));
        sb[2] = cz + CM(60);
        stroke_add(f, sa, sb, 7, 0x678);
      }

      /* Bram himself standing by the open bonnet, saluting when we flash. */
      struct Spot bs = bram_spot;
      bs.along += CM(175);
      bs.across -= CM(135);
      bs.yaw = ANGLE_HALF;
      int pose = bram_salute > 0
                 ? figure_pose(FIG_ATTENDANT, (bram_salute > 120 || (g_beats >> 4 & 1)) ? ATTENDANT_RAISE : ATTENDANT_WAVE)
                 : figure_pose(FIG_ATTENDANT, ATTENDANT_STAND);
      road_draw(f, FIG_ATTENDANT, pose, &bs, 0);
    }
  }

  /* One of Bram's old roadblocks further up Signal Street: barriers pulled wide open, attendant waves us through. */
  if (open_rb_spot.edge >= 0){
    struct Lie rl;
    road_lie(&rl, &open_rb_spot);
    int far = fx_near_hypot(rl.x - me.car.lie.x, rl.y - me.car.lie.y);
    if (far < M(200) && in_sight(f, rl.x, rl.y, far)){
      for (int sk = -1; sk <= 1; sk += 2){
        struct Spot bs = open_rb_spot;
        bs.across = sk * CM(560);
        bs.yaw = sk > 0 ? DEGREES(74) : -DEGREES(74);
        struct FigureDraw* d = road_draw(f, FIG_BARRIER, BARRIER_STAND, &bs, BARRIER_LAMP_LAMP);
        if (d) d->scale = 320;
        glow_add(f, rl.x + BYDIR(bs.across, rl.right[0]), rl.y + BYDIR(bs.across, rl.right[1]),
                 rl.z + CM(145), 115, 0x4CF, GLOW_ROUND, 1);
      }
      struct Spot as = open_rb_spot;
      as.along -= CM(180);
      as.across = CM(575);
      as.yaw = ANGLE_QUARTER * 3;
      int apose = far < M(90) ? figure_pose(FIG_ATTENDANT, g_beats >> 4 & 1 ? ATTENDANT_WAVE : ATTENDANT_RAISE) : 0;
      road_draw(f, FIG_ATTENDANT, apose, &as, 0);
    }
  }
}

/* ---- Ongoing City Life: Answering House, Tram, Stations, Helicopter, Mirror ---- */

/* One has come in: locate city edges and things and reset all transient city state. */
void city_open(void){
  char buf[24];
  house_step = 0;
  house_timer = 0;
  for (int i = 0; i < SIG_COUNT; ++i){
    numbered_name(buf, "sig_red_", i);
    sig_thing[i] = region_thing(buf);
  }
  signals_reset();
  for (int i = 0; i < HOUSE_FLOORS; ++i){
    numbered_name(buf, "house_fl_", i);
    thing_tell(buf, 0);
  }
  circles_open();
  bus_open();
  post_bram_open();
  post_bram_beat();

  tram_edge = region_edge("Tram_Tunnel");
  tram_active = tram_edge >= 0;
  tram_bell = 0;
  if (tram_active) tram_reset(1);
  bridge_under_edge = region_edge("Bridge_under");
  ship_hooted = 0;
  st2_thing = station_thing(2);
  st3_thing = station_thing(3);
  heli_x = me.car.lie.x;
  heli_y = me.car.lie.y;
  heli_z = me.car.lie.z + M(34);
  heli_active = 0;
  skirt_boards_open = -1;
  chev_phase = -1;
  {
    int has_skirt = (st.parts & PART_SKIRT) != 0;
    thing_tell("skirt_boards_w", has_skirt);
    thing_tell("skirt_boards_e", has_skirt);
    skirt_boards_open = has_skirt;
  }
  vista_haze_beat();
}

/* Light the six-storey house on Signal Street one floor at a time after being flashed. */
static void house_beat(void){
  char buf[24];
  if (house_step >= HOUSE_FLOORS) return;
  if (!thing_open("house_fl_trigger")) return;
  if (house_timer > 0){
    house_timer -= 1;
    return;
  }
  numbered_name(buf, "house_fl_", house_step);
  thing_tell(buf, 1);
  if (house_step > 0) audio_effect(SFX_FLASH_ANSWER, 150);
  house_step += 1;
  house_timer = 14;
}

/* Advance the oncoming tram along Tram_Tunnel, ring on flash, and collide with player or Bram. */
static void tram_beat(void){
  if (!tram_active) return;
  int back = fx_cos(tram.course) < 0;
  int len = edge_length(tram_edge);
  tram.at.along += back ? -TRAM_SPEED : TRAM_SPEED;
  if (tram.at.along < M(25)) tram_reset(0);
  else if (tram.at.along > len - M(25)) tram_reset(1);
  else road_lie(&tram.lie, &tram.at);
  tram.v = TRAM_SPEED;

  if (tram_bell) tram_bell -= 1;
  if (me.car.at.edge == tram_edge){
    int side;
    int gap = road_gap(&me.car.at, &tram.at, &side);
    if (gap != ROAD_FAR && fx_abs(gap) < M(160)){
      if (me.flash == 24){
        tram_bell = 36;
        audio_effect(SFX_STATION_BELL, 220);
        audio_effect(SFX_FLASH_ANSWER, 180);
      }
      int hard = cars_meet(&me.car, &tram, TRAM_HALF);
      if (hard > SPEED(14)){
        audio_effect(SFX_HIT, 235);
        me_hurt();
      } else if (hard && g_ticks % 8 == 0) audio_effect(SFX_HIT_LIGHT, 150);
    }
  }
  /* Bram can also be knocked into the tunnel wall by the tram. */
  if (rival_duel() && g_rival.who == RIVAL_BRAM && g_rival.car.at.edge == tram_edge){
    int hard = cars_meet(&g_rival.car, &tram, TRAM_HALF);
    if (hard > SPEED(12)){
      g_rival.car.stun = 50;
      audio_effect(SFX_HIT, 230);
      rival_lose();
    }
  }
}

/* Track the pursuit helicopter overhead and update siren and rotor ambient hums during Bram's chase. */
static void pursuit_beat(void){
  if (!rival_duel() || g_rival.who != RIVAL_BRAM){
    heli_active = 0;
    audio_hum(HUM_SIREN, 0);
    audio_hum(HUM_HELI, 0);
    return;
  }
  int quiet_ambush = g_rival.act == 7;
  int siren = 0;
  if (!quiet_ambush && g_rival.gap != ROAD_FAR){
    int dist_m = fx_abs(g_rival.gap) >> 16;
    siren = dist_m < 220 ? 235 - dist_m : 15;
  }
  audio_hum(HUM_SIREN, siren);

  int want_heli = rival_stage() >= 1 && !quiet_ambush && me.car.lie.sample->room != ROOM_TUNNEL && me.car.lie.sample->room != ROOM_HALL;
  heli_active = want_heli;
  audio_hum(HUM_HELI, want_heli ? 165 : 0);
  if (want_heli){
    int tx = me.car.lie.x + BYDIR(M(48), me.car.lie.ahead[0]) + (fx_sin(g_beats * 120) << 3);
    int ty = me.car.lie.y + BYDIR(M(48), me.car.lie.ahead[1]) + (fx_cos(g_beats * 120) << 3);
    int tz = me.car.lie.z + M(32);
    heli_x += (tx - heli_x) / 14;
    heli_y += (ty - heli_y) / 14;
    heli_z += (tz - heli_z) / 14;
  }
}

/* Update River_Skirt boards when PART_SKIRT changes and chase the three dead-end chevron styles. */
static void dead_ends_and_skirt_beat(void){
  int has_skirt = (st.parts & PART_SKIRT) != 0;
  if (has_skirt != skirt_boards_open){
    thing_tell("skirt_boards_w", has_skirt);
    thing_tell("skirt_boards_e", has_skirt);
    skirt_boards_open = has_skirt;
  }
  int p = (g_beats / 12) % 3;
  if (p != chev_phase){
    char buf[20];
    chev_phase = p;
    for (int i = 0; i < 3; ++i){
      numbered_name(buf, "turn_chev_", i);
      /* Keep two adjacent chevrons bright as the wave sweeps in the turn direction so the wall
       * reads unmistakably from 250+ m away on every beat. */
      thing_tell(buf, i == p || i == (p + 2) % 3 ? 1 : 0);
    }
  }
  /* Harbour ship hanging upside down overhead on Bridge_under hoots as we pass and answers flashes. */
  if (bridge_under_edge >= 0){
    if (me.car.at.edge == bridge_under_edge){
      if (!ship_hooted && me.car.at.along > M(115) && me.car.at.along < M(235)){
        ship_hooted = 1;
        audio_effect(SFX_SHIP_HELLO, 225);
      }
      if (me.flash == 24) audio_effect(SFX_SHIP_ANSWER, 220);
    } else ship_hooted = 0;
  }
}

/* Once a beat, after everybody has moved. */
void city_beat(void){
  vista_haze_beat();
  dead_ends_and_skirt_beat();
  circles_beat();
  bus_beat();
  signals_beat();
  post_bram_beat();
  house_beat();
  tram_beat();
  pursuit_beat();
  if (g_rival.who == RIVAL_BRAM && g_rival.phase == PHASE_WAITS && g_rival.gap != ROAD_FAR && fx_abs(g_rival.gap) < M(190)){
    radio_tell("bram_wait");
  }
  if (night_hour() == HOUR_LATE && g_beats > 180) radio_tell("city_late");
  if (g_beats % 16 == 0 && night_hour() == HOUR_DAY){
    int open = me.car.lie.sample->room != ROOM_TUNNEL && me.car.lie.sample->room != ROOM_HALL ? 1 : 0;
    audio_hum(HUM_CHILDREN, open * (me.car.v < SPEED(30) ? 95 : 30));
    audio_hum(HUM_BIRDS, open * 65);
  }
}

/* Draw the three-car lit tram and its headlamp beam when the player is near Tram_Tunnel. */
static void draw_tram(struct Frame* f){
  if (!tram_active) return;
  int far = fx_near_hypot(tram.lie.x - me.car.lie.x, tram.lie.y - me.car.lie.y);
  if (far > M(260)) return;
  int back = fx_cos(tram.course) < 0;
  for (int k = 0; k < TRAM_CARS; ++k){
    struct Car seg = tram;
    seg.at.along += back ? k * TRAM_CAR_GAP : -k * TRAM_CAR_GAP;
    if (seg.at.along < M(4) || seg.at.along > edge_length(tram_edge) - M(4)) continue;
    road_lie(&seg.lie, &seg.at);
    int fig = k == 0 ? FIG_LOCO : FIG_COACH;
    unsigned lamps = k == 0 ? (LOCO_LAMP_HEAD_C | LOCO_LAMP_HEAD_L | LOCO_LAMP_HEAD_R) : (COACH_LAMP_TAIL_L | COACH_LAMP_TAIL_R);
    struct FigureDraw* d = car_draw(f, &seg, fig, lamps, 0x39E);
    if (d) d->shine = 140;
    glow_add(f, seg.lie.x, seg.lie.y, seg.lie.z + CM(190), 85, 0x6CF, GLOW_ROUND, 1);
  }
  beam_add(f, &tram, 4, 0, tram_bell ? 88 : 54, tram_bell ? 0xFFFFFF : 0xFFE6A8);
}

/* Draw waving attendants at Stations 2 and 3 (Station 1's attendant is a named thing). */
static void draw_attendant(struct Frame* f, int st_idx, int side_off, int yaw_deg){
  if (st_idx < 0) return;
  struct Thing* t = &g_region.things[st_idx];
  /* Dark station attendant only steps out once the canopy is woken up. */
  if (t->p[1] && !thing_open(region_name(t->name))) return;
  int far = fx_near_hypot(FROM_UNITS(t->x) - me.car.lie.x, FROM_UNITS(t->y) - me.car.lie.y);
  if (far > M(150) || f->figures >= DRAWN_FIGURES) return;
  struct Spot s;
  struct Lie l;
  thing_spot(st_idx, &s);
  s.along += M(3);
  s.across += side_off;
  road_lie(&l, &s);
  if (!in_sight(f, l.x, l.y, far)) return;
  struct FigureDraw* d = &f->figure[f->figures++];
  int yaw = DEGREES(yaw_deg);
  d->fig = FIG_ATTENDANT;
  d->pose = d->pose2 = (short)(far < M(70) ? figure_pose(FIG_ATTENDANT, g_beats >> 4 & 1 ? ATTENDANT_WAVE : ATTENDANT_RAISE) : 0);
  d->mix = 0;
  d->x = l.x;
  d->y = l.y;
  d->z = l.z;
  d->ahead[0] = (short)fx_cos(yaw);
  d->ahead[1] = (short)fx_sin(yaw);
  d->ahead[2] = 0;
  d->right[0] = (short)fx_sin(yaw);
  d->right[1] = (short)-fx_cos(yaw);
  d->right[2] = 0;
  d->up[0] = d->up[1] = 0;
  d->up[2] = DIR_ONE;
  d->scale = 256;
  light_of_hour(&d->light, 160);
  d->paint = -1;
  d->look = LOOK_PLAIN;
  d->much = 0;
  d->tint = 0;
  d->shine = 60;
  d->lamps = 0xFFFFFFFF;
  d->parts = 0;
}

/* Draw the pursuit helicopter and its sweeping searchlight beam on the wet street ahead. */
static void draw_helicopter(struct Frame* f){
  if (!heli_active || f->figures >= DRAWN_FIGURES) return;
  struct FigureDraw* d = &f->figure[f->figures++];
  d->fig = FIG_HELICOPTER;
  d->pose = d->pose2 = HELICOPTER_PITCH_FWD;
  d->mix = 0;
  d->x = heli_x;
  d->y = heli_y;
  d->z = heli_z;
  for (int k = 0; k < 3; ++k){
    d->ahead[k] = (short)me.car.lie.ahead[k];
    d->right[k] = (short)me.car.lie.right[k];
    d->up[k] = (short)(k == 2 ? DIR_ONE : 0);
  }
  d->scale = 300;
  light_of_hour(&d->light, 80);
  d->paint = -1;
  d->look = LOOK_PLAIN;
  d->much = 0;
  d->tint = 0;
  d->shine = 160;
  d->lamps = HELICOPTER_LAMP_SEARCHLIGHT | HELICOPTER_LAMP_TAIL | (g_beats >> 3 & 1 ? HELICOPTER_LAMP_BEACON : 0);
  d->parts = 0;

  /* Sweeping white searchlight cone down onto the road ahead of us. */
  int sweep = fx_sin(g_beats * 340) * 6;
  struct Spot aim = me.car.at;
  int back = fx_cos(me.car.course) < 0;
  aim.along += back ? -M(32) : M(32);
  aim.across = fx_clamp(sweep, -M(5), M(5));
  road_cross(&aim);
  struct Lie hit;
  road_lie(&hit, &aim);
  int a[3];
  int b[3];
  a[0] = heli_x;
  a[1] = heli_y;
  a[2] = heli_z - M(1);
  b[0] = hit.x;
  b[1] = hit.y;
  b[2] = hit.z + CM(30);
  stroke_add(f, a, b, 34, 0x678);
  glow_add(f, hit.x, hit.y, hit.z + CM(30), 210, 0xCDF, GLOW_ROUND, 1);
  glow_add(f, heli_x, heli_y, heli_z - CM(80), 90, 0xFFF, GLOW_ROUND, 0);
}

/* Enable the engine's real 3D rear-view mirror at the top of the frame whenever Bram is behind us. */
static void draw_mirror(struct Frame* f){
  struct Rival* r = &g_rival;
  if (me.scene || me.back || !rival_duel() || r->who != RIVAL_BRAM) return;
  if (r->gap == ROAD_FAR || r->gap <= -M(4) || r->gap > M(180)) return;
  struct Car* c = &me.car;
  int a[3];
  int rt[3];
  int u[3];
  car_axes(c, a, rt, u);
  f->mirror.on = 1;
  f->mirror.first = me.view != CAMERA_BONNET ? 1 : 0;
  f->mirror.eye.x = c->lie.x - BYDIR(CM(230), a[0]) + BYDIR(CM(145), u[0]);
  f->mirror.eye.y = c->lie.y - BYDIR(CM(230), a[1]) + BYDIR(CM(145), u[1]);
  f->mirror.eye.z = c->lie.z - BYDIR(CM(230), a[2]) + BYDIR(CM(145), u[2]);
  for (int k = 0; k < 3; ++k){
    f->mirror.eye.ahead[k] = (short)-a[k];
    f->mirror.eye.right[k] = (short)-rt[k];
    f->mirror.eye.up[k] = (short)u[k];
  }
  f->mirror.eye.focal = MIRROR_FOCAL;
  f->mirror.eye.edge = c->at.edge;
  f->mirror.eye.along = c->at.along;
  hud_icon(f, ICON_MIRROR, 104, 20, 0);
}

/* Figures, glows and strokes of our own for a picture. */
void city_draw(struct Frame* f){
  circles_draw(f);
  bus_draw(f);
  signals_draw(f);
  post_bram_draw(f);
  draw_tram(f);
  draw_attendant(f, st2_thing, CM(580), 180);
  draw_attendant(f, st3_thing, -CM(620), 0);
  draw_helicopter(f);
  draw_mirror(f);
}
