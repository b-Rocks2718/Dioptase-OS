/* The Sea That Was Told. The tide lifts and lowers the waves, the water
 * and the stone ship together over six seconds, carrying anyone who stands
 * on them; the ship sails between its four moorings from the wheel; the
 * inverted lighthouse sweeps its beam across the cavern once its lantern
 * burns; and a light inside the great fish's belly brings the player back
 * into the basin. */
#include "realm.h"
#include "minds.h"

/* Saved region slots in region_own() (zeroed on a fresh game). */
#define SEA_TIDE 0                   /* target tide level: -1 low, 0 mid, 1 high */
#define SEA_TIDE_U 1                 /* current vertical tide shift in units (-1024..1024) */
#define SEA_SHIP_STOP 2              /* current ship mooring index (0..3) */
#define SEA_SHIP_GOAL 3              /* target ship mooring index (0..3) */
#define SEA_SHIP_X 4                 /* ship horizontal shift X in units */
#define SEA_SHIP_Y 5                 /* ship horizontal shift Y in units */
#define SEA_LIGHTHOUSE 6             /* 1 once the lighthouse lantern is lit */
#define SEA_MIRRORS 7                /* 1 while the clockwork wheel drives the mirrors */
#define SEA_BEAM_YAW 8               /* current lantern beam yaw (0..65535) */
#define SEA_BOSS 9                   /* 0 sea patrol, 1 basin fight, 2 defeated, 3 calmed */
#define SEA_BELLY 10                 /* 1 while player is inside Fish_Belly */
#define SEA_RET_X 11                 /* return X in units when leaving Fish_Belly */
#define SEA_RET_Y 12                 /* return Y in units when leaving Fish_Belly */
#define SEA_RET_Z 13                 /* return Z in units when leaving Fish_Belly */
#define SEA_COUGH 14                 /* set to 1 when LIGHT inside belly coughs the player out */

#define TIDE_STEP 1024               /* 4.0 m per tide level, in units (256 u/m) */
#define TIDE_SHIFT_SCALE 16          /* sub-unit fixed-point scale for ~6 s per level */
#define TIDE_RATE 45                 /* 45/16 u/tick -> 364 ticks (~6.1 s) per level */
#define WAVE_SLOTS 7
#define SHIP_STOPS 4
#define SHIP_SPEED 14                /* ~3.3 m/s sailing speed in units/tick */
#define BEAM_STEP 92                 /* ~11.8 s per full lantern sweep */

static int* sea;
static int tide_fp;
static int wave_p[WAVE_SLOTS];
static int sea_water_p;
static int basin_water_p;
static int ship_p;
static int mirror_p[3];
static int beam_p;

static int tide_stone_t[3];
static int ship_wheel_t;
static int ship_scene_t;
static int ship_stop_t[SHIP_STOPS];
static int lamp_t;

static int ship_home_x;
static int ship_home_y;
static int wheel_home_x;
static int wheel_home_y;
static int wheel_home_z;
static int scene_home_x;
static int scene_home_y;
static int scene_home_z;

static int ship_fp_x;
static int ship_fp_y;
static int ship_moving;
static int music_mode;               /* 0 sea, 1 boss */

/* Apply the current tide height and ship offset to every moving piece of the sea. */
static void apply_sea_pieces(void){
  int tz = sea[SEA_TIDE_U];
  for (int i = 0; i < WAVE_SLOTS; ++i)
    if (wave_p[i] >= 0) piece_shift(wave_p[i], 0, 0, tz);
  if (sea_water_p >= 0) piece_shift(sea_water_p, 0, 0, tz);
  if (basin_water_p >= 0) piece_shift(basin_water_p, 0, 0, tz);
  if (ship_p >= 0) piece_shift(ship_p, sea[SEA_SHIP_X], sea[SEA_SHIP_Y], tz);
  if (ship_wheel_t >= 0){
    items[ship_wheel_t].x = wheel_home_x + FROM_UNITS(sea[SEA_SHIP_X]);
    items[ship_wheel_t].y = wheel_home_y + FROM_UNITS(sea[SEA_SHIP_Y]);
    items[ship_wheel_t].z = wheel_home_z + FROM_UNITS(tz);
  }
  if (ship_scene_t >= 0){
    items[ship_scene_t].x = scene_home_x + FROM_UNITS(sea[SEA_SHIP_X]);
    items[ship_scene_t].y = scene_home_y + FROM_UNITS(sea[SEA_SHIP_Y]);
    items[ship_scene_t].z = scene_home_z + FROM_UNITS(tz);
  }
}

