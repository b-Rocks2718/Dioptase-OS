/* The Drift: loose suns returning to their rings, the great breaching whale of
 * stone, dock ship recall, wind, the Nest, and the heart.
 *
 * Each fallen sun wakes when carried back into its ring of eight carved stones.
 * The whale orbits the Mast with eight tethered ballast weights: cutting either
 * a ballast block or its rope drops the weight, changing how high and swiftly
 * the whale swims and enriching its three riding phases (side roll, tail-heave
 * surge, sternward gust), each announced at least 0.8 s ahead by song and cloud
 * mist. Once all eight weights are gone, the whale breaches high through the
 * Gate arch to wake the third sun without clipping the stone.
 */
#include "game.h"
#include "body.h"
#include "models.h"
#include "icons.h"

#define FLAG_FREE 1                  /* the whale is rid of its eight weights */
#define FLAG_WAITING 4               /* the neck is gone, but there was no slot for the rock */
#define FLAG_NEST 2                  /* the house on the Mast is open */

#define MAST_X 7897088               /* 120.5 */
#define MAST_Z 7897088
#define ROUND 4915200                /* 75 blocks from the Mast */
#define WHALE_LOW (51 << FIX_SHIFT)  /* clears the west rope bridge at y=72 */
#define WHALE_EAST_BASE (54 << FIX_SHIFT)
#define WHALE_FREE_EAST (63 << FIX_SHIFT)

#define DOCK_X (164 << FIX_SHIFT) + FIX_HALF
#define DOCK_Y (58 << FIX_SHIFT)
#define DOCK_Z (159 << FIX_SHIFT) + FIX_HALF
#define LAMP7_X (150 << FIX_SHIFT) + FIX_HALF
#define LAMP7_Z (152 << FIX_SHIFT) + FIX_HALF
#define LAMP8_X (201 << FIX_SHIFT) + FIX_HALF
#define LAMP8_Z (162 << FIX_SHIFT) + FIX_HALF
#define LOFT_SHIP_X (196 << FIX_SHIFT)
#define LOFT_SHIP_Y (60 << FIX_SHIFT)
#define LOFT_SHIP_Z (163 << FIX_SHIFT) + FIX_HALF
#define LAMP9_X (174 << FIX_SHIFT) + FIX_HALF
#define LAMP9_Z (192 << FIX_SHIFT) + FIX_HALF
#define LIGHT_SHIP_X (174 << FIX_SHIFT) + FIX_HALF
#define LIGHT_SHIP_Y (63 << FIX_SHIFT)
#define LIGHT_SHIP_Z (186 << FIX_SHIFT) + FIX_HALF

#define BODY_LIFT 3                  /* tethered Region 1 lift raft */
#define BODY_SUN1 4                  /* tethered Sun 1 crystal slab */
#define LIFT_BASE_X (89 << FIX_SHIFT)
#define LIFT_BASE_Y (66 << FIX_SHIFT)
#define LIFT_BASE_Z ((144 << FIX_SHIFT) + FIX_HALF)
#define SUN1_BASE_X ((85 << FIX_SHIFT) + FIX_HALF)
#define SUN1_BASE_Y (79 << FIX_SHIFT)
#define SUN1_BASE_Z ((130 << FIX_SHIFT) + FIX_HALF)

#define ROAD_STONES 4
#define ROAD_DROP 9                  /* blocks each east road stone hangs below before Sun 1 wakes */
/* (x0, x1, z0, z1, y_lo, y_hi) of the four east road stones in their raised state. */
static short road_box[ROAD_STONES][6] = {
  {94, 102, 152, 160, 54, 64},
  {104, 122, 151, 160, 51, 67},
  {124, 132, 152, 158, 55, 65},
  {134, 141, 152, 158, 55, 64},
};
/* Each stone's two top lanterns (x, y, z) in the raised state: unlit while sunk, lit on arrival. */
static short road_lamp[ROAD_STONES][2][3] = {
  {{94, 63, 158}, {101, 63, 154}},
  {{104, 64, 158}, {121, 63, 153}},
  {{124, 64, 157}, {131, 64, 153}},
  {{134, 63, 156}, {141, 63, 152}},
};

#define SUN2_BASE_FLOATS 23          /* 17 underside + 6 full rim cradles built into Sun 2's rock */
#define SUN2_READY_FLOATS 29         /* +6 added floats (in cradles or anywhere on the rock) */
#define SUN2_CRADLES 6
#define SUN2_HOLD_LIGHT 0x6BF        /* same hold-light hue as body_ask */
/* Six empty rim cradles (x, z) at y=78 framed by bone clasps on Sun 2's rock. */
static short sun2_cradles[SUN2_CRADLES][2] = {
  {151, 75}, {151, 77}, {148, 78}, {150, 72}, {145, 72}, {143, 74},
};

#define MOVE_ROLL 0                  /* Phase 1+: lateral cross-roll shake */
#define MOVE_HEAVE 1                 /* Phase 2+: dive-and-breach vertical heave */
#define MOVE_GUST 2                  /* Phase 3: sternward cloud slipstream */

static int move_timer;               /* negative: warning countdown; positive: active move */
static int move_kind;                /* MOVE_* */
static int move_dir;                 /* -1 or +1 side for roll */
static int move_cool;                /* ticks before next riding move */
static int move_cycle;               /* rotates moves within a phase */
static int heave_y;                  /* temporary vertical dive/breach offset */
static int weights;                  /* last known ballast count on the whale */
static int last_blocks;              /* detects block edits on the whale for tether cuts */
static int ship_recall_cool;         /* cooldown between dock ship recall nudges */
static int ship_empty_ticks;         /* consecutive ticks nobody is on or near the ship */
static int ship_mooring;             /* 1 while the empty ship is gliding into a berth */
static int lift_mark_from;           /* body.from id of the tethered lift for fetch-back */
static int lift_wait;                /* ticks player waited on R1-D while freed lift sits high */
static int road_off[ROAD_STONES];    /* downward offset 0..ROAD_DROP of each east road stone */
static int road_rising;              /* 0: sunk waiting for Sun 1, 1: rising, 2: all up */
static int nest_wait;                /* ticks since all three woke on this visit */
static int road_timer;               /* ticks elapsed since Sun 1 woke */
static int sun2_floats;              /* last float count on Sun 2's rock */
static int sun2_cracked;             /* 1 once Sun 2's neck has cracked under lift */
static int sun2_neck_intact;         /* remaining solid blocks in Sun 2's 2x2x2 neck */
static int sun2_neck_break;          /* 1 while the cracked neck is collapsing */
static int sun2_neck_timer;          /* ticks into the 0.4 s neck collapse */
static int sun2_strain;              /* ticks since it has cracked */
#define SUN2_HOLDS 230               /* so long a cracked neck still holds what pulls at it */
#define SUN2_GROANS 55               /* ticks from one groan of it to the next */
#define SUN2_AGAIN 60                /* ticks to the next try when there was no free place for a body */
#define SUN2_BOX_X 142               /* the rock, and a block more on its three free sides */
#define SUN2_BOX_Y 74
#define SUN2_BOX_Z 72
#define SUN2_BOX_W 11
#define SUN2_BOX_H 12
#define SUN2_BOX_D 8
#define RING_MARK 30                 /* signals 31 to 33: the middles of the empty settings */
#define LONGING 100                  /* ticks between two flights of lights from a sun to its ring */
static struct Thing* rings[4];

/* Count carved setting stones around (x, y, z) within vertical band [-3, up_reach]. */
static int in_ring(int x, int y, int z, int up_reach){
  int stones = 0;
  for (int dy = -3; dy <= up_reach; ++dy){
    for (int dz = -6; dz <= 6; ++dz){
      for (int dx = -6; dx <= 6; ++dx){
        if (world_get(x + dx, y + dy, z + dz) == BLOCK_OLD_CARVED) stones += 1;
      }
    }
  }
  return stones >= 8;
}

/* Convert a world point into local block coordinates of body b. */
static void whale_local(struct Body* b, int wx, int wy, int wz, int* lx, int* ly, int* lz){
  int dx = wx - b->x;
  int dz = wz - b->z;
  int c = fx_cos(b->yaw >> 4);
  int s = fx_sin(b->yaw >> 4);
  int rx = fx_mul(dx, c) + fx_mul(dz, s);
  int rz = fx_mul(dz, c) - fx_mul(dx, s);
  *lx = (rx + (b->w << FIX_SHIFT) / 2) >> FIX_SHIFT;
  *ly = (wy - b->y) >> FIX_SHIFT;
  *lz = (rz + (b->d << FIX_SHIFT) / 2) >> FIX_SHIFT;
}

/* Check whether a local coordinate inside body b holds a solid block. */
static int whale_solid(struct Body* b, int x, int y, int z){
  if (x < 0 || y < 0 || z < 0 || x >= b->w || y >= b->h || z >= b->d) return 0;
  return g_blocks[BODY_AT(b, x, y, z)].flags & BF_SOLID;
}

/* Check whether the player is currently riding on or inside the whale. */
static int player_on_whale(int which, struct Body* b){
  if (pl.on_body == which) return 1;
  int lx;
  int ly;
  int lz;
  whale_local(b, pl.x, pl.y, pl.z, &lx, &ly, &lz);
  return lx >= 0 && lx < b->w && lz >= 0 && lz < b->d && ly >= 0 && ly <= b->h + 2;
}

/* Check whether the player is sheltered under the whale's roof/canopy (check_roof=1)
 * or braced (check_roof=0): beside a blossom tree trunk or carved bone stair, or anywhere by
 * holding tight with the key for treading softly, which lets nobody over an edge. */
static int whale_sheltered(struct Body* b, int check_roof){
  int lx;
  int ly;
  int lz;
  whale_local(b, pl.x, pl.y + FIX_HALF, pl.z, &lx, &ly, &lz);
  if (check_roof){
    for (int dy = 1; dy <= 8; ++dy){
      if (whale_solid(b, lx, ly + dy, lz)) return 1;
    }
    return 0;
  }
  if (pl.soft && pl.ground) return 1;
  /* Braced inside the carved rib stairwell (including the top landing at x=7..10). */
  if (lx >= 7 && lx <= 12 && (lz == 2 || lz == 12) && ly >= 8 && ly <= 14) return 1;
  if (lx >= 7 && lx <= 10 && (lz == 3 || lz == 11) && ly >= 12 && ly <= 14) return 1;
  /* Braced within two blocks of one of the wind-bent blossom tree trunks on the back. */
  for (int dz = -2; dz <= 2; ++dz){
    for (int dx = -2; dx <= 2; ++dx){
      int nx = lx + dx;
      int nz = lz + dz;
      if (nx < 0 || nz < 0 || nx >= b->w || nz >= b->d || ly < 0 || ly + 1 >= b->h) continue;
      if (BODY_AT(b, nx, ly, nz) == BLOCK_PALEWOOD || BODY_AT(b, nx, ly + 1, nz) == BLOCK_PALEWOOD) return 1;
    }
  }
  return 0;
}

