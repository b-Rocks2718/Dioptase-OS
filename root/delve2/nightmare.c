/* Stage the same arena from both the bedside and the fight laboratory. */
#include "realm.h"
#include "nightmare.h"
#include "chart.h"
#include "icons.h"
#include "plat.h"

int g_harder;

/* The basin notices the player on its own. The other three normally
 * have an earlier signal that also wakes the great creature. */
void nightmare_stage(void){
  if (st.region == REGION_MINE){
    player_place(0, M(10), 0, ANGLE_QUARTER * 3);
    tell_all(thing_at(thing_named("Mouth"))->target, 1);
  } else if (st.region == REGION_HALLS){
    player_place(0, M(47), 0, ANGLE_QUARTER);
    tell_named("Cantor", 1);
  } else if (st.region == REGION_SEA){
    player_place(M(14), M(51), 0, ANGLE_HALF);
  } else if (st.region == REGION_WOOD){
    player_place(0, CM(1350), CM(750), ANGLE_QUARTER);
    /* The normal wake sequence removes the shell before this signal. */
    region_own()[0] = 31;             /* all five WOOD_SPIKES */
    region_own()[1] = 1;              /* WOOD_SHELL, awake */
    piece_show(region_piece("SunShell"), 0);
    piece_show(region_piece("SunShell_whole"), 0);
    tell_named("TheSun", 1);
    audio_music(MUSIC_BOSS_SUN);
    audio_layers(1);
  }
  audio_room(ROOM_DREAM);
}
/* Keep the save intact even if initialising the arena operates switches,
 * awards something, or tries to write one of the two disk slots. */
static struct Saved awake;
#define SEA_BELLY 10                 /* r_sea.c, the swallowed player */
static int origin = -1;
static int flames;
static int breath;
static int result;
static unsigned seed;

/* Slots are FINISHED in the mine and RELEASE in the Halls. The last
 * two regions promote their old local endings to global flags on entry. */
int nightmare_open(int r){
  if (r == REGION_MINE) return st.own[REGION_MINE * 16 + 2];
  if (r == REGION_HALLS) return st.own[REGION_HALLS * 16 + 4];
  if (r == REGION_SEA) return st.flags & SAVED_SEA;
  if (r == REGION_WOOD) return st.flags & SAVED_WOOD;
  return 0;
}

/* The four miniatures in the book, indexed by arena. The Host is
 * the Order's painting of its sign writers. */
static int mural[4] = {0, 5, 4, 3};

/* A victory reveals its miniature even if the original wall was missed. */
int nightmare_framed(int number){
  for (int i = 0; i < 4; ++i)
    if (mural[i] == number) return (st.spare[NIGHT_WINS] >> i) & 1;
  return 0;
}

/* The paintings are forty pixels high. Offset the rows slightly so
 * the frame and its neighbour never share a scanline. */
void nightmare_icon(struct Frame* f, int region, int x, int y, int chosen, int light){
  int panel = mural[region - REGION_MINE];
  int fade = 16 - light;
  int edging = nightmare_framed(panel) ? 0x4CF : 0xC38;
  hud_box(f, x - 22, y - 22, 44, 44, edging, fade + (chosen ? 0 : 5));
  hud_icon(f, ICON_MYTH + panel, x, y, fade + (chosen ? 0 : 4));
  hud_box(f, x - 20, y - 20, 40, 40, 0x704, chosen ? 13 : 8);
  if (chosen){
    int pulse = 2 + (fx_sin(g_beats * 760) >> 13);
    hud_box(f, x - 24, y - 22, 3, 44, 0xFAF, pulse);
    hud_box(f, x + 21, y - 22, 3, 44, 0xFAF, pulse);
  }
}

/* Do not carry a shot or a partly written word over either boundary. */
static void clear_hand(void){
  fill_words((unsigned*)&g_staff, 0, sizeof(struct Staff) / 4);
  g_staff.loaded[0] = g_staff.loaded[1] = SIGN_NONE;
  g_quake = g_stop = 0;
}

/* Start from an untouched arena. Keep the player's learned words and
 * strength, but leave the dog at home and reset every regional switch. */
void nightmare_begin(int region, int bed){
  copy_words((unsigned*)&awake, (unsigned*)&st, sizeof(struct Saved) / 4);
  origin = bed;
  flames = pl.flames;
  breath = pl.breath;
  seed = g_seed;
  result = 0;
  g_harder = 1;
  fill_words((unsigned*)&st, 0, sizeof(struct Saved) / 4);
  st.bed = -1;
  st.flags = SAVED_STAFF | (awake.flags & SAVED_RING);
  st.known = awake.known | (1 << (SIGN_SLEEP / 2));
  st.crystals = awake.crystals;
  st.spare[NIGHT_WINS] = awake.spare[NIGHT_WINS];
  clear_hand();
  if (realm_enter(region, -1)){
    nightmare_end(0);
    return;
  }
  pl.flames = flames_most();
  pl.breath = breath_most();
  nightmare_stage();
}

/* Outcomes can arrive inside the actor loop. Defer unloading the region
 * until the next beat, when no caller still holds a pointer into it. */
void nightmare_end(int won){
  if (g_harder && !result) result = won ? 1 : -1;
}

/* Crossing an arena exit breaks the dream. The belly is part of the
 * fish encounter, and the outer shore is not. */
int nightmare_done(void){
  if (!g_harder) return 0;
  if (pl.dead || !pl.flames) return 1;
  if (result) return 1;
  int x = pl.m.x;
  int y = pl.m.y;
  if (st.region == REGION_MINE) return fx_abs(x) > M(17) || fx_abs(y) > M(17);
  if (st.region == REGION_HALLS) return y < M(36) || y > M(60) || fx_abs(x) > M(12);
  if (st.region == REGION_SEA) return !region_own()[SEA_BELLY] &&
    (x <= M(-16) || x >= M(19) || y <= M(43) || y >= M(73));
  return y < M(10) || y > M(34) || fx_abs(x) > M(14);
}

/* Restore once for region initialisation and again after its one-time
 * operations. Only a first victory should cause a write on waking. */
void nightmare_wake(void){
  if (!g_harder || origin < 0) return;
  int prize = result > 0 && !pl.dead && pl.flames ? 1 << (st.region - REGION_MINE) : 0;
  result = -1;                       /* a failed reload must stay on the wake path */
  /* Cut off the dream's sound and reverb at once into the quiet of the bed. */
  audio_music(MUSIC_NONE);
  audio_room(ROOM_SILENT);
  copy_words((unsigned*)&st, (unsigned*)&awake, sizeof(struct Saved) / 4);
  clear_hand();
  if (realm_enter(awake.region, origin)){
    plat_log("Nightmare cannot return to region %d. Retrying at the bed.\n", &awake.region);
    return;
  }
  copy_words((unsigned*)&st, (unsigned*)&awake, sizeof(struct Saved) / 4);
  g_seed = seed;
  pl.flames = flames;
  pl.breath = breath;
  items[origin].p[0] = 1;            /* no second heal or autosave on the bed */
  origin = -1;
  g_harder = result = 0;
  chart_region();
  if (prize && !(st.spare[NIGHT_WINS] & prize)){
    st.spare[NIGHT_WINS] |= prize;
    save_write();
  }
}