/* Update the rotating lighthouse mirrors and beam piece for the current yaw. */
static void apply_lighthouse(void){
  int yaw = sea[SEA_BEAM_YAW] & ANGLE_MASK;
  for (int i = 0; i < 3; ++i)
    if (mirror_p[i] >= 0) piece_turn(mirror_p[i], yaw);
  if (beam_p >= 0){
    piece_show(beam_p, sea[SEA_LIGHTHOUSE] != 0);
    if (sea[SEA_LIGHTHOUSE]) piece_turn(beam_p, yaw);
  }
}

/* Keep the Sea music and its layers matched to the lighthouse and the great fish. */
static void sync_music(void){
  struct Beast* bf = beast_find(BEAST_BIGFISH);
  if (sea[SEA_BOSS] == 1 && bf && bf->mood != MOOD_CALM && bf->mood != MOOD_DEAD){
    if (music_mode != 1){
      audio_music(MUSIC_BOSS_FISH);
      music_mode = 1;
    }
    int stage = bf->hp <= 34 ? 7 : bf->hp <= 67 ? 3 : 1;
    audio_layers(stage);
    return;
  }
  if (music_mode != 0){
    audio_music(MUSIC_SEA);
    music_mode = 0;
  }
  if (sea[SEA_BOSS] >= 2) audio_layers(11);
  else if (sea[SEA_LIGHTHOUSE]) audio_layers(3);
  else audio_layers(1);
}

/* Begin a tide shift one level up (dir > 0) or down (dir < 0), if not already at the limit. */
static int shift_tide(int dir, int x, int y, int z){
  int next = fx_clamp(sea[SEA_TIDE] + dir, -1, 1);
  if (next == sea[SEA_TIDE]) return 0;
  sea[SEA_TIDE] = next;
  tell_named("Goal_Tide", 1);
  sound_at(SFX_GREAT_QUAKE, x, y, z, 210);
  sound_at(SFX_STEP_WATER, x, y, z, 220);
  flare(x, y, z + CM(80), M(10), 80, 220, 240, 36, pl.zone);
  ring_burst(x, y, z + CM(60), 0x8EF, 420);
  g_quake = fx_max(g_quake, 14);
  return 1;
}

/* Start sailing the stone ship to the next or previous mooring waypoint. */
static int sail_ship(int step){
  int next = (sea[SEA_SHIP_GOAL] + step + SHIP_STOPS) % SHIP_STOPS;
  if (ship_stop_t[next] < 0) return 0;
  sea[SEA_SHIP_GOAL] = next;
  ship_moving = 1;
  tell_named("Goal_Ship", 1);
  if (ship_wheel_t >= 0){
    sound_at(SFX_LIFT_START, items[ship_wheel_t].x, items[ship_wheel_t].y, items[ship_wheel_t].z, 210);
    ring_burst(items[ship_wheel_t].x, items[ship_wheel_t].y, items[ship_wheel_t].z, 0x7DF, 260);
  }
  return 1;
}

/* Eject the player from Fish_Belly back into Deep_Basin; cough=1 deals belly damage to the fish. */
static void leave_belly(int cough){
  int rx = sea[SEA_RET_X] ? FROM_UNITS(sea[SEA_RET_X]) : M(11);
  int ry = sea[SEA_RET_Y] ? FROM_UNITS(sea[SEA_RET_Y]) : M(56);
  int rz = sea[SEA_RET_Z] ? FROM_UNITS(sea[SEA_RET_Z]) : CM(20);
  sea[SEA_BELLY] = 0;
  if (cough) sea[SEA_COUGH] = 1;
  player_place(rx, ry, rz, ANGLE_QUARTER);
  pl.m.vz = cough ? 5200 : 2400;
  pl.m.ground = 0;
  pl.safe = 90;
  g_quake = fx_max(g_quake, cough ? 22 : 10);
  sound_at(cough ? SFX_BIGFISH_HURT : SFX_BIGFISH_OPEN, rx, ry, rz, 240);
  flare(rx, ry, rz + M(1), M(10), 220, 260, 200, 40, pl.zone);
}

