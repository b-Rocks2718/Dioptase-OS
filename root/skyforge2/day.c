/* The day, from morning to moonlight, as a table of stages; everything between two of them is a mixture. */
#include "day.h"
#include "land.h"
#include "wind.h"

/* A stage. Colours 0xRRGGBB; angles in degrees, 0 east, 90 north. */
struct Stage {
  short sun_yaw;
  short sun_up;
  int sun;                           /* the light of the sun on a surface that faces it */
  int sky;                           /* and what comes from everywhere else */
  int top;
  int middle;
  int low;
  int glow;
  int deep;                          /* water */
  int shoal;
  short haze;                        /* metres */
  short clouds;
  short mist;
  short sea;                         /* metres */
  short wind_yaw;                    /* where it blows to */
  short wind;                        /* dm a second */
  short warm;                        /* 0..256 */
};
static struct Stage stages[8] = {
  {-24, 17, 0xf2c892, 0x424e6a, 0x2f63ae, 0x86b2d6, 0xf4dfc2, 0xffd89a, 0x0d4a63, 0x46a294, 2300, 5, 9, 200, -90, 70, 40},
  {-48, 36, 0xd8c29c, 0x3e4c6c, 0x2a62b8, 0x6eaade, 0xdceaea, 0xfff0c8, 0x0b4f74, 0x3cb0a4, 2900, 6, 3, 200, -135, 85, 140},
  {-90, 58, 0xc6bca2, 0x3e4c6c, 0x2460c0, 0x5ea6e4, 0xd0ebf4, 0xffffe6, 0x0a5a86, 0x36c2b4, 3400, 5, 0, 202, 90, 100, 256},
  {-132, 46, 0xd0be98, 0x3e4a68, 0x2a64ba, 0x74acd8, 0xe2ebe2, 0xfff2cc, 0x0c5880, 0x3cb8aa, 3000, 7, 0, 212, 80, 110, 230},
  {-146, 27, 0xeabc82, 0x444a66, 0x305fa8, 0x90b0c8, 0xf6dfb4, 0xffdc98, 0x0e4e70, 0x4aa89a, 2700, 8, 1, 228, 45, 125, 120},
  {-153, 9, 0xffa860, 0x524866, 0x34488c, 0x9c86a4, 0xfbb478, 0xffb45c, 0x163a5c, 0x5c8c8c, 2400, 9, 4, 248, 0, 110, 30},
  {-158, 3, 0xff8648, 0x5a4468, 0x2e3472, 0x8c6494, 0xff9a58, 0xff9038, 0x1c2c50, 0x6a7080, 2100, 9, 6, 262, 20, 60, 0},
  {-171, 18, 0x596fb6, 0x252743, 0x040822, 0x101947, 0x614767, 0x617fa8, 0x092141, 0x428795, 1750, 4, 5, 262, 20, 60, 0},
};

/* A colour between two, k of 256. */
static int between(int a, int b, int k){
  int out = 0;
  for (int s = 0; s <= 16; s += 8){
    int x = a >> s & 255, y = b >> s & 255;
    out |= (x + (y - x) * k / 256) << s;
  }
  return out;
}

/* Interpolate a scalar within the same pair of stages. */
static int part(int a, int b, int k){ return a + (b - a) * k / 256; }

/* The stage before a time and how far it is to the next one. */
static struct Stage* stage_at(int time, int* k){
  time = fx_clamp(time, 0, NIGHT_STAGE * 256);
  int i = fx_min(time >> 8, NIGHT_STAGE - 1);
  *k = time - (i << 8);
  return &stages[i];
}

/* Expand the artist's RGB triplet into separate light multipliers. */
static void tint(struct Tint* t, int c){
  t->r = (short)(c >> 16 & 255);
  t->g = (short)(c >> 8 & 255);
  t->b = (short)(c & 255);
  t->spare = 0;
}

/* A local palette in clear light, at sunset and under the moon.
 * The hour table supplies the common direction and a share of each
 * colour, so the dawn, noon and afternoon remain distinct. */
