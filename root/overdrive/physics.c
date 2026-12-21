/*
 * OVERDRIVE 60 Hz Arcade Driving Physics, Power-Drift 3-Tier Boost,
 * Slipstream Drafting, 7-Car Competitive AI, 3D Particles & Expert Autopilot.
 */

#include "overdrive.h"

static const char* g_rival_names[MAX_RIVALS] = {
  "APEX-01", "VORTEX", "SOLARIS", "COBALT", "KITSUNE", "MIRAGE", "PHANTOM"
};

static unsigned g_rng = 0x5EED1234u;
static int next_rand(void) {
  g_rng = g_rng * 1664525u + 1013904223u;
  return (int)((g_rng >> 16) & 0x7FFF);
}

void set_popup(const char* text, unsigned char col, int ticks) {
  int i = 0;
  while (text[i] && i < 31) {
    g_popup.text[i] = text[i];
    ++i;
  }
  g_popup.text[i] = 0;
  g_popup.color = col;
  g_popup.timer = ticks;
}

/* Append an integer to a small string buffer (avoids printf/snprintf overhead). */
static int append_str(char* dst, int pos, const char* s) {
  while (*s && pos < 31) dst[pos++] = *s++;
  dst[pos] = 0;
  return pos;
}

static int append_int(char* dst, int pos, int val) {
  char tmp[12];
  int n = 0;
  if (val < 0) {
    if (pos < 31) dst[pos++] = '-';
    val = -val;
  }
  if (val == 0) {
    if (pos < 31) dst[pos++] = '0';
    dst[pos] = 0;
    return pos;
  }
  while (val > 0 && n < 11) {
    tmp[n++] = (char)('0' + (val % 10));
    val /= 10;
  }
  while (n > 0 && pos < 31) dst[pos++] = tmp[--n];
  dst[pos] = 0;
  return pos;
}

void spawn_particle(int kind, int x, int y, int z, int vx, int vy, int vz, int col, int life) {
  int i;
  for (i = 0; i < MAX_PARTICLES; ++i) {
    if (!g_scene.particles[i].active) {
      struct Particle* p = &g_scene.particles[i];
      p->active = 1;
      p->kind = (unsigned char)kind;
      p->col = (unsigned char)col;
      p->life = (unsigned char)life;
      p->x = x;
      p->y = y;
      p->z = z;
      p->vx = (short)vx;
      p->vy = (short)vy;
      p->vz = (short)vz;
      return;
    }
  }
}

/* Initialize a stage (track, player grid start, rival pack, ghost & timers). */
void race_init_stage(int biome, int mode, int car_class, int reset_score) {
  int i;
  struct PlayerCar* pl = &g_scene.player;

  g_biome = clamp_i(biome, 0, NUM_BIOMES - 1);
  g_mode = mode;
  track_generate(g_biome, mode);
  track_get_fork_targets(g_biome, &g_fork_left_biome, &g_fork_right_biome);

  /* Clear particles */
  for (i = 0; i < MAX_PARTICLES; ++i) g_scene.particles[i].active = 0;
  g_scene.particle_count = 0;
  g_scene.sky_scroll = 0;
  g_scene.flash_timer = 0;

  /* Reset player vehicle on starting grid */
  pl->z = 6 * SEG_LEN;
  pl->x = 0;
  pl->y = 0;
  pl->vy = 0;
  pl->speed = (mode == MODE_DEMO) ? 21500 : 0;
  pl->steer = 0;
  pl->yaw = 0;
  pl->roll = 0;
  pl->pitch = 0;
  pl->rpm = 2200;
  pl->gear = 1;
  pl->drift_dir = 0;
  pl->drift_timer = 0;
  pl->drift_tier = 0;
  pl->boost_timer = 0;
  pl->boost_tier = 0;
  pl->nitro = 500;       /* Start with half Nitro tank ready to roll! */
  pl->slipstream = 0;
  pl->shake = 0;
  pl->spin_timer = 0;
  pl->offroad = 0;
  pl->in_tunnel = 0;
  pl->fork_choice = 0;
  pl->car_class = clamp_i(car_class, 0, 2);
  pl->braking = 0;

  /* Configure laps, timers & rival pack per mode */
  g_lap = 1;
  g_total_laps = (mode == MODE_GP) ? 2 : 1;
  g_race_ticks = 0;
  g_go_timer = 0;
  g_rec_ghost_len = 0;
  g_popup.timer = 0;

  if (reset_score) {
    g_score = 0;
    g_near_misses = 0;
    g_max_drift_score = 0;
    g_stage_num = 1;
    g_gp_points = 0;
    g_ta_new_pb = 0;
    g_tour_route[0] = g_biome;
    g_tour_route[1] = -1;
    g_tour_route[2] = -1;
  }

  /* Generous arcade checkpoint timer (in 60 Hz ticks) */
  g_time_left = (mode == MODE_TOUR) ? (60 * 60) : (99 * 60);

  /* Spawn rivals (disabled in solo Time Attack) */
  if (mode == MODE_TIME_ATTACK) {
    for (i = 0; i < MAX_RIVALS; ++i) g_scene.rivals[i].active = 0;
    g_total_cars = 1;
    g_position = 1;
    g_scene.ghost_active = (g_save.ghost_len[g_biome] > 4);
    g_scene.ghost_z = pl->z;
    g_scene.ghost_x = 0;
    g_scene.ghost_yaw = 0;
  } else {
    g_scene.ghost_active = 0;
    g_total_cars = MAX_RIVALS + 1;
    g_position = g_total_cars;
    for (i = 0; i < MAX_RIVALS; ++i) {
      struct RivalCar* rv = &g_scene.rivals[i];
      int lane = ((i % 3) - 1) * 950;
      rv->active = 1;
      rv->z = pl->z + 2400 + i * 2400 + (mode == MODE_TOUR ? i * 2000 : 0);
      rv->x = lane;
      rv->target_x = lane;
      /* Spread rival skill levels so you have constant exhilarating overtakes! */
      rv->base_speed = 19000 + i * 1150 + g_stage_num * 450;
      if (mode == MODE_TOUR) rv->base_speed -= 1800;
      rv->speed = (mode == MODE_DEMO) ? rv->base_speed : 0;
      rv->yaw = 0;
      rv->roll = 0;
      rv->color_set = i;
      rv->model_id = (i == 0) ? 1 : 3;  /* Lead ace drives a Solaris F1! */
      rv->ai_timer = 30 + i * 17;
      rv->near_miss_cd = 0;
      rv->name = g_rival_names[i];
    }
  }

  /* Select biome's signature FM Radio track */
  g_radio_station = g_biomes[g_biome].default_song;
  audio_set_song(g_radio_station);
}

