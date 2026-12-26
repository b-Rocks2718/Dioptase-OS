/* The Meadow: the wide sunlit hillside outside the geode after the second
 * ending. Bright morning fills the sky, the eight stand and sit across the
 * flowering slope, the player's small lamp rests burning in the grass, and the
 * player is free to walk and glide in the morning wind with bare hands. */
#include "game.h"
#include "models.h"
#include "air.h"

/* Ground height (block y) near (bx, bz) so meadow figures sit flush on grass. */
static int meadow_ground(int bx, int bz, int guess){
  int y = guess;
  for (int k = 0; k < 8 && (g_blocks[world_get(bx, y, bz)].flags & BF_SOLID); ++k) y += 1;
  for (int k = 0; k < 8 && !(g_blocks[world_get(bx, y - 1, bz)].flags & BF_SOLID); ++k) y -= 1;
  return y;
}

/* Push one figure or prop onto the frame if within range; yaw has 4096 to the turn. */
static void put_model(struct Frame* f, int model, int pose, int x, int y, int z, int yaw, int bright){
  if (f->models >= DRAWN_MODELS) return;
  struct ModelDraw* m = &f->model[f->models];
  f->models += 1;
  m->model = (short)model;
  m->pose = (short)pose;
  m->x = x;
  m->y = y;
  m->z = z;
  m->yaw = (short)(yaw & ANGLE_MASK);
  m->hue = HUE_OWN;
  m->bright = (unsigned char)bright;
}

/* One of the eight on the hillside: what they do there, how they greet whoever comes to
 * them, and which note of the melody is theirs (their place in this list). */
struct Friend {
  short model;
  short does;                        /* first pose, how many, and ticks for each */
  short doings;
  short pace;
  short greets;
  short greetings;
  short beat;
  short x;                           /* block; the ground is somewhere near y */
  short y;
  short z;
  short yaw;                         /* degrees, when nobody is near */
};
#define FRIENDS 8
#define FLYER 2                      /* the one who holds the kite */
static struct Friend friends[FRIENDS] = {
  {MODEL_GARDENER, POSE_GARDENER_KNEEL_PLANT, POSES_GARDENER_KNEEL_PLANT, 36, POSE_GARDENER_CLAP, POSES_GARDENER_CLAP, 10, 112, 40, 95, 60},
  {MODEL_DIVER, POSE_DIVER_STAND, POSES_DIVER_STAND, 38, POSE_DIVER_LIFT_LAMP, POSES_DIVER_LIFT_LAMP, 34, 116, 34, 124, 95},
  {MODEL_KITE_FLYER, POSE_KITE_FLYER_FLY_KITE, POSES_KITE_FLYER_FLY_KITE, 18, POSE_KITE_FLYER_POINT_UP, POSES_KITE_FLYER_POINT_UP, 40, 136, 38, 108, 70},
  {MODEL_MACHINIST, POSE_MACHINIST_STAND, POSES_MACHINIST_STAND, 32, POSE_MACHINIST_COUNT, POSES_MACHINIST_COUNT, 14, 127, 40, 94, 130},
  {MODEL_SINGER, POSE_SINGER_STAND, POSES_SINGER_STAND, 40, POSE_SINGER_SING, POSES_SINGER_SING, 18, 106, 38, 106, 85},
  {MODEL_SMITH, POSE_SMITH_STAND, POSES_SMITH_STAND, 44, POSE_SMITH_CARRY_PAN, POSES_SMITH_CARRY_PAN, 26, 102, 38, 104, 80},
  {MODEL_GRANDMOTHER, POSE_GRANDMOTHER_SIT, POSES_GRANDMOTHER_SIT, 48, POSE_GRANDMOTHER_LAUGH, POSES_GRANDMOTHER_LAUGH, 16, 118, 39, 99, 90},
  {MODEL_EIGHTH_UNHOODED, POSE_EIGHTH_UNHOODED_STAND, POSES_EIGHTH_UNHOODED_STAND, 36, POSE_EIGHTH_UNHOODED_SHADE_EYES, POSES_EIGHTH_UNHOODED_SHADE_EYES, 44, 129, 40, 93, 110}};
static int friend_yaw[FRIENDS];      /* 4096 to the turn */
static int friend_glad[FRIENDS];     /* ticks for which they still greet */
static int friend_met[FRIENDS];      /* 1 while one is with them */
static int answering;                /* ticks since somebody rang or clapped, 0: nobody has */

#define GLAD_TICKS 150
#define MEET_NEAR (5 << FIX_SHIFT)
#define LOOK_NEAR (9 << FIX_SHIFT)
#define ANSWER_WAIT 40               /* ticks until the first one answers, */
#define ANSWER_PACE 26               /* and from each to the next */

/* Whoever comes to one of them is looked at, and greeted; and to a bell they answer, one
 * after another, with the melody. */