/* Drop any ballast block whose ropework tether was cut so cutting ropes frees weights. */
static void whale_check_tethers(int which, struct Body* b){
  if (b->blocks == last_blocks) return;
  last_blocks = b->blocks;
  for (int z = 0; z < b->d; ++z){
    for (int x = 0; x < b->w; ++x){
      for (int y = 0; y < b->h; ++y){
        if (BODY_AT(b, x, y, z) != BLOCK_BALLAST) continue;
        int tied = 0;
        for (int d = 0; d < 6; ++d){
          int nx = x + dir_x[d];
          int ny = y + dir_y[d];
          int nz = z + dir_z[d];
          if (nx < 0 || ny < 0 || nz < 0 || nx >= b->w || ny >= b->h || nz >= b->d) continue;
          if (BODY_AT(b, nx, ny, nz) == BLOCK_ROPEWORK) tied = 1;
        }
        if (tied) continue;
        int wx;
        int wy;
        int wz;
        body_out(b, (x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, &wx, &wy, &wz);
        body_put(which, x, y, z, BLOCK_AIR, -1);
        last_blocks = b->blocks;
        spark_burst(wx, wy, wz, 0x445, 16, 4200, 0);
        spark_burst(wx, wy, wz, 0xEEF, 12, 3200, 2);
        sound_at(SFX_BREAK_STONE, wx, wy, wz, 220);
      }
    }
  }
}

/* Emit a tall pale mist plume from the whale's blowhole (local 7.5, 14.5, 7.5). */
static void whale_spout(struct Body* b, int count, int glow){
  int wx;
  int wy;
  int wz;
  body_out(b, (7 << FIX_SHIFT) + FIX_HALF, (14 << FIX_SHIFT) + FIX_HALF, (7 << FIX_SHIFT) + FIX_HALF, &wx, &wy, &wz);
  for (int i = 0; i < count; ++i){
    int vx = fx_random(&g_seed, 2200) - 1100;
    int vy = 3600 + fx_random(&g_seed, 2800);
    int vz = fx_random(&g_seed, 2200) - 1100;
    spark(wx, wy, wz, vx, vy, vz, glow ? 0xFFE : 0xEEF, 42 + fx_random(&g_seed, 26), glow ? 3 : 2);
  }
}

/* Emit cloud wisps streaming past the whale's back/flanks and clear warning streaks during telegraphs. */
static void whale_clouds(struct Body* b, int free, int riding){
  int ang = b->yaw >> 4;
  int fwd_x = -fx_cos(ang);          /* whale nose points along local -x */
  int fwd_z = -fx_sin(ang);
  int side_x = fwd_z;                /* points along local +z */
  int side_z = -fwd_x;

  /* Ambient cloud wake streaming past the brow, treetops, flanks, and tail fluke. */
  int count = free ? 3 : (riding ? 2 : 1);
  if ((g_ticks & 1) == 0){
    for (int i = 0; i < count; ++i){
      int lx = (fx_random(&g_seed, 34) + 3) << FIX_SHIFT;
      int ly = (fx_random(&g_seed, 9) + 9) << FIX_SHIFT;
      int lz = (fx_random(&g_seed, 2) ? 1 : b->d - 2) << FIX_SHIFT;
      int wx;
      int wy;
      int wz;
      body_out(b, lx, ly, lz, &wx, &wy, &wz);
      int drift = free ? 3800 : 2600;
      spark(wx, wy, wz, -fx_mul(fwd_x, drift), fx_random(&g_seed, 500) - 200, -fx_mul(fwd_z, drift),
            free ? 0xFFE : 0xEEF, 36 + fx_random(&g_seed, 24), free ? 3 : 2);
    }
  }

  /* Periodic breath plume from the blowhole so the whale reads across the dark sky. */
  if (g_ticks % 240 == 0) whale_spout(b, free ? 16 : 10, free);

  /* Clear directional telegraph streaks right around the rider before every move. */
  if (riding && move_timer < 0){
    for (int i = 0; i < 3; ++i){
      int ox = fx_random(&g_seed, 8 << FIX_SHIFT) - (4 << FIX_SHIFT);
      int oy = fx_random(&g_seed, 3 << FIX_SHIFT);
      int oz = fx_random(&g_seed, 8 << FIX_SHIFT) - (4 << FIX_SHIFT);
      if (move_kind == MOVE_ROLL){
        spark(pl.x + ox, pl.y + oy, pl.z + oz,
              fx_mul(side_x, move_dir * 5200), 400, fx_mul(side_z, move_dir * 5200), 0xEEF, 24, 3);
      } else if (move_kind == MOVE_HEAVE){
        spark(pl.x + ox, pl.y + oy, pl.z + oz,
              0, 5600, 0, 0xFFE, 28, 4);
      } else {
        spark(pl.x + ox, pl.y + oy, pl.z + oz,
              -fx_mul(fwd_x, 6200), 250, -fx_mul(fwd_z, 6200), 0xEEF, 24, 3);
      }
    }
  }
}

/* ---- what the whale asks for, and what it does for its rider ----
 *
 * Two of its weights hang under the hall inside it. While they do, drops of light fall on the
 * crystal in its back through which one gets in there, and in the hall on the two holes in the
 * floor. Bodies turn, so the drops are kept in the whale's own blocks. */
#define SKYLIGHT_Y 14                /* the crystal is one block thick: x 12 and 13, z 7 and 8 */
#define HALL_ROOF 10                 /* below it one is in the hall */
#define ASK_HIGH 8                   /* blocks that a drop falls */
#define ASK_FALL 8000                /* 16.16 blocks a tick */
static void whale_drop(struct Body* b, int lx, int ly, int lz, int high){
  int wx;
  int wy;
  int wz;
  int at = g_ticks % DROP_PACE * ASK_FALL;
  if (at >= (high << FIX_SHIFT) + ASK_FALL) return;
  body_out(b, lx, ly + (high << FIX_SHIFT) - at, lz, &wx, &wy, &wz);
  if (at < high << FIX_SHIFT){
    spark(wx, wy, wz, 0, 0, 0, 0xFFE, 13, 7);
    spark(wx, wy, wz, 0, 0, 0, 0xFFF, 4, 9);
  } else {
    spark_burst(wx, wy + 9000, wz, 0xFFE, 14, 2800, 6);
    sound_at(SFX_DROP_0 + (g_ticks / DROP_PACE & 3), wx, wy, wz, 150);
  }
}

/* Extending a body past a low face shifts the local block numbers.
 * The star is at (18,6,7) in the original box. Use its displacement
 * after grow() or a load. A missing star gives no such reference. */
static void whale_origin(struct Body* b, int* x, int* y, int* z){
  *x = *y = *z = 0;
  /* The original 44 by 19 by 15 box must still fit. */
  if (b->star_x < 18 || b->star_y < 6 || b->star_z < 7) return;
  if (b->star_x - 18 + 44 > b->w || b->star_y - 6 + 19 > b->h || b->star_z - 7 + 15 > b->d) return;
  *x = b->star_x - 18;
  *y = b->star_y - 6;
  *z = b->star_z - 7;
}

/* Drop light over the remaining inner weights or their way in. */
static void whale_asks(struct Body* b){
  int lx;
  int ly;
  int lz;
  int ox;
  int oy;
  int oz;
  int inner = 0;
  whale_origin(b, &ox, &oy, &oz);
  whale_local(b, pl.x, pl.y + FIX_HALF, pl.z, &lx, &ly, &lz);
  for (int x = ox + 11; x <= ox + 23; x += 12){
    if (BODY_AT(b, x, oy + 1, oz + 7) != BLOCK_BALLAST) continue;
    inner += 1;
    if (ly < oy + HALL_ROOF) whale_drop(b, (x << FIX_SHIFT) + FIX_HALF, (oy + 3) << FIX_SHIFT, ((oz + 7) << FIX_SHIFT) + FIX_HALF, 4);
  }
  if (inner && ly >= oy + HALL_ROOF) whale_drop(b, (ox + 13) << FIX_SHIFT, (oy + SKYLIGHT_Y) << FIX_SHIFT, (oz + 8) << FIX_SHIFT, ASK_HIGH);
}

/* Only the four panes burst. Leave other white crystal built on the deck alone. */
static void whale_opens(int which){
  struct Body* b = &bodies[which];
  int ox;
  int oy;
  int oz;
  whale_origin(b, &ox, &oy, &oz);
  int y = oy + SKYLIGHT_Y - 1;
  for (int x = ox + 12; x <= ox + 13; ++x){
    for (int z = oz + 7; z <= oz + 8; ++z){
      if (BODY_AT(b, x, y, z) != BLOCK_CRYSTAL_WHITE) continue;
      int wx;
      int wy;
      int wz;
      body_out(b, (x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, &wx, &wy, &wz);
      spark_burst(wx, wy, wz, 0xFFE, 16, 4600, 5);
      body_put(which, x, y, z, BLOCK_AIR, 0);
    }
  }
  sound_at(SFX_BREAK_CRYSTAL, b->x, b->y + ((y + 1) << FIX_SHIFT), b->z, 240);
}

/* Whoever falls off the whale after some time on its back is caught by it, and wakes there
 * again; who then falls off once more right away, which can only be meant, wakes at a lamp. */
#define KNOWN_AFTER 600              /* ticks aboard */
#define CAUGHT_WITHIN 600            /* ticks since they were last aboard */
static int aboard;                   /* ticks aboard since they last woke somewhere */
static int aboard_last;
static int whale_is;                 /* the number of its body */

/* Try the clear stretches of deck, skipping any the player dug away. */
int drift_catches(int* x, int* y, int* z, int* yaw){
  static short place[3] = {14, 18, 9};                                 /* along its back, in the middle */
  struct Body* b = &bodies[whale_is];
  int was = aboard;
  aboard = 0;
  if ((HERE->flags & FLAG_FREE) || !b->used || b->kind != BODY_WHALE || was < KNOWN_AFTER || g_ticks - aboard_last > CAUGHT_WITHIN) return 0;
  int ox;
  int oy;
  int oz;
  whale_origin(b, &ox, &oy, &oz);
  for (int i = 0; i < 3; ++i){
    body_out(b, ((ox + place[i]) << FIX_SHIFT) + FIX_HALF, (oy + SKYLIGHT_Y) << FIX_SHIFT, ((oz + 7) << FIX_SHIFT) + FIX_HALF, x, y, z);
    if (!body_fits(*x, *y + 3000, *z, BODY_HALF, BODY_HEIGHT)) continue;
    if (body_under(*x, *y, *z, BODY_HALF) != whale_is) continue;
    *y += 3000;
    *yaw = ((b->yaw >> 4) + ANGLE_COUNT / 2) & ANGLE_MASK;
    move_cool = 240;
    sound_at(SFX_WHALE_CALL, *x, *y, *z, 230);
    whale_spout(b, 20, 1);
    return 1;
  }
  return 0;
}

/* Advance the whale's orbit, diving/breaching altitude, tether cuts, and 3-phase ride. */
static void whale_tick(int which){
  struct Body* b = &bodies[which];
  int free = (HERE->flags & FLAG_FREE) != 0;
  int riding = player_on_whale(which, b);

  whale_check_tethers(which, b);
  if (weights == 0 && !free) weights = b->ballast;
  whale_is = which;
  if (pl.on_body == which && pl.ground && !pl.lost){
    aboard += 1;
    aboard_last = g_ticks;
  }
  if (riding && !free) whale_asks(b);
  /* A save can fall between the last cut and this tick. On reload
   * there is no previous positive count to compare against. */
  if (!free && (b->ballast < weights || !b->ballast)){
    /* A ballast weight came loose: the whale sings, shudders, sends guiding lights
     * toward the remaining uncut weights, and rouses sooner without cancelling active moves. */
    weights = b->ballast;
    sound_at(SFX_WHALE_CALL, b->x, b->y, b->z, 255);
    whale_spout(b, 22, 1);
    g_quake = 38;
    spark_burst(b->x, b->y + (12 << FIX_SHIFT), b->z, 0xFFE, 28, 5200, 3);
    if (weights > 0){
      for (int z = 0; z < b->d; ++z){
        for (int x = 0; x < b->w; ++x){
          for (int y = 0; y < b->h; ++y){
            if (BODY_AT(b, x, y, z) != BLOCK_BALLAST) continue;
            int wx;
            int wy;
            int wz;
            body_out(b, (x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, &wx, &wy, &wz);
            spark_fly(pl.x, pl.y + FIX_ONE, pl.z, wx, wy + FIX_ONE, wz, 0xFFE, 80);
          }
        }
      }
    }
    if (move_cool > 35) move_cool = 35;
    if (weights == 0){
      HERE->flags |= FLAG_FREE;
      free = 1;
      whale_opens(which);
      sound_at(SFX_WHALE_BREACH, b->x, b->y, b->z, 255);
      audio_music(MUSIC_DRIFT);
      audio_layers(31);
      save_write();
    }
  }

  /* Speed rises gently as weights are cut and surges once freed. */
  int freed = fx_clamp(8 - weights, 0, 8);
  int step = free ? 14 : (6 + (freed / 3));
  b->b = (b->b + step) & 65535;
  int a = 16384 + b->b;
  b->x = MAST_X + fx_mul(fx_cos(a >> 4), ROUND) + fx_mul(fx_cos((a >> 4) + 1) - fx_cos(a >> 4), (a & 15) * (ROUND / 16));
  b->z = MAST_Z + fx_mul(fx_sin(a >> 4), ROUND) + fx_mul(fx_sin((a >> 4) + 1) - fx_sin(a >> 4), (a & 15) * (ROUND / 16));
  b->yaw = b->b;

  /* Cruise safely under the Rope Bridge and High Garden islands (min_y=72) around
   * West/North/South, and breach high only on the wide-open Eastern Gate approach (cos > 0.5). */
  int east = fx_cos(a >> 4);
  int breach = east > 32768 ? (east - 32768) * 2 : 0;   /* 0 outside East .. 65536 at Gate */
  int cruise = WHALE_LOW + ((freed * 3) << (FIX_SHIFT - 3)); /* 51 .. 54 */
  int east_high = free ? WHALE_FREE_EAST : (WHALE_EAST_BASE + ((freed * 3) << (FIX_SHIFT - 2)));
  int want = cruise + fx_mul(east_high - cruise, breach) + fx_sin(g_ticks * 4) * 2 + heave_y;
  b->y += fx_clamp(want - b->y, -1100, 1100);

  if (g_ticks % 1350 == 700) sound_at(SFX_WHALE_CALL, b->x, b->y, b->z, 210);
  whale_clouds(b, free, riding);
  /* Drip a glint of light onto each remaining ballast weight's tether when nearby. */
  if (!free && (riding || fx_near_hypot(b->x - pl.x, b->z - pl.z) < (52 << FIX_SHIFT)) && g_ticks % 48 == 0){
    for (int z = 0; z < b->d; ++z){
      for (int x = 0; x < b->w; ++x){
        for (int y = 0; y < b->h; ++y){
          if (BODY_AT(b, x, y, z) != BLOCK_BALLAST) continue;
          int wx;
          int wy;
          int wz;
          body_out(b, (x << FIX_SHIFT) + FIX_HALF, ((y + 1) << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, &wx, &wy, &wz);
          spark(wx, wy + FIX_ONE, wz, 0, -1600, 0, 0xFFE, 32, 4);
        }
      }
    }
  }

  /* Once freed, the whale carries Sun 3 gently without shaking its rider. */
  if (free){
    heave_y -= heave_y >> 4;
    move_timer = 0;
    return;
  }

  /* Choose and run rich, fair telegraphed riding moves by phase while player is aboard. */
  if (move_cool > 0) move_cool -= 1;
  if (riding && move_timer == 0 && move_cool == 0){
    int phase = weights > 5 ? 1 : weights > 2 ? 2 : 3;
    move_cycle += 1;
    if (phase == 1){
      move_kind = MOVE_ROLL;
      move_timer = -64;              /* 1.07 s warning */
    } else if (phase == 2){
      move_kind = (move_cycle & 1) ? MOVE_HEAVE : MOVE_ROLL;
      move_timer = move_kind == MOVE_HEAVE ? -66 : -64;
    } else {
      int m = move_cycle % 3;
      move_kind = m == 0 ? MOVE_GUST : m == 1 ? MOVE_HEAVE : MOVE_ROLL;
      move_timer = move_kind == MOVE_HEAVE ? -66 : -62;
    }
    move_dir = (move_cycle & 2) ? 1 : -1;
    sound_at(move_kind == MOVE_HEAVE ? SFX_WHALE_BREACH : SFX_WHALE_CALL, pl.x, pl.y, pl.z, 240);
    whale_spout(b, move_kind == MOVE_HEAVE ? 18 : 12, move_kind == MOVE_HEAVE);
  }

  if (move_timer < 0){
    move_timer += 1;
    if (!whale_sheltered(b, 1)) hud_hint(HINT_HOLD);
    g_quake = fx_max(g_quake, 8);
    if (move_kind == MOVE_HEAVE) heave_y = fx_max(heave_y - 2400, -(2 << FIX_SHIFT));
    if (move_timer == 0){
      move_timer = 56;
    }
  } else if (move_timer > 0){
    move_timer -= 1;
    g_quake = fx_max(g_quake, 22);
    int ang = b->yaw >> 4;
    int fwd_x = -fx_cos(ang);
    int fwd_z = -fx_sin(ang);
    int side_x = fwd_z;              /* points along local +z */
    int side_z = -fwd_x;
    int phase = weights > 5 ? 1 : weights > 2 ? 2 : 3;
    int lx = 0;
    int ly = 0;
    int lz = 7;
    if (riding) whale_local(b, pl.x, pl.y + FIX_HALF, pl.z, &lx, &ly, &lz);
    /* On a flank gallery, outward roll shoves toward the drop; on the back, follows move_dir. */
    int out_dir = (lz <= 3) ? -1 : (lz >= 11) ? 1 : move_dir;

    if (move_kind == MOVE_HEAVE){
      heave_y = fx_min(heave_y + 4200, 3 << FIX_SHIFT);
      if (riding && !whale_sheltered(b, 1)){
        int braced = whale_sheltered(b, 0);
        if (move_timer == 50){
          if (pl.ground && !braced) pl.vy = phase == 3 ? 5600 : 5000;
          sound_at(SFX_WHALE_BREACH, pl.x, pl.y, pl.z, 220);
        }
        if (!braced && move_timer >= 10 && move_timer <= 50){
          int shove = pl.ground ? (phase == 3 ? 1760 : 1620) : 440;
          pl.vx += fx_mul(side_x, out_dir * shove);
          pl.vz += fx_mul(side_z, out_dir * shove);
        }
      }
    } else if (move_kind == MOVE_ROLL){
      if (riding && !whale_sheltered(b, 1)){
        int braced = whale_sheltered(b, 0);
        int amp = braced ? 30 : (phase == 1 ? 1720 : phase == 2 ? 1800 : 1880);
        if (!pl.ground) amp >>= 2;
        /* One-way sustained crest for 44 ticks so unbraced riders slide off the edge. */
        if (move_timer >= 10){
          pl.vx += fx_mul(side_x, out_dir * amp);
          pl.vz += fx_mul(side_z, out_dir * amp);
          if (!braced && pl.ground && move_timer == 48) pl.vy = phase >= 2 ? 3600 : 3200;
        }
      }
    } else {
      /* Sternward cloud gust: harmless inside the church cave or under rib canopy. */
      if (riding && !whale_sheltered(b, 1)){
        int braced = whale_sheltered(b, 0);
        int push = braced ? 30 : (pl.ground ? 1780 : 440);
        if (move_timer >= 10){
          pl.vx -= fx_mul(fwd_x, push);
          pl.vz -= fx_mul(fwd_z, push);
          if (!braced && pl.ground && move_timer == 50) pl.vy = 3200;
        }
      }
    }

    if (move_timer == 0){
      heave_y = 0;
      move_cool = phase == 1 ? 156 : phase == 2 ? 148 : 142;
    }
  } else {
    heave_y -= heave_y >> 3;
  }
}

/* Keep a loose fallen sun from vanishing into the abyss if cut loose without enough floats. */
static void rescue_sun_body(struct Body* b, struct Thing* sun){
  if (b->y >= (34 << FIX_SHIFT) && b->x > (24 << FIX_SHIFT) && b->x < (210 << FIX_SHIFT) && b->z > (20 << FIX_SHIFT) && b->z < (210 << FIX_SHIFT)) return;
  int from_x = b->x;
  int from_y = b->y;
  int from_z = b->z;
  b->vx = 0;
  b->vy = 0;
  b->vz = 0;
  if (sun->number == 2){
    b->x = (147 << FIX_SHIFT) + FIX_HALF;
    b->y = 75 << FIX_SHIFT;
    b->z = (75 << FIX_SHIFT) + FIX_HALF;
  } else {
    b->x = (85 << FIX_SHIFT) + FIX_HALF;
    b->y = 76 << FIX_SHIFT;
    b->z = (130 << FIX_SHIFT) + FIX_HALF;
  }
  /* Whoever has fallen with it sees it come back up as a light. */
  spark_call(from_x, from_y, from_z, b->x, b->y + FIX_ONE * 3, b->z, 0xEEF);
  spark_burst(b->x, b->y + FIX_ONE, b->z, 0xEEF, 24, 4200, 3);
  sound_at(SFX_CALL_OUT, b->x, b->y, b->z, 140);
}

/* Gently moor an empty Old Ship level with whichever outer quay (Dock, Net Loft,
 * or Lighthouse) it rests near after 3 s without anyone aboard, and recall it if
 * left far across the Drift when the player returns on foot. */
static void dock_ship_recall(void){
  static int berths[3][3] = {
    {DOCK_X, DOCK_Y, DOCK_Z},
    {LOFT_SHIP_X, LOFT_SHIP_Y, LOFT_SHIP_Z},
    {LIGHT_SHIP_X, LIGHT_SHIP_Y, LIGHT_SHIP_Z},
  };
  int ship_i = -1;
  for (int i = 0; i < BODIES_MAX; ++i){
    if (bodies[i].used && bodies[i].kind == BODY_SHIP){
      ship_i = i;
      break;
    }
  }
  if (ship_i < 0) return;
  struct Body* b = &bodies[ship_i];

  /* Track how long nobody has been aboard or leaping near the ship so mooring never
   * pulls the deck out from under a jumping player. */
  int aboard = (pl.on_body == ship_i) || body_air(ship_i, pl.x, pl.y, pl.z, FIX_ONE * 2);
  if (aboard){
    ship_empty_ticks = 0;
    ship_mooring = 0;
  } else if (ship_empty_ticks < 240){
    ship_empty_ticks += 1;
  }

  /* Self-moor: after ~3 s empty, glide smoothly onto any berth within 14 blocks. */
  if (ship_empty_ticks >= 180){
    int best = -1;
    int least = 14 << FIX_SHIFT;
    for (int k = 0; k < 3; ++k){
      int d = fx_near_hypot(b->x - berths[k][0], b->z - berths[k][2]);
      if (d < least && fx_abs(b->y - berths[k][1]) < (8 << FIX_SHIFT)){
        least = d;
        best = k;
      }
    }
    if (best >= 0){
      int dx = berths[best][0] - b->x;
      int dy = berths[best][1] - b->y;
      int dz = berths[best][2] - b->z;
      int horiz = fx_near_hypot(dx, dz);
      if (horiz > 14000 || fx_abs(dy) > 10000){
        int sx = fx_clamp(dx >> 5, -1400, 1400);
        int sy = fx_clamp(dy >> 4, -1200, 1200);
        int sz = fx_clamp(dz >> 5, -1400, 1400);
        /* Pull horizontally clear of any quay overhang before descending to berth height. */
        if (horiz > FIX_HALF && dy < 0) sy = 0;
        body_steer(ship_i, sx, sy, sz);
        ship_mooring = 1;
      } else if (ship_mooring){
        ship_mooring = 0;
        sound_at(SFX_PLACE_WOOD, b->x, b->y + (4 << FIX_SHIFT), b->z, 105);
      }
    }
  }

  if (ship_recall_cool > 0){
    ship_recall_cool -= 1;
    return;
  }
  int tx = 0;
  int ty = 0;
  int tz = 0;
  if (fx_near_hypot(pl.x - LAMP7_X, pl.z - LAMP7_Z) <= (18 << FIX_SHIFT)){
    tx = DOCK_X; ty = DOCK_Y; tz = DOCK_Z;
  } else if (fx_near_hypot(pl.x - LAMP8_X, pl.z - LAMP8_Z) <= (16 << FIX_SHIFT)){
    tx = LOFT_SHIP_X; ty = LOFT_SHIP_Y; tz = LOFT_SHIP_Z;
  } else if (fx_near_hypot(pl.x - LAMP9_X, pl.z - LAMP9_Z) <= (16 << FIX_SHIFT)){
    tx = LIGHT_SHIP_X; ty = LIGHT_SHIP_Y; tz = LIGHT_SHIP_Z;
  } else return;

  if (pl.on_body == ship_i) return;
  int far = fx_near_hypot(b->x - tx, b->z - tz);
  if (far < (14 << FIX_SHIFT) && fx_abs(b->y - ty) < (8 << FIX_SHIFT)) return;
  b->x = tx;
  b->y = ty;
  b->z = tz;
  b->vx = 0;
  b->vy = 0;
  b->vz = 0;
  ship_mooring = 0;
  spark_burst(tx, ty + (5 << FIX_SHIFT), tz, 0xEEF, 20, 3200, 3);
  sound_at(SFX_LAMP_ON, tx, ty + (4 << FIX_SHIFT), tz, 130);
  ship_recall_cool = 180;
}

/* The wave that goes before the whale: it takes a ship that lies in its way gently aside,
 * towards the Mast or away from it, so that they pass each other flank to flank. High over
 * its back there is room. */
#define WAKE_AHEAD (11 << FIX_SHIFT) /* so far before its nose it begins */
#define WAKE_INNER FIX_ONE           /* and this it leaves between them on the side of the Mast; */
#define WAKE_OUTER (4 << FIX_SHIFT)  /* on the other side its nose and its tail swing out */
#define WHALE_ROOM 22                /* blocks over its belly: the crowns of its trees, and how far it still rises */
static void whale_wake(int which){
  struct Body* ship = &bodies[which];
  struct Body* whale = 0;
  for (int i = 0; i < BODIES_MAX; ++i) if (bodies[i].used && bodies[i].kind == BODY_WHALE) whale = &bodies[i];
  if (!whale || ship->y > whale->y + (WHALE_ROOM << FIX_SHIFT) || ship->y + (ship->h << FIX_SHIFT) < whale->y) return;
  int dx = ship->x - whale->x;
  int dz = ship->z - whale->z;
  int half = (fx_max(ship->w, ship->d) << FIX_SHIFT) / 2;
  int longer = (whale->w << FIX_SHIFT) / 2 + half;
  if (fx_near_hypot(dx, dz) > longer + WAKE_AHEAD) return;
  /* Its nose points along -x of its own axes. */
  if (fx_mul(dx, fx_cos(whale->yaw >> 4)) + fx_mul(dz, fx_sin(whale->yaw >> 4)) > longer) return;
  int out_x = ship->x - MAST_X;
  int out_z = ship->z - MAST_Z;
  int far = fx_max(fx_hypot(out_x, out_z), FIX_ONE);
  int over = (whale->d << FIX_SHIFT) / 2 + half + (far < ROUND ? WAKE_INNER : WAKE_OUTER) - fx_abs(far - ROUND);
  if (over <= 0) return;
  int pace = fx_clamp(over >> 6, 300, 7000);
  if (far < ROUND) pace = -pace;
  out_x = fx_div(out_x, far);
  out_z = fx_div(out_z, far);
  /* Between rocks, where there is no room at the side, it lifts the ship over its back. */
  if (!body_shove(which, fx_mul(out_x, pace), 0, fx_mul(out_z, pace))) body_shove(which, 0, fx_abs(pace), 0);
  /* One sees it as mist that breaks along the side of the hull. */
  int from = pace < 0 ? half + FIX_ONE : -half - FIX_ONE;
  int along = (half >> 6) * (g_ticks * 29 % 128 - 64);
  spark(ship->x + fx_mul(out_x, from) - fx_mul(out_z, along), ship->y + (g_ticks * 5 % 4 << (FIX_SHIFT - 1)), ship->z + fx_mul(out_z, from) + fx_mul(out_x, along), fx_mul(out_x, pace) >> 1, 900, fx_mul(out_z, pace) >> 1, 0xFFE, 44, 5);
}

/* What is left of a 3-block vertical tether rope at (rx, py+1..py+3, rz) goes, with flying
 * sparks and the snap of wood. */
static void snap_rope(int rx, int py, int rz){
  edit_begin();
  for (int dy = 1; dy <= 3; ++dy){
    if (world_get(rx, py + dy, rz) == BLOCK_ROPEWORK) set_block(rx, py + dy, rz, BLOCK_AIR);
  }
  edit_end();
  int wx = (rx << FIX_SHIFT) + FIX_HALF;
  int wy = (py + 2) << FIX_SHIFT;
  int wz = (rz << FIX_SHIFT) + FIX_HALF;
  spark_burst(wx, wy, wz, 0xFFE, 14, 3400, 3);
  sound_at(SFX_BREAK_WOOD, wx, wy, wz, 210);
}

/* Does such a rope hold? If any single block of it was cut, the rest snaps away. */
static int check_rope(int rx, int py, int rz){
  int n = 0;
  for (int dy = 1; dy <= 3; ++dy){
    if (world_get(rx, py + dy, rz) == BLOCK_ROPEWORK) n += 1;
  }
  if (n == 3) return 1;
  if (n > 0) snap_rope(rx, py, rz);
  return 0;
}

/* Shift one half of the 6x3x5 lift raft up or back down by 1 voxel so cutting
 * one rope visibly tilts the free side higher over the remaining tether. */
static void lift_tilt_voxels(int which, struct Body* b, int side, int up){
  int x0 = side == 1 ? 0 : 3;
  int x1 = side == 1 ? 3 : 6;
  for (int z = 0; z < b->d; ++z){
    for (int x = x0; x < x1; ++x){
      if (up){
        int t1 = BODY_AT(b, x, 1, z);
        int t0 = BODY_AT(b, x, 0, z);
        body_put(which, x, 2, z, t1, 0);
        body_put(which, x, 1, z, t0, 0);
        body_put(which, x, 0, z, BLOCK_AIR, 0);
      } else {
        int t2 = BODY_AT(b, x, 2, z);
        int t1 = BODY_AT(b, x, 1, z);
        body_put(which, x, 0, z, t1, 0);
        body_put(which, x, 1, z, t2, 0);
        body_put(which, x, 2, z, BLOCK_AIR, 0);
      }
    }
  }
  if (up && pl.on_body == which) pl.y += FIX_ONE;
}

/* Animate the tethered Region 1 lift: straining upward on both ropes, tilting
 * sharply over the remaining rope when one is cut, and releasing upward when
 * both are severed. */
static void lift_tick(int which, struct Body* b){
  int left_ok = check_rope(87, 63, 147);
  int right_ok = check_rope(90, 63, 147);
  b->vx = 0;
  b->vy = 0;
  b->vz = 0;
  if (!left_ok && !right_ok){
    if (b->b == 1 || b->b == 2){
      lift_tilt_voxels(which, b, b->b, 0);
      b->b = 0;
    }
    b->x = LIFT_BASE_X;
    b->z = LIFT_BASE_Z;
    b->yaw = 0;
    b->kind = BODY_LOOSE;
    lift_wait = 0;
    sound_at(SFX_BODY_FREE, b->x, b->y + FIX_ONE, b->z, 230);
    spark_burst(b->x, b->y + FIX_ONE, b->z, 0x9FF, 28, 5200, 4);
    return;
  }
  if (left_ok && right_ok){
    if (b->b == 1 || b->b == 2){
      lift_tilt_voxels(which, b, b->b, 0);
      b->b = 0;
    }
    int tug = (fx_sin(g_ticks * 28) + 65536) >> 3; /* 0..16384 steady heave */
    int surge = (g_ticks % 160 < 36) ? fx_sin((g_ticks % 160) * 56) >> 2 : 0;
    b->x = LIFT_BASE_X;
    b->y = LIFT_BASE_Y + 4000 + tug + fx_max(surge, 0);
    b->z = LIFT_BASE_Z;
    b->yaw = (fx_sin(g_ticks * 19) >> 7) & 65535;
    return;
  }
  /* One rope remains: tilt the free half up 1 block and lean around the surviving tether. */
  int want_tilt = left_ok ? 2 : 1;   /* 1 = left cut (left up), 2 = right cut (right up) */
  if (b->b != want_tilt){
    if (b->b == 1 || b->b == 2) lift_tilt_voxels(which, b, b->b, 0);
    lift_tilt_voxels(which, b, want_tilt, 1);
    b->b = want_tilt;
  }
  int heave = (fx_sin(g_ticks * 44) + 65536) >> 3;
  int lean_dir = want_tilt == 1 ? -1 : 1;
  b->x = LIFT_BASE_X + lean_dir * 12000;
  b->y = LIFT_BASE_Y + 18000 + heave;
  b->z = LIFT_BASE_Z;
  b->yaw = (lean_dir * 1800 + (fx_sin(g_ticks * 32) >> 6)) & 65535;
}

/* Animate tethered Sun 1: straining upward on its three ropes, leaning away
 * from whichever rope(s) are severed, and shooting straight into its bone ring
 * once all three ropes are gone. One stroke is enough for that: what is left cannot hold it,
 * and first creaks, then snaps, one rope after the other. */
#define ROPE_HOLDS 80                /* ticks for which a rope bears more than its part */
static short sun1_ropes[3][3] = {{83, 75, 132}, {87, 75, 132}, {85, 75, 128}};
static int sun1_gives;               /* ticks until the next one snaps, or 0 */
static void sun1_tick(struct Body* b){
  int r_sw = check_rope(sun1_ropes[0][0], sun1_ropes[0][1], sun1_ropes[0][2]);
  int r_se = check_rope(sun1_ropes[1][0], sun1_ropes[1][1], sun1_ropes[1][2]);
  int r_n = check_rope(sun1_ropes[2][0], sun1_ropes[2][1], sun1_ropes[2][2]);
  int intact = r_sw + r_se + r_n;
  b->vx = 0;
  b->vy = 0;
  b->vz = 0;
  if (intact == 0){
    b->x = SUN1_BASE_X;
    b->z = SUN1_BASE_Z;
    b->yaw = 0;
    b->kind = BODY_HOME;
    sun1_gives = 0;
    sound_at(SFX_BODY_FREE, b->x, b->y + (2 << FIX_SHIFT), b->z, 240);
    spark_burst(b->x, b->y + (2 << FIX_SHIFT), b->z, 0xFFE, 32, 5600, 4);
    return;
  }
  if (intact < 3){
    short* rope = sun1_ropes[r_sw ? 0 : r_se ? 1 : 2];
    if (!sun1_gives){
      sun1_gives = ROPE_HOLDS;
      sound_at(SFX_WHEEL_TURN, SUN1_BASE_X, 77 << FIX_SHIFT, SUN1_BASE_Z, 235);
    } else if (--sun1_gives == 0) snap_rope(rope[0], rope[1], rope[2]);
    /* It frays: splinters fly off the one that goes next. */
    if (g_ticks % 5 == 0) spark((rope[0] << FIX_SHIFT) + FIX_HALF, ((rope[1] + 1) << FIX_SHIFT) + (g_ticks % (3 << FIX_SHIFT)) * 7919 % (3 << FIX_SHIFT), (rope[2] << FIX_SHIFT) + FIX_HALF, (g_ticks * 37 % 5 - 2) * 900, 600, (g_ticks * 53 % 5 - 2) * 900, 0x9CF, 22, 0);
  }
  int tug = (fx_sin(g_ticks * (26 + (3 - intact) * 12)) + 65536) >> 3;
  int lift_bias = (3 - intact) * 14000;
  int off_x = (r_sw - r_se) * 14000;
  int off_z = (r_sw + r_se - r_n * 2) * 8000;
  b->x = SUN1_BASE_X - off_x;
  b->y = SUN1_BASE_Y + 4000 + lift_bias + tug;
  b->z = SUN1_BASE_Z - off_z;
  int twist = (r_sw - r_se) * 1600 + (r_n == 0 ? 1200 : 0);
  b->yaw = (twist + (fx_sin(g_ticks * 21) >> 7)) & 65535;
}

/* A rock with a sun on it that has come free and is light enough flies home by itself: first
 * over to where its ring is, hardly rising, then straight up into it. No fan is needed for
 * that, and nothing that somebody has built on it or beside it holds it up. */
#define HOME_PACE 2200               /* 2 blocks a second */
#define HOME_CLIMB 2600
#define HOME_HOVER 700               /* how it rises while it is still on its way over */
#define HOME_NEAR 2000               /* from the middle of the ring: it is there */
static int flies_home(struct Body* b, int x, int y, int z, struct Thing* ring){
  int dx = ring->x - x;
  int dy = ring->y - y;
  int dz = ring->z - z;
  int over = fx_near_hypot(dx, dz) < FIX_HALF;
  b->vx += (fx_clamp(dx >> 5, -HOME_PACE, HOME_PACE) - b->vx) >> 4;
  b->vz += (fx_clamp(dz >> 5, -HOME_PACE, HOME_PACE) - b->vz) >> 4;
  b->vy += ((over ? fx_clamp(dy >> 4, -HOME_CLIMB, HOME_CLIMB) : HOME_HOVER) - b->vy) >> 4;
  b->x += b->vx;
  b->y += b->vy;
  b->z += b->vz;
  return over && fx_abs(dy) < HOME_NEAR;
}

/* Advance one Drift physics body per tick: steer the whale, handle tethered
 * lift and Sun 1 strain, reset lost ships or fallen suns, and wake a sun once
 * its star reaches its stone ring. */
void drift_body(int which){
  struct Body* b = &bodies[which];
  if (b->kind == BODY_WHALE) whale_tick(which);
  if (b->kind == BODY_SHIP) whale_wake(which);
  if (b->kind == BODY_LIFT){
    lift_tick(which, b);
    return;
  }
  if (b->kind == BODY_SUN1){
    sun1_tick(b);
    return;
  }
  /* If the player freed the lift from the quay below instead of aboard it,
   * bring the empty lift gently back down after 1.5 s so nobody is stranded. */
  if (b->kind == BODY_LOOSE && lift_mark_from && b->from == lift_mark_from){
    int player_below = pl.y < (72 << FIX_SHIFT) && fx_near_hypot(pl.x - LIFT_BASE_X, pl.z - (151 << FIX_SHIFT)) < (15 << FIX_SHIFT);
    if (pl.on_body == which){
      lift_wait = 0;
      b->a = 0;
    } else if (player_below && b->y >= (72 << FIX_SHIFT)){
      lift_wait += 1;
      if (lift_wait > 90) b->a = 1;
    } else if (!player_below){
      lift_wait = 0;
      b->a = 0;
    }
    if (b->a && pl.on_body != which){
      b->vy = 0;
      if (b->y > LIFT_BASE_Y + 4000) b->y -= 3200;
      else b->y = LIFT_BASE_Y + 4000 + ((fx_sin(g_ticks * 24) + 65536) >> 4);
    }
    return;
  }
  if (b->kind == BODY_SHIP && (b->y < (34 << FIX_SHIFT) || b->x < (16 << FIX_SHIFT) || b->x > (240 << FIX_SHIFT) || b->z < (16 << FIX_SHIFT) || b->z > (240 << FIX_SHIFT))){
    b->x = DOCK_X;
    b->y = DOCK_Y;
    b->z = DOCK_Z;
    b->vx = 0;
    b->vy = 0;
    b->vz = 0;
  }
  if (b->star_x < 0){
    if (b->kind == BODY_HOME) b->kind = BODY_LOOSE;
    return;
  }
  /* The first slab comes from a body mark, the second from the map.
   * Each keeps its own sun even when they pass or its neighbour wakes.
   * weigh() refreshes the star location on every edit and load. */
  int region = b->kind == BODY_WHALE ? 3 : b->from ? 1 : 2;
  struct Thing* sun = thing_find(THING_SUN, region);
  if (!sun) return;
  if (g_ticks % 10 != which && b->kind != BODY_HOME && !sun->state) return;
  int x;
  int y;
  int z;
  body_out(b, (b->star_x << FIX_SHIFT) + FIX_HALF, (b->star_y << FIX_SHIFT) + FIX_HALF, (b->star_z << FIX_SHIFT) + FIX_HALF, &x, &y, &z);
  sun->x = x;
  sun->y = y;
  sun->z = z;
  /* Older dawn saves can have both a lit sun and a rock still in
   * flight. Finish docking it. realm_sun ignores a second dawn. */
  if (sun->state && b->kind != BODY_HOME) return;
  if (b->kind == BODY_WHALE && !(HERE->flags & FLAG_FREE)) return;
  if (b->kind == BODY_LOOSE){
    rescue_sun_body(b, sun);
    if (body_lift(which) > 0) b->kind = BODY_HOME;
  }
  if (b->kind == BODY_HOME && sun->number > 0 && sun->number < 4 && rings[sun->number]){
    /* A little below the middle is near enough: there is room for whoever rides on it. */
    int there = flies_home(b, x, y, z, rings[sun->number]);
    if (!there && (g_ticks % 10 != which || !in_ring(x >> FIX_SHIFT, y >> FIX_SHIFT, z >> FIX_SHIFT, 3))) return;
  } else if (!in_ring(x >> FIX_SHIFT, y >> FIX_SHIFT, z >> FIX_SHIFT, b->kind == BODY_WHALE ? 18 : 3)) return;
  /* The dawn writes a save. Finish docking before it records the map. */
  if (b->kind != BODY_WHALE) body_land(which);
  realm_sun(sun->number);
}

/* Open the shutters and trapdoor leaves of the Nest around signal 1 marks. */
static void drift_open(int quietly){
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind != THING_SIGNAL || t->number != 1) continue;
    for (int y = -3; y <= 3; ++y){
      for (int z = -3; z <= 3; ++z){
        for (int x = -3; x <= 3; ++x){
          int bx = (t->x >> FIX_SHIFT) + x;
          int by = (t->y >> FIX_SHIFT) + y;
          int bz = (t->z >> FIX_SHIFT) + z;
          int type = world_get(bx, by, bz);
          if (type == BLOCK_OLD_CARVED || type == BLOCK_OLD_WINDOW || type == BLOCK_OLD_SLAB || type == BLOCK_OLD_TILE) set_block(bx, by, bz, BLOCK_AIR);
        }
      }
    }
    if (!quietly) sound_at(SFX_GATE_OPEN, t->x, t->y, t->z, 255);
  }
}

/* Sink the four east road stones by ROAD_DROP blocks (with their top lanterns
 * unlit and Lamp 14 lowered onto the sunken overlook) when Sun 1 has not yet
 * woken. Runs in drift_begin before light_world() so lighting matches at once. */
static void road_begin(void){
  road_timer = 0;
  if (HERE->suns & 2){
    for (int k = 0; k < ROAD_STONES; ++k) road_off[k] = 0;
    road_rising = 2;
    return;
  }
  road_rising = 0;
  for (int k = 0; k < ROAD_STONES; ++k){
    road_off[k] = ROAD_DROP;
    for (int j = 0; j < 2; ++j){
      int lx = road_lamp[k][j][0];
      int ly = road_lamp[k][j][1];
      int lz = road_lamp[k][j][2];
      if (world_get(lx, ly, lz) == BLOCK_LANTERN) world_put(lx, ly, lz, BLOCK_OLD_CARVED);
    }
    int x0 = road_box[k][0];
    int x1 = road_box[k][1];
    int z0 = road_box[k][2];
    int z1 = road_box[k][3];
    int y0 = road_box[k][4];
    int y1 = road_box[k][5];
    for (int z = z0; z <= z1; ++z){
      for (int x = x0; x <= x1; ++x){
        for (int y = y0; y <= y1; ++y){
          int t = world_get(x, y, z);
          if (t == BLOCK_AIR) continue;
          world_put(x, y - ROAD_DROP, z, t);
          world_put(x, y, z, BLOCK_AIR);
        }
      }
    }
  }
  struct Thing* lamp14 = thing_find(THING_LAMP, 14);
  if (lamp14) lamp14->y -= ROAD_DROP << FIX_SHIFT;
}

/* Lift one east road stone by a single block, keeping any player on or under it
 * safely clear, and light its top lanterns with a bell note when it arrives. */
static void road_raise_step(int k){
  int off = road_off[k];
  int x0 = road_box[k][0];
  int x1 = road_box[k][1];
  int z0 = road_box[k][2];
  int z1 = road_box[k][3];
  int y0 = road_box[k][4] - off;
  int y1 = road_box[k][5] - off;
  int cx = ((x0 + x1) << (FIX_SHIFT - 1)) + FIX_HALF;
  int cz = ((z0 + z1) << (FIX_SHIFT - 1)) + FIX_HALF;

  edit_begin();
  for (int z = z0; z <= z1; ++z){
    for (int x = x0; x <= x1; ++x){
      for (int y = y1; y >= y0; --y){
        int t = world_get(x, y, z);
        if (t == BLOCK_AIR) continue;
        set_passing(x, y + 1, z, t);
        set_passing(x, y, z, BLOCK_AIR);
      }
    }
  }
  road_off[k] = off - 1;

  if (k == 1){
    struct Thing* lamp14 = thing_find(THING_LAMP, 14);
    if (lamp14) lamp14->y += FIX_ONE;
  }

  /* Keep anyone standing on or overlapping a rising stone safely above it. */
  int px = pl.x >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  int py = pl.y >> FIX_SHIFT;
  if (px >= x0 - 1 && px <= x1 + 1 && pz >= z0 - 1 && pz <= z1 + 1 && py >= y0 - 2 && py <= y1 + 3){
    pl.y += FIX_ONE;
    for (int tries = 0; tries < 14; ++tries){
      int by = pl.y >> FIX_SHIFT;
      int blocked = (g_blocks[world_get(px, by, pz)].flags & BF_SOLID) ||
                    (g_blocks[world_get(px, by + 1, pz)].flags & BF_SOLID);
      if (!blocked) break;
      pl.y += FIX_ONE;
    }
    if (pl.vy < 0) pl.vy = 0;
  }

  /* Rising float sparks beneath the stone on every step; rumble when it begins. */
  if (off == ROAD_DROP){
    sound_at(SFX_GATE_OPEN, cx, (y1 << FIX_SHIFT), cz, 140);
  }
  for (int s = 0; s < 5; ++s){
    int sx = (x0 + fx_random(&g_seed, x1 - x0 + 1)) << FIX_SHIFT;
    int sz = (z0 + fx_random(&g_seed, z1 - z0 + 1)) << FIX_SHIFT;
    spark(sx + FIX_HALF, y0 << FIX_SHIFT, sz + FIX_HALF, 0, 2600, 0, 0x9DF, 34, 3);
  }

  edit_end();

  /* On arrival at top height: switch on both lanterns outside edit_begin/end so
   * light_change immediately floods the full lantern radius across the stone. */
  if (road_off[k] == 0){
    for (int j = 0; j < 2; ++j){
      int lx = road_lamp[k][j][0];
      int ly = road_lamp[k][j][1];
      int lz = road_lamp[k][j][2];
      set_passing(lx, ly, lz, BLOCK_LANTERN);
      spark_burst((lx << FIX_SHIFT) + FIX_HALF, (ly << FIX_SHIFT) + FIX_HALF, (lz << FIX_SHIFT) + FIX_HALF, 0xFFE, 20, 4200, 4);
    }
    sound_at(SFX_BELL_0 + k * 2, cx, (y1 + 2) << FIX_SHIFT, cz, 235);
    sound_at(SFX_LAMP_ON, cx, (y1 + 2) << FIX_SHIFT, cz, 190);
  }
}

/* Once Sun 1 wakes, raise the four sunken east road stones one after another
 * from the near end to the far end in plain view of Sun 1 Court and the Meadow. */
static void road_tick(void){
  if (road_rising == 2) return;
  if (road_rising == 0){
    if (!(HERE->suns & 2)) return;
    road_rising = 1;
    road_timer = 0;
  }
  road_timer += 1;
  int left = 0;
  for (int k = 0; k < ROAD_STONES; ++k){
    if (road_off[k] <= 0) continue;
    left += 1;
    int start = 24 + k * 42;
    if (road_timer >= start && ((road_timer - start) % 5) == 0){
      road_raise_step(k);
    }
  }
  if (!left) road_rising = 2;
}

/* Count floats in the full box that leaves with the second rock. */
static int sun2_count_floats(void){
  int n = 0;
  for (int z = SUN2_BOX_Z; z < SUN2_BOX_Z + SUN2_BOX_D; ++z){
    for (int x = SUN2_BOX_X; x < SUN2_BOX_X + SUN2_BOX_W; ++x){
      for (int y = SUN2_BOX_Y; y < SUN2_BOX_Y + SUN2_BOX_H; ++y){
        if (world_get(x, y, z) == BLOCK_FLOAT) n += 1;
      }
    }
  }
  return n;
}

/* Count remaining solid blocks in Sun 2's 2x2x2 stone neck (147..148, 76..77, 70..71). */
static int sun2_count_neck(void){
  int n = 0;
  for (int z = 70; z <= 71; ++z){
    for (int x = 147; x <= 148; ++x){
      for (int y = 76; y <= 77; ++y){
        if (g_blocks[world_get(x, y, z)].flags & BF_SOLID) n += 1;
      }
    }
  }
  return n;
}

/* Paint a high-contrast dark fracture checkerboard across Sun 2's stone neck.
 * Use raw=1 inside drift_begin (before light_world) and raw=0 live in drift_tick. */
static void sun2_crack_neck(int raw){
  static short crack_cells[4][3] = {
    {147, 77, 70}, {148, 77, 71}, {148, 76, 70}, {147, 76, 71},
  };
  if (!raw) edit_begin();
  for (int i = 0; i < 4; ++i){
    int x = crack_cells[i][0];
    int y = crack_cells[i][1];
    int z = crack_cells[i][2];
    if (world_get(x, y, z) != BLOCK_CLOUDSTONE) continue;
    if (raw) world_put(x, y, z, BLOCK_BASALT);
    else set_passing(x, y, z, BLOCK_BASALT);
  }
  if (!raw) edit_end();
}

/* Emit dust and stone crumbs falling off Sun 2's stone neck. */
static void sun2_neck_dust(int count){
  for (int i = 0; i < count; ++i){
    int wx = (147 << FIX_SHIFT) + fx_random(&g_seed, 2 << FIX_SHIFT);
    int wy = (76 << FIX_SHIFT) + fx_random(&g_seed, 2 << FIX_SHIFT);
    int wz = (70 << FIX_SHIFT) + fx_random(&g_seed, 2 << FIX_SHIFT);
    int vx = fx_random(&g_seed, 1200) - 600;
    int vz = fx_random(&g_seed, 1200) - 600;
    int vy = -650 - fx_random(&g_seed, 750);
    int life = 36 + fx_random(&g_seed, 16);
    spark(wx, wy, wz, vx, vy, vz, (i & 1) ? 0x89A : 0x678, life, 3);
  }
}

/* Initialize Sun 2 cradle and neck state on world entry. */
static void sun2_begin(void){
  sun2_floats = 0;
  sun2_cracked = 0;
  sun2_neck_intact = 0;
  sun2_neck_break = 0;
  sun2_neck_timer = 0;
  sun2_strain = 0;
  if ((HERE->suns & 4) || world_get(147, 79, 75) != BLOCK_STAR) return;
  /* Aim the pre-mounted fan west (-x, dir 1) so its exhaust blows off the rock rather than upward. */
  if (world_get(143, 78, 75) == BLOCK_FAN) circuit_dir(143, 78, 75, 1);
  if (HERE->flags & FLAG_WAITING){
    sun2_neck_break = 1;
    sun2_neck_timer = -1;
    return;
  }
  sun2_floats = sun2_count_floats();
  sun2_neck_intact = sun2_count_neck();
  if (sun2_floats >= SUN2_READY_FLOATS){
    sun2_cracked = 1;
    sun2_crack_neck(1);
  }
}

/* The neck has already broken. If all slots are taken, retry only
 * the launch, leaving any blocks built across the gap in peace. */
static void sun2_launch(void){
  int which = body_take(SUN2_BOX_X, SUN2_BOX_Y, SUN2_BOX_Z, SUN2_BOX_W, SUN2_BOX_H, SUN2_BOX_D, BODY_HOME);
  if (which < 0){
    HERE->flags |= FLAG_WAITING;
    sun2_neck_timer = -SUN2_AGAIN;
  } else {
    HERE->flags &= ~FLAG_WAITING;
    sun2_neck_break = 0;
    sound_at(SFX_BODY_FREE, bodies[which].x, bodies[which].y, bodies[which].z, 220);
  }
}

/* Drive Sun 2's interactive cues while still attached to its rock: light drips
 * onto empty cradles, pre-mounted fan exhaust, ascending float tones and upward
 * strain, neck cracking with hold-lights, and neck collapse into flight. */
static void sun2_tick(void){
  if ((HERE->suns & 4) || world_get(147, 79, 75) != BLOCK_STAR) return;

  int near = fx_near_hypot(((147 << FIX_SHIFT) + FIX_HALF) - pl.x, ((75 << FIX_SHIFT) + FIX_HALF) - pl.z) < (52 << FIX_SHIFT);

  /* 1. Active neck collapse (0.4 s): sever z=71 first, then z=70 unless player stands on z=70, then release body. */
  if (sun2_neck_break){
    sun2_neck_timer += 1;
    if (sun2_neck_timer == 0) sun2_launch();
    else if (sun2_neck_timer == 4){
      edit_begin();
      for (int x = 147; x <= 148; ++x){
        if (world_get(x, 77, 71) != BLOCK_AIR) set_block(x, 77, 71, BLOCK_AIR);
      }
      edit_end();
      sun2_neck_dust(16);
      sound_at(SFX_BREAK_STONE, (148 << FIX_SHIFT), (77 << FIX_SHIFT), (71 << FIX_SHIFT) + FIX_HALF, 220);
      g_quake = fx_max(g_quake, 22);
    } else if (sun2_neck_timer == 12){
      edit_begin();
      for (int x = 147; x <= 148; ++x){
        if (world_get(x, 76, 71) != BLOCK_AIR) set_block(x, 76, 71, BLOCK_AIR);
      }
      edit_end();
      sun2_neck_dust(18);
      sound_at(SFX_BREAK_STONE, (148 << FIX_SHIFT), (76 << FIX_SHIFT), (71 << FIX_SHIFT) + FIX_HALF, 230);
      g_quake = fx_max(g_quake, 24);
    } else if (sun2_neck_timer == 20){
      int px = pl.x >> FIX_SHIFT;
      int pz = pl.z >> FIX_SHIFT;
      int on_z70 = (pz == 70 && px >= 146 && px <= 149);
      if (!on_z70){
        edit_begin();
        for (int x = 147; x <= 148; ++x){
          for (int y = 76; y <= 77; ++y){
            if (world_get(x, y, 70) != BLOCK_AIR) set_block(x, y, 70, BLOCK_AIR);
          }
        }
        edit_end();
      }
      sun2_neck_dust(20);
      sound_at(SFX_GATE_OPEN, (148 << FIX_SHIFT), (77 << FIX_SHIFT), (71 << FIX_SHIFT) + FIX_HALF, 210);
      g_quake = fx_max(g_quake, 26);
      sun2_launch();
    }
    return;
  }

  /* 2. Check float count on the rock every 4 ticks: answer each new float and crack the neck at 6 added. */
  if ((g_ticks & 3) == 0){
    int cur = sun2_count_floats();
    if (cur > sun2_floats){
      int added = fx_clamp(cur - SUN2_BASE_FLOATS, 1, 6);
      int tone = added >= 6 ? SFX_FLOAT_CARRIES : (SFX_FLOAT_0 + fx_min(added - 1, 3));
      sound_at(tone, (147 << FIX_SHIFT) + FIX_HALF, (78 << FIX_SHIFT), (75 << FIX_SHIFT) + FIX_HALF, 225);
      sound_at(SFX_STILL_MOVE, (148 << FIX_SHIFT), (77 << FIX_SHIFT), (71 << FIX_SHIFT), 145);
      g_quake = fx_max(g_quake, 14 + added * 3);
      if (pl.ground && pl.x >= (143 << FIX_SHIFT) && pl.x < (152 << FIX_SHIFT) && pl.z >= (72 << FIX_SHIFT) && pl.z < (79 << FIX_SHIFT)){
        pl.vy = fx_max(pl.vy, 1800);
      }
      /* Upward float surge along the rock rim + dust cascading from the strained neck. */
      for (int s = 0; s < 14; ++s){
        int rx = (143 + fx_random(&g_seed, 9)) << FIX_SHIFT;
        int rz = (72 + fx_random(&g_seed, 7)) << FIX_SHIFT;
        spark(rx + FIX_HALF, (78 << FIX_SHIFT) + FIX_HALF, rz + FIX_HALF, 0, 4400 + added * 250, 0, 0xFAC, 34, 4);
      }
      sun2_neck_dust(12 + added * 2);
      if (cur >= SUN2_READY_FLOATS && !sun2_cracked){
        sun2_cracked = 1;
        sun2_crack_neck(0);
        sun2_neck_intact = sun2_count_neck();
        sound_at(SFX_GATE_OPEN, (148 << FIX_SHIFT), (77 << FIX_SHIFT), (71 << FIX_SHIFT), 235);
        g_quake = fx_max(g_quake, 32);
        sun2_neck_dust(24);
        for (int h = 0; h < 3; ++h){
          spark_fly((147 << FIX_SHIFT) + FIX_HALF, (79 << FIX_SHIFT) + FIX_HALF, (75 << FIX_SHIFT) + FIX_HALF,
                    (148 << FIX_SHIFT), (77 << FIX_SHIFT) + FIX_HALF, (71 << FIX_SHIFT) + FIX_HALF, SUN2_HOLD_LIGHT, 48 + h * 14);
        }
      }
    }
    sun2_floats = cur;

    /* One stroke into any block of the cracked neck collapses the whole neck in 0.4 s, and
     * without one it gives way by itself, groaning and shaking, a few seconds later; but not
     * under somebody's feet. Whoever is on the rock then rides to the ring with it. */
    if (sun2_cracked){
      int cur_neck = sun2_count_neck();
      /* Somebody can stand here indefinitely. Cap the tremor and
       * the dust budget while waiting for them to step away. */
      if (sun2_strain < SUN2_HOLDS) sun2_strain += 4;
      if (sun2_strain % SUN2_GROANS < 4){
        sound_at(SFX_STILL_MOVE, (148 << FIX_SHIFT), (77 << FIX_SHIFT), (71 << FIX_SHIFT), 170 + sun2_strain / 4);
        g_quake = fx_max(g_quake, 14 + sun2_strain / 12);
        sun2_neck_dust(10 + sun2_strain / 16);
      }
      int px = pl.x >> FIX_SHIFT;
      int pz = pl.z >> FIX_SHIFT;
      int on_neck = px >= 146 && px <= 149 && pz >= 70 && pz <= 71;
      if (cur_neck < sun2_neck_intact || (sun2_strain >= SUN2_HOLDS && !on_neck)){
        sun2_neck_break = 1;
        sun2_neck_timer = 0;
        sun2_neck_dust(18);
        sound_at(SFX_BREAK_STONE, (148 << FIX_SHIFT), (77 << FIX_SHIFT), (71 << FIX_SHIFT) + FIX_HALF, 230);
        g_quake = fx_max(g_quake, 24);
        return;
      }
      sun2_neck_intact = cur_neck;
    } else {
      sun2_neck_intact = sun2_count_neck();
    }
  }

  if (!near) return;

  /* 3. Pre-mounted east-pushing fan at (143, 78, 75) blows visible wind streams west. */
  if (world_get(143, 78, 75) == BLOCK_FAN && (g_ticks % 6) == 0){
    int wy = (78 << FIX_SHIFT) + FIX_HALF + fx_random(&g_seed, 28000) - 14000;
    int wz = (75 << FIX_SHIFT) + FIX_HALF + fx_random(&g_seed, 28000) - 14000;
    spark((143 << FIX_SHIFT) - 4000, wy, wz, -5200, 150, fx_random(&g_seed, 500) - 250, 0xEED, 28, 4);
  }

  /* 4. Before ready: drip a drop of light onto each empty rim cradle every ~2 s, matching light_drips elsewhere. */
  if (!sun2_cracked){
    for (int i = 0; i < SUN2_CRADLES; ++i){
      int cx = sun2_cradles[i][0];
      int cz = sun2_cradles[i][1];
      if (world_get(cx, 78, cz) == BLOCK_FLOAT) continue;
      light_drips((cx << FIX_SHIFT) + FIX_HALF, 86 << FIX_SHIFT, (cz << FIX_SHIFT) + FIX_HALF, 78 << FIX_SHIFT, 20 + i);
    }
  } else {
    /* Once cracked: hold-lights fly from the star to the cracked neck and dust falls steadily. */
    if (g_ticks % 44 == 0){
      spark_fly((147 << FIX_SHIFT) + FIX_HALF, (79 << FIX_SHIFT) + FIX_HALF, (75 << FIX_SHIFT) + FIX_HALF,
                (148 << FIX_SHIFT), (77 << FIX_SHIFT) + FIX_HALF, (71 << FIX_SHIFT) + FIX_HALF, SUN2_HOLD_LIGHT, 52);
      spark_fly((147 << FIX_SHIFT) + FIX_HALF, (79 << FIX_SHIFT) + FIX_HALF, (75 << FIX_SHIFT) + FIX_HALF,
                (147 << FIX_SHIFT) + FIX_HALF, (77 << FIX_SHIFT) + FIX_HALF, (71 << FIX_SHIFT) + FIX_HALF, 0xFFE, 64);
    }
    if (g_ticks % 26 == 0) sun2_neck_dust(3);
  }
}

void drift_begin(void){
  move_timer = 0;
  move_kind = MOVE_ROLL;
  move_dir = 1;
  move_cool = 95;
  move_cycle = 0;
  heave_y = 0;
  weights = 0;
  last_blocks = 0;
  ship_recall_cool = 0;
  ship_empty_ticks = 0;
  ship_mooring = 0;
  lift_mark_from = 0;
  lift_wait = 0;
  sun1_gives = 0;
  aboard = 0;
  nest_wait = 0;
  for (int i = 0; i < g_mark_count; ++i){
    if (g_marks[i].kind == MARK_BODY && g_marks[i].p[3] == BODY_LIFT) lift_mark_from = i + 1;
  }
  for (int i = 0; i < thing_count; ++i) if (things[i].kind == THING_PROP && things[i].model == MODEL_KITE_FLYER) things[i].pose = POSE_KITE_FLYER_SIT;
  for (int r = 1; r < 4; ++r) rings[r] = thing_find(THING_SIGNAL, RING_MARK + r);
  if (HERE->flags & FLAG_NEST) drift_open(1);
  road_begin();
  sun2_begin();
}

/* What drips from the suns of other worlds drips here from the places they have fallen
 * out of. The first one still lies under its own. */
static void rings_drip(void){
  for (int r = 1; r < 4; ++r){
    struct Thing* ring = rings[r];
    struct Thing* sun = thing_find(THING_SUN, r);
    if (!ring || !sun || sun->state) continue;
    if (fx_near_hypot(ring->x - pl.x, ring->z - pl.z) > 80 << FIX_SHIFT && fx_near_hypot(sun->x - pl.x, sun->z - pl.z) > 40 << FIX_SHIFT) continue;
    /* And from wherever the sun is now small lights fly to where it belongs. */
    if (g_ticks % LONGING == r * 20){
      int far = fx_near_hypot(ring->x - sun->x, ring->z - sun->z) >> FIX_SHIFT;
      for (int i = 0; i < 3; ++i) spark_fly(sun->x, sun->y + FIX_ONE * 2, sun->z, ring->x, ring->y + FIX_ONE * 2, ring->z, 0xFFE, 90 + far * 2 + i * 16);
    }
    int under = fx_near_hypot(ring->x - sun->x, ring->z - sun->z) < 2 << FIX_SHIFT && sun->y < ring->y;
    light_drips(ring->x, ring->y + (3 << FIX_SHIFT), ring->z, under ? sun->y + (2 << FIX_SHIFT) : 0, r);
  }
}

/* Draw bright thin pale tension lines up intact taut ropes of the lift and Sun 1,
 * send rising guiding lights from the lift up to Sun 1 Court, flake dust from the
 * wooden bollards, and emit an occasional soft creak only when standing nearby. */
static void tethers_strain(void){
  static short lift_ropes[2][3] = {{87, 63, 147}, {90, 63, 147}};

  /* Lift: thin light tension sparks, bollard dust, rare soft creak, and lights rising to Sun 1 Court. */
  if (fx_near_hypot(LIFT_BASE_X - pl.x, LIFT_BASE_Z - pl.z) < (42 << FIX_SHIFT)){
    int intact = 0;
    for (int i = 0; i < 2; ++i){
      int rx = lift_ropes[i][0];
      int py = lift_ropes[i][1];
      int rz = lift_ropes[i][2];
      if (world_get(rx, py + 1, rz) != BLOCK_ROPEWORK) continue;
      intact += 1;
      int wx = (rx << FIX_SHIFT) + FIX_HALF;
      int wz = (rz << FIX_SHIFT) + FIX_HALF;
      if ((g_ticks % 6) == (i * 3)){
        /* Crisp bright pale line rising straight up the center of the rope at person height. */
        spark(wx, (py + 1) << FIX_SHIFT, wz, 0, 3800, 0, 0xFFE, 44, 3);
      }
      if (g_ticks % 160 == 10){
        /* Dust flaking off the wooden bollard on each surge. */
        int wy = (py << FIX_SHIFT) + 54000;
        for (int k = 0; k < 4; ++k){
          int vx = fx_random(&g_seed, 900) - 450;
          int vz = fx_random(&g_seed, 900) - 450;
          spark(wx + (vx << 4), wy, wz + (vz << 4), vx, -480 - fx_random(&g_seed, 420), vz, 0x8AB, 34, 2);
        }
      }
    }
    if (intact){
      /* Guiding lights rising steadily from the straining lift straight up to Sun 1 Court. */
      if (g_ticks % 22 == 0){
        int lx = LIFT_BASE_X + fx_random(&g_seed, 3 << FIX_SHIFT) - ((3 << FIX_SHIFT) / 2);
        int lz = LIFT_BASE_Z + fx_random(&g_seed, 2 << FIX_SHIFT) - FIX_ONE;
        spark_fly(lx, (67 << FIX_SHIFT) + FIX_HALF, lz, (84 << FIX_SHIFT) + FIX_HALF, (75 << FIX_SHIFT) + FIX_HALF, (144 << FIX_SHIFT) + FIX_HALF, 0xFFE, 78);
      }
      /* Soft creak only when close to the lift and infrequent so it never nags from afar. */
      if (g_ticks % 380 == 10 && fx_near_hypot(LIFT_BASE_X - pl.x, LIFT_BASE_Z - pl.z) < (22 << FIX_SHIFT)){
        sound_at(SFX_WHEEL_TURN, LIFT_BASE_X, (65 << FIX_SHIFT), LIFT_BASE_Z, 120);
      }
    }
  }

  /* Sun 1: thin light tension sparks, bollard dust, and rare soft creak while tied down. */
  if (!(HERE->suns & 2) && fx_near_hypot(SUN1_BASE_X - pl.x, SUN1_BASE_Z - pl.z) < (42 << FIX_SHIFT)){
    int intact = 0;
    for (int i = 0; i < 3; ++i){
      int rx = sun1_ropes[i][0];
      int py = sun1_ropes[i][1];
      int rz = sun1_ropes[i][2];
      if (world_get(rx, py + 1, rz) != BLOCK_ROPEWORK) continue;
      intact += 1;
      int wx = (rx << FIX_SHIFT) + FIX_HALF;
      int wz = (rz << FIX_SHIFT) + FIX_HALF;
      if ((g_ticks % 6) == (i * 2)){
        spark(wx, (py + 1) << FIX_SHIFT, wz, 0, 3800, 0, 0xFFE, 44, 3);
      }
      if (g_ticks % 160 == 85){
        int wy = (py << FIX_SHIFT) + 54000;
        for (int k = 0; k < 4; ++k){
          int vx = fx_random(&g_seed, 900) - 450;
          int vz = fx_random(&g_seed, 900) - 450;
          spark(wx + (vx << 4), wy, wz + (vz << 4), vx, -480 - fx_random(&g_seed, 420), vz, 0x8AB, 34, 2);
        }
      }
    }
    if (intact && g_ticks % 380 == 195 && fx_near_hypot(SUN1_BASE_X - pl.x, SUN1_BASE_Z - pl.z) < (22 << FIX_SHIFT)){
      sound_at(SFX_WHEEL_TURN, SUN1_BASE_X, (77 << FIX_SHIFT), SUN1_BASE_Z, 120);
    }
  }
}

/* Wind comes up through the breaks in the ways and carries dust with it. By that one sees from
 * afar where a way breaks off, also where the far side hides the hole from eye height. */
#define BREATH_NEAR (20 << FIX_SHIFT)
#define BREATH_PACE 4                /* ticks */
#define BREATH_LIGHT 0xFC6           /* as blue as the deep, to be seen before pale wood */
static void gaps_breathe(void){
  if (g_ticks % BREATH_PACE) return;
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind != MARK_GAP || fx_abs(m->x - pl.x) > BREATH_NEAR || fx_abs(m->z - pl.z) > BREATH_NEAR || fx_abs(m->y - pl.y) > BREATH_NEAR) continue;
    int x = m->x + fx_random(&g_seed, m->p[0] << FIX_SHIFT) - (m->p[0] << FIX_SHIFT) / 2;
    int z = m->z + fx_random(&g_seed, m->p[1] << FIX_SHIFT) - (m->p[1] << FIX_SHIFT) / 2;
    spark(x, m->y - FIX_ONE - FIX_HALF, z, 0, 6200, 0, BREATH_LIGHT, 64, 7);
  }
}

void drift_tick(void){
  dock_ship_recall();
  rings_drip();
  tethers_strain();
  road_tick();
  sun2_tick();
  gaps_breathe();
  if ((HERE->suns & 14) == 14 && !(HERE->flags & FLAG_NEST)){
    nest_wait += 1;
    if (nest_wait > 420){
      HERE->flags |= FLAG_NEST;
      drift_open(0);
    }
  }
}

void drift_heart(void){
  if (HERE->suns & 1) return;
  if ((HERE->suns & 14) != 14){
    audio_effect(SFX_LAMP_FADE, 160);
    return;
  }
  realm_sun(0);
  game_gift(ICON_KITE, 420);
  st.gifts |= GIFT_KITE;
}
