/* Where somebody has died (sand.h), and what waits there until they come for it.
 *
 * The last such place and what lies there stand in `sb`. Those before it that have not been emptied
 * are lists among what is kept of a realm (keep.h). Over each stands a beam of light. */
#include "game.h"
#include "sand.h"

#define OLDER 8                      /* so many in each realm besides the last one; then the oldest goes */
#define GRAVE_HEAD 4                 /* X, y, Z, and when; then a word for each stack */
#define GRAVE_WORDS 40               /* GRAVE_HEAD + PACK */
#define REACH_WIDE (2 << FIX_SHIFT)  /* so near the player has to be, and so near in height */
#define REACH_HIGH (3 << FIX_SHIFT)
#define TRIES_EACH 16                /* ticks: a pack that is full may have room again */
#define GRAVE_LIGHT 0x7DF
#define BEAM_LIGHT 0x7CE
#define BEAM_SPOTS 26

int grave_at(int n, struct Where* at){
  int count;
  if (n == OLDER){
    *at = sb.grave;
    return sb.grave.realm == win_realm;
  }
  unsigned* list = keep_list(LIST_GRAVES + n, &count);
  if (count != GRAVE_WORDS) return 0;
  at->realm = win_realm;
  at->X = (int)list[0];
  at->y = (int)list[1];
  at->Z = (int)list[2];
  return 1;
}

/* The last one becomes one of the older ones of its realm, if something still lies there. */
static void put_by(void){
  int any = 0;
  int to = 0;
  unsigned first = 0xFFFFFFFF;
  if (sb.grave.realm < 0) return;
  for (int i = 0; i < PACK; ++i) any |= sb.lost[i].count;
  if (!any) return;
  keep_realm(sb.grave.realm);
  /* On a free place, or on that of the oldest. */
  for (int n = 0; n < OLDER; ++n){
    int count;
    unsigned* list = keep_list(LIST_GRAVES + n, &count);
    unsigned when = count == GRAVE_WORDS ? list[3] : 0;
    if (when >= first) continue;
    first = when;
    to = n;
  }
  unsigned* list = keep_list_new(LIST_GRAVES + to, GRAVE_WORDS);
  if (list){
    struct Stack* things = (struct Stack*)(list + GRAVE_HEAD);
    list[0] = (unsigned)sb.grave.X;
    list[1] = (unsigned)sb.grave.y;
    list[2] = (unsigned)sb.grave.Z;
    list[3] = (unsigned)sb.ticks + 1;
    for (int i = 0; i < PACK; ++i) things[i] = sb.lost[i];
  }
  keep_realm(win_realm);
}

void grave_dig(void){
  int any = 0;
  if (sb.mode == SB_CREATIVE) return;
  for (int i = 0; i < PACK; ++i) if (sb.pack[i].count && item_info(sb.pack[i].item)->stack > 1) any = 1;
  if (!any) return;
  put_by();
  for (int i = 0; i < PACK; ++i){
    sb.lost[i].count = 0;
    if (!sb.pack[i].count || item_info(sb.pack[i].item)->stack == 1) continue;
    sb.lost[i] = sb.pack[i];
    sb.pack[i].item = 0;
    sb.pack[i].count = 0;
  }
  where_is(&sb.grave, fx_clamp(pl.x >> FIX_SHIFT, 0, WORLD_W - 1), fx_clamp(pl.y >> FIX_SHIFT, 2, WORLD_H - 4), fx_clamp(pl.z >> FIX_SHIFT, 0, WORLD_W - 1));
}

/* Sparks rise from one of them. Is the player there, and is it time to take what there is room for? */
static int comes_for(struct Where* at){
  int x;
  int y;
  int z;
  if (!where_at(at, &x, &y, &z)) return 0;
  int gx = (x << FIX_SHIFT) + FIX_HALF;
  int gz = (z << FIX_SHIFT) + FIX_HALF;
  y <<= FIX_SHIFT;
  if (g_ticks % 3 == 0) spark(gx + fx_random(&g_seed, FIX_ONE) - FIX_HALF, y + fx_random(&g_seed, FIX_ONE * 2), gz, 0, 900, 0, GRAVE_LIGHT, 50, 5);
  return g_ticks % TRIES_EACH == 0 && fx_abs(pl.x - gx) <= REACH_WIDE && fx_abs(pl.z - gz) <= REACH_WIDE && fx_abs(pl.y - y) <= REACH_HIGH;
}