static void friends_tick(void){
  if (ending_running()) return;
  if (answering && ++answering > ANSWER_WAIT + FRIENDS * ANSWER_PACE + GLAD_TICKS) answering = 0;
  for (int i = 0; i < FRIENDS; ++i){
    struct Friend* who = &friends[i];
    int x = (who->x << FIX_SHIFT) + FIX_HALF;
    int z = (who->z << FIX_SHIFT) + FIX_HALF;
    int far = fx_near_hypot(pl.x - x, pl.z - z);
    int want = who->yaw * 512 / 45;
    if (far < LOOK_NEAR || answering) want = fx_atan2(pl.z - z, pl.x - x);
    int turn = ((want - friend_yaw[i] + 2048) & ANGLE_MASK) - 2048;
    friend_yaw[i] = (friend_yaw[i] + fx_clamp(turn, -30, 30)) & ANGLE_MASK;
    if (friend_glad[i] > 0) friend_glad[i] -= 1;
    if (far > LOOK_NEAR) friend_met[i] = 0;
    int greets = answering == ANSWER_WAIT + i * ANSWER_PACE;
    if (far < MEET_NEAR && !friend_met[i]){
      friend_met[i] = 1;
      greets = !answering;
    }
    if (!greets) continue;
    friend_glad[i] = GLAD_TICKS;
    int y = meadow_ground(who->x, who->z, who->y) << FIX_SHIFT;
    /* From far away they are heard too when all of them answer. */
    int near = fx_min(far, 6 << FIX_SHIFT);
    int cx = far > near ? pl.x + fx_div(fx_mul(x - pl.x, near), far) : x;
    int cz = far > near ? pl.z + fx_div(fx_mul(z - pl.z, near), far) : z;
    sound_at(SFX_BELL_0 + i, cx, y + FIX_ONE, cz, 150);
    spark_burst(x, y + (2 << FIX_SHIFT), z, 0xEFF, 14, 2400, 6);
  }
}

/* Start the sequential bell-and-greeting answer across the eight meadow figures if one is not already underway. */
void meadow_call(void){
  if (!answering) answering = 1;
}

void meadow_prepare(void){
  for (int r = 0; r < 4; ++r) g_lighting->awake[r] = 256;
}

void meadow_begin(void){
  for (int r = 0; r < 4; ++r) g_lighting->awake[r] = 256;
  air_day(256);
  st.pick = 0;
  st.gifts |= GIFT_KITE;
  pl.lamp = lamp_full();
  audio_layers(3);
  answering = 0;
  for (int i = 0; i < FRIENDS; ++i){
    friend_yaw[i] = friends[i].yaw * 512 / 45;
    friend_glad[i] = 0;
    friend_met[i] = 0;
  }
}

void meadow_tick(void){
  pl.lamp = lamp_full();
  friends_tick();
  audio_hum(HUM_WIND, 75);
  /* Occasional drifting spring blossom or sunlit pollen mote in the breeze. */
  if (g_ticks % 18 == 0){
    int sx = pl.x + fx_random(&g_seed, 28 << FIX_SHIFT) - (14 << FIX_SHIFT);
    int sy = pl.y + (2 << FIX_SHIFT) + fx_random(&g_seed, 6 << FIX_SHIFT);
    int sz = pl.z + fx_random(&g_seed, 28 << FIX_SHIFT) - (14 << FIX_SHIFT);
    spark(sx, sy, sz, 900, 120, 600, 0xEFF, 90, 2);
  }
}

void meadow_draw(struct Frame* f){
  if (ending_running()) return;
  /* Reserve slots so dense meadow flowers never crowd out the eight friends. */
  if (f->models > DRAWN_MODELS - 12) f->models = DRAWN_MODELS - 12;

  /* The player's small hand lamp resting down in the grass before the crack. */
  int ly = meadow_ground(120, 89, 41);
  put_model(f, MODEL_HAND_LAMP, POSE_HAND_LAMP_LIT, (120 << FIX_SHIFT) + FIX_HALF, ly << FIX_SHIFT, (89 << FIX_SHIFT) + FIX_HALF, 0, 24);

  /* The eight scattered peacefully across the morning hillside. */
  for (int i = 0; i < FRIENDS; ++i){
    struct Friend* who = &friends[i];
    int y = meadow_ground(who->x, who->z, who->y);
    int glad = GLAD_TICKS - friend_glad[i];
    int pose = who->does + (g_ticks / who->pace) % who->doings;
    if (friend_glad[i] > 0) pose = who->greets + (glad / who->beat) % who->greetings;
    put_model(f, who->model, pose, (who->x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (who->z << FIX_SHIFT) + FIX_HALF, friend_yaw[i], 16);
    if (i != FLYER) continue;
    /* The kite flies high on the morning breeze above the one who holds it. */
    int sway = fx_sin((g_ticks * 18) & ANGLE_MASK) >> 1;
    put_model(f, MODEL_KITE, POSE_KITE_FLY, ((who->x + 3) << FIX_SHIFT) + sway, (y + 6) << FIX_SHIFT, ((who->z + 4) << FIX_SHIFT) + FIX_HALF, 70 * 512 / 45, 40);
  }
}
