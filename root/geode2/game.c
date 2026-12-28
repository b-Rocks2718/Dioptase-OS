/* The course of the game (game.h): its ticks, the picture it asks for, fading from one
 * place to another, going from lamp to lamp, the lamp that goes out. The loop around it
 * that belongs to the machine is in play.c. */
#include "game.h"
#include "air.h"
#include "icons.h"
#include "assets.h"
#include "body.h"
#include "sand.h"

int g_ticks;
unsigned g_seed = 1;
int g_quake;

/* Fading: the picture goes dark, something happens, it comes back. */
#define FADE 24
#define DO_NOTHING 0
#define DO_TRAVEL 1
#define DO_MOVE 2
#define DO_WAKE 3
static int fade;                     /* 0 all there .. FADE black */
static int fading;                   /* 1 going dark, -1 coming back, 0 neither */
static int then;                     /* DO_*, when it is dark */
static int to_world;
static int to_entry;
static int to_number;
static int to_x;
static int to_y;
static int to_z;
static int to_yaw;

/* The name of a place. */
static char* title_text;
static int title_time;
/* What has been given. */
static int gift_icon;
static int gift_wait;
static int gift_time;

/* Going from lamp to lamp: 1 while one is choosing. */
static int choosing;
static struct Thing* chosen;
static int in_light;                 /* the picture goes white instead of dark: the way between two lamps */

void sound_at(int effect, int x, int y, int z, int loud){
  int far = fx_near_hypot(fx_near_hypot(x - pl.x, z - pl.z), y - pl.y - FIX_ONE) >> 14;     /* quarter blocks */
  if (far > 170) return;
  audio_effect(effect, loud * (170 - far) / 170 * (170 - far) / 170);
}

/* Begin to go dark; what is under way already is not disturbed. */
static void go_dark(int what){
  if (fading > 0) return;
  fading = 1;
  then = what;
  in_light = 0;
}

void game_travel(int world, int entry, int number){
  if (fading > 0) return;
  to_world = world;
  to_entry = entry;
  to_number = number;
  audio_effect(SFX_TRAVEL, 200);
  go_dark(DO_TRAVEL);
}

void game_move(int x, int y, int z, int yaw){
  if (fading > 0) return;
  to_x = x;
  to_y = y;
  to_z = z;
  to_yaw = yaw;
  go_dark(DO_MOVE);
}

void game_title(char* text){
  title_text = text;
  title_time = 0;
}

void game_gift(int icon, int wait){
  gift_icon = icon;
  gift_wait = wait;
  gift_time = 0;
}

void game_ending(int which){
  st.ending = which;
  ending_begin(which);
}

/* Back to the last lamp, or to where one came in. */
static void wake(void){
  struct Thing* lamp = HERE->lamp ? thing_find(THING_LAMP, HERE->lamp) : NULL;
  int x = 0;
  int y = 0;
  int z = 0;
  int yaw = 0;
  if (world_catches(&x, &y, &z, &yaw)){
    player_place(x, y, z, yaw << 4);
    pl.lamp = lamp_full();
    return;
  }
  if (lamp){
    x = lamp->x;
    y = lamp->y;
    z = lamp->z;
    /* Beside it, where there is room. */
    for (int i = 0; i < 8; ++i){
      int a = i * 512;
      int nx = lamp->x + fx_mul(fx_cos(a), 90000);
      int nz = lamp->z + fx_mul(fx_sin(a), 90000);
      if (!body_fits(nx, y, nz, BODY_HALF, BODY_HEIGHT) || body_fits(nx, y - 200, nz, BODY_HALF, BODY_HEIGHT)) continue;
      x = nx;
      z = nz;
      yaw = (a + 2048) & ANGLE_MASK;
      break;
    }
  } else {
    for (int i = 0; i < g_mark_count; ++i){
      if (g_marks[i].kind != MARK_START) continue;
      x = g_marks[i].x;
      y = g_marks[i].y;
      z = g_marks[i].z;
      yaw = g_marks[i].yaw;
    }
  }
  player_place(x, y, z, yaw << 4);
  pl.lamp = lamp_full();
  /* A way out close by counts as one that has just been left (thing.c, exit_tick). */
  for (int i = 0; i < thing_count; ++i) if (things[i].kind == THING_EXIT) things[i].timer = 0;
}

