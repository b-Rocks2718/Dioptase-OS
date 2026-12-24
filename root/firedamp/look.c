/* Finding things in a stratum's look; see look.h. */
#include "plat.h"
#include "look.h"

int look_stamp_number(struct Look* look, char* name){
  for (int n = 0; n < look->stamps; n++){
    struct Stamp* s = LOOK_STAMP(look, n);
    int i = 0;
    while (i < 16 && name[i] && s->name[i] == name[i]) i++;
    if (i == 16 || (!name[i] && !s->name[i])) return n;
  }
  return -1;
}

struct Stamp* look_stamp(struct Look* look, char* name){
  int n = look_stamp_number(look, name);
  return n < 0 ? NULL : LOOK_STAMP(look, n);
}

/* By RIM_: how much brighter than the wall, 64 for twice as bright, and which way
 * it leans. */
static int rim_light[5] = {44, -26, 16, 16, -34};
static int rim_lean_x[5] = {0, 0, -6, 6, 0};
static int rim_lean_y[5] = {-6, 6, 0, 0, 0};

/* A field of a tone without its fraction, and within its bounds. */
static int field(int v){ return (v < 0 ? 0 : v > 1020 ? 1020 : v) & ~3; }

void look_rims(struct Look* look){
  int wall[3] = {0, 0, 0};           /* average tones: red, green, blue */
  int far[3] = {0, 0, 0};
  if (!look->texture[TEX_WALL]) return;
  struct Texture* t = LOOK_TEXTURE(look, TEX_WALL);
  for (int i = 0; i < 1024; i++){
    /* 61 has no factor in common with the texture's size: a sample of all of it. */
    unsigned tone = look->tone[t->colour[t->pixel[i * 61 & 65535]]];
    unsigned beyond = look->vista_tone[i & 255];
    for (int k = 0; k < 3; k++){
      wall[k] += tone >> (20 - k * 10) & 1023;
      far[k] += beyond >> (20 - k * 10) & 1023;
    }
  }
  int grey = (far[0] + far[1] + far[2]) / 3;
  for (int i = 0; i < 5; i++){
    int part[3];
    for (int k = 0; k < 3; k++) part[k] = field((wall[k] + (look->vista && i != RIM_BEHIND ? (far[k] - grey) / 2 : 0) >> 10) + rim_light[i]);
    look->tone[COL_RIM + i] = TONE_OPAQUE | TONE(part[0], part[1], part[2]);
    look->lean_x[COL_RIM + i] = rim_lean_x[i];
    look->lean_y[COL_RIM + i] = rim_lean_y[i];
    look->gives[COL_RIM + i] = 0;
  }
}