struct Climate {
  unsigned sun;
  unsigned sky;
  unsigned top;
  unsigned middle;
  unsigned low;
  unsigned glow;
  unsigned deep;
  unsigned shoal;
  int haze;
};
static struct Climate climate[BIOMES][3] = {
  { /* Emerald */
    {0xf3d795,0x446887,0x0869a0,0x4ebad3,0xfff2ba,0xffed9c,0x063d50,0x18c99e,2700},
    {0xff964a,0x525378,0x144482,0x98749d,0xffb674,0xff952a,0x142f55,0x38bb99,2050},
    {0x7195bc,0x243a54,0x040e2a,0x0c374f,0x377978,0x79decc,0x05283f,0x358d86,1750}
  },
  { /* Citadel */
    {0xebd4b3,0x526995,0x2c4686,0x83a2c4,0xffdebb,0xffe392,0x193761,0x77b2bb,3200},
    {0xffb684,0x5c6284,0x33285d,0xb2637b,0xffab65,0xff7028,0x2e2851,0xbf8975,2300},
    {0x7698d3,0x2f2950,0x0a0b2b,0x232359,0x974b5c,0xb099db,0x152350,0x497499,1850}
  },
  { /* Shallows */
    {0xcdbea9,0x415e77,0x07479a,0x16b3df,0xc3edf1,0xfff4cf,0x006187,0x19ffde,3400},
    {0xff9a65,0x616291,0x503d94,0xc27199,0xffbb8b,0xff8851,0x173962,0x39c7af,2400},
    {0x669ecc,0x253a62,0x041944,0x153f74,0x5575a0,0x8fddef,0x15305a,0x37bdbf,2000}
  },
  { /* Caldera */
    {0xff9952,0x754857,0x341426,0x9e3525,0xff903b,0xffd454,0xd82904,0xffab12,1550},
    {0xff6430,0x713342,0x200e29,0x6d1e26,0xf45525,0xff992c,0xb61e08,0xff8e15,1350},
    {0x9c5375,0x5c303f,0x0e0616,0x311023,0xb22a16,0xff5824,0xa92409,0xff8512,1200}
  },
  { /* Cryo */
    {0xddeaff,0x7564ba,0x2541aa,0x708ee4,0xdebafb,0xffdbfc,0x15379e,0x3deaff,3350},
    {0xff95a5,0x785da5,0x292268,0x9857b3,0xff96c1,0xffdcbd,0x262271,0x66d6ef,2700},
    {0x82adff,0x513482,0x090d3f,0x292b74,0x8858ae,0x90d8ff,0x1c1c67,0x19ccff,2200}
  },
  { /* Taken */
    {0xa9f19b,0x8d51b2,0x040b1b,0x05352e,0x65c585,0x9dff67,0x311450,0xc830bf,1750},
    {0xceff6c,0x933aa4,0x050619,0x143325,0x77b23f,0xb4f445,0x2e0b46,0xb11b94,1500},
    {0x689f73,0x79379d,0x030513,0x09251f,0x276845,0x63fc9e,0x270a46,0x932c94,1400}
  }
};

/* Both the moon and the sun use the directional source. */
void day_light(int time, struct Hour* h){
  int k;
  struct Stage* a = stage_at(time, &k);
  struct Stage* b = a + 1;
  h->biome = (short)fx_clamp(g_biome, 0, BIOMES - 1);
  h->rain = 0;
  h->night = (short)fx_clamp(time - (NIGHT_STAGE - 1) * 256, 0, 256);
  struct Climate* u = climate[h->biome];
  int t = fx_clamp((time - 3 * 256) / 3, 0, 256);
  if (h->night){ ++u; t = h->night; }
  struct Climate* v = u + 1;
  int local = h->biome == BIOME_TAKEN || h->biome == BIOME_CALDERA ? 244 : 184;
  tint(&h->sun, between(between(a->sun,b->sun,k), between(u->sun,v->sun,t), local));
  tint(&h->sky, between(between(a->sky,b->sky,k), between(u->sky,v->sky,t), local));
  h->sun_yaw = (short)(part(a->sun_yaw * 16, b->sun_yaw * 16, k) * 65536 / (360 * 16));
  h->sun_up = (short)(part(a->sun_up * 16, b->sun_up * 16, k) * 65536 / (360 * 16));
  h->sky_top = (unsigned)between(between(a->top,b->top,k), between(u->top,v->top,t), local);
  h->sky_middle = (unsigned)between(between(a->middle,b->middle,k), between(u->middle,v->middle,t), local);
  h->sky_low = (unsigned)between(between(a->low,b->low,k), between(u->low,v->low,t), local);
  h->glow = (unsigned)between(between(a->glow,b->glow,k), between(u->glow,v->glow,t), local);
  h->water_deep = (unsigned)between(between(a->deep,b->deep,k), between(u->deep,v->deep,t), local);
  h->water_shoal = (unsigned)between(between(a->shoal,b->shoal,k), between(u->shoal,v->shoal,t), local);
  h->haze = part(part(a->haze,b->haze,k), part(u->haze,v->haze,t), local);
  h->clouds = (short)part(a->clouds, b->clouds, k);
  h->mist = (short)part(a->mist, b->mist, k);
}

/* Follow the shorter arc between prevailing wind directions. */
void day_wind(int time){
  int k;
  struct Stage* a = stage_at(time, &k);
  struct Stage* b = a + 1;
  int yaw = DEGREES(a->wind_yaw), to = DEGREES(b->wind_yaw);
  g_wind.yaw = (yaw + fx_turn(yaw, to) * k / 256) & ANGLE_MASK;
  g_wind.speed = part(a->wind, b->wind, k) * 65536 / 10;
  g_wind.sun = part(a->warm, b->warm, k);
}

/* The last daylight tide is held throughout the night. */
int day_sea(int time){
  int k;
  struct Stage* a = stage_at(time, &k);
  return part(a->sea * 32, (a + 1)->sea * 32, k);
}

/* Blend from the selected mission hour. Keep the direction of the
 * prevailing light so a passing storm cannot turn every shadow. */
void day_storm(struct Hour* h, int intensity){
  h->rain = (short)fx_clamp(intensity, 0, 16);
  int k = h->rain * 16;
  h->sky_top = between(h->sky_top, 0x101935, k);
  h->sky_middle = between(h->sky_middle, 0x32445e, k);
  h->sky_low = between(h->sky_low, 0x8da3ac, k);
  h->glow = between(h->glow, 0x7c8bad, k);
  h->sun.r = part(h->sun.r, 56, k);
  h->sun.g = part(h->sun.g, 63, k);
  h->sun.b = part(h->sun.b, 82, k);
  h->sky.r = part(h->sky.r, 65, k);
  h->sky.g = part(h->sky.g, 82, k);
  h->sky.b = part(h->sky.b, 110, k);
  h->clouds = part(h->clouds, 15, k);
  h->mist = part(h->mist, 13, k);
  h->haze = part(h->haze, 900, k);
}