/* Advance from Stage Clear intermission into the chosen Grand Tour next biome with a fresh countdown! */
void race_start_next_stage(void) {
  struct PlayerCar* pl = &g_scene.player;
  int next_b = clamp_i(g_next_biome, 0, NUM_BIOMES - 1);
  if (g_stage_num < 3) {
    g_tour_route[g_stage_num] = next_b;
    g_stage_num++;
  }
  race_init_stage(next_b, MODE_TOUR, pl->car_class, 0);
  g_time_left = g_stage_saved_time;
  g_race_ticks = g_stage_saved_ticks;
  pl->nitro = g_stage_saved_nitro;
  g_state = STATE_COUNTDOWN;
  g_countdown = 180;
}

/* Expert AI Autopilot for Attract Mode & Demo Mode: apexes turns, power-drifts, dodges rivals! */
void autopilot_compute(int* out_accel, int* out_brake, int* out_steer, int* out_drift, int* out_nitro) {
  struct PlayerCar* pl = &g_scene.player;
  int total_z = g_seg_count * SEG_LEN;
  int wz = pl->z % total_z;
  int seg_idx, look_curve = 0, near_curve = 0;
  int target_x = 0;
  int i, r;
  int fork_gap;

  if (wz < 0) wz += total_z;
  seg_idx = wz / SEG_LEN;

  /* Look ahead 22 segments to read upcoming curves & Y-forks */
  for (i = 1; i <= 22; ++i) {
    int c = g_segs[(seg_idx + i) % g_seg_count].curve;
    look_curve += c;
    if (i <= 8) near_curve += c;
  }

  /* Aim for inside apex of upcoming bends, or pick a Y-fork branch */
  fork_gap = g_segs[(seg_idx + 12) % g_seg_count].fork_gap;
  if (fork_gap > 0) {
    int branch = ((g_race_ticks / 1800) & 1) ? 1 : -1;
    target_x = branch * (fork_gap + 100);
  } else {
    target_x = clamp_i(-look_curve * 2, -1200, 1200);
  }

  /* Steer toward any nearby boost pad! */
  for (i = 2; i <= 16; ++i) {
    unsigned char fl = g_segs[(seg_idx + i) % g_seg_count].flags;
    if (fl & SEG_F_BOOST_L) { target_x = -1200; break; }
    if (fl & SEG_F_BOOST_C) { target_x = 0; break; }
    if (fl & SEG_F_BOOST_R) { target_x = 1200; break; }
  }

  /* Smoothly dodge slower rivals directly ahead */
  for (r = 0; r < MAX_RIVALS; ++r) {
    struct RivalCar* rv = &g_scene.rivals[r];
    int dz;
    if (!rv->active) continue;
    dz = rv->z - pl->z;
    if (dz > 200 && dz < 4200 && abs_i(rv->x - target_x) < 750) {
      target_x = (rv->x > 0) ? -1150 : 1150;
    }
  }

  {
    int err = target_x - pl->x;
    int steer = clamp_i(err / 420, -1, 1);
    int sharp = abs_i(look_curve) > 480;

    *out_accel = 1;
    *out_brake = 0;
    *out_steer = steer;
    /* Initiate stylish golden/magenta Power Drifts through sweeping bends! */
    *out_drift = (sharp && pl->speed > 18000 && abs_i(near_curve) > 150) ? 1 : 0;
    /* Fire Nitro on straightaways when charged! */
    *out_nitro = (!sharp && pl->nitro >= 600 && pl->boost_timer == 0) ? 1 : 0;
  }
}