/* It is dark: do what was to be done. */
static void in_the_dark(void){
  hud_elsewhere();
  if (then == DO_TRAVEL){
    int from = st.world;
    if (realm_enter(to_world, to_entry, to_number)){
      /* There is no such place yet: back to where one came from. */
      if (from != to_world) realm_enter(from, MARK_LAMP, st.worlds[from].lamp);
    }
    save_write();
  } else if (then == DO_MOVE) player_place(to_x, to_y, to_z, to_yaw);
  else if (then == DO_WAKE){
    wake();
    if (in_light){
      spark_burst(pl.x, pl.y + FIX_ONE, pl.z, 0x7CF, 60, 7000, 5);
      audio_effect(SFX_LAMP_ON, 200);
    }
  }
  then = DO_NOTHING;
}

/* ---- from lamp to lamp ---- */

void game_lamps(void){
  int lit = 0;
  for (int i = 0; i < thing_count; ++i) lit += things[i].kind == THING_LAMP && things[i].state;
  if (lit < 2) return;
  choosing = 1;
  chosen = NULL;
  audio_effect(SFX_LAMP_STEP_BACK, 145);
}

/* While one is choosing: the burning lamp nearest to where one looks. */
#define LOOKED_AT 61000              /* cosine of what is still looked at, 16.16 */
static void choose(struct Input* in){
  struct Thing* here = thing_find(THING_LAMP, HERE->lamp);
  int best = 0;
  chosen = NULL;
  if (!here || fx_near_hypot(pl.x - here->x, pl.z - here->z) > 4 << FIX_SHIFT || (in->held & (IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT))){
    choosing = 0;
    return;
  }
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind != THING_LAMP || !t->state || t == here) continue;
    int dx = t->x - pl.x;
    int dy = t->y + 170000 - pl.y - pl.eye;
    int dz = t->z - pl.z;
    int far = fx_max(fx_hypot(fx_hypot(dx, dz), dy), 1);
    int along = fx_mul(fx_div(dx, far), look_x) + fx_mul(fx_div(dy, far), look_y) + fx_mul(fx_div(dz, far), look_z);
    if (along < LOOKED_AT) continue;
    /* Of two that stand almost one behind the other the nearer one is meant. */
    along -= (far >> FIX_SHIFT) * 6;
    if (along > best){
      best = along;
      chosen = t;
    }
  }
  if (!(in->pressed & (IN_USE | IN_DIG))) return;
  /* This press is not for the lamp post one still stands at. */
  in->pressed &= ~(IN_USE | IN_DIG);
  choosing = 0;
  if (chosen && fading <= 0){
    st.worlds[st.world].lamp = chosen->number;
    /* One flies ahead of oneself, in a rush of light. */
    for (int i = 0; i < 16; ++i){
      int x = pl.x + fx_random(&g_seed, FIX_ONE * 4) - FIX_ONE * 2;
      int y = pl.y + fx_random(&g_seed, FIX_ONE * 3);
      int z = pl.z + fx_random(&g_seed, FIX_ONE * 4) - FIX_ONE * 2;
      spark_fly(x, y, z, chosen->x, chosen->y + 176000, chosen->z, 0x7CF, 60 + i * 5);
    }
    audio_effect(SFX_LAMP_RUSH, 175);
    go_dark(DO_WAKE);
    in_light = 1;
  }
}

int game_choosing(void){ return choosing ? chosen ? 2 : 1 : 0; }