/* Locate pieces and things for the Sea and restore saved tide, ship, and lighthouse states. */
void sea_begin(void){
  sea = region_own();
  char wname[12] = "Sea_Wave_1";
  for (int i = 0; i < WAVE_SLOTS; ++i){
    wname[9] = (char)('1' + i);
    wave_p[i] = region_piece(wname);
  }
  sea_water_p = region_piece("Sea_Water");
  basin_water_p = region_piece("Basin_Water");
  ship_p = region_piece("Ship");
  mirror_p[0] = region_piece("Mirror_1");
  mirror_p[1] = region_piece("Mirror_2");
  mirror_p[2] = region_piece("Mirror_3");
  beam_p = region_piece("Lighthouse_Beam");

  tide_stone_t[0] = thing_named("Tide_Sign");
  tide_stone_t[1] = thing_named("Tide_Sign_Coral");
  tide_stone_t[2] = thing_named("Tide_Sign_Basin");
  ship_wheel_t = thing_named("Ship_Wheel");
  ship_scene_t = thing_named("Scene_Ship_Bow");
  lamp_t = thing_named("Lighthouse_Lamp");

  char sname[14] = "Ship_Stop_0";
  for (int i = 0; i < SHIP_STOPS; ++i){
    sname[10] = (char)('0' + i);
    ship_stop_t[i] = thing_named(sname);
  }
  if (ship_stop_t[0] >= 0){
    ship_home_x = g_region.things[ship_stop_t[0]].x;
    ship_home_y = g_region.things[ship_stop_t[0]].y;
  } else {
    ship_home_x = -1997;
    ship_home_y = 1331;
  }
  if (ship_wheel_t >= 0){
    wheel_home_x = items[ship_wheel_t].x;
    wheel_home_y = items[ship_wheel_t].y;
    wheel_home_z = items[ship_wheel_t].z;
  }
  if (ship_scene_t >= 0){
    scene_home_x = items[ship_scene_t].x;
    scene_home_y = items[ship_scene_t].y;
    scene_home_z = items[ship_scene_t].z;
  }

  /* Sync lighthouse state if the lamp thing itself was saved lit. */
  if (lamp_t >= 0 && items[lamp_t].state == 1) sea[SEA_LIGHTHOUSE] = 1;
  if (sea[SEA_LIGHTHOUSE]){
    tell_named("Lighthouse_Sea_Glow", 1);
    tell_named("Goal_Lighthouse", 1);
    tell_named("Door_Pier_Short", 1);
  }

  /* Snap saved tide and ship positions into place without carrying the player on load. */
  tide_fp = sea[SEA_TIDE_U] * TIDE_SHIFT_SCALE;
  ship_fp_x = sea[SEA_SHIP_X] * 16;
  ship_fp_y = sea[SEA_SHIP_Y] * 16;
  ship_moving = sea[SEA_SHIP_STOP] != sea[SEA_SHIP_GOAL];
  apply_sea_pieces();
  apply_lighthouse();

  /* Clear transient belly flag on load so reloading after death/save never teleports on LIGHT. */
  sea[SEA_BELLY] = 0;
  if (sea[SEA_BOSS] >= 2){
    tell_named("Goal_Basin", 1);
    tell_named("Door_House_Gate", 1);
  }

  /* Restore the great fish if already calmed or defeated in an earlier visit. */
  struct Beast* bf = beast_find(BEAST_BIGFISH);
  if (bf){
    bf->m.mind = MOVES_FREE;
    if (sea[SEA_BOSS] == 3) beast_mood(bf, MOOD_CALM);
    else if (sea[SEA_BOSS] == 2) beast_mood(bf, MOOD_DEAD);
  }
  music_mode = 0;
  sync_music();
}