/* Spawn ambient weather particles for current biome. */
static void update_weather_particles(void) {
  int w = g_biomes[g_biome].weather;
  if (w == 2 && (g_race_ticks & 1) == 0) {
    /* Neon Metropolis rain streaks */
    spawn_particle(PART_WEATHER, next_rand() % VIEW_W, 10 + (next_rand() % 40),
                   0, -2, 7, 0, (next_rand() & 1) ? 62 : 93, 28);
  } else if (w == 3 && (g_race_ticks & 1) == 0) {
    /* Alpine Midnight falling snowflakes */
    spawn_particle(PART_WEATHER, next_rand() % VIEW_W, 8 + (next_rand() % 30),
                   0, (next_rand() % 3) - 1, 2, 0, 190, 60);
  } else if (w == 4 && (g_race_ticks % 3) == 0) {
    /* Volcanic Caldera rising glowing embers */
    spawn_particle(PART_WEATHER, next_rand() % VIEW_W, VIEW_H - 12,
                   0, (next_rand() % 3) - 1, -3, 0, 204, 48);
  }
}

/* Advance all 3D screen/world particles one tick. */
static void tick_particles(void) {
  int i, cnt = 0;
  for (i = 0; i < MAX_PARTICLES; ++i) {
    struct Particle* p = &g_scene.particles[i];
    if (!p->active) continue;
    p->x += p->vx;
    p->y += p->vy;
    if (p->kind == PART_SPARK) {
      p->vy += 1;  /* Gravity pulls sparks down to bounce off asphalt! */
      if (p->y > 224) {
        p->y = 224;
        p->vy = -(p->vy >> 1);
      }
    } else if (p->kind == PART_SMOKE) {
      p->y -= 1;
    } else if (p->kind == PART_FIREWK) {
      p->vy += 1;
    }
    if (p->life <= 1 || p->x < -8 || p->x > VIEW_W + 8 || p->y < -8 || p->y > VIEW_H + 8) {
      p->active = 0;
    } else {
      p->life--;
      cnt++;
    }
  }
  g_scene.particle_count = cnt;
}