/* Over the lamp of the house a small roof, so that one finds home from anywhere. */
static void draw_roof(struct Frame* f, struct Thing* t, int far){
  int wide = 26000 + far * 900;
  int c = fx_cos(pl.yaw >> 4);
  int s = fx_sin(pl.yaw >> 4);
  for (int k = -2; k <= 2 && f->spots < SPOTS_MAX; ++k){
    struct Spot* p = &f->spot[f->spots];
    f->spots += 1;
    p->x = t->x - fx_mul(s, k * wide);
    p->y = t->y + 176000 + wide * 5 - fx_abs(k) * wide;
    p->z = t->z + fx_mul(c, k * wide);
    p->size = (short)(8 + far / 4);
    p->colour = 0xBEF;
    p->glow = 8;
    p->over = 1;
  }
}

/* The world steps back, and every burning lamp is seen through the walls. */
static void draw_choice(struct Frame* f){
  f->dark = fx_max(f->dark, 6);
  if (st.world == WORLD_ISLAND) island_compass(f);
  if (chosen) hud_icon(f, ICON_KEY_E, 154, 150, 0);
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind != THING_LAMP || !t->state || t->number == HERE->lamp || f->spots + 2 > SPOTS_MAX) continue;
    int far = fx_near_hypot(t->x - pl.x, t->z - pl.z) >> FIX_SHIFT;
    if (st.world == WORLD_ISLAND && t->number == 1) draw_roof(f, t, far);
    for (int k = 0; k < 2; ++k){
      struct Spot* s = &f->spot[f->spots];
      f->spots += 1;
      s->x = t->x;
      s->y = t->y + 176000;
      s->z = t->z;
      /* The nearer the larger, but the farthest is still a light and not a dot. */
      s->size = (short)fx_min(k ? 16 + far / 4 : (t == chosen ? 90 : 60) + far * (t == chosen ? 5 : 2) / 2, 400);
      s->colour = (short)(k ? 0xDFF : 0x59E);
      s->glow = (short)(t == chosen ? 8 : 5);
      s->over = 1;
    }
  }
}

/* ---- ticks ---- */

int game_new(int loaded){
  if (!loaded) save_new();
  st.world = WORLD_ISLAND;
  st.pick = 1;
  pl.lamp = lamp_full();
  title_text = NULL;
  gift_wait = 0;
  gift_time = 0;
  choosing = 0;
  /* It comes out of the dark. */
  fading = -1;
  fade = FADE;
  if (!loaded) return realm_enter(st.world, MARK_START, 0);
  realm_start();
  return 0;
}

/* Does the ground end before one's feet, and is it deep there? */
#define BRINK 5                      /* blocks */
static int at_the_brink(void){
  if (!pl.ground || pl.on_body >= 0) return 0;
  int x = (pl.x + fx_cos(pl.yaw >> 4) * 5 / 4) >> FIX_SHIFT;
  int z = (pl.z + fx_sin(pl.yaw >> 4) * 5 / 4) >> FIX_SHIFT;
  int y = pl.y >> FIX_SHIFT;
  for (int k = -1; k <= BRINK; ++k) if (y - k > 0 && world_get(x, y - k, z) != BLOCK_AIR) return 0;
  return 1;
}

/* The hints, each when it is first of use. */
static void hints(void){
  /* Nobody is told to dig while people of long ago stand before them. */
  if (g_ticks % 30 || scene_running()) return;
  if (st.ticks > 150 && st.ticks < 1200) hud_hint(HINT_WALK);
  if (thing_near && thing_near->kind == THING_LAMP && !thing_near->state && !(st.worlds[WORLD_UNDERWOOD].lamps | (st.worlds[WORLD_ISLAND].lamps & ~2u))) hud_hint(HINT_USE);
  if (player_touches() && st.ticks > 120) hud_hint(HINT_USE);
  if (pl.aim == 1 && st.ticks > 1500) hud_hint(HINT_DIG);
  /* A pod wants earth: the key for putting is shown there first. */
  if (st.count[st.slot] && pl.aim && (st.kind[st.slot] == BLOCK_SEED ? world_get(pl.aim_x, pl.aim_y, pl.aim_z) == BLOCK_LOAM : st.ticks > 400)) hud_hint(HINT_PUT);
  if (st.count[1]) hud_hint(HINT_BELT);
  if (pl.climbing && !pl.ground) hud_hint(HINT_CLIMB);
  if (pl.steers) hud_hint(HINT_STEER);
  if (!st.free && boat_rows()) hud_hint(HINT_ROW);
  if (pl.wet) hud_hint(HINT_SWIM);
  if (at_the_brink()) hud_hint(HINT_CAREFUL);
}