/* Advance the tide, stone ship, lighthouse sweep, belly escape, and music each tick. */
void sea_tick(void){
  int dirty = 0;

  /* Tide motion: smooth ~6 seconds per level, roaring as it moves. */
  int want_fp = sea[SEA_TIDE] * TIDE_STEP * TIDE_SHIFT_SCALE;
  if (tide_fp != want_fp){
    tide_fp = fx_toward(tide_fp, want_fp, TIDE_RATE);
    int new_u = tide_fp / TIDE_SHIFT_SCALE;
    if (new_u != sea[SEA_TIDE_U]){
      sea[SEA_TIDE_U] = new_u;
      dirty = 1;
    }
    g_quake = fx_max(g_quake, 6);
    hum_at(HUM_WATER, pl.m.x, pl.m.y, pl.m.z, 235);
    if (g_ticks % 6 == 0){
      int wz = M(-1) - CM(50) + FROM_UNITS(sea[SEA_TIDE_U]);
      spark_new(pl.m.x + ((g_ticks * 7919 & 0x3FFFF) - 0x20000), pl.m.y + ((g_ticks * 104729 & 0x3FFFF) - 0x20000), wz, 0, 0, 1200, 36, 18, 0x9EF, SPARK_FLOAT);
    }
    if (tide_fp == want_fp) sound_at(SFX_LIFT_STOP, pl.m.x, pl.m.y, pl.m.z, 170);
  }

  /* Stone ship sailing smoothly toward its target mooring. */
  if (ship_moving && ship_stop_t[sea[SEA_SHIP_GOAL]] >= 0){
    struct Thing* dst = &g_region.things[ship_stop_t[sea[SEA_SHIP_GOAL]]];
    int gx = (dst->x - ship_home_x) * 16;
    int gy = (dst->y - ship_home_y) * 16;
    int dx = gx - ship_fp_x;
    int dy = gy - ship_fp_y;
    int dist = fx_hypot(dx, dy);
    int step = SHIP_SPEED * 16;
    if (dist <= step){
      ship_fp_x = gx;
      ship_fp_y = gy;
      sea[SEA_SHIP_STOP] = sea[SEA_SHIP_GOAL];
      ship_moving = 0;
      if (ship_wheel_t >= 0){
        items[ship_wheel_t].p[0] = 0;
        sound_at(SFX_LIFT_STOP, items[ship_wheel_t].x, items[ship_wheel_t].y, items[ship_wheel_t].z, 190);
      }
    } else {
      ship_fp_x += dx * step / dist;
      ship_fp_y += dy * step / dist;
      if (ship_wheel_t >= 0) hum_at(HUM_WATER, items[ship_wheel_t].x, items[ship_wheel_t].y, items[ship_wheel_t].z, 195);
    }
    int nx = ship_fp_x / 16;
    int ny = ship_fp_y / 16;
    if (nx != sea[SEA_SHIP_X] || ny != sea[SEA_SHIP_Y]){
      sea[SEA_SHIP_X] = nx;
      sea[SEA_SHIP_Y] = ny;
      dirty = 1;
    }
  }

  if (dirty) apply_sea_pieces();

  /* Lighthouse beam & mirror rotation once lit or turned from the clockwork room. */
  if (sea[SEA_LIGHTHOUSE] || sea[SEA_MIRRORS]){
    sea[SEA_BEAM_YAW] = (sea[SEA_BEAM_YAW] + BEAM_STEP) & ANGLE_MASK;
    apply_lighthouse();
  }

  /* If the player brings light to themselves inside Fish_Belly, the great fish coughs them out. */
  if (((sea[SEA_BELLY] && pl.m.x > M(70)) || pl.m.x > M(84)) && !pl.dead){
    int lit = pl.glow > 0;
    for (int i = 0; i < PATCHES_MAX && !lit; ++i)
      if (patches[i].kind == PATCH_LIGHT && patches[i].x > M(84)) lit = 1;
    if (lit) leave_belly(1);
  }

  if (g_ticks % 15 == 0) sync_music();
}

/* Draw the sweeping lighthouse lantern glow across the cavern sea. */
void sea_draw(struct Frame* f){
  if (!sea[SEA_LIGHTHOUSE]) return;
  int lx = CM(950);
  int ly = M(23);
  int lz = CM(560);
  int yaw = sea[SEA_BEAM_YAW] & ANGLE_MASK;
  int c = fx_cos(yaw);
  int s = fx_sin(yaw);
  int wz = M(1) + FROM_UNITS(sea[SEA_TIDE_U]);
  glow_add(f, lx, ly, lz, 150, 0x9FF, GLOW_ROUND, 0);
  for (int k = 1; k <= 3; ++k){
    int d = M(10 * k);
    int bx = lx + BYDIR(d, c);
    int by = ly + BYDIR(d, s);
    int bz = wz + M(2);
    int zone = region_zone(bx, by, bz, pl.zone, 0);
    if (zone >= 0) glim_add(f, bx, by, bz, M(14), 70, 260, 250, zone);
  }
}

/* Return 1 if (x, y, z) lies within margin (16.16) of a piece's shifted bounding box. */
static int near_piece(int piece, int x, int y, int z, int margin){
  if (piece < 0 || piece >= g_region.head->npiece) return 0;
  struct Piece* p = &g_region.pieces[piece];
  struct PieceAt* at = &g_piece[piece];
  int m = margin >> 8;
  int ux = (x >> 8) - at->x;
  int uy = (y >> 8) - at->y;
  int uz = (z >> 8) - at->z;
  return ux >= p->lo[0] - m && ux <= p->hi[0] + m && uy >= p->lo[1] - m && uy <= p->hi[1] + m && uz >= p->lo[2] - m && uz <= p->hi[2] + m;
}