/* What lies there goes straight into the pack: what flew would be in no place that is saved. What finds
 * no room stays. 1 if nothing is left. */
static int gives(struct Where* at, struct Stack* things){
  int some = 0;
  int more = 0;
  for (int i = 0; i < PACK; ++i){
    if (!things[i].count) continue;
    int left = pack_add(things[i].item, things[i].count);
    some += things[i].count - left;
    more += left;
    things[i].count = (short)left;
  }
  if (some){
    spark_burst((at->X - win_x << FIX_SHIFT) + FIX_HALF, (at->y + 1) << FIX_SHIFT, (at->Z - win_z << FIX_SHIFT) + FIX_HALF, GRAVE_LIGHT, 50, 6000, 6);
    audio_effect(SFX_LAMP_ON, 220);
  }
  return !more;
}

void grave_tick(void){
  struct Where at;
  if (pl.lost) return;
  if (comes_for(&sb.grave) && gives(&sb.grave, sb.lost)) sb.grave.realm = -1;
  for (int n = 0; n < OLDER; ++n){
    if (!grave_at(n, &at) || !comes_for(&at)) continue;
    unsigned* list = keep_list_new(LIST_GRAVES + n, GRAVE_WORDS);
    if (list && gives(&at, (struct Stack*)(list + GRAVE_HEAD))) keep_list_new(LIST_GRAVES + n, 0);
  }
}

/* A thin beam. That of the last grave is seen from everywhere: the nearer half of the way to it is not
 * shorter than the picture is deep. Under the ground, where it goes through all the rock, it is only
 * faint. The older ones are seen from where one sees the ground they stand on, and on the map. */
#define BEAM_GLOW 5
#define BEAM_FAINT 2
static void beam(struct Frame* f, struct Where* at, int last){
  int dx = at->X - win_x - (pl.x >> FIX_SHIFT);
  int dz = at->Z - win_z - (pl.z >> FIX_SHIFT);
  int far = fx_max(fx_near_hypot(dx << 4, dz << 4) >> 4, 1);
  int most = (g_lighting->view_dist >> FIX_SHIFT) - 8;
  int gx = (at->X - win_x << FIX_SHIFT) + FIX_HALF;
  int gz = (at->Z - win_z << FIX_SHIFT) + FIX_HALF;
  int over = far > most;
  int glow = over && sky_deep() > 128 ? BEAM_FAINT : BEAM_GLOW;
  if (over && !last) return;
  if (over){
    gx = pl.x + (dx << 8) / far * (most << 8);
    gz = pl.z + (dz << 8) / far * (most << 8);
    far = most;
  }
  int foot = over ? (pl.y >> FIX_SHIFT) - 8 : at->y;
  for (int k = 0; k < BEAM_SPOTS && f->spots < SPOTS_MAX; ++k){
    struct Spot* s = &f->spot[f->spots++];
    s->x = gx;
    s->y = (foot + k * 3 << FIX_SHIFT) + ((g_ticks * 900 + k * 7000) & 0x1FFFF);
    s->z = gz;
    s->size = (short)(4 + far * 2 / 5);                                  /* close by a thread of small lights */
    s->colour = BEAM_LIGHT;
    s->glow = (short)fx_min(glow, BEAM_SPOTS - k);
    s->over = (short)over;
  }
}

void grave_draw(struct Frame* f){
  struct Where at;
  for (int n = 0; n <= OLDER; ++n) if (grave_at(n, &at)) beam(f, &at, n == OLDER);
}

/* For tests: so many of an item lie in the older ones of a realm (keep_realm). */
int grave_goods(int item){
  int all = 0;
  for (int n = 0; n < OLDER; ++n){
    int count;
    unsigned* list = keep_list(LIST_GRAVES + n, &count);
    struct Stack* things = (struct Stack*)(list + GRAVE_HEAD);
    for (int i = 0; i < PACK && count; ++i) if (things[i].count && things[i].item == item) all += things[i].count;
  }
  return all;
}