/* Is there nothing under somebody who falls any more but the floor of the world? It gets dark
 * before they would stand on that, but not over a way down to another world. */
#define DEEP 18                      /* blocks */
#define WAY_NEAR (6 << FIX_SHIFT)
static int falls_for_good(void){
  if (pl.y < FIX_ONE / 2) return 1;
  if (pl.y >= DEEP << FIX_SHIFT || pl.vy > -9000 || pl.wet || pl.flying || st.free) return 0;
  for (int y = pl.y >> FIX_SHIFT; y > 0; --y) if (world_get(pl.x >> FIX_SHIFT, y, pl.z >> FIX_SHIFT) != BLOCK_AIR) return 0;
  for (int i = 0; i < thing_count; ++i) if (things[i].kind == THING_EXIT && fx_near_hypot(things[i].x - pl.x, things[i].z - pl.z) < WAY_NEAR) return 0;
  return 1;
}

void game_tick(struct Input* in){
  if (sand_on){
    sand_tick(in);
    return;
  }
  g_ticks += 1;
  st.ticks += 1;
  fx_rand(&g_seed);
  if (ending_running()){
    ending_tick(in);
    return;
  }
  if (fading){
    fade = fx_clamp(fade + fading, 0, FADE);
    if (fade == FADE && fading > 0){
      in_the_dark();
      fading = -1;
    } else if (fade == 0) fading = 0;
    if (fading > 0 && then != DO_WAKE){
      in->held = 0;
      in->pressed = 0;
    }
  }
  if (choosing) choose(in);
  if (st.free && (in->pressed & IN_PALETTE) && !free_palette_open()){
    free_palette_toggle();
    in->pressed &= ~IN_PALETTE;
  }
  body_tick();
  if (book_open()){
    book_tick(in);
    struct Input calm;
    calm.held = 0;
    calm.pressed = 0;
    calm.turn = 0;
    calm.look = 0;
    calm.slot = 0;
    calm.scroll = 0;
    player_tick(&calm);
  } else if (home_spy_open()){
    home_spy_tick(in);
    struct Input calm;
    calm.held = 0;
    calm.pressed = 0;
    calm.turn = 0;
    calm.look = 0;
    calm.slot = 0;
    calm.scroll = 0;
    player_tick(&calm);
  } else if (free_palette_open()){
    free_palette_tick(in);
    struct Input calm;
    calm.held = 0;
    calm.pressed = 0;
    calm.turn = 0;
    calm.look = 0;
    calm.slot = 0;
    calm.scroll = 0;
    player_tick(&calm);
  } else {
    player_tick(in);
  }
  if (pl.lost == 90) go_dark(DO_WAKE);
  /* The deep. */
  if (!pl.lost && falls_for_good()) go_dark(DO_WAKE);
  sim_tick();
  things_tick();
  realm_tick();
  if (st.free) free_tick(in);
  rings_tick();
  scene_tick(in);
  sparks_tick();
  hud_tick(in);
  if (!st.free) hints();
  if (g_quake > 0) g_quake -= 1;
  if (title_text && ++title_time > 330) title_text = NULL;
  if (gift_icon){
    gift_time += 1;
    if (gift_time == gift_wait) audio_moment(MOMENT_PICK, 0);
    if (gift_time > gift_wait + 300) gift_icon = 0;
  }
}

/* ---- the picture ---- */