/* Advance one 60 Hz tick of race physics, drifting, rivals, ghost, & checkpoints! */
void race_tick(int inp_accel, int inp_brake, int inp_steer, int inp_drift, int inp_nitro) {
  struct PlayerCar* pl = &g_scene.player;
  const struct CarSpec* spec = &g_car_specs[pl->car_class];
  int total_z = g_seg_count * SEG_LEN;
  int wz, seg_idx;
  struct Segment* seg;
  int max_spd, target_yaw, target_roll;
  int i;

  if (g_seg_count <= 0) return;
  g_race_ticks++;
  if (g_popup.timer > 0) g_popup.timer--;
  if (g_go_timer > 0) g_go_timer--;
  if (g_scene.flash_timer > 0) g_scene.flash_timer--;
  if (pl->shake > 0) pl->shake--;
  if (pl->spin_timer > 0) pl->spin_timer--;

  /* Handle 3-2-1-GO countdown freeze */
  if (g_state == STATE_COUNTDOWN) {
    int prev = g_countdown;
    g_countdown--;
    if (prev == 180 || prev == 120 || prev == 60) {
      audio_play_sfx(SFX_COUNTDOWN);
    }
    /* Let player rev engine on the starting grid! */
    if (inp_accel) {
      pl->rpm = clamp_i(pl->rpm + 260, 2200, 8800);
    } else {
      pl->rpm = clamp_i(pl->rpm - 180, 2000, 8800);
    }
    if (g_countdown <= 0) {
      g_state = STATE_RACE;
      g_race_ticks = 0;
      g_go_timer = 45;
      audio_play_sfx(SFX_GO);
      /* Perfect launch bonus if revving near sweet spot! */
      if (pl->rpm >= 6200 && pl->rpm <= 8200) {
        pl->boost_timer = 55;
        pl->boost_tier = 2;
        if (inp_accel) pl->speed = 7500;
        set_popup("PERFECT LAUNCH! +500", 0x3C, 75);
        g_score += 500;
        audio_play_sfx(SFX_BOOST);
      } else {
        set_popup("GO!! OVERDRIVE!", 0x1E, 45);
      }
    }
    tick_particles();
    return;
  }

  /* Current segment under player */
  wz = pl->z % total_z;
  if (wz < 0) wz += total_z;
  seg_idx = wz / SEG_LEN;
  seg = &g_segs[seg_idx];
  pl->in_tunnel = (seg->flags & SEG_F_TUNNEL) ? 1 : 0;
  pl->braking = inp_brake;

  /* 1. Manual Nitro Overdrive activation */
  if (inp_nitro && pl->nitro >= 250 && pl->boost_timer < 20) {
    pl->nitro -= 250;
    pl->boost_timer = 95;
    pl->boost_tier = 3;
    pl->shake = 10;
    g_scene.flash_timer = 8;
    audio_play_sfx(SFX_BOOST);
    set_popup("NITRO OVERDRIVE!", 0x1F, 60);
  }

  /* 2. Power Drift State Machine (3-Tier Boost Charge, 100x precision & offroad shoulder pause!) */
  if (inp_drift && pl->speed > 9000) {
    if (pl->drift_dir == 0 && inp_steer != 0 && !pl->offroad) {
      pl->drift_dir = inp_steer;
      pl->drift_timer = 0;
      pl->drift_tier = 0;
    }
    if (pl->drift_dir != 0 && !pl->offroad) {
      int prev_tier = pl->drift_tier;
      pl->drift_timer += spec->drift_charge + (abs_i(seg->curve) > 25 ? 100 : 0);
      if (pl->drift_timer >= 11500) pl->drift_tier = 3;
      else if (pl->drift_timer >= 6800) pl->drift_tier = 2;
      else if (pl->drift_timer >= 3000) pl->drift_tier = 1;

      if (pl->drift_tier > prev_tier) {
        if (pl->drift_tier == 1) audio_play_sfx(SFX_DRIFT_T1);
        else if (pl->drift_tier == 2) audio_play_sfx(SFX_DRIFT_T2);
        else audio_play_sfx(SFX_DRIFT_T3);
      }

      /* Paint dark tire skidmarks onto this track segment! */
      {
        int sx_slot = clamp_i(((pl->x + ROAD_HALF_W) * 16) / (ROAD_HALF_W * 2), 1, 14);
        seg->skid_l = (unsigned char)clamp_i(sx_slot - 1, 1, 14);
        seg->skid_r = (unsigned char)clamp_i(sx_slot + 1, 1, 14);
      }

      /* Emit crisp velocity-streak sparks & dithered smoke right from rear tire contact points! */
      {
        int spark_col = (pl->drift_tier >= 3) ? 94 : (pl->drift_tier == 2 ? 142 : (pl->drift_tier == 1 ? 62 : 124));
        int base_x = (VIEW_W >> 1) - (pl->drift_dir * 4);
        spawn_particle(PART_SPARK, base_x - 24 + (next_rand() % 6), 206, 0,
                       -pl->drift_dir * (3 + (next_rand() % 4)), -(1 + (next_rand() % 3)), 0, spark_col, 11);
        spawn_particle(PART_SPARK, base_x + 24 - (next_rand() % 6), 206, 0,
                       -pl->drift_dir * (3 + (next_rand() % 4)), -(1 + (next_rand() % 3)), 0, spark_col, 11);
        if ((g_race_ticks & 3) == 0) {
          spawn_particle(PART_SMOKE, base_x - pl->drift_dir * 20, 207, 0,
                         -pl->drift_dir * 2, -1, 0, 11, 14);
        }
      }
      g_score += 4 + pl->drift_tier * 3;
    }
  } else if (pl->drift_dir != 0) {
    /* Drift Released -> IGNITE CHARGED BOOST! */
    if (pl->drift_tier > 0) {
      int bonus = pl->drift_tier * 450 + (pl->drift_timer / 25);
      char msg[32];
      int p = 0;
      pl->boost_tier = pl->drift_tier;
      pl->boost_timer = 40 + pl->drift_tier * 28;
      pl->nitro = clamp_i(pl->nitro + pl->drift_tier * 130, 0, 1000);
      pl->shake = 4 + pl->drift_tier * 2;
      g_scene.flash_timer = 5;
      g_score += bonus;
      if (bonus > g_max_drift_score) g_max_drift_score = bonus;
      audio_play_sfx(SFX_BOOST);

      p = append_str(msg, p, pl->drift_tier >= 3 ? "OVERDRIVE DRIFT +" :
                             (pl->drift_tier == 2 ? "SUPER DRIFT +" : "DRIFT BOOST +"));
      append_int(msg, p, bonus);
      set_popup(msg, pl->drift_tier >= 3 ? 0xFF : (pl->drift_tier == 2 ? 0xFC : 0x1F), 65);
    }
    pl->drift_dir = 0;
    pl->drift_timer = 0;
    pl->drift_tier = 0;
  }

  /* 3. Speed, Acceleration, Slipstream & Boost Surge */
  max_spd = spec->max_speed;
  if (pl->boost_timer > 0) {
    pl->boost_timer--;
    max_spd += 2200 + pl->boost_tier * 1500;
  }
  if (pl->slipstream > 25) {
    max_spd += pl->slipstream * 24;
  }

  /* Offroad check (accounts for dual Y-fork geometry!) */
  {
    int dist_center;
    if (seg->fork_gap > 120) {
      int dl = abs_i(pl->x + seg->fork_gap);
      int dr = abs_i(pl->x - seg->fork_gap);
      dist_center = dl < dr ? dl : dr;
      pl->fork_choice = (pl->x >= 0) ? 1 : 0;
    } else {
      dist_center = abs_i(pl->x);
    }
    pl->offroad = (dist_center > ROAD_HALF_W + 180) ? 1 : 0;
    if (pl->offroad) {
      max_spd = (max_spd * 62) / 100;
    }
  }

  /* Pure player throttle control: never auto-drive when gas is released or brake is pressed! */
  if (inp_brake) {
    pl->boost_timer = 0;
    pl->speed -= 380;
  } else if (inp_accel) {
    int gain = spec->accel + (pl->boost_timer > 0 ? 180 : 0);
    /* Taper acceleration smoothly near top speed */
    if (pl->speed > (max_spd * 3) >> 2) gain = (gain * 3) >> 2;
    pl->speed += gain;
  } else {
    pl->speed -= 95; /* Immediate natural engine coasting drag */
  }
  if (pl->offroad && pl->speed > max_spd) {
    pl->speed -= 240;
  }
  if (pl->speed > max_spd) {
    pl->speed -= 140; /* Smoothly settle after boost ends */
  }
  pl->speed = clamp_i(pl->speed, 0, 36000);

  /* Check glowing Turbo Boost Pads on road! */
  if (seg->flags & (SEG_F_BOOST_L | SEG_F_BOOST_C | SEG_F_BOOST_R)) {
    int hit_pad = 0;
    if ((seg->flags & SEG_F_BOOST_L) && pl->x < -550 && pl->x > -1850) hit_pad = 1;
    if ((seg->flags & SEG_F_BOOST_C) && abs_i(pl->x) < 620) hit_pad = 1;
    if ((seg->flags & SEG_F_BOOST_R) && pl->x > 550 && pl->x < 1850) hit_pad = 1;
    if (hit_pad && pl->boost_timer < 40) {
      pl->boost_timer = 65;
      pl->boost_tier = 2;
      pl->speed += 2200;
      pl->nitro = clamp_i(pl->nitro + 120, 0, 1000);
      g_score += 300;
      audio_play_sfx(SFX_BOOST_PAD);
      set_popup("TURBO PAD! +300", 0x1F, 45);
    }
  }

  /* 4. Direct Player Steering, Balanced Corner Centrifugal Force & Controlled Drift Arc */
  {
    int target_s = inp_steer * 1024;
    int ds = target_s - pl->steer;
    if (abs_i(ds) <= 24) {
      pl->steer = target_s;
    } else if (target_s == 0 || (target_s > 0 && pl->steer < 0) || (target_s < 0 && pl->steer > 0)) {
      pl->steer += ds / 2; /* Instant crisp recenter or direction change */
    } else {
      pl->steer += ds / 3; /* Smooth, predictable turn-in */
    }
    if (pl->speed > 400) {
      int spd_frac = (pl->speed << 10) / 28500;
      int lat_move;
      if (pl->drift_dir != 0) {
        /* Pure player-directed drift: steer left -> go left, steer right -> go right, neutral -> hold line! */
        lat_move = (pl->steer * spec->grip * spd_frac * 5) >> 22;
      } else {
        lat_move = (pl->steer * spec->grip * spd_frac) >> 20;
      }
      pl->x += lat_move;
      /* Balanced outward corner centrifugal force (halved during matching drift so you carve apexes!) */
      {
        int cent = (seg->curve * spd_frac * spd_frac) >> 21;
        if (pl->drift_dir != 0 && ((pl->drift_dir > 0 && seg->curve > 0) || (pl->drift_dir < 0 && seg->curve < 0))) {
          cent = cent >> 1;
        }
        pl->x -= cent;
      }
    }
    /* Clamp maximum shoulder excursion */
    {
      int max_x = ROAD_HALF_W + 680 + seg->fork_gap;
      if (pl->x < -max_x) { pl->x = -max_x; pl->speed = (pl->speed * 92) / 100; }
      if (pl->x >  max_x) { pl->x =  max_x; pl->speed = (pl->speed * 92) / 100; }
    }
  }

  /* 5. Advance Forward Z, Update Sky Parallax & Hill Airtime */
  {
    int prev_z = pl->z;
    int dz = pl->speed / 128;
    pl->z += dz;
    g_scene.sky_scroll += (seg->curve * dz) / 1300;
    g_score += dz / 45;

    /* Exciting crest airtime when flying over steep drops at 200+ km/h! */
    {
      int h0 = track_interp_y(prev_z);
      int h1 = track_interp_y(pl->z);
      int dh = h1 - h0;
      if (pl->y == 0 && dh < -18 && pl->speed > 20000) {
        pl->vy = (-dh) + 22;
      }
      if (pl->y > 0 || pl->vy > 0) {
        pl->vy -= 14;
        pl->y += pl->vy;
        if (pl->y < 0) { pl->y = 0; pl->vy = 0; }
      }
    }

    /* Checkpoint half-way time extension (Grand Tour) */
    {
      int half_z = (g_seg_count >> 1) * SEG_LEN;
      if (g_mode == MODE_TOUR && prev_z < half_z && pl->z >= half_z) {
        g_time_left += 24 * 60;
        g_score += 1000;
        g_scene.flash_timer = 6;
        audio_play_sfx(SFX_CHECKPOINT);
        set_popup("CHECKPOINT! +24 SEC", 0xFC, 80);
      }
    }

    /* Stage / Lap completion check (monotonic z in GP preserves exact Lap 2 rank & pacing!) */
    if (g_mode == MODE_GP) {
      int new_lap = 1 + (pl->z / total_z);
      if (new_lap > g_lap) {
        if (new_lap <= g_total_laps) {
          g_lap = new_lap;
          g_score += 1500;
          audio_play_sfx(SFX_CHECKPOINT);
          set_popup(g_lap == g_total_laps ? "FINAL LAP!!" : "NEXT LAP!", 0xFC, 90);
        } else {
          pl->z = g_total_laps * total_z - SEG_LEN;
          g_state = STATE_RESULTS;
          audio_set_song(5);
          {
            int grade = (g_position == 1 || g_score >= 18000) ? 0 : (g_position <= 3 ? 1 : 2);
            records_submit_score(g_score, g_mode, pl->car_class, g_biome, grade);
          }
          for (i = 0; i < 24; ++i) {
            spawn_particle(PART_FIREWK, 80 + (next_rand() % 160), 40 + (next_rand() % 50), 0,
                           (next_rand() % 9) - 4, -(next_rand() % 6), 0,
                           (i & 1) ? 142 : ((i & 2) ? 62 : 94), 45);
          }
          return;
        }
      }
    } else if (pl->z >= total_z) {
      if (g_mode == MODE_DEMO) {
        /* Seamless continuous stage progression in Attract/Demo mode! */
        int next_b = (g_biome + 1) % NUM_BIOMES;
        race_init_stage(next_b, MODE_DEMO, (pl->car_class + 1) % 3, 0);
        return;
      } else {
        /* Stage Finished! */
        pl->z = total_z - SEG_LEN;
        if (g_mode == MODE_TOUR && g_stage_num < 3) {
          /* Pause cleanly on a Stage Clear intermission screen before launching the next biome! */
          g_next_biome = (pl->fork_choice == 0) ? g_fork_left_biome : g_fork_right_biome;
          g_stage_saved_time = g_time_left + 32 * 60;
          g_stage_saved_ticks = g_race_ticks;
          g_stage_saved_nitro = pl->nitro;
          g_score += 2500;
          pl->speed = 0;
          pl->drift_dir = 0;
          pl->drift_timer = 0;
          pl->drift_tier = 0;
          pl->boost_timer = 0;
          g_state = STATE_STAGE_DONE;
          audio_play_sfx(SFX_CHECKPOINT);
          for (i = 0; i < 18; ++i) {
            spawn_particle(PART_FIREWK, 80 + (next_rand() % 160), 40 + (next_rand() % 50), 0,
                           (next_rand() % 9) - 4, -(next_rand() % 6), 0,
                           (i & 1) ? 142 : 62, 40);
          }
          return;
        } else {
          /* Race / Tour / Time Attack Complete! */
          g_state = STATE_RESULTS;
          audio_set_song(5); /* Podium Victory Anthem! */
          /* Submit persistent score / Time Attack ghost to SD disk! */
          if (g_mode == MODE_TIME_ATTACK) {
            g_ta_new_pb = records_submit_time(g_biome, g_race_ticks, g_rec_ghost, g_rec_ghost_len);
          } else {
            int grade = (g_position == 1 || g_score >= 18000) ? 0 : (g_position <= 3 ? 1 : 2);
            records_submit_score(g_score, g_mode, pl->car_class, g_biome, grade);
          }
          /* Launch celebratory fireworks! */
          for (i = 0; i < 24; ++i) {
            spawn_particle(PART_FIREWK, 80 + (next_rand() % 160), 40 + (next_rand() % 50), 0,
                           (next_rand() % 9) - 4, -(next_rand() % 6), 0,
                           (i & 1) ? 142 : ((i & 2) ? 62 : 94), 45);
          }
          return;
        }
      }
    }
  }

  /* 6. Visual 3D Car Orientation (Yaw, Roll, Pitch) & 6-Gear RPM Transmission */
  {
    target_yaw = clamp_i((pl->drift_dir != 0 ? (pl->steer >> 6) : (pl->steer >> 5)) + (pl->drift_dir * 40), -68, 68);
    if (pl->spin_timer > 0) target_yaw += ((pl->spin_timer & 2) ? 36 : -36);
    {
      int dy = target_yaw - pl->yaw;
      if (abs_i(dy) <= 2) pl->yaw = target_yaw;
      else pl->yaw += dy / 3;
    }

    target_roll = clamp_i(-(pl->steer >> 7) - (pl->drift_dir * 5), -9, 9);
    {
      int dr = target_roll - pl->roll;
      if (abs_i(dr) <= 1) pl->roll = target_roll;
      else pl->roll += dr / 3;
    }

    {
      int h0 = g_segs[seg_idx].world_y;
      int h1 = g_segs[(seg_idx + 2) % g_seg_count].world_y;
      int target_pitch = clamp_i((h1 - h0) >> 3, -36, 36) + (pl->braking ? 14 : (pl->boost_timer > 0 ? -12 : 0));
      pl->pitch += (target_pitch - pl->pitch) / 3;
    }

    /* 6-Gear Transmission tuned for 0..305 km/h */
    {
      int g = 1 + (pl->speed / 4800);
      int g_min, g_span;
      if (g > 6) g = 6;
      pl->gear = g;
      g_min = (g - 1) * 4800;
      g_span = 5400;
      pl->rpm = 2600 + ((pl->speed - g_min) * 6800) / g_span;
      if (pl->boost_timer > 0) pl->rpm += 800;
      pl->rpm = clamp_i(pl->rpm, 2000, 9800);
    }
  }

  /* 7. Rival AI Update, Slipstream Drafting, Near-Miss & Bumper Collisions */
  {
    int rank = 1;
    int drafting_now = 0;

    for (i = 0; i < MAX_RIVALS; ++i) {
      struct RivalCar* rv = &g_scene.rivals[i];
      int dz, dx, target_spd;
      if (!rv->active) continue;
      if (rv->near_miss_cd > 0) rv->near_miss_cd--;

      /* Rubber-banded fair arcade pacing so pack battles stay exciting! */
      dz = rv->z - pl->z;
      target_spd = rv->base_speed;
      if (g_mode == MODE_GP) {
        if (dz > 18000) target_spd -= 2800;
        else if (dz < -14000) target_spd += 3400;
      }
      if (rv->speed < target_spd) rv->speed += 140;
      else if (rv->speed > target_spd) rv->speed -= 90;
      rv->z += rv->speed / 128;

      /* Smooth lane-changing & Y-Fork branch splitting! */
      {
        int r_wz = rv->z % total_z;
        int r_fg;
        if (r_wz < 0) r_wz += total_z;
        r_fg = g_segs[r_wz / SEG_LEN].fork_gap;
        if (r_fg > 120) {
          rv->target_x = ((i & 1) ? 1 : -1) * r_fg;
        } else {
          rv->ai_timer--;
          if (rv->ai_timer <= 0) {
            rv->ai_timer = 75 + (next_rand() % 90);
            rv->target_x = ((next_rand() % 3) - 1) * 950;
          }
        }
      }
      if (rv->x < rv->target_x - 24) { rv->x += 22; rv->yaw = 18; rv->roll = -8; }
      else if (rv->x > rv->target_x + 24) { rv->x -= 22; rv->yaw = -18; rv->roll = 8; }
      else { rv->yaw = (rv->yaw * 3) >> 2; rv->roll = (rv->roll * 3) >> 2; }

      /* Position tracking */
      if (rv->z > pl->z) rank++;

      /* Slipstream draft check */
      dx = abs_i(rv->x - pl->x);
      if (dz > 300 && dz < 2200 && dx < 540 && pl->speed > 11500) {
        drafting_now = 1;
      }

      /* Near-Miss detection when blasting past a rival cleanly! */
      if (abs_i(dz) < 260 && dx >= 580 && dx < 1050 && pl->speed > 15000 && rv->near_miss_cd == 0) {
        rv->near_miss_cd = 120;
        g_near_misses++;
        g_score += 250;
        pl->nitro = clamp_i(pl->nitro + 95, 0, 1000);
        audio_play_sfx(SFX_NEAR_MISS);
        set_popup("NEAR MISS! +250", 0x1F, 45);
      }

      /* Forgiving bumper-to-bumper collision with brief spin cooldown */
      if (pl->spin_timer == 0 && abs_i(dz) < 230 && dx < 560) {
        int push = (pl->x < rv->x) ? -280 : 280;
        pl->x += push;
        rv->x -= push;
        pl->speed = (pl->speed * 78) / 100;
        pl->shake = 12;
        pl->spin_timer = 14;
        audio_play_sfx(SFX_CRASH);
        for (int s = 0; s < 8; ++s) {
          spawn_particle(PART_SPARK, (VIEW_W >> 1) + (next_rand() % 40) - 20, 200, 0,
                         (next_rand() % 9) - 4, -(next_rand() % 6), 0, 142, 18);
        }
      }
    }

    if (g_mode != MODE_TIME_ATTACK) g_position = rank;

    if (drafting_now) {
      int prev_s = pl->slipstream;
      pl->slipstream = clamp_i(pl->slipstream + 3, 0, 100);
      pl->nitro = clamp_i(pl->nitro + 2, 0, 1000);
      if (prev_s < 50 && pl->slipstream >= 50) {
        g_score += 300;
        set_popup("SLIPSTREAM RUSH! +300", 0x3F, 50);
      }
    } else {
      pl->slipstream = clamp_i(pl->slipstream - 2, 0, 100);
    }
  }

  /* 8. Time Attack Ghost Recording & Playback (5 Hz = every 12 ticks) */
  if (g_mode == MODE_TIME_ATTACK) {
    if ((g_race_ticks % 12) == 0 && g_rec_ghost_len < MAX_GHOST_FRAMES) {
      g_rec_ghost[g_rec_ghost_len].z = pl->z;
      g_rec_ghost[g_rec_ghost_len].x = (short)pl->x;
      g_rec_ghost[g_rec_ghost_len].yaw = (short)pl->yaw;
      g_rec_ghost_len++;
    }
    if (g_scene.ghost_active) {
      int glen = g_save.ghost_len[g_biome];
      int idx = g_race_ticks / 12;
      int frac = g_race_ticks % 12;
      if (idx + 1 < glen) {
        struct GhostFrame* a = &g_save.ghosts[g_biome][idx];
        struct GhostFrame* b = &g_save.ghosts[g_biome][idx + 1];
        g_scene.ghost_z = a->z + ((b->z - a->z) * frac) / 12;
        g_scene.ghost_x = a->x + ((b->x - a->x) * frac) / 12;
        g_scene.ghost_yaw = a->yaw + ((b->yaw - a->yaw) * frac) / 12;
      } else {
        g_scene.ghost_active = 0;
      }
    }
  }

  /* 9. Grand Tour Checkpoint Countdown */
  if (g_mode == MODE_TOUR && g_state == STATE_RACE) {
    g_time_left--;
    if (g_time_left <= 0) {
      g_time_left = 0;
      g_state = STATE_RESULTS;
      records_submit_score(g_score, g_mode, pl->car_class, g_biome, 3);
      set_popup("TIME OVER!", 0xE0, 120);
      return;
    }
  }

  /* 10. Ambient weather & particle physics */
  update_weather_particles();
  tick_particles();
}
