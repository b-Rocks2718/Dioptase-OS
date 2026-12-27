/* The course of the night. Each rival who has been beaten is an hour; every region has its own look at each
 * of them: the pass is in snow whatever the time, the drowned road is always the dead hour, and whoever
 * comes back to the coast at four in the morning does not find the evening there again. */
#include "night.h"

static struct Hour from;             /* the light we come from and go to */
static struct Hour to;
static int going;                    /* the hour it is going over to, */
static int step;                     /* beats of that so far */
static int whole;                    /* and how long it takes */
static int forced = -1;
static int kept;

static int mix(int a, int b, int k){ return a + (b - a) * k / 256; }

static void mix_tint(struct Tint* to_, struct Tint* a, struct Tint* b, int k){
  to_->r = (short)mix(a->r, b->r, k);
  to_->g = (short)mix(a->g, b->g, k);
  to_->b = (short)mix(a->b, b->b, k);
}

static unsigned mix_colour(unsigned a, unsigned b, int k){
  return (unsigned)(mix((int)(a >> 16 & 255), (int)(b >> 16 & 255), k) << 16 | mix((int)(a >> 8 & 255), (int)(b >> 8 & 255), k) << 8 | mix((int)(a & 255), (int)(b & 255), k));
}

void hour_between(struct Hour* h, struct Hour* a, struct Hour* b, int k){
  mix_tint(&h->sky, &a->sky, &b->sky, k);
  mix_tint(&h->dusk, &a->dusk, &b->dusk, k);
  mix_tint(&h->dawn, &a->dawn, &b->dawn, k);
  mix_tint(&h->lamp, &a->lamp, &b->lamp, k);
  h->haze = mix_colour(a->haze, b->haze, k);
  h->haze_near = mix(a->haze_near, b->haze_near, k);
  h->haze_far = mix(a->haze_far, b->haze_far, k);
  h->sky_top = mix_colour(a->sky_top, b->sky_top, k);
  h->sky_middle = mix_colour(a->sky_middle, b->sky_middle, k);
  h->sky_low = mix_colour(a->sky_low, b->sky_low, k);
  /* Suns do not wander over the sky: each stands or sinks where it is. */
  struct Hour* near = k < 128 ? a : b;
  h->sun_yaw = near->sun_yaw;
  h->sun_up = mix(a->sun_up, b->sun_up, k);
  h->moon_yaw = near->moon_yaw;
  h->moon_up = mix(a->moon_up, b->moon_up, k);
  h->stars = (short)mix(a->stars, b->stars, k);
  h->clouds = (short)mix(a->clouds, b->clouds, k);
  h->windows = (short)mix(a->windows, b->windows, k);
  h->wet = (short)mix(a->wet, b->wet, k);
  h->rain = (short)mix(a->rain, b->rain, k);
  h->snow = (short)mix(a->snow, b->snow, k);
  h->mirror = (short)mix(a->mirror, b->mirror, k);
  h->turned = near->turned;
}

