/* The film at the end (ending.h). */
#include "ending.h"
#include "air.h"
#include "course.h"
#include "mission.h"
#include "ui.h"
#include "figures.h"

/* A stretch of it: the zone and its hour, where it begins and which way it goes, how high. It ends when its beats are over. */
struct Leg {
  int biome;
  int hour;                          /* 0..6, 7: night */
  int from[2];                       /* metres */
  int to[2];
  int above;
  int beats;
  int eye;                           /* degrees that the eye stands round us at the beginning, */
  int eye_to;                        /* and at the end */
};
#define LEGS 7
static struct Leg legs[LEGS] = {
  {BIOME_CITADEL, 4, {4300, 2350}, {4380, 4600}, 150, 660, 150, 20},
  {BIOME_SHALLOWS, 4, {2500, 1480}, {4700, 1620}, 60, 660, -140, -30},
  {BIOME_CALDERA, 5, {7450, 3900}, {5900, 3150}, 90, 620, 60, -40},
  {BIOME_CRYO, 6, {2300, 6300}, {1100, 7500}, 120, 640, -170, 0},
  {BIOME_TAKEN, 7, {6500, 7350}, {4300, 7750}, 70, 700, 30, -10},
  {BIOME_EMERALD, 0, {5300, 7560}, {4350, 6000}, 90, 620, -20, 60},
  {BIOME_EMERALD, 0, {1050, 2950}, {2500, 4300}, 140, 980, 170, 0},
};

/* What stands under the picture: who, and for what. Two to a stretch. */
struct Name {
  char* what;
  char* who;
};
#define CREDITS 14
static struct Name names[CREDITS] = {
  {"", ""},
  {"WRITTEN BY", "CLAUDE OPUS 5.6"},
  {"FLIGHT, WATER, THE WAR", "CLAUDE OPUS 5.6"},
  {"LAND, LIGHT, SHADOW, FIRE", "ASTRA 6.3"},
  {"FIGHTS, GROUND FORCES, THE LAST BATTLES", "ASTRA 6.3"},
  {"DISPLAY, PAGES, PORTRAITS", "CLAUDE OPUS 5.6"},
  {"MORE MISSIONS, BALANCE, SPEED", "CLAUDE OPUS 5.6"},
  {"JETS AND THORN", "GEMINI 4 NEON"},
  {"MUSIC, VOICES, SOUNDS", "GEMINI 4 NEON"},
  {"THE SKY LEAGUE, MISSIONS", "GEMINI 4 NEON"},
  {"AFTER SKYFORGE BY", "GEMINI ARGON"},
  {"MADE FOR", "DIOPTASE"},
  {"", ""},
  {"THANK YOU FOR FLYING", "SKYFORGE 2"},
};

#define FLASH 26                     /* beats of white between two stretches */
#define LETTERS 260                  /* beats that a name stands */

static int leg;
static int beat;                     /* of this stretch */
static int held;                     /* beats that somebody has held a key */

/* The next stretch: everybody is there at once. */
static void begin(int which){
  struct Leg* l = &legs[which];
  leg = which;
  beat = 0;
  st.stage = l->hour;
  g_biome = l->biome;
  course_restore();
  int yaw = fx_atan2(l->to[1] - l->from[1], l->to[0] - l->from[0]);
  game_place(M(l->from[0]), M(l->from[1]), M(l->above), yaw);
  me.leads = LEADS_FILM;
  static short who[3] = {NAME_MAGPIE, NAME_WREN, NAME_NONE};
  for (int k = 0; k < 3; ++k){
    int aside = (k & 1 ? -1 : 1) * (30 + k * 12), back = 30 + k * 18;
    int x = l->from[0] - (fx_cos(yaw) * back >> 14) + (fx_sin(yaw) * aside >> 14), y = l->from[1] - (fx_sin(yaw) * back >> 14) - (fx_cos(yaw) * aside >> 14);
    int wing = flyer_new(KIND_WING, SIDE_US, x, y, mission_over(x, y, l->above), yaw);
    if (wing == NONE) continue;
    if (who[k] != NAME_NONE) flyer_name(wing, who[k]);
    flyer_order(wing, ORDER_KEEP, NONE, k);
  }
}

void ending_open(void){
  g_mode = MODE_END;
  held = 0;
  begin(0);
  audio_music(MUSIC_MORNING);
}

void ending_beat(struct Input* in){
  struct Leg* l = &legs[leg];
  struct Bird* b = &me.bird;
  held = in->held ? held + 1 : 0;
  if (++beat >= l->beats && leg < LEGS - 1){
    begin(leg + 1);
    l = &legs[leg];
  }
  /* The hands: towards its end, over whatever stands on the way. */
  int off = fx_turn(b->yaw, fx_atan2(M(l->to[1]) - b->y, M(l->to[0]) - b->x));
  int before = fx_max(land_surface(b->x + BYDIR(M(130), fx_cos(b->yaw)), b->y + BYDIR(M(130), fx_sin(b->yaw))), land_surface(b->x + BYDIR(M(260), fx_cos(b->yaw)), b->y + BYDIR(M(260), fx_sin(b->yaw))));
  int rise = fx_max(before, land_surface(b->x, b->y)) + M(l->above) - b->z - b->climb * 90;
  in->pressed = beat == l->beats / 2 && leg % 2 == 0 ? IN_ROLL : 0;
  in->held = (off > DEGREES(5) - b->bank / 6 ? IN_LEFT : off < -DEGREES(5) - b->bank / 6 ? IN_RIGHT : 0) | (rise > M(4) ? IN_UP : rise < -M(4) ? IN_DOWN : 0);
  int k = ui_ease(beat, l->beats);
  me.swing = DEGREES(l->eye) + (DEGREES(l->eye_to) - DEGREES(l->eye)) / 256 * k;
}

int ending_over(void){ return held > 60 || (leg == LEGS - 1 && beat >= legs[leg].beats); }

void ending_draw(struct Frame* f){
  struct Leg* l = &legs[leg];
  int light = beat < FLASH ? 16 - beat * 16 / FLASH : beat > l->beats - FLASH ? 16 - (l->beats - beat) * 16 / FLASH : 0;
  if (light){
    f->fade = fx_clamp(light, 0, 16);
    f->fade_to = leg == LEGS - 1 && beat > FLASH ? 0x122 : 0xFFF;
  }
  if (!leg && beat < 300){
    int fade = fx_clamp(beat < 60 ? 16 - beat / 4 : beat > 260 ? (beat - 260) / 3 : 0, 0, 16);
    if (fade < 16){
      hud_icon(f, ICON_TITLE, (VIEW_W - icon_width(ICON_TITLE)) / 2, 36, fade);
    }
    return;
  }
  for (int i = 0; i < 2; ++i){
    struct Name* n = &names[leg * 2 + i];
    int since = beat - 60 - i * (l->beats - 80) / 2;
    if (!n->who[0] || since < 0 || since > LETTERS) continue;
    int fade = fx_clamp(since < 32 ? 16 - since / 2 : since > LETTERS - 32 ? (since - LETTERS + 32) / 2 : 0, 0, 16);
    int y = 200;
    if (fade >= 16) continue;
    ui_middle(f, ICON_SMALL, 160, y, n->what, UI_CYAN, fade);
    ui_middle(f, ICON_HEAD, 160, y + 11, n->who, UI_WHITE, fade);
  }
}
