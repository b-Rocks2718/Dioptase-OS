/* The silent scenes (S1..S15) and three distant sightings; scene.h defines the
 * line format, vertical interpolation, and visual/audio cues. Each shard scene
 * plays on a stage origin (scene_stage) set 4 to 9 blocks ahead of where the
 * player stands when pressing E, with the hanging shard light at the front edge
 * of the stage and every figure framed within a 60-degree view. */
#include "game.h"
#include "models.h"
#include "scene.h"

/* S1 — Island, tower door terrace (stage 120, 52, 121; shard 120.5, 46, 128.5):
 * eight figures step out onto the high terrace before the dark door with lamps,
 * pause under the black sky, one lifts a lamp high, and two bright stars kindle
 * overhead. (26 s = 1560 ticks) */
static struct Line scene_s1[36] = {
  /* Eight emerge from the terrace flanks onto the flat stone before the tower door. */
  {MODEL_GARDENER, 0, 200, POSE_GARDENER_WALK, POSES_GARDENER_WALK, 9, -24, 6, -10, 4, 0, 0, 0, 0},
  {MODEL_HAND_LAMP, 0, 560, POSE_HAND_LAMP_LIT, 1, 30, -22, 8, -10, 6, 0, 8, 8, LINE_GLOW},
  {MODEL_DIVER, 30, 240, POSE_DIVER_WALK, POSES_DIVER_WALK, 9, -24, 2, -18, 2, 0, 0, 0, 0},
  {MODEL_HAND_LAMP, 30, 1260, POSE_HAND_LAMP_LIT, 1, 30, -22, 4, -18, 4, 0, 8, 8, LINE_GLOW},
  {MODEL_KITE_FLYER, 60, 260, POSE_KITE_FLYER_RUN, POSES_KITE_FLYER_RUN, 7, 24, 6, 2, 2, 180, 0, 0, 0},
  {MODEL_MACHINIST, 80, 280, POSE_MACHINIST_WALK, POSES_MACHINIST_WALK, 7, -24, 8, -14, 8, 0, 0, 0, 0},
  {MODEL_SINGER, 110, 310, POSE_SINGER_WALK, POSES_SINGER_WALK, 9, -24, 4, -22, 6, 0, 0, 0, 0},
  {MODEL_SMITH, 140, 340, POSE_SMITH_WALK, POSES_SMITH_WALK, 11, 24, 4, -4, 6, 180, 0, 0, 0},
  {MODEL_GRANDMOTHER, 170, 370, POSE_GRANDMOTHER_WALK, POSES_GRANDMOTHER_WALK, 12, 24, 6, 10, 4, 180, 0, 0, 0},
  {MODEL_EIGHTH, 200, 400, POSE_EIGHTH_CARRY_LADDER, POSES_EIGHTH_CARRY_LADDER, 10, 24, 2, 18, 2, 180, 0, 0, 0},
  /* Pause: all eight stand across the terrace facing south/up under the black sky. */
  {MODEL_GARDENER, 200, 560, POSE_GARDENER_STAND, POSES_GARDENER_STAND, 30, -10, 4, -10, 4, 90, 0, 0, 0},
  {MODEL_DIVER, 240, 1260, POSE_DIVER_STAND, POSES_DIVER_STAND, 32, -18, 2, -18, 2, 80, 0, 0, 0},
  {MODEL_KITE_FLYER, 260, 1060, POSE_KITE_FLYER_STAND, POSES_KITE_FLYER_STAND, 26, 2, 2, 2, 2, 95, 0, 0, 0},
  {MODEL_MACHINIST, 280, 1560, POSE_MACHINIST_STAND, POSES_MACHINIST_STAND, 24, -14, 8, -14, 8, 85, 0, 0, 0},
  {MODEL_SINGER, 310, 1560, POSE_SINGER_STAND, POSES_SINGER_STAND, 30, -22, 6, -22, 6, 70, 0, 0, 0},
  {MODEL_SMITH, 340, 1560, POSE_SMITH_STAND, POSES_SMITH_STAND, 34, -4, 6, -4, 6, 90, 0, 0, 0},
  {MODEL_GRANDMOTHER, 370, 1160, POSE_GRANDMOTHER_STAND, POSES_GRANDMOTHER_STAND, 34, 10, 4, 10, 4, 105, 0, 0, 0},
  {MODEL_EIGHTH, 400, 1560, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 34, 18, 2, 18, 2, 115, 0, 0, 0},
  {MODEL_LADDER, 400, 1560, POSE_LADDER_UPRIGHT, 1, 60, 22, 0, 22, 0, 90, 0, 0, 0},
  /* Beat 2: the gardener lifts her lamp high above her head and holds it. */
  {MODEL_GARDENER, 560, 1560, POSE_GARDENER_LIFT_LAMP, POSES_GARDENER_LIFT_LAMP, 28, -10, 4, -10, 4, 90, 0, 0, 0},
  {MODEL_HAND_LAMP, 560, 740, POSE_HAND_LAMP_LIT, 1, 30, -10, 6, -10, 6, 0, 8, 22, LINE_GLOW},
  {MODEL_HAND_LAMP, 740, 1560, POSE_HAND_LAMP_LIT, 1, 30, -10, 6, -10, 6, 0, 22, 22, LINE_GLOW},
  /* Beat 3: high above the terrace the first star kindles, then a second answers. */
  {MODEL_CRYSTAL_SMALL, 900, 1560, POSE_CRYSTAL_SMALL_WHITE_GLOW, 1, 60, -8, 2, -8, 2, 0, 42, 42, LINE_SUN | LINE_SPARK},
  {MODEL_CRYSTAL_SMALL, 1080, 1560, POSE_CRYSTAL_SMALL_WHITE_GLOW, 1, 60, 8, 0, 8, 0, 45, 48, 48, LINE_GLOW | LINE_SPARK},
  /* Beat 4: the kite flyer points up, the grandmother laughs, the diver raises a lamp too. */
  {MODEL_KITE_FLYER, 1060, 1560, POSE_KITE_FLYER_POINT_UP, POSES_KITE_FLYER_POINT_UP, 30, 2, 2, 2, 2, 95, 0, 0, 0},
  {MODEL_GRANDMOTHER, 1160, 1560, POSE_GRANDMOTHER_LAUGH, POSES_GRANDMOTHER_LAUGH, 18, 10, 4, 10, 4, 105, 0, 0, 0},
  {MODEL_DIVER, 1260, 1560, POSE_DIVER_LIFT_LAMP, POSES_DIVER_LIFT_LAMP, 28, -18, 2, -18, 2, 80, 0, 0, 0},
  {MODEL_HAND_LAMP, 1260, 1400, POSE_HAND_LAMP_LIT, 1, 30, -18, 4, -18, 4, 0, 8, 22, LINE_GLOW},
  {MODEL_HAND_LAMP, 1400, 1560, POSE_HAND_LAMP_LIT, 1, 30, -18, 4, -18, 4, 0, 22, 22, LINE_GLOW},
  {-1, 1560, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S2 — Underwood, the greenhouse (stage 91, 50, 161; shard 90.5, 50, 166.5):
 * the gardener plants under the glass roof, on the very spot where the stump of a
 * great root stands today, while the others gather round in a clear semicircle;
 * a pause; something green sprouts, grows straight up to the bud under the roof, and
 * it is day in the house; they clap and laugh. (24 s, and a while longer) */
static struct Line scene_s2[36] = {
  /* Gardener enters from west with watering can and kneels in front of the spot (0, -8). */
  {MODEL_GARDENER, 0, 180, POSE_GARDENER_WALK, POSES_GARDENER_WALK, 8, -20, 10, 1, 2, 340, 0, 0, 0},
  {MODEL_WATERING_CAN, 0, 180, POSE_WATERING_CAN_IDLE, 1, 60, -18, 12, 6, 6, 340, 4, 0, 0},
  {MODEL_WATERING_CAN, 180, 1440, POSE_WATERING_CAN_IDLE, 1, 60, 6, 6, 6, 6, 340, 0, 0, 0},
  {MODEL_GARDENER, 180, 560, POSE_GARDENER_KNEEL_PLANT, POSES_GARDENER_KNEEL_PLANT, 24, 1, 2, 1, 2, 265, 0, 0, 0},
  /* The other seven gather in a neat open semicircle within +-2.5 blocks. */
  {MODEL_DIVER, 60, 210, POSE_DIVER_CARRY_OAR, POSES_DIVER_CARRY_OAR, 9, -22, 8, -18, -8, 300, 0, 0, 0},
  {MODEL_DIVER, 210, 1440, POSE_DIVER_STAND, POSES_DIVER_STAND, 28, -18, -8, -18, -8, 0, 0, 0, 0},
  {MODEL_KITE_FLYER, 90, 220, POSE_KITE_FLYER_RUN, POSES_KITE_FLYER_RUN, 6, 20, 8, 14, -6, 245, 0, 0, 0},
  {MODEL_KITE_FLYER, 220, 1020, POSE_KITE_FLYER_STAND, POSES_KITE_FLYER_STAND, 24, 14, -6, 14, -6, 185, 0, 0, 0},
  {MODEL_MACHINIST, 120, 250, POSE_MACHINIST_WALK, POSES_MACHINIST_WALK, 6, 20, 14, 14, 9, 220, 0, 0, 0},
  {MODEL_MACHINIST, 250, 1040, POSE_MACHINIST_STAND, POSES_MACHINIST_STAND, 22, 14, 9, 14, 9, 230, 0, 0, 0},
  {MODEL_SINGER, 150, 280, POSE_SINGER_WALK, POSES_SINGER_WALK, 8, 22, 4, 18, 2, 200, 0, 0, 0},
  {MODEL_SINGER, 280, 1060, POSE_SINGER_STAND, POSES_SINGER_STAND, 28, 18, 2, 18, 2, 210, 0, 0, 0},
  {MODEL_SMITH, 180, 320, POSE_SMITH_WALK, POSES_SMITH_WALK, 10, -22, 2, -18, 0, 0, 0, 0, 0},
  {MODEL_SMITH, 320, 1440, POSE_SMITH_STAND, POSES_SMITH_STAND, 30, -18, 0, -18, 0, 350, 0, 0, 0},
  {MODEL_GRANDMOTHER, 200, 360, POSE_GRANDMOTHER_WALK, POSES_GRANDMOTHER_WALK, 11, 20, -2, 15, -16, 250, 0, 0, 0},
  {MODEL_GRANDMOTHER, 360, 1020, POSE_GRANDMOTHER_SIT, POSES_GRANDMOTHER_SIT, 40, 15, -16, 15, -16, 150, 0, 0, 0},
  {MODEL_EIGHTH, 230, 380, POSE_EIGHTH_CARRY_LADDER, POSES_EIGHTH_CARRY_LADDER, 10, -20, 10, -10, 8, 350, 0, 0, 0},
  {MODEL_EIGHTH, 380, 1440, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 32, -10, 8, -10, 8, 315, 0, 0, 0},
  {MODEL_LADDER, 380, 1440, POSE_LADDER_UPRIGHT, 1, 60, -16, 8, -16, 8, 0, 0, 0, 0},
  /* Pause: Gardener steps back and everyone watches the bare earth. */
  {MODEL_GARDENER, 560, 620, POSE_GARDENER_WALK, POSES_GARDENER_WALK, 10, 1, 2, 8, 0, 345, 0, 0, 0},
  {MODEL_GARDENER, 620, 980, POSE_GARDENER_STAND, POSES_GARDENER_STAND, 28, 8, 0, 8, 0, 225, 0, 0, 0},
  /* Something green rises from the soil, and does not stop before it touches the bud. */
  {MODEL_FERN, 760, 1000, POSE_FERN_SWAY, POSES_FERN_SWAY, 24, 0, -8, 0, -8, 0, 8, 108, LINE_SPARK | LINE_SHOOT},
  /* It stays for a while when they have gone. */
  {MODEL_FERN, 1000, 1800, POSE_FERN_SWAY, POSES_FERN_SWAY, 24, 0, -8, 0, -8, 0, 108, 108, LINE_SPARK | LINE_SHOOT | LINE_DAWN | LINE_NOTE(0)},
  {MODEL_MOSS_CUSHION, 840, 1440, POSE_MOSS_CUSHION_PLUMP, 1, 60, 3, -6, 3, -6, 30, 0, 0, LINE_SPARK},
  {MODEL_FERN, 900, 1440, POSE_FERN_SWAY, POSES_FERN_SWAY, 28, -2, -6, -2, -6, 60, 0, 0, 0},
  {MODEL_MUSHROOM_SMALL, 940, 1440, POSE_MUSHROOM_SMALL_PALE, 1, 60, -3, -5, -3, -5, 0, 0, 0, 0},
  /* Joy: clapping, laughing, singing, counting. */
  {MODEL_GARDENER, 980, 1440, POSE_GARDENER_CLAP, POSES_GARDENER_CLAP, 10, 8, 0, 8, 0, 225, 0, 0, 0},
  {MODEL_GRANDMOTHER, 1020, 1440, POSE_GRANDMOTHER_LAUGH, POSES_GRANDMOTHER_LAUGH, 16, 15, -16, 15, -16, 150, 0, 0, 0},
  {MODEL_KITE_FLYER, 1020, 1440, POSE_KITE_FLYER_POINT_UP, POSES_KITE_FLYER_POINT_UP, 26, 14, -6, 14, -6, 185, 0, 0, 0},
  {MODEL_MACHINIST, 1040, 1440, POSE_MACHINIST_COUNT, POSES_MACHINIST_COUNT, 12, 14, 9, 14, 9, 230, 0, 0, 0},
  {MODEL_SINGER, 1060, 1440, POSE_SINGER_SING, POSES_SINGER_SING, 18, 18, 2, 18, 2, 210, 0, 0, 0},
  {-1, 1800, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S3 — Underwood, hall under the tree (stage 120, 28, 130; shard 120.5, 28, 136.0):
 * the gardener sits by her lamp, the eighth lays a coat gently around her on
 * the near side, she pats his arm; he leaves, turns back once, and green crystal grows. */
static struct Line scene_s3[24] = {
  {MODEL_HAND_LAMP, 0, 1560, POSE_HAND_LAMP_LIT, 1, 60, -18, 4, -18, 4, 0, 0, 0, LINE_GLOW},
  {MODEL_WATERING_CAN, 0, 1560, POSE_WATERING_CAN_IDLE, 1, 60, -20, -4, -20, -4, 60, 0, 0, 0},
  {MODEL_GARDENER, 0, 160, POSE_GARDENER_WALK, POSES_GARDENER_WALK, 10, 12, 4, -8, -2, 195, 0, 0, 0},
  {MODEL_GARDENER, 160, 260, POSE_GARDENER_SIT_DOWN, POSES_GARDENER_SIT_DOWN, 32, -8, -2, -8, -2, 55, 0, 0, 0},
  {MODEL_GARDENER, 260, 680, POSE_GARDENER_SIT, POSES_GARDENER_SIT, 50, -8, -2, -8, -2, 55, 0, 0, 0},
  /* Eighth walks in from east carrying folded coat/blanket and lays it around her from the side. */
  {MODEL_EIGHTH, 300, 500, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 11, 20, 2, 2, -2, 180, 0, 0, 0},
  {MODEL_BLANKET, 300, 500, POSE_BLANKET_FOLDED, 1, 60, 18, 2, 0, -1, 180, 8, 8, 0},
  {MODEL_EIGHTH, 500, 680, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 40, 2, -2, 2, -2, 165, 0, 0, 0},
  {MODEL_BLANKET, 500, 660, POSE_BLANKET_FOLDED, 1, 60, 0, -1, -8, -2, 55, 8, 4, 0},
  {MODEL_BLANKET, 660, 1560, POSE_BLANKET_FOLDED, 1, 60, -8, -2, -8, -2, 55, 4, 4, 0},
  /* She lifts her hand briefly to pat his arm; quiet pause together. */
  {MODEL_GARDENER, 680, 780, POSE_GARDENER_CLAP, 1, 60, -8, -2, -8, -2, 25, 0, 0, LINE_SPARK},
  {MODEL_GARDENER, 780, 1560, POSE_GARDENER_SIT, POSES_GARDENER_SIT, 50, -8, -2, -8, -2, 55, 0, 0, 0},
  {MODEL_EIGHTH, 680, 920, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 32, 2, -2, 2, -2, 165, 0, 0, 0},
  /* He leaves east, stops to look back once, then walks on while green crystal grows. */
  {MODEL_EIGHTH, 920, 1120, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 11, 2, -2, 14, 2, 15, 0, 0, 0},
  {MODEL_EIGHTH, 1120, 1300, POSE_EIGHTH_LOOK_BACK, POSES_EIGHTH_LOOK_BACK, 44, 14, 2, 14, 2, 15, 0, 0, 0},
  {MODEL_EIGHTH, 1300, 1520, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 11, 14, 2, 22, -4, 325, 0, 0, 0},
  {MODEL_CRYSTAL_SMALL, 1020, 1180, POSE_CRYSTAL_SMALL_GREEN_GLOW, 1, 60, -2, -6, -2, -6, 40, -6, 0, LINE_SPARK},
  {MODEL_CRYSTAL_SMALL, 1180, 1560, POSE_CRYSTAL_SMALL_GREEN_GLOW, 1, 60, -2, -6, -2, -6, 40, 0, 0, 0},
  {MODEL_CRYSTAL_SMALL, 1140, 1560, POSE_CRYSTAL_SMALL_GREEN_GLOW, 1, 60, -14, 4, -14, 4, 130, 0, 0, LINE_SPARK},
  {MODEL_CRYSTAL_MED, 1280, 1560, POSE_CRYSTAL_MED_GREEN_GLOW, 1, 60, -2, 4, -2, 4, 210, 0, 0, LINE_SPARK},
  {MODEL_CRYSTAL_LARGE, 1400, 1560, POSE_CRYSTAL_LARGE_GREEN_GLOW, 1, 60, -14, -6, -14, -6, 300, 0, 0, 0},
  {-1, 1560, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S4 — Still Sea, shoals pool (stage 86, 45, 186; shard 83.5, 45, 181.5):
 * the diver teaches the grandmother to float right in the open near-center pool;
 * friends stand along the far south and west sandbanks facing the pool so no back
 * or post ever stands between the player and the floating pair. (24 s = 1440) */
static struct Line scene_s4[32] = {
  /* Diver and Grandmother step from the west edge straight into the open center pool. */
  {MODEL_DIVER, 0, 220, POSE_DIVER_CARRY_OAR, POSES_DIVER_CARRY_OAR, 9, -22, 0, -4, 4, 20, 0, -10, 0},
  {MODEL_OAR, 220, 1440, POSE_OAR_IDLE, 1, 60, -22, -4, -22, -4, 45, 0, 0, 0},
  {MODEL_GRANDMOTHER, 0, 260, POSE_GRANDMOTHER_WALK, POSES_GRANDMOTHER_WALK, 12, -20, 6, 4, 0, 350, 0, -10, 0},
  /* Friends gather along the far south bank (z=+22..+26) and far west flank, clear of center. */
  {MODEL_GARDENER, 40, 220, POSE_GARDENER_WALK, POSES_GARDENER_WALK, 9, -26, 10, -22, 14, 340, 0, 0, 0},
  {MODEL_GARDENER, 220, 920, POSE_GARDENER_STAND, POSES_GARDENER_STAND, 28, -22, 14, -22, 14, 325, 0, 0, 0},
  {MODEL_KITE_FLYER, 60, 200, POSE_KITE_FLYER_RUN, POSES_KITE_FLYER_RUN, 6, -16, 26, -10, 24, 290, 0, 0, 0},
  {MODEL_KITE_FLYER, 200, 920, POSE_KITE_FLYER_STAND, POSES_KITE_FLYER_STAND, 24, -10, 24, -10, 24, 285, 0, 0, 0},
  {MODEL_MACHINIST, 90, 240, POSE_MACHINIST_WALK, POSES_MACHINIST_WALK, 7, -4, 26, 0, 24, 270, 0, 0, 0},
  {MODEL_MACHINIST, 240, 960, POSE_MACHINIST_STAND, POSES_MACHINIST_STAND, 22, 0, 24, 0, 24, 270, 0, 0, 0},
  {MODEL_SINGER, 110, 260, POSE_SINGER_WALK, POSES_SINGER_WALK, 9, 14, 26, 10, 24, 250, 0, 0, 0},
  {MODEL_SINGER, 260, 960, POSE_SINGER_STAND, POSES_SINGER_STAND, 28, 10, 24, 10, 24, 255, 0, 0, 0},
  {MODEL_SMITH, 130, 280, POSE_SMITH_WALK, POSES_SMITH_WALK, 11, -28, 4, -24, 6, 355, 0, 0, 0},
  {MODEL_SMITH, 280, 1440, POSE_SMITH_STAND, POSES_SMITH_STAND, 30, -24, 6, -24, 6, 350, 0, 0, 0},
  {MODEL_EIGHTH, 150, 300, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 10, 22, 22, 18, 20, 240, 0, 0, 0},
  {MODEL_EIGHTH, 300, 1440, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 30, 18, 20, 18, 20, 240, 0, 0, 0},
  /* Beat 2: Diver demonstrates buoyant floating in the open center pool while Grandmother watches. */
  {MODEL_DIVER, 220, 420, POSE_DIVER_BUOY, POSES_DIVER_BUOY, 24, -4, 4, -2, 6, 330, -10, -4, LINE_SPARK},
  {MODEL_DIVER, 420, 560, POSE_DIVER_BUOY, POSES_DIVER_BUOY, 24, -2, 6, -4, 4, 330, -4, -7, 0},
  {MODEL_GRANDMOTHER, 260, 560, POSE_GRANDMOTHER_STAND, POSES_GRANDMOTHER_STAND, 30, 4, 0, 4, 0, 220, -10, -10, 0},
  /* Beat 3: Grandmother steps out into the pool and floats up buoyantly. */
  {MODEL_DIVER, 560, 920, POSE_DIVER_BUOY, POSES_DIVER_BUOY, 24, -4, 4, -6, 6, 330, -7, -5, 0},
  {MODEL_GRANDMOTHER, 560, 680, POSE_GRANDMOTHER_SIT_DOWN, POSES_GRANDMOTHER_SIT_DOWN, 36, 4, 0, 8, 2, 240, -10, -6, 0},
  {MODEL_GRANDMOTHER, 680, 900, POSE_GRANDMOTHER_SIT, POSES_GRANDMOTHER_SIT, 36, 8, 2, 10, 4, 245, -6, -2, LINE_SPARK},
  /* Beat 4: Everybody laughs and claps from the open south and west banks. */
  {MODEL_GRANDMOTHER, 900, 1180, POSE_GRANDMOTHER_LAUGH, POSES_GRANDMOTHER_LAUGH, 16, 10, 4, 8, 2, 250, -2, -4, 0},
  {MODEL_GRANDMOTHER, 1180, 1440, POSE_GRANDMOTHER_LAUGH, POSES_GRANDMOTHER_LAUGH, 16, 8, 2, 10, 4, 255, -4, -2, 0},
  {MODEL_DIVER, 920, 1440, POSE_DIVER_LIFT_LAMP, POSES_DIVER_LIFT_LAMP, 24, -6, 6, -6, 6, 330, -5, -4, 0},
  {MODEL_GARDENER, 920, 1440, POSE_GARDENER_CLAP, POSES_GARDENER_CLAP, 10, -22, 14, -22, 14, 325, 0, 0, 0},
  {MODEL_KITE_FLYER, 920, 1160, POSE_KITE_FLYER_RUN, POSES_KITE_FLYER_RUN, 6, -10, 24, -16, 22, 295, 0, 0, 0},
  {MODEL_KITE_FLYER, 1160, 1440, POSE_KITE_FLYER_POINT_UP, POSES_KITE_FLYER_POINT_UP, 24, -16, 22, -16, 22, 295, 0, 0, 0},
  {MODEL_MACHINIST, 960, 1440, POSE_MACHINIST_COUNT, POSES_MACHINIST_COUNT, 12, 0, 24, 0, 24, 270, 0, 0, 0},
  {MODEL_SINGER, 960, 1440, POSE_SINGER_SING, POSES_SINGER_SING, 18, 10, 24, 10, 24, 255, 0, 0, 0},
  {-1, 1440, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S5 — Still Sea, jetty of the water tower (stage 119, 45, 142; shard 118.5, 45, 136.5):
 * the diver sits down on the left plank deck clear of lamp 10; the eighth
 * stands in 3/4 profile at the south pier rim holding the line to a pale ghostly
 * boat floating unmistakably in cold light out over the open water. (26 s) */
static struct Line scene_s5[24] = {
  {MODEL_HAND_LAMP, 0, 1560, POSE_HAND_LAMP_LIT, 1, 60, -16, -6, -16, -6, 0, 0, 0, LINE_GLOW},
  {MODEL_OAR, 0, 1560, POSE_OAR_IDLE, 1, 60, -18, -2, -18, -2, 90, 0, 0, 0},
  /* Pale ghostly rowing boat moored off the south-west edge of the pier clearly visible over water. */
  {MODEL_ROWING_BOAT, 0, 280, POSE_ROWING_BOAT_IDLE, 1, 60, -4, 24, -4, 24, 30, -2, -2, 0},
  {MODEL_DIVER, 0, 280, POSE_DIVER_STAND, POSES_DIVER_STAND, 30, -4, 6, -4, 6, 95, 0, 0, 0},
  {MODEL_EIGHTH, 0, 480, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 34, 8, -4, 8, -4, 125, 0, 0, 0},
  /* Beat 2: Diver lets the boat go; it begins drifting as she walks left and sits facing south-east. */
  {MODEL_ROWING_BOAT, 280, 600, POSE_ROWING_BOAT_IDLE, 1, 60, -4, 24, -6, 34, 34, -2, -2, 0},
  {MODEL_DIVER, 280, 480, POSE_DIVER_WALK, POSES_DIVER_WALK, 10, -4, 6, -12, -4, 235, 0, 0, 0},
  {MODEL_DIVER, 480, 600, POSE_DIVER_SIT_DOWN, POSES_DIVER_SIT_DOWN, 36, -12, -4, -12, -4, 45, 0, 0, 0},
  {MODEL_DIVER, 600, 1560, POSE_DIVER_SIT, POSES_DIVER_SIT, 50, -12, -4, -12, -4, 45, 0, 0, 0},
  /* Beat 3: Eighth steps to the south rim in 3/4 profile holding the boat's line. */
  {MODEL_EIGHTH, 480, 620, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 11, 8, -4, 2, 6, 125, 0, 0, 0},
  {MODEL_EIGHTH, 620, 1140, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 44, 2, 6, 2, 6, 120, 0, 0, 0},
  {MODEL_REEL_OF_STRING, 620, 1140, POSE_REEL_OF_STRING_IDLE, 1, 60, 0, 11, 0, 11, 120, 4, 4, 0},
  {MODEL_ROWING_BOAT, 600, 880, POSE_ROWING_BOAT_IDLE, 1, 60, -6, 34, -6, 36, 38, -2, -1, 0},
  {MODEL_ROWING_BOAT, 880, 1140, POSE_ROWING_BOAT_IDLE, 1, 60, -6, 36, -6, 34, 30, -1, -2, 0},
  /* Beat 4: He lets go at last; the ghostly boat drifts away and blue crystal grows around her. */
  {MODEL_ROWING_BOAT, 1140, 1560, POSE_ROWING_BOAT_IDLE, 1, 60, -6, 34, -10, 58, 42, -2, -2, 0},
  {MODEL_EIGHTH, 1140, 1340, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 34, 2, 6, 2, 6, 120, 0, 0, 0},
  {MODEL_EIGHTH, 1340, 1560, POSE_EIGHTH_LOOK_BACK, POSES_EIGHTH_LOOK_BACK, 44, 2, 6, 2, 6, 215, 0, 0, 0},
  {MODEL_CRYSTAL_SMALL, 960, 1560, POSE_CRYSTAL_SMALL_BLUE_GLOW, 1, 60, -16, -8, -16, -8, 20, 0, 0, LINE_SPARK},
  {MODEL_CRYSTAL_MED, 1160, 1560, POSE_CRYSTAL_MED_BLUE_GLOW, 1, 60, -6, -2, -6, -2, 150, 0, 0, LINE_SPARK},
  {MODEL_CRYSTAL_LARGE, 1340, 1560, POSE_CRYSTAL_LARGE_BLUE_GLOW, 1, 60, -14, -10, -14, -10, 270, 0, 0, 0},
  {-1, 1560, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S6 — Drift, Lift Court terrace before the Tethered Lift (stage 89, 63, 155; shard 83.5, 63, 155.5):
 * looking east across the open stone terrace into the wide sky, the kite flyer rides a
 * lifting crystal rock while four friends cling to its trailing rope and are pulled
 * right-to-left across the open court. (24 s) */
static struct Line scene_s6[34] = {
  /* Beat 1: Kite flyer runs onto the floating rock slab; four friends hold the trailing rope. */
  {MODEL_CRYSTAL_LARGE, 0, 280, POSE_CRYSTAL_LARGE_WHITE_GLOW, 1, 60, 0, 6, 0, 6, 0, 0, 0, 0},
  {MODEL_GLASS_FLOAT, 0, 280, POSE_GLASS_FLOAT_IDLE, 1, 60, 0, 6, 0, 6, 0, 0, 0, 0},
  {MODEL_KITE_FLYER, 0, 200, POSE_KITE_FLYER_RUN, POSES_KITE_FLYER_RUN, 6, -4, 22, 0, 6, 280, 0, 0, 0},
  {MODEL_KITE_FLYER, 200, 280, POSE_KITE_FLYER_FLY_KITE, POSES_KITE_FLYER_FLY_KITE, 16, 0, 6, 0, 6, 270, 14, 14, 0},
  {MODEL_KITE, 160, 280, POSE_KITE_FLY, 1, 60, 0, 4, 0, 2, 270, 28, 36, LINE_GLOW},
  {MODEL_GARDENER, 0, 280, POSE_GARDENER_STAND, POSES_GARDENER_STAND, 28, 2, 12, 2, 12, 270, 0, 0, 0},
  {MODEL_DIVER, 0, 280, POSE_DIVER_STAND, POSES_DIVER_STAND, 28, 4, 18, 4, 18, 270, 0, 0, 0},
  {MODEL_MACHINIST, 0, 280, POSE_MACHINIST_STAND, POSES_MACHINIST_STAND, 24, 6, 22, 6, 22, 270, 0, 0, 0},
  {MODEL_EIGHTH, 0, 280, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 30, 8, 26, 8, 26, 270, 0, 0, 0},
  {MODEL_GRANDMOTHER, 0, 1080, POSE_GRANDMOTHER_SIT, POSES_GRANDMOTHER_SIT, 40, -10, -14, -10, -14, 50, 0, 0, 0},
  /* Beat 2: The wind catches and the rock lifts off the stone terrace into clear sky. */
  {MODEL_CRYSTAL_LARGE, 280, 560, POSE_CRYSTAL_LARGE_WHITE_GLOW, 1, 60, 0, 6, 2, 0, 15, 0, 14, LINE_SPARK},
  {MODEL_KITE_FLYER, 280, 560, POSE_KITE_FLYER_FLY_KITE, POSES_KITE_FLYER_FLY_KITE, 12, 0, 6, 2, 0, 270, 14, 30, 0},
  {MODEL_KITE, 280, 560, POSE_KITE_FLY, 1, 60, 0, 2, 4, -6, 270, 36, 52, LINE_GLOW},
  {MODEL_REEL_OF_STRING, 280, 560, POSE_REEL_OF_STRING_IDLE, 1, 60, 2, 10, 4, 4, 270, 6, 14, 0},
  {MODEL_GARDENER, 280, 560, POSE_GARDENER_WALK, POSES_GARDENER_WALK, 8, 2, 12, 4, 6, 270, 0, 0, 0},
  {MODEL_DIVER, 280, 560, POSE_DIVER_WALK, POSES_DIVER_WALK, 8, 4, 18, 6, 12, 270, 0, 0, 0},
  {MODEL_MACHINIST, 280, 560, POSE_MACHINIST_WALK, POSES_MACHINIST_WALK, 6, 6, 22, 8, 16, 270, 0, 0, 0},
  {MODEL_EIGHTH, 280, 560, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 8, 8, 26, 10, 20, 270, 0, 0, 0},
  /* Beat 3: The rock sails across the open sky pulling the whole line behind it. */
  {MODEL_CRYSTAL_LARGE, 560, 1080, POSE_CRYSTAL_LARGE_WHITE_GLOW, 1, 60, 2, 0, 4, -14, 30, 14, 24, LINE_SPARK},
  {MODEL_KITE_FLYER, 560, 1080, POSE_KITE_FLYER_FLY_KITE, POSES_KITE_FLYER_FLY_KITE, 10, 2, 0, 4, -14, 270, 30, 40, 0},
  {MODEL_KITE, 560, 1080, POSE_KITE_FLY, 1, 60, 4, -6, 6, -18, 270, 52, 62, LINE_GLOW},
  {MODEL_REEL_OF_STRING, 560, 1080, POSE_REEL_OF_STRING_IDLE, 1, 60, 4, 4, 6, -10, 270, 14, 18, 0},
  {MODEL_GARDENER, 560, 1080, POSE_GARDENER_WALK, POSES_GARDENER_WALK, 6, 4, 6, 6, -8, 275, 0, 4, 0},
  {MODEL_DIVER, 560, 1080, POSE_DIVER_BUOY, POSES_DIVER_BUOY, 16, 6, 12, 8, -2, 275, 0, 7, 0},
  {MODEL_MACHINIST, 560, 1080, POSE_MACHINIST_WALK, POSES_MACHINIST_WALK, 5, 8, 16, 10, 4, 275, 0, 2, 0},
  {MODEL_EIGHTH, 560, 1080, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 6, 10, 20, 12, 10, 275, 0, 0, 0},
  /* Beat 4: Settling gently over the court; clapping and laughter. */
  {MODEL_CRYSTAL_LARGE, 1080, 1440, POSE_CRYSTAL_LARGE_WHITE_GLOW, 1, 60, 4, -14, 4, -14, 30, 24, 4, 0},
  {MODEL_KITE_FLYER, 1080, 1440, POSE_KITE_FLYER_POINT_UP, POSES_KITE_FLYER_POINT_UP, 24, 4, -14, 4, -14, 135, 40, 20, 0},
  {MODEL_KITE, 1080, 1440, POSE_KITE_FLY, 1, 60, 6, -18, 4, -16, 270, 62, 42, LINE_GLOW},
  {MODEL_GARDENER, 1080, 1440, POSE_GARDENER_CLAP, POSES_GARDENER_CLAP, 10, 6, -8, 6, -8, 145, 0, 0, 0},
  {MODEL_DIVER, 1080, 1440, POSE_DIVER_STAND, POSES_DIVER_STAND, 26, 8, -2, 8, -2, 155, 0, 0, 0},
  {MODEL_EIGHTH, 1080, 1440, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 28, 12, 10, 12, 10, 165, 0, 0, 0},
  {MODEL_GRANDMOTHER, 1080, 1440, POSE_GRANDMOTHER_LAUGH, POSES_GRANDMOTHER_LAUGH, 16, -10, -14, -10, -14, 30, 0, 0, 0},
  {-1, 1440, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S7 — Drift, roof of the Lighthouse (stage 174, 89, 194; shard 172.5, 89, 199.5):
 * framed 5.7 blocks ahead across the open roof at the northern parapet, the kite
 * flyer points straight up at the sky-rind; the eighth pauses, nods, and shoulders
 * the ghostly ladder. (22 s) */
static struct Line scene_s7[16] = {
  {MODEL_LADDER, 0, 860, POSE_LADDER_UPRIGHT, 1, 60, -12, 4, -12, 4, 90, 0, 0, 0},
  {MODEL_KITE_FLYER, 0, 260, POSE_KITE_FLYER_STAND, POSES_KITE_FLYER_STAND, 28, 10, 4, 10, 4, 160, 0, 0, 0},
  {MODEL_EIGHTH, 0, 220, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 10, -14, 8, -6, 6, 350, 0, 0, 0},
  {MODEL_EIGHTH, 220, 620, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 34, -6, 6, -6, 6, 10, 0, 0, 0},
  /* Beat 2: Kite flyer points straight up: there. */
  {MODEL_KITE_FLYER, 260, 960, POSE_KITE_FLYER_POINT_UP, POSES_KITE_FLYER_POINT_UP, 34, 10, 4, 10, 4, 160, 0, 0, 0},
  {MODEL_CRYSTAL_SMALL, 360, 760, POSE_CRYSTAL_SMALL_WHITE_GLOW, 1, 60, 8, 2, 8, 2, 0, 38, 38, LINE_GLOW | LINE_SPARK},
  /* Beat 3: A long pause, then the eighth bows his head once in quiet agreement. */
  {MODEL_EIGHTH, 620, 760, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 38, -6, 6, -6, 6, 10, 0, 0, 0},
  {MODEL_EIGHTH, 760, 860, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 10, -6, 6, -12, 4, 195, 0, 0, 0},
  /* Beat 4: He shoulders the ladder, looks back once, and turns toward the east parapet. */
  {MODEL_EIGHTH, 860, 1040, POSE_EIGHTH_CARRY_LADDER, 1, 60, -12, 4, -12, 4, 15, 0, 0, LINE_SPARK},
  {MODEL_KITE_FLYER, 960, 1320, POSE_KITE_FLYER_STAND, POSES_KITE_FLYER_STAND, 30, 10, 4, 10, 4, 160, 0, 0, 0},
  {MODEL_EIGHTH, 1040, 1180, POSE_EIGHTH_LOOK_BACK, POSES_EIGHTH_LOOK_BACK, 44, -12, 4, -12, 4, 15, 0, 0, 0},
  {MODEL_EIGHTH, 1180, 1320, POSE_EIGHTH_CARRY_LADDER, POSES_EIGHTH_CARRY_LADDER, 10, -12, 4, 0, 6, 20, 0, 0, 0},
  {-1, 1320, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S8 — Works, the yard (stage 92, 30, 170; shard 91.5, 30, 174.5): the machinist
 * and the eighth build a counting machine; every full round one lamp more turns
 * on; together they count out how long to wait. (26 s = 1560 ticks) */
static struct Line scene_s8[28] = {
  {MODEL_SMALL_TABLE, 0, 1560, POSE_SMALL_TABLE_IDLE, 1, 60, 0, -4, 0, -4, 0, 0, 0, 0},
  {MODEL_MACHINIST, 0, 200, POSE_MACHINIST_CARRY_BOX, POSES_MACHINIST_CARRY_BOX, 8, 22, 4, 12, 4, 180, 0, 0, 0},
  {MODEL_TOOL_BOX, 200, 1560, POSE_TOOL_BOX_IDLE, 1, 60, 18, -2, 18, -2, 0, 0, 0, 0},
  {MODEL_EIGHTH, 0, 220, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 10, -22, 4, -12, 4, 0, 0, 0, 0},
  /* Four dark lamps lined up along the back edge of the yard machine. */
  {MODEL_HAND_LAMP, 160, 560, POSE_HAND_LAMP_DARK, 1, 60, -12, -12, -12, -12, 0, 6, 6, LINE_DARK},
  {MODEL_HAND_LAMP, 160, 740, POSE_HAND_LAMP_DARK, 1, 60, -4, -12, -4, -12, 0, 6, 6, LINE_DARK},
  {MODEL_HAND_LAMP, 160, 920, POSE_HAND_LAMP_DARK, 1, 60, 4, -12, 4, -12, 0, 6, 6, LINE_DARK},
  {MODEL_HAND_LAMP, 160, 1100, POSE_HAND_LAMP_DARK, 1, 60, 12, -12, 12, -12, 0, 6, 6, LINE_DARK},
  /* Beat 2: Building and setting the mechanism together. */
  {MODEL_MACHINIST, 200, 520, POSE_MACHINIST_COUNT, POSES_MACHINIST_COUNT, 14, 12, 4, 12, 4, 235, 0, 0, LINE_SPARK},
  {MODEL_EIGHTH, 220, 520, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 38, -12, 4, -12, 4, 305, 0, 0, 0},
  /* Beat 3: The counter sweeps round; each full round one lamp more lights. */
  {MODEL_CANDLE, 520, 740, POSE_CANDLE_LIT, 1, 60, -8, -4, 8, -4, 0, 8, 8, LINE_GLOW},
  {MODEL_CANDLE, 740, 920, POSE_CANDLE_LIT, 1, 60, 8, -4, -8, -4, 0, 8, 8, LINE_GLOW},
  {MODEL_CANDLE, 920, 1100, POSE_CANDLE_LIT, 1, 60, -8, -4, 8, -4, 0, 8, 8, LINE_GLOW},
  {MODEL_CANDLE, 1100, 1340, POSE_CANDLE_LIT, 1, 60, 8, -4, -8, -4, 0, 8, 8, LINE_GLOW},
  {MODEL_HAND_LAMP, 560, 1560, POSE_HAND_LAMP_LIT, 1, 60, -12, -12, -12, -12, 0, 6, 6, LINE_GLOW | LINE_SPARK | LINE_NOTE(0)},
  {MODEL_HAND_LAMP, 740, 1560, POSE_HAND_LAMP_LIT, 1, 60, -4, -12, -4, -12, 0, 6, 6, LINE_GLOW | LINE_SPARK | LINE_NOTE(2)},
  {MODEL_HAND_LAMP, 920, 1560, POSE_HAND_LAMP_LIT, 1, 60, 4, -12, 4, -12, 0, 6, 6, LINE_GLOW | LINE_SPARK | LINE_NOTE(4)},
  {MODEL_HAND_LAMP, 1100, 1560, POSE_HAND_LAMP_LIT, 1, 60, 12, -12, 12, -12, 0, 6, 6, LINE_GLOW | LINE_SPARK | LINE_NOTE(5)},
  /* Together they count out the beats and pause in quiet agreement. */
  {MODEL_MACHINIST, 520, 1180, POSE_MACHINIST_COUNT, POSES_MACHINIST_COUNT, 16, 12, 4, 12, 4, 240, 0, 0, 0},
  {MODEL_EIGHTH, 520, 840, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 30, -12, 4, -12, 4, 300, 0, 0, 0},
  {MODEL_EIGHTH, 840, 1180, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 44, -12, 4, -12, 4, 300, 0, 0, 0},
  {MODEL_MACHINIST, 1180, 1560, POSE_MACHINIST_STAND, POSES_MACHINIST_STAND, 30, 12, 4, 12, 4, 180, 0, 0, 0},
  {MODEL_EIGHTH, 1180, 1560, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 34, -12, 4, -12, 4, 0, 0, 0, 0},
  {-1, 1560, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S9 — Works, alcove beside the engine hall (stage 120, 30, 153; shard 120.5, 30, 157.5):
 * the machinist sits down; yellow crystal grows around her while the counter
 * keeps ticking on and on without stopping. (24 s = 1440 ticks) */
static struct Line scene_s9[24] = {
  /* Framed squarely inside the 7x7 balcony (x=118..122, z=151.5..154.5). */
  {MODEL_SMALL_TABLE, 0, 1440, POSE_SMALL_TABLE_IDLE, 1, 60, 10, -4, 10, -4, 0, 0, 0, 0},
  {MODEL_TOOL_BOX, 0, 1440, POSE_TOOL_BOX_IDLE, 1, 60, 16, 4, 16, 4, 0, 0, 0, 0},
  {MODEL_HAND_LAMP, 0, 1440, POSE_HAND_LAMP_LIT, 1, 60, -14, 4, -14, 4, 0, 0, 0, LINE_GLOW},
  /* Machinist walks to her spot, counts once more, and sits down facing the counter. */
  {MODEL_MACHINIST, 0, 200, POSE_MACHINIST_WALK, POSES_MACHINIST_WALK, 8, 12, 10, -6, 2, 200, 0, 0, 0},
  {MODEL_MACHINIST, 200, 340, POSE_MACHINIST_COUNT, POSES_MACHINIST_COUNT, 16, -6, 2, -6, 2, 340, 0, 0, 0},
  {MODEL_MACHINIST, 340, 460, POSE_MACHINIST_SIT_DOWN, POSES_MACHINIST_SIT_DOWN, 36, -6, 2, -6, 2, 45, 0, 0, 0},
  {MODEL_MACHINIST, 460, 1440, POSE_MACHINIST_SIT, POSES_MACHINIST_SIT, 50, -6, 2, -6, 2, 45, 0, 0, 0},
  /* Citrine crystal grows slowly around her seated figure. */
  {MODEL_CRYSTAL_SMALL, 540, 1440, POSE_CRYSTAL_SMALL_YELLOW_GLOW, 1, 60, -2, 8, -2, 8, 30, 0, 0, LINE_SPARK},
  {MODEL_CRYSTAL_MED, 720, 1440, POSE_CRYSTAL_MED_YELLOW_GLOW, 1, 60, -12, 8, -12, 8, 140, 0, 0, LINE_SPARK},
  {MODEL_CRYSTAL_LARGE, 920, 1440, POSE_CRYSTAL_LARGE_YELLOW_GLOW, 1, 60, -4, -4, -4, -4, 260, 0, 0, 0},
  /* Relentless binary counter pulses on the table long after she is still. */
  {MODEL_HAND_LAMP, 0, 180, POSE_HAND_LAMP_LIT, 1, 60, 4, -4, 4, -4, 0, 8, 8, LINE_GLOW | LINE_NOTE(2)},
  {MODEL_HAND_LAMP, 180, 360, POSE_HAND_LAMP_LIT, 1, 60, 10, -4, 10, -4, 0, 8, 8, LINE_GLOW | LINE_NOTE(3)},
  {MODEL_HAND_LAMP, 360, 540, POSE_HAND_LAMP_LIT, 1, 60, 16, -4, 16, -4, 0, 8, 8, LINE_GLOW | LINE_NOTE(2)},
  {MODEL_HAND_LAMP, 540, 720, POSE_HAND_LAMP_LIT, 1, 60, 4, -4, 4, -4, 0, 8, 8, LINE_GLOW | LINE_SPARK | LINE_NOTE(4)},
  {MODEL_HAND_LAMP, 720, 900, POSE_HAND_LAMP_LIT, 1, 60, 10, -4, 10, -4, 0, 8, 8, LINE_GLOW | LINE_NOTE(2)},
  {MODEL_HAND_LAMP, 900, 1080, POSE_HAND_LAMP_LIT, 1, 60, 16, -4, 16, -4, 0, 8, 8, LINE_GLOW | LINE_SPARK | LINE_NOTE(3)},
  {MODEL_HAND_LAMP, 1080, 1260, POSE_HAND_LAMP_LIT, 1, 60, 4, -4, 4, -4, 0, 8, 8, LINE_GLOW | LINE_NOTE(2)},
  {MODEL_HAND_LAMP, 1260, 1440, POSE_HAND_LAMP_LIT, 1, 60, 10, -4, 10, -4, 0, 8, 8, LINE_GLOW | LINE_SPARK | LINE_NOTE(5)},
  {-1, 1440, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S10 — Hush, the gallery (stage 70, 34, 99; shard 70.5, 34, 93.5): the singer
 * gives one note each to six friends along an open concave arc, one to herself, and the
 * lowest and last to the eighth; over every bell hangs a pearl for each place in the
 * melody. Together they sound a full chord. (28 s = 1680 ticks) */
static struct Line scene_s10[36] = {
  /* Seven friends stand in a wide concave south arc so every bell's pearls read clearly. */
  {MODEL_GARDENER, 0, 1680, POSE_GARDENER_STAND, POSES_GARDENER_STAND, 30, -28, 0, -28, 0, 295, 0, 0, 0},
  {MODEL_KITE_FLYER, 0, 1680, POSE_KITE_FLYER_STAND, POSES_KITE_FLYER_STAND, 26, -20, 6, -20, 6, 285, 0, 0, 0},
  {MODEL_GRANDMOTHER, 0, 1680, POSE_GRANDMOTHER_SIT, POSES_GRANDMOTHER_SIT, 40, -10, 10, -10, 10, 275, 0, 0, 0},
  {MODEL_DIVER, 0, 1680, POSE_DIVER_STAND, POSES_DIVER_STAND, 30, 0, 11, 0, 11, 270, 0, 0, 0},
  {MODEL_MACHINIST, 0, 1680, POSE_MACHINIST_STAND, POSES_MACHINIST_STAND, 24, 10, 10, 10, 10, 265, 0, 0, 0},
  {MODEL_SMITH, 0, 1680, POSE_SMITH_STAND, POSES_SMITH_STAND, 32, 20, 6, 20, 6, 255, 0, 0, 0},
  {MODEL_EIGHTH, 0, 960, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 34, 30, 0, 30, 0, 245, 0, 0, 0},
  {MODEL_EIGHTH, 960, 1120, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 44, 30, 0, 30, 0, 245, 0, 0, 0},
  {MODEL_EIGHTH, 1120, 1680, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 34, 30, 0, 30, 0, 245, 0, 0, 0},
  /* Singer moves smoothly along the front of the arc giving each person one note. */
  {MODEL_SINGER, 0, 180, POSE_SINGER_STAND, POSES_SINGER_STAND, 28, 0, -8, 0, -8, 90, 0, 0, 0},
  {MODEL_SINGER, 180, 260, POSE_SINGER_WALK, POSES_SINGER_WALK, 9, 0, -8, -20, -4, 165, 0, 0, 0},
  {MODEL_SINGER, 260, 360, POSE_SINGER_RING_BELL, POSES_SINGER_RING_BELL, 22, -20, -4, -20, -4, 145, 0, 0, 0},
  {MODEL_BELL, 280, 1680, POSE_BELL_RING, 1, 60, -28, 0, -28, 0, 0, 16, 16, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(0)},
  {MODEL_SINGER, 360, 480, POSE_SINGER_RING_BELL, POSES_SINGER_RING_BELL, 22, -14, -2, -14, -2, 125, 0, 0, 0},
  {MODEL_BELL, 390, 1680, POSE_BELL_RING, 1, 60, -20, 6, -20, 6, 0, 18, 18, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(1)},
  {MODEL_SINGER, 480, 600, POSE_SINGER_RING_BELL, POSES_SINGER_RING_BELL, 22, -6, 0, -6, 0, 105, 0, 0, 0},
  {MODEL_BELL, 510, 1680, POSE_BELL_RING, 1, 60, -10, 10, -10, 10, 0, 14, 14, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(2)},
  {MODEL_SINGER, 600, 720, POSE_SINGER_RING_BELL, POSES_SINGER_RING_BELL, 22, 0, 1, 0, 1, 90, 0, 0, 0},
  {MODEL_BELL, 630, 1680, POSE_BELL_RING, 1, 60, 0, 11, 0, 11, 0, 18, 18, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(3)},
  {MODEL_SINGER, 720, 840, POSE_SINGER_RING_BELL, POSES_SINGER_RING_BELL, 22, 8, 0, 8, 0, 75, 0, 0, 0},
  {MODEL_BELL, 750, 1680, POSE_BELL_RING, 1, 60, 10, 10, 10, 10, 0, 14, 14, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(4)},
  {MODEL_SINGER, 840, 960, POSE_SINGER_RING_BELL, POSES_SINGER_RING_BELL, 22, 16, -2, 16, -2, 55, 0, 0, 0},
  {MODEL_BELL, 870, 1680, POSE_BELL_RING, 1, 60, 20, 6, 20, 6, 0, 20, 20, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(5)},
  /* Her own bell, the seventh, stays high above her with its seven pearls through the chord. */
  {MODEL_BELL, 950, 1120, POSE_BELL_RING, 1, 60, 16, -4, 16, -6, 0, 25, 25, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(6)},
  {MODEL_BELL, 1120, 1240, POSE_BELL_RING, 1, 60, 16, -6, 0, -4, 0, 25, 26, LINE_GLOW | LINE_PEARLS | LINE_NOTE(6)},
  /* Pause before the eighth: she rings the last and lowest note of all. */
  {MODEL_SINGER, 960, 1120, POSE_SINGER_RING_BELL, POSES_SINGER_RING_BELL, 26, 22, -4, 22, -4, 30, 0, 0, 0},
  {MODEL_BELL, 1050, 1680, POSE_BELL_RING, 1, 60, 30, 0, 30, 0, 0, 15, 15, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(7)},
  /* Singer returns to center and raises the full chord together with all eight bells clear. */
  {MODEL_SINGER, 1120, 1240, POSE_SINGER_WALK, POSES_SINGER_WALK, 9, 22, -4, 0, -6, 195, 0, 0, 0},
  {MODEL_SINGER, 1240, 1680, POSE_SINGER_SING, POSES_SINGER_SING, 18, 0, -6, 0, -6, 90, 0, 0, 0},
  {MODEL_BELL, 1240, 1680, POSE_BELL_RING, 1, 60, 0, -4, 0, -4, 0, 26, 26, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(6)},
  {MODEL_CRYSTAL_SMALL, 1292, 1680, POSE_CRYSTAL_SMALL_VIOLET_GLOW, 1, 60, -10, 2, -10, 2, 0, 40, 42, LINE_GLOW | LINE_NOTE(2)},
  {MODEL_CRYSTAL_SMALL, 1304, 1680, POSE_CRYSTAL_SMALL_VIOLET_GLOW, 1, 60, 10, 2, 10, 2, 0, 40, 42, LINE_GLOW | LINE_NOTE(4)},
  {MODEL_CRYSTAL_SMALL, 1316, 1680, POSE_CRYSTAL_SMALL_VIOLET_GLOW, 1, 60, 0, 6, 0, 6, 0, 42, 44, LINE_GLOW | LINE_SPARK | LINE_NOTE(7)},
  {-1, 1680, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S11 — Hush, outside the Choir's door (stage 120, 34, 148; shard 120.5, 34, 153.5):
 * the singer sits alone before the threshold and hums while the first three bells of
 * the melody answer;
 * the eighth stands apart listening, then quietly turns away. (26 s = 1560) */
static struct Line scene_s11[22] = {
  {MODEL_HAND_LAMP, 0, 1560, POSE_HAND_LAMP_LIT, 1, 60, -16, 0, -16, 0, 0, 0, 0, LINE_GLOW},
  {MODEL_BELL, 0, 520, POSE_BELL_STILL, 1, 60, -18, -6, -18, -6, 0, 16, 16, 0},
  {MODEL_BELL, 0, 580, POSE_BELL_STILL, 1, 60, -10, -8, -10, -8, 0, 20, 20, 0},
  {MODEL_BELL, 0, 640, POSE_BELL_STILL, 1, 60, -2, -6, -2, -6, 0, 16, 16, 0},
  /* Singer walks to her place before the door and sits down. */
  {MODEL_SINGER, 0, 220, POSE_SINGER_WALK, POSES_SINGER_WALK, 10, 4, 6, -10, -2, 210, 0, 0, 0},
  {MODEL_SINGER, 220, 340, POSE_SINGER_SIT_DOWN, POSES_SINGER_SIT_DOWN, 36, -10, -2, -10, -2, 60, 0, 0, 0},
  {MODEL_SINGER, 340, 1560, POSE_SINGER_SIT, POSES_SINGER_SIT, 48, -10, -2, -10, -2, 60, 0, 0, 0},
  /* She hums; the three bells answer one after another. */
  {MODEL_BELL, 520, 1560, POSE_BELL_RING, 1, 60, -18, -6, -18, -6, 0, 16, 16, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(0)},
  {MODEL_BELL, 580, 1560, POSE_BELL_RING, 1, 60, -10, -8, -10, -8, 0, 20, 20, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(1)},
  {MODEL_BELL, 640, 1560, POSE_BELL_RING, 1, 60, -2, -6, -2, -6, 0, 16, 16, LINE_GLOW | LINE_SPARK | LINE_PEARLS | LINE_NOTE(2)},
  /* The eighth walks up from east and stops apart outside the door, listening. */
  {MODEL_EIGHTH, 540, 780, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 11, 24, 8, 14, 4, 195, 0, 0, 0},
  {MODEL_EIGHTH, 780, 1200, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 36, 14, 4, 14, 4, 195, 0, 0, 0},
  /* Amethyst crystal grows around the seated singer; one low note, then he goes. */
  {MODEL_CRYSTAL_SMALL, 940, 1560, POSE_CRYSTAL_SMALL_VIOLET_GLOW, 1, 60, -16, 4, -16, 4, 25, 0, 0, LINE_SPARK},
  {MODEL_CRYSTAL_MED, 1100, 1560, POSE_CRYSTAL_MED_VIOLET_GLOW, 1, 60, -4, 4, -4, 4, 150, 0, 0, LINE_SPARK},
  {MODEL_CRYSTAL_LARGE, 1240, 1560, POSE_CRYSTAL_LARGE_VIOLET_GLOW, 1, 60, -12, -8, -12, -8, 280, 0, 0, LINE_NOTE(7)},
  {MODEL_EIGHTH, 1200, 1340, POSE_EIGHTH_LOOK_BACK, POSES_EIGHTH_LOOK_BACK, 44, 14, 4, 14, 4, 195, 0, 0, 0},
  {MODEL_EIGHTH, 1340, 1560, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 11, 14, 4, 24, 10, 25, 0, 0, 0},
  {-1, 1560, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S12 — Ember, topmost ledge under the chimney (stage 111, 92, 131; shard 116.5, 92, 131.5):
 * the eighth climbs the long ladder into the chimney and digs; suddenly bright
 * daylight pours down onto him; he stands still in the sun, then hurries down. */
static struct Line scene_s12[16] = {
  /* Tall stacked ladder running straight up into the stone chimney shaft. */
  {MODEL_LADDER, 0, 1560, POSE_LADDER_UPRIGHT, 1, 60, -8, 0, -8, 0, 0, 0, 0, 0},
  {MODEL_LADDER, 0, 1560, POSE_LADDER_UPRIGHT, 1, 60, -8, 0, -8, 0, 0, 22, 22, 0},
  {MODEL_HAND_LAMP, 0, 1560, POSE_HAND_LAMP_LIT, 1, 60, 6, 4, 6, 4, 0, 0, 0, LINE_GLOW},
  /* Beat 1: He steps to the foot and climbs steadily up into the dark chimney. */
  {MODEL_EIGHTH, 0, 160, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 10, 12, 4, -2, 0, 200, 0, 0, 0},
  {MODEL_EIGHTH, 160, 520, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 11, -2, 0, -2, 0, 180, 0, 32, 0},
  /* Beat 2: Digging overhead at the top of the ladder — three slow strokes. */
  {MODEL_EIGHTH, 520, 640, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 28, -2, 0, -2, 0, 180, 32, 32, LINE_SPARK},
  {MODEL_EIGHTH, 640, 760, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 28, -2, 0, -2, 0, 180, 32, 32, LINE_SPARK},
  {MODEL_EIGHTH, 760, 860, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 24, -2, 0, -2, 0, 180, 32, 32, LINE_SPARK},
  /* Beat 3: Daylight breaks through from above as bright white-gold sun pours in. */
  {MODEL_CRYSTAL_SMALL, 860, 1560, POSE_CRYSTAL_SMALL_WHITE_GLOW, 1, 60, -2, 0, -2, 0, 0, 56, 56, LINE_SUN | LINE_SPARK},
  {MODEL_CRYSTAL_SMALL, 880, 1560, POSE_CRYSTAL_SMALL_WHITE_GLOW, 1, 60, -2, 0, -2, 0, 45, 42, 42, LINE_SUN},
  /* He freezes in astonishment bathed in sunlight, lifts his face to the open sky. */
  {MODEL_EIGHTH, 860, 1080, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 36, -2, 0, -2, 0, 0, 32, 32, LINE_SUN},
  {MODEL_EIGHTH, 1080, 1340, POSE_EIGHTH_LOOK_BACK, POSES_EIGHTH_LOOK_BACK, 44, -2, 0, -2, 0, 0, 32, 32, LINE_SUN},
  /* Warm sunbeams drift down the chimney; he hurries back down the ladder. */
  {MODEL_EIGHTH, 1340, 1540, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 6, -2, 0, 4, 0, 0, 32, 0, LINE_GLOW},
  {-1, 1560, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S13 — Nursery, inside the door (stage 120, 21, 148; shard 120.5, 21, 153.5):
 * the eighth runs in carrying the white flower, leans in on the side so the flower
 * stays cleanly on the near side before the seated grandmother; nothing moves; he sits. */
static struct Line scene_s13[22] = {
  /* Grandmother sits completely still in opal crystal beside her burning lamp on the left. */
  {MODEL_GRANDMOTHER, 0, 1560, POSE_GRANDMOTHER_SIT, POSES_GRANDMOTHER_SIT, 50, -10, -4, -10, -4, 55, 0, 0, 0},
  {MODEL_HAND_LAMP, 0, 1560, POSE_HAND_LAMP_LIT, 1, 60, -18, -2, -18, -2, 0, 0, 0, LINE_GLOW},
  {MODEL_BLANKET, 0, 1560, POSE_BLANKET_FOLDED, 1, 60, -10, -4, -10, -4, 55, 4, 4, 0},
  {MODEL_CRYSTAL_SMALL, 0, 1560, POSE_CRYSTAL_SMALL_OPAL_GLOW, 1, 60, -16, -8, -16, -8, 30, 0, 0, 0},
  {MODEL_CRYSTAL_MED, 0, 1560, POSE_CRYSTAL_MED_OPAL_GLOW, 1, 60, -4, -8, -4, -8, 160, 0, 0, 0},
  /* Beat 1: He runs in from east holding a white flower clearly on the near side. */
  {MODEL_EIGHTH, 180, 380, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 5, 22, 4, 6, -2, 175, 0, 0, 0},
  {MODEL_FLOWER, 180, 380, POSE_FLOWER_STANDING, 1, 60, 18, 6, 0, 2, 0, 8, 8, LINE_GLOW},
  /* Beat 2: Facing her in 3/4 profile (yaw 150) so the held flower gleams openly between them. */
  {MODEL_EIGHTH, 380, 560, POSE_EIGHTH_HOLD_FLOWER, POSES_EIGHTH_HOLD_FLOWER, 24, 6, -2, 6, -2, 150, 0, 0, 0},
  {MODEL_FLOWER, 380, 560, POSE_FLOWER_STANDING, 1, 60, 0, 2, -2, 2, 0, 8, 12, LINE_GLOW | LINE_SPARK},
  {MODEL_EIGHTH, 560, 700, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 28, 6, -2, 4, -2, 150, 0, 0, 0},
  {MODEL_FLOWER, 560, 700, POSE_FLOWER_STANDING, 1, 60, -2, 2, -4, 2, 0, 12, 9, LINE_GLOW},
  {MODEL_EIGHTH, 700, 840, POSE_EIGHTH_HOLD_FLOWER, POSES_EIGHTH_HOLD_FLOWER, 26, 4, -2, 4, -2, 150, 0, 0, 0},
  {MODEL_FLOWER, 700, 840, POSE_FLOWER_STANDING, 1, 60, -4, 2, -4, 2, 0, 9, 12, LINE_GLOW},
  /* Beat 3: Nothing moves. Long stillness. He lays the flower gently on the near boards. */
  {MODEL_EIGHTH, 840, 1020, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 36, 4, -2, 4, -2, 150, 0, 0, 0},
  {MODEL_FLOWER, 840, 1020, POSE_FLOWER_STANDING, 1, 60, -4, 2, -4, 4, 0, 12, 1, LINE_GLOW},
  {MODEL_FLOWER, 1020, 1560, POSE_FLOWER_LAID, 1, 60, -4, 4, -4, 4, 45, 0, 0, LINE_GLOW},
  /* Beat 4: He walks one quiet step beside her and sits down on the boards. */
  {MODEL_EIGHTH, 1020, 1140, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 12, 4, -2, 10, -4, 345, 0, 0, 0},
  {MODEL_EIGHTH, 1140, 1560, POSE_EIGHTH_SIT_DARK, POSES_EIGHTH_SIT_DARK, 48, 10, -4, 10, -4, 90, 0, 0, 0},
  {-1, 1560, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S14 — Obsidian, middle of the miniature island (stage 120, 39, 120; shard 120.5, 39, 115.5):
 * the eighth cups his hands round the smith's lamp to warm them; it gutters out;
 * the smith's hand moves; the eighth steps back and stares at his own hands. */
static struct Line scene_s14[22] = {
  /* Smith sits encased in red garnet crystal beside his burning lamp and fire pan. */
  {MODEL_SMITH, 0, 780, POSE_SMITH_SIT, POSES_SMITH_SIT, 50, -14, 2, -14, 2, 0, 0, 0, 0},
  {MODEL_CRYSTAL_SMALL, 0, 1560, POSE_CRYSTAL_SMALL_RED_GLOW, 1, 60, -18, -4, -18, -4, 20, 0, 0, 0},
  {MODEL_CRYSTAL_MED, 0, 1560, POSE_CRYSTAL_MED_RED_GLOW, 1, 60, -16, 8, -16, 8, 140, 0, 0, 0},
  {MODEL_HAND_LAMP, 0, 640, POSE_HAND_LAMP_LIT, 1, 60, -2, 2, -2, 2, 0, 0, 0, LINE_GLOW},
  {MODEL_FIRE_PAN, 0, 640, POSE_FIRE_PAN_BURNING, 1, 60, -6, 8, -6, 8, 0, 0, 0, LINE_GLOW},
  /* Beat 1: The eighth walks in cold and bows to cup his hands over the smith's lamp. */
  {MODEL_EIGHTH, 120, 320, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 10, 22, 6, 6, 2, 190, 0, 0, 0},
  {MODEL_EIGHTH, 320, 660, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 40, 6, 2, 6, 2, 180, 0, 0, 0},
  /* Beat 2: The lamp gutters out; dark stillness for two full seconds. */
  {MODEL_HAND_LAMP, 640, 1560, POSE_HAND_LAMP_DARK, 1, 60, -2, 2, -2, 2, 0, 0, 0, LINE_DARK | LINE_SPARK},
  {MODEL_FIRE_PAN, 640, 1560, POSE_FIRE_PAN_DARK, 1, 60, -6, 8, -6, 8, 0, 0, 0, LINE_DARK},
  {MODEL_EIGHTH, 660, 860, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 36, 6, 2, 6, 2, 180, 0, 0, 0},
  /* Beat 3: Inside the garnet crystal, the smith's large hand stirs. */
  {MODEL_SMITH, 780, 1040, POSE_SMITH_CARRY_PAN, POSES_SMITH_CARRY_PAN, 38, -14, 2, -14, 2, 0, 0, 0, LINE_SPARK},
  {MODEL_SMITH, 1040, 1560, POSE_SMITH_SIT, POSES_SMITH_SIT, 48, -14, 2, -14, 2, 0, 0, 0, 0},
  /* Beat 4: The eighth steps back, looks down at his own hands, then lays a flower. */
  {MODEL_EIGHTH, 860, 980, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 10, 6, 2, 16, 2, 180, 0, 0, 0},
  {MODEL_EIGHTH, 980, 1280, POSE_EIGHTH_HOLD_FLOWER, POSES_EIGHTH_HOLD_FLOWER, 34, 16, 2, 16, 2, 180, 0, 0, 0},
  {MODEL_EIGHTH, 1280, 1400, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 11, 16, 2, 6, 2, 180, 0, 0, 0},
  {MODEL_EIGHTH, 1400, 1560, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 38, 6, 2, 6, 2, 180, 0, 0, 0},
  {MODEL_FLOWER, 1420, 1560, POSE_FLOWER_LAID, 1, 60, 2, 2, 2, 2, 25, 0, 0, LINE_GLOW | LINE_SPARK},
  {-1, 1560, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* S15 — Obsidian, before the dark house (stage 120, 38, 141; shard 117.5, 38, 135.5):
 * viewed diagonally from the side clear of the stool, the eighth watches the lit
 * window in 3/4 profile, lays a single white flower visibly on the doorstep, looks
 * back once, and leaves. (24 s) */
static struct Line scene_s15[16] = {
  /* One small warm lamp burning steadily in the front window of the dark house. */
  {MODEL_HAND_LAMP, 0, 1440, POSE_HAND_LAMP_LIT, 1, 60, -18, 24, -18, 24, 0, 12, 12, LINE_GLOW},
  {MODEL_CANDLE, 0, 1440, POSE_CANDLE_LIT, 1, 60, 18, 24, 18, 24, 0, 12, 12, LINE_GLOW},
  /* Beat 1: Out of the dark east he walks slowly into the yard before the house. */
  {MODEL_EIGHTH, 120, 380, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 12, 22, -6, 6, -2, 165, 0, 0, 0},
  {MODEL_FLOWER, 120, 380, POSE_FLOWER_STANDING, 1, 60, 18, -4, 2, 0, 0, 7, 7, LINE_GLOW},
  /* Beat 2: Long, quiet stillness watching the lit window in clear 3/4 profile. */
  {MODEL_EIGHTH, 380, 820, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 38, 6, -2, 6, -2, 125, 0, 0, 0},
  {MODEL_FLOWER, 380, 820, POSE_FLOWER_STANDING, 1, 60, 2, 0, 2, 0, 0, 7, 7, LINE_GLOW},
  /* Beat 3: He steps to the doorstep and lays one white flower gently down on the near side. */
  {MODEL_EIGHTH, 820, 980, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 12, 6, -2, 4, 10, 100, 0, 0, 0},
  {MODEL_FLOWER, 820, 980, POSE_FLOWER_STANDING, 1, 60, 2, 0, 0, 12, 0, 7, 7, LINE_GLOW},
  {MODEL_EIGHTH, 980, 1120, POSE_EIGHTH_BOW_LAMP, POSES_EIGHTH_BOW_LAMP, 36, 4, 10, 4, 10, 125, 0, 0, 0},
  {MODEL_FLOWER, 1020, 1440, POSE_FLOWER_LAID, 1, 60, -2, 12, -2, 12, 15, 0, 0, LINE_GLOW | LINE_SPARK},
  /* Beat 4: He looks back once at the warm window, then walks off into the dark west. */
  {MODEL_EIGHTH, 1120, 1240, POSE_EIGHTH_LOOK_BACK, POSES_EIGHTH_LOOK_BACK, 42, 4, 10, 4, 10, 115, 0, 0, 0},
  {MODEL_EIGHTH, 1240, 1440, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 12, 4, 10, -20, -4, 215, 0, 0, 0},
  {-1, 1440, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* ---- Three distant sightings ---- */

/* Sighting 0: Underwood, on the King's cap across the wood (71, 60, 62). */
static struct Line sight_underwood[5] = {
  {MODEL_EIGHTH, 0, 240, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 40, 0, 0, 0, 0, 10, 0, 0, 0},
  {MODEL_EIGHTH, 240, 360, POSE_EIGHTH_LOOK_BACK, POSES_EIGHTH_LOOK_BACK, 36, 0, 0, 0, 0, 10, 0, 0, 0},
  {MODEL_EIGHTH, 360, 660, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 11, 0, 0, -56, -16, 195, 0, 0, 0},
  {-1, 660, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* Sighting 1: Still Sea, on the bridge that goes nowhere (107, 34, 74). */
static struct Line sight_still_sea[5] = {
  {MODEL_EIGHTH, 0, 240, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 40, 0, 0, 0, 0, 90, 0, 0, 0},
  {MODEL_EIGHTH, 240, 360, POSE_EIGHTH_LOOK_BACK, POSES_EIGHTH_LOOK_BACK, 36, 0, 0, 0, 0, 90, 0, 0, 0},
  {MODEL_EIGHTH, 360, 660, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 11, 0, 0, 44, 0, 0, 0, 0, 0},
  {-1, 660, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

/* Sighting 2: Drift, on the farthest rock across the whale's lane (33, 67, 162). */
static struct Line sight_drift[5] = {
  {MODEL_EIGHTH, 0, 240, POSE_EIGHTH_STAND, POSES_EIGHTH_STAND, 40, 0, 0, 0, 0, 330, 0, 0, 0},
  {MODEL_EIGHTH, 240, 360, POSE_EIGHTH_LOOK_BACK, POSES_EIGHTH_LOOK_BACK, 36, 0, 0, 0, 0, 330, 0, 0, 0},
  {MODEL_EIGHTH, 360, 660, POSE_EIGHTH_WALK, POSES_EIGHTH_WALK, 11, 0, 0, -28, 12, 155, 0, 0, 0},
  {-1, 660, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0}};

struct Sighting sightings[SIGHTINGS] = {
  {WORLD_UNDERWOOD, 17, 71, 60, 62, 68, 0, 0},
  {WORLD_STILL_SEA, 18, 107, 34, 74, 48, 0, 0},
  {WORLD_DRIFT, 19, 33, 67, 162, 64, 2, 0}};

struct Line* sighting_lines(int i){
  if (i == 0) return sight_underwood;
  if (i == 1) return sight_still_sea;
  if (i == 2) return sight_drift;
  return NULL;
}

/* Stage origin table: world, shard number, stage block (x, y, z), opening bell note. */
struct StagePos {
  short world;
  short number;
  short x;
  short y;
  short z;
  short note;
};

static struct StagePos stage_pos[15] = {
  {WORLD_ISLAND,    1,  120, 52, 121, 0},
  {WORLD_UNDERWOOD, 2,   91, 50, 161, 0},
  {WORLD_UNDERWOOD, 3,  120, 28, 130, 0},
  {WORLD_STILL_SEA, 4,   86, 45, 186, 1},
  {WORLD_STILL_SEA, 5,  119, 45, 142, 1},
  {WORLD_DRIFT,     6,   89, 63, 155, 2},
  {WORLD_DRIFT,     7,  174, 89, 194, 2},
  {WORLD_WORKS,     8,   92, 30, 170, 3},
  {WORLD_WORKS,     9,  120, 30, 153, 3},
  /* In the Hush every bell means something, so no other opens a scene there. */
  {WORLD_HUSH,      10,  70, 34,  99, -1},
  {WORLD_HUSH,      11, 120, 34, 148, -1},
  {WORLD_EMBER,     12, 111, 92, 131, 5},
  {WORLD_NURSERY,   13, 120, 21, 148, 6},
  {WORLD_OBSIDIAN,  14, 120, 39, 120, 7},
  {WORLD_OBSIDIAN,  15, 120, 38, 141, 7}};

int scene_stage(int world, int number, int* ox, int* oy, int* oz, int* note){
  for (int i = 0; i < 15; ++i){
    if (stage_pos[i].world == world && stage_pos[i].number == number){
      *ox = stage_pos[i].x;
      *oy = stage_pos[i].y;
      *oz = stage_pos[i].z;
      *note = stage_pos[i].note;
      return 1;
    }
  }
  return 0;
}

struct Line* scene_of(int world, int number){
  if (world == WORLD_ISLAND && number == 1) return scene_s1;
  if (world == WORLD_UNDERWOOD && number == 2) return scene_s2;
  if (world == WORLD_UNDERWOOD && number == 3) return scene_s3;
  if (world == WORLD_STILL_SEA && number == 4) return scene_s4;
  if (world == WORLD_STILL_SEA && number == 5) return scene_s5;
  if (world == WORLD_DRIFT && number == 6) return scene_s6;
  if (world == WORLD_DRIFT && number == 7) return scene_s7;
  if (world == WORLD_WORKS && number == 8) return scene_s8;
  if (world == WORLD_WORKS && number == 9) return scene_s9;
  if (world == WORLD_HUSH && number == 10) return scene_s10;
  if (world == WORLD_HUSH && number == 11) return scene_s11;
  if (world == WORLD_EMBER && number == 12) return scene_s12;
  if (world == WORLD_NURSERY && number == 13) return scene_s13;
  if (world == WORLD_OBSIDIAN && number == 14) return scene_s14;
  if (world == WORLD_OBSIDIAN && number == 15) return scene_s15;
  return NULL;
}