/* Answer RISE and FALL at the tide stones, wheel signs on the ship, and LIGHT in Fish_Belly. */
int sea_sign(int sign, int x, int y, int z){
  if (sign == SIGN_RISE || sign == SIGN_FALL){
    int near_stone = 0;
    for (int i = 0; i < 3; ++i){
      int t = tide_stone_t[i];
      if (t >= 0 && fx_near_hypot(items[t].x - x, items[t].y - y) < M(7) && fx_abs(items[t].z - z) < M(5)) near_stone = 1;
    }
    /* Also allow raising or lowering the tide directly from the sea water, waves, or ship. */
    if (!near_stone && near_piece(sea_water_p, x, y, z, M(3))) near_stone = 1;
    if (!near_stone && near_piece(basin_water_p, x, y, z, M(3))) near_stone = 1;
    if (!near_stone && near_piece(ship_p, x, y, z, M(2))) near_stone = 1;
    if (near_stone) return shift_tide(sign == SIGN_RISE ? 1 : -1, x, y, z);
  }
  if (ship_wheel_t >= 0 && fx_near_hypot(items[ship_wheel_t].x - x, items[ship_wheel_t].y - y) < M(3) && fx_abs(items[ship_wheel_t].z - z) < M(3)){
    if (sign == SIGN_PUSH || sign == SIGN_WAKE) return sail_ship(1);
    if (sign == SIGN_PULL || sign == SIGN_SLEEP) return sail_ship(-1);
  }
  /* PULL cast at the stone ship from the pier draws it right to the pier mooring (stop 1). */
  if (sign == SIGN_PULL && near_piece(ship_p, x, y, z, M(4)) && ship_stop_t[1] >= 0){
    sea[SEA_SHIP_GOAL] = 1;
    ship_moving = 1;
    tell_named("Goal_Ship", 1);
    sound_at(SFX_LIFT_START, x, y, z, 200);
    return 1;
  }
  /* Lighting inside the lantern chamber reaches the lamp even if the ray passes through the model. */
  if ((sign == SIGN_LIGHT || sign == SIGN_FIRE) && lamp_t >= 0 && items[lamp_t].state != 1){
    if (fx_near_hypot(items[lamp_t].x - x, items[lamp_t].y - y) < M(4) && fx_abs(items[lamp_t].z - z) < M(3)){
      tell_named("Lighthouse_Lamp", 1);
      return 1;
    }
  }
  if (sea[SEA_BELLY] || pl.m.x > M(84)){
    if (sign == SIGN_LIGHT){
      leave_belly(1);
      return 1;
    }
    if (sign == SIGN_OPEN){
      leave_belly(0);
      return 1;
    }
  }
  return 0;
}

/* Respond to named thing signals: lighthouse lantern, clockwork mirrors, ship wheel, and basin areas. */
void sea_signal(int name, int on){
  if (named(name, "lighthouse_lit") && on){
    if (!sea[SEA_LIGHTHOUSE]){
      sea[SEA_LIGHTHOUSE] = 1;
      sea[SEA_BEAM_YAW] = 39000;
      tell_named("Lighthouse_Sea_Glow", 1);
      tell_named("Goal_Lighthouse", 1);
      tell_named("Door_Pier_Short", 1);
      apply_lighthouse();
      sound_at(SFX_OPEN_LOCK, CM(950), M(23), CM(580), 240);
      audio_moment(MOMENT_SECRET, 0);
      flare(CM(950), M(23), CM(580), M(18), 90, 290, 270, 60, pl.zone);
      sync_music();
    }
  } else if (named(name, "mirror_turn")){
    sea[SEA_MIRRORS] = on != 0;
  } else if (named(name, "ship_sail") && on){
    sail_ship(1);
  }
}

/* Record when the great fish is calmed or defeated and update the gate and music. */
void sea_beast(struct Beast* b, int what){
  if (b->kind != BEAST_BIGFISH) return;
  if (what == BEAST_CALMED || what == BEAST_DIED) st.flags |= SAVED_SEA;
  if (what == BEAST_CALMED){
    sea[SEA_BOSS] = 3;
    tell_named("Goal_Basin", 1);
    tell_named("Door_House_Gate", 1);
    sync_music();
  } else if (what == BEAST_DIED){
    sea[SEA_BOSS] = 2;
    tell_named("Goal_Basin", 1);
    tell_named("Door_House_Gate", 1);
    sync_music();
  }
}