/* A name in wide letters. */
static void draw_title(struct Frame* f){
  int t = title_time;
  int faint = t < 60 ? 8 - t / 7 : t > 260 ? (t - 260) / 8 : 0;
  int gap = 4;
  int w = 0;
  if (faint >= 8 || t < 20) return;
  for (char* p = title_text; *p; ++p){
    char one[2];
    one[0] = *p;
    one[1] = 0;
    w += hud_width(one) + gap;
  }
  int x = (VIEW_W - w + gap) / 2;
  for (char* p = title_text; *p; ++p){
    char one[2];
    one[0] = *p;
    one[1] = 0;
    hud_text(f, x, 64, one, faint);
    x += hud_width(one) + gap;
  }
}

void game_camera(struct Frame* f){
  int bob = pl.ground && fx_abs(pl.vx) + fx_abs(pl.vz) > 2000 ? fx_sin(pl.stride >> 5) >> 6 : 0;
  int shake_x = g_quake ? fx_random(&g_seed, g_quake * 60 + 1) - g_quake * 30 : 0;
  int shake_y = g_quake ? fx_random(&g_seed, g_quake * 60 + 1) - g_quake * 30 : 0;
  int lean = pl.hurt ? fx_sin(pl.hurt * 51) >> 13 : 0;
  f->models = 0;
  f->spots = 0;
  f->flats = 0;
  /* Never exactly on the border of two blocks: a ray would cross it at no distance. */
  f->cam.x = (pl.x + shake_x) | 8;
  f->cam.y = fx_clamp(pl.y + pl.eye + bob + shake_y, 0, (WORLD_H - 1) << FIX_SHIFT);
  f->cam.z = pl.z | 8;
  f->cam.yaw = ((pl.yaw >> 4) + lean + (sand_on ? fight_lean() : 0)) & ANGLE_MASK;
  f->cam.pitch = fx_clamp(pl.pitch >> 4, -PITCH_MAX, PITCH_MAX);
  f->view = tables_view(f->cam.y, f->cam.pitch);
  /* The lamp breathes a little; when it goes out, it goes out quickly. */
  int lamp = pl.lost ? fx_max(FIX_ONE - pl.lost * 3000, 0) : pl.lamp + (fx_sin(g_ticks * 30) >> 3) - (pl.hurt ? pl.hurt % 8 << 12 : 0);
  if (!rings_only()) air_lamp(fx_max(lamp, 0));
  air_water(pl.wet == 2);
  g_lighting->water_time = g_ticks;
  tables_sky(f->view);
}

void game_draw(struct Frame* f){
  if (sand_on){
    sand_draw(f);
    return;
  }
  game_camera(f);
  f->dark = in_light ? 0 : fade * 16 / FADE;
  f->white = in_light ? fade * 16 / FADE : 0;
  if (pl.lost) f->dark = fx_max(f->dark, fx_min(pl.lost / 6, 15));
  f->box = (pl.aim == 1 || pl.edge) && pl.aim_body < 0 && !choosing && !pl.lost && !book_open() && !home_spy_open();
  if (f->box && st.count[st.slot] && !pl.edge) f->box = 2 + pl.aim_face;
  /* What one would dig; over an edge the place where the block in the hand would go. */
  f->box_x = pl.aim_x + (pl.edge ? dir_x[pl.aim_face] : 0);
  f->box_y = pl.aim_y;
  f->box_z = pl.aim_z + (pl.edge ? dir_z[pl.aim_face] : 0);
  body_draw(f);
  scene_draw(f);
  things_draw(f);
  world_draw(f);
  realm_draw(f);
  sparks_draw(f);
  if (choosing) draw_choice(f);
  else if (!book_open() && !home_spy_open()){
    player_draw(f);
    hud_draw(f);
  }
  if (st.free) free_draw(f);
  if (title_text && !book_open() && !home_spy_open()) draw_title(f);
  if (gift_icon && gift_time > gift_wait){
    int t = gift_time - gift_wait;
    int faint = t < 30 ? 8 - t / 4 : t > 260 ? (t - 260) / 5 : 0;
    hud_icon(f, gift_icon, VIEW_W / 2 - 12, 92, fx_clamp(faint, 0, 8));
  }
  if (home_spy_open()) home_spy_draw(f);
  if (book_open()) book_draw(f);
  if (ending_running()) ending_draw(f);
}