void hour_of(struct Hour* h, int hour){
  struct Hour a;
  struct Hour b;
  switch (hour){
  case HOUR_DUSK: hour_set(h, "dusk"); return;
  case HOUR_BLUE: hour_set(h, "blue"); return;
  case HOUR_NIGHT:
    hour_set(h, "night");
    if (st.region == REGION_HARBOUR){
      /* Sodium reflected from the low sea mist. Putting this with the
       * hour keeps the colour when a scripted drive sets the time. */
      h->sky_top = 0x0A1020;
      h->sky_middle = 0x272032;
      h->sky_low = 0x944727;
      h->haze = 0x834222;
      h->haze_near = 12;
      h->haze_far = 202;
      h->stars = 1;
      h->clouds = 14;
      h->moon_up = DEGREES(-25);
      h->wet = 14;
    }
    return;
  case HOUR_STARS:
    hour_set(h, "night");
    h->stars = 16;
    h->clouds = 1;
    return;
  case HOUR_RAIN: hour_set(h, "rain"); return;
  case HOUR_SNOW:
    /* Three in the morning, snow in the lamps, a moon somewhere behind it. */
    hour_set(h, "snow");
    h->sky.r = 0x2A;
    h->sky.g = 0x34;
    h->sky.b = 0x54;
    h->sky_top = 0x090D1E;
    h->sky_middle = 0x131B34;
    h->sky_low = 0x2B3656;
    h->haze = 0x222C48;
    h->haze_near = 16;
    h->haze_far = 260;
    h->snow = 6;
    h->clouds = 13;
    h->stars = 0;
    return;
  case HOUR_DAWN: hour_set(h, "dawn"); return;
  case HOUR_DAY: hour_set(h, "day"); return;
  case HOUR_AFTERGLOW:
    hour_set(&a, "dusk");
    hour_set(&b, "blue");
    hour_between(h, &a, &b, 150);
    /* The sun is down: what still glows is the sky, not the slopes that look at it. */
    h->dusk.r = (short)(h->dusk.r / 4);
    h->dusk.g = (short)(h->dusk.g / 4);
    h->dusk.b = (short)(h->dusk.b / 3);
    return;
  case HOUR_LATE:
    hour_set(h, "night");
    h->wet = 16;
    h->stars = 5;
    h->clouds = 12;
    h->windows = 3;
    return;
  case HOUR_DEAD:
    hour_set(&a, "night");
    hour_set(&b, "dawn");
    hour_between(h, &a, &b, 56);
    /* Colours have gone to bed: everything towards slate. */
    h->sky_top = 0x10151E;
    h->sky_middle = 0x1C242E;
    h->sky_low = 0x46525A;
    h->haze = 0x3A454D;
    h->haze_near = 14;
    h->haze_far = 240;
    h->stars = 2;
    h->windows = 1;
    return;
  default:                           /* HOUR_GREY */
    hour_set(&a, "night");
    hour_set(&b, "dawn");
    hour_between(h, &a, &b, 150);
    h->dawn.r = h->dawn.g = h->dawn.b = 0;
    h->sun_up = DEGREES(-6);
    h->windows = 2;
  }
}

/* How many of the six who keep a part have been beaten. */
static int done(void){
  int n = 0;
  for (int i = 1; i <= 6; ++i) n += st.rivals >> i & 1;
  return n;
}

int night_hour(void){
  /* By what has been done: with nothing, one, two ... six of them. */
  static char everywhere[7] = {HOUR_DUSK, HOUR_BLUE, HOUR_NIGHT, HOUR_STARS, HOUR_RAIN, HOUR_LATE, HOUR_GREY};
  if (st.stage >= 9) return HOUR_DAY;
  if (forced >= 0) return forced;
  int n = done();
  switch (st.region){
  case REGION_COAST: return n == 0 ? HOUR_DUSK : n == 1 ? HOUR_AFTERGLOW : everywhere[n];
  case REGION_CITY: return n < 2 ? HOUR_BLUE : everywhere[n];
  case REGION_HARBOUR: return n < 5 ? HOUR_NIGHT : everywhere[n];
  case REGION_FLATS: return n < 4 ? HOUR_STARS : n == 4 ? HOUR_RAIN : everywhere[n];
  case REGION_PASS: return n < 6 ? HOUR_SNOW : HOUR_GREY;
  case REGION_TIDE: return HOUR_DEAD;
  case REGION_RING: return st.rivals >> 7 & 1 ? HOUR_DAWN : HOUR_GREY;
  default: return HOUR_DAWN;
  }
}

void night_open(void){
  forced = -1;
  going = night_hour();
  hour_of(&g_hour, going);
  step = whole = 0;
}

void night_force(int hour, int beats){
  forced = hour;
  int next = night_hour();
  from = g_hour;
  hour_of(&to, next);
  going = next;
  step = 0;
  whole = fx_max(beats, 1);
}

void night_keep(void){ kept = 1; }

void night_beat(void){
  int next = night_hour();
  if (kept){
    kept = step = whole = 0;
    going = next;
    return;
  }
  if (next != going){
    from = g_hour;
    hour_of(&to, next);
    going = next;
    step = 0;
    whole = 60 * 25;
  }
  if (step >= whole) return;
  step += 1;
  if (step % 8 == 0 || step == whole) hour_between(&g_hour, &from, &to, fx_muldiv(step, 256, whole));
}
