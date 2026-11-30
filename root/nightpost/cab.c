/* The cab is a fixed-point perspective drawing in ordinary user RAM. Rails
 * use the train's current and next blocks. Scenery projects from repeating
 * world positions, so a stopped train holds the same view under the weather. */
#include "cab.h"

#define SKY_WIDTH 240
#define HORIZON 54
#define GROUND_ROWS 63
#define SKY_MARGIN ((SKY_WIDTH - CAB_WIDTH) / 2)
#define CAB_MID (CAB_WIDTH / 2)
#define FOCAL_Y 1008
#define FOCAL_X 84
#define FAR_DEPTH 216
#define NEAR_DEPTH 15
#define TREE_SPACING 32
#define LOCAL_PACE 6
#define EXPRESS_PACE 8
#define DISTRICT_COUNT 6

/* The ink changes with the landscape while lamps keep their own color. */
struct CabInk {
  unsigned short zenith;
  unsigned short horizon;
  unsigned short cloud;
  unsigned short ridge;
  unsigned short land;
  unsigned short grass;
  unsigned short verge;
  unsigned short trees;
  unsigned short edge;
  int weather;
};

/* Depth and turn follow the service chosen by the desk, including on hold. */
struct CabPose {
  int distance;
  int bend;
  int approach;
  int signal;
  int yard;
  int points;
  int gliding;
};

/* Cached ridge heights keep the skyline independent from the pixel loops. */
struct Skyline {
  short far_ridge;
  short near_ridge;
  short forest;
  short star;
};

/* Still air, rain, and snow share the same distinct projected landscape. */
enum CabWeather { CAB_CLEAR, CAB_RAIN, CAB_SNOW };

static const struct CabInk inks[DISTRICT_COUNT] = {
  {0x522, 0x9BC, 0x899, 0x646, 0x433, 0x465, 0x676, 0x232, 0x454, CAB_CLEAR},
  {0x521, 0xCCA, 0xAA8, 0x875, 0x653, 0x764, 0x876, 0x442, 0x653, CAB_RAIN},
  {0x632, 0xBA7, 0x986, 0x765, 0x543, 0x664, 0x876, 0x343, 0x565, CAB_CLEAR},
  {0x733, 0xFCA, 0xDBA, 0xB98, 0x865, 0xBA8, 0xDBA, 0x655, 0xCAA, CAB_SNOW},
  {0x611, 0x9AB, 0x888, 0x643, 0x533, 0x655, 0x877, 0x332, 0x564, CAB_RAIN},
  {0x742, 0x8DF, 0x9BC, 0x789, 0x556, 0x776, 0x887, 0x534, 0x766, CAB_CLEAR}
};
static const unsigned short yard_inks[RAIL_YARDS] = {0x78F, 0x5CF, 0xAE5, 0xFB9};
static unsigned short sky[HORIZON][SKY_WIDTH];
static struct Skyline skyline[SKY_WIDTH];
static short depths[GROUND_ROWS];
static short turn_factors[GROUND_ROWS];
static unsigned short ground_colors[GROUND_ROWS];
static unsigned short fleck_colors[GROUND_ROWS];
static unsigned short beam_colors[GROUND_ROWS];
static const struct CabInk *ink;
static unsigned terrain_key;
static unsigned cached_terrain;
static int cached_district = -1;

/* Mix two packed VGA colors by a sixteenth of the distance. */
static unsigned short mix(unsigned a, unsigned b, int toward) {
  unsigned color = 0;
  for (int shift = 0; shift < 12; shift += 4) {
    int av = (a >> shift) & 15u;
    int bv = (b >> shift) & 15u;
    color |= (unsigned)((av * (16 - toward) + bv * toward) >> 4) << shift;
  }
  return color;
}

/* Map a coordinate into a slow triangle wave for the ridge silhouettes. */
static int triangle(int x, int half) {
  int sample = x & (half * 2 - 1);
  return sample < half ? sample : half * 2 - sample;
}

/* Use only defined unsigned arithmetic to scatter stars and trackside marks. */
static unsigned scatter(unsigned seed) {
  seed ^= seed >> 16;
  seed *= 0x45D9F3Bu;
  seed ^= seed >> 16;
  return seed;
}

/* Draw one clipped view row in the tightly packed RAM windshield. */
static void span(unsigned short *view, int y, int first, int end, unsigned short color) {
  if (y < 0 || y >= CAB_HEIGHT) return;
  if (first < 0) first = 0;
  if (end > CAB_WIDTH) end = CAB_WIDTH;
  if (first >= end) return;
  unsigned short *dst = view + (y << 7) + (y << 6) + (y << 4) + first;
  for (int x = first; x < end; ++x) *dst++ = color;
}

/* Stack short horizontal spans for sleepers, posts, and window ornaments. */
static void slab(unsigned short *view, int x, int y, int w, int h, unsigned short color) {
  for (int row = 0; row < h; ++row) span(view, y + row, x, x + w, color);
}

/* Loading cranes silhouette the eastern harbor against the cloud band. */
static void harbor_skyline(void) {
  for (int crane = 0; crane < 4; ++crane) {
    int x = 26 + crane * 54;
    int base = skyline[x].forest + 3;
    int top = base - 17 + (crane & 1) * 4;
    int reach = 20 + (crane & 1) * 4;
    for (int y = top; y < base; ++y) {
      sky[y][x] = ink->trees;
      sky[y][x + 1] = ink->trees;
    }
    for (int i = -5; i <= reach; ++i) {
      sky[top][x + i] = ink->trees;
      if (i >= 0 && i < reach / 2) sky[top + i / 2][x + reach / 2 - i] = ink->trees;
    }
    for (int y = top; y < top + 10; ++y) sky[y][x + reach] = ink->ridge;
    sky[top - 1][x] = 0x6BF;
    sky[top + 10][x + reach] = 0x7AA;
    for (int light = 0; light < 6; ++light) {
      int at = x - 9 + (light << 2);
      int y = skyline[at].forest + 3 + (light & 1);
      if (y < HORIZON) sky[y][at] = (light & 1) ? 0x48E : 0x597;
    }
  }
}

/* Build a sky large enough to bank sideways without a visible repeat seam. */
void cab_prepare(int district, unsigned terrain) {
  if (district < 0 || district >= DISTRICT_COUNT) district = 0;
  if (cached_district == district && cached_terrain == terrain) return;
  cached_district = district;
  cached_terrain = terrain;
  ink = inks + district;
  terrain_key = terrain ^ ((unsigned)district * 0x9E3779B1u);
  int phase = (terrain_key >> 9) & 31u;
  int moon_x = SKY_WIDTH - 51 - (int)((terrain_key >> 17) & 31u);
  int moon_y = district == 3 ? 14 : 17;
  for (int x = 0; x < SKY_WIDTH; ++x) {
    struct Skyline *column = skyline + x;
    unsigned grain = scatter(terrain_key + (unsigned)x);
    int valley = triangle(x, 128) >> 4;
    column->far_ridge = HORIZON - 24 + valley - triangle(x + phase, 64) / 5 - triangle(x + 7, 16) / 4;
    column->near_ridge = HORIZON - 12 + valley / 3 - triangle(x + 46 + phase, 64) / 6 - triangle(x, 16) / 6;
    column->forest = HORIZON - 3 - triangle(x + 12 + phase, 64) / 14 - (grain & 3u);
    column->star = (grain & 7u) < 2 ? (int)((grain >> 11) & 31u) : -1;
  }
  for (int y = 0; y < HORIZON; ++y) {
    int shade = y * 16 / HORIZON;
    unsigned short sky_color = mix(ink->zenith, ink->horizon, shade);
    unsigned short dither = mix(ink->zenith, ink->horizon, shade + 1);
    unsigned short moon_halo = mix(sky_color, 0xBDF, 5);
    unsigned short haze = mix(sky_color, ink->cloud, 7);
    int dy = y - moon_y;
    int inner = 9 * 9 - dy * dy;
    int outer = 13 * 13 - dy * dy;
    int cloud_row = y == 20 || y == 24 || y == 27 || y == 33;
    for (int x = 0; x < SKY_WIDTH; ++x) {
      const struct Skyline *column = skyline + x;
      int dx = x - moon_x;
      unsigned short color = ((x + y) & 1) ? sky_color : dither;
      if (y == column->star) color = (x & 1) ? 0xBAA : 0x877;
      if (dx >= -13 && dx <= 13) {
        int r2 = dx * dx;
        if (r2 < outer) color = moon_halo;
        if (r2 < inner) color = y > moon_y + 4 ? 0x9BC : 0xCDF;
      }
      if (cloud_row && ((x + phase + y * 3) & 63) < 44 && (x & 3) != 1) color = haze;
      if (y >= column->far_ridge) color = y < column->far_ridge + 2 ? ink->cloud : ink->ridge;
      if (y >= column->near_ridge) color = y == column->near_ridge ? ink->ridge : ink->land;
      if (y >= column->forest) color = (x & 7) == 0 ? ink->edge : ink->trees;
      sky[y][x] = color;
    }
  }
  if (district == 4) harbor_skyline();
  for (int row = 0; row < GROUND_ROWS; ++row) {
    int far = GROUND_ROWS - row;
    depths[row] = FOCAL_Y / (row + 1);
    turn_factors[row] = (far * far) >> 4;
    ground_colors[row] = mix(ink->trees, ink->grass, 4 + row * 12 / GROUND_ROWS);
    fleck_colors[row] = mix(ground_colors[row], ink->verge, 10);
    beam_colors[row] = mix(ground_colors[row], 0x6AD, 4 + row / 7);
  }
}

/* A pending train looks down the outgoing block from its platform. */
int cab_approach(struct CabApproach *approach, const struct Desk *desk,
                 const struct RailTrain *train) {
  if (desk->focus < 0) return 0;
  if (train) {
    approach->from = train->from;
    approach->to = train->to;
    approach->ticks = train->duration - train->progress;
    return 1;
  }
  const struct RailState *rail = &desk->rail;
  const struct RailJob *job = rail->shift->jobs + desk->focus;
  int edge = rail_job_exit(rail, desk->focus, -1, job->start);
  if (edge < 0) return 0;
  const struct RailEdge *block = rail->shift->edges + edge;
  approach->from = job->start;
  approach->to = rail_neighbor(block, job->start);
  approach->ticks = rail_block_ticks(block, job->express);
  return 1;
}

/* Use the current approach and the selected waybill's exit to steer the horizon. */
static void cab_pose(struct CabPose *pose, const struct Desk *desk) {
  pose->distance = 0;
  pose->bend = 0;
  pose->approach = FAR_DEPTH;
  pose->signal = -1;
  pose->yard = -1;
  pose->points = 0;
  pose->gliding = 0;
  if (desk->focus < 0) return;
  const struct RailState *rail = &desk->rail;
  const struct RailShift *shift = rail->shift;
  const struct RailTrain *train = train_for_job(rail, desk->focus);
  const struct RailJob *job = shift->jobs + desk->focus;
  int pace = job->express ? EXPRESS_PACE : LOCAL_PACE;
  struct CabApproach approach;
  if (!cab_approach(&approach, desk, train)) return;
  int from = approach.from;
  int to = approach.to;
  if (train) {
    pose->distance = train->motion * pace;
    if (!train->waiting && rail->status == RAIL_RUNNING) {
      pose->distance += desk->tick_phase * pace / TICK_FRAMES;
      pose->gliding = 1;
    }
  }
  pose->approach = approach.ticks * pace + NEAR_DEPTH + 5;
  int signal = shift->nodes[to].signal;
  if (signal >= 0) pose->signal = rail->signals[signal];
  pose->yard = shift->nodes[to].terminal;
  pose->points = shift->nodes[to].junction >= 0;
  int next_edge = rail_job_exit(rail, desk->focus, from, to);
  if (next_edge < 0) return;
  const struct RailEdge *next_block = shift->edges + next_edge;
  int next = rail_neighbor(next_block, to);
  int dx = shift->nodes[to].x - shift->nodes[from].x;
  int dy = shift->nodes[to].y - shift->nodes[from].y;
  int tx = shift->nodes[next].x - shift->nodes[to].x;
  int ty = shift->nodes[next].y - shift->nodes[to].y;
  int length = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
  int next_length = (tx < 0 ? -tx : tx) + (ty < 0 ? -ty : ty);
  if (length && next_length) pose->bend = (dx * ty - dy * tx) * 53 / (length * next_length);
}

/* Perspective widens the gauge toward the windshield and bends the far end. */
static int rail_center(int y, int bend) {
  return CAB_MID + (bend * turn_factors[y - HORIZON]) / 256;
}

/* Layer soil, a warm headlight fringe, ties, and two cold steel rails. */
static void track(unsigned short *pixels, const struct CabPose *pose) {
  int bank = SKY_MARGIN + pose->bend / 6;
  for (int y = 0; y < HORIZON; ++y) {
    const unsigned short *src = sky[y] + bank;
    unsigned short *dst = pixels + (y << 7) + (y << 6) + (y << 4);
    for (int x = 0; x < CAB_WIDTH; ++x) *dst++ = *src++;
  }
  for (int row = 0; row < GROUND_ROWS; ++row) {
    int y = HORIZON + row;
    int center = rail_center(y, pose->bend);
    int gauge = 1 + row / 2;
    int ballast = gauge + 2 + row / 5;
    int beam = ballast + row / 3;
    int stride = depths[row] + pose->distance;
    int tie = (stride & 7) < 2;
    unsigned short earth = stride & 16 ? ground_colors[row] : ink->land;
    span(pixels, y, 0, CAB_WIDTH, earth);
    if (row > 3) {
      unsigned grain = scatter(terrain_key + (unsigned)stride);
      for (int tuft = 0; tuft < 6; ++tuft) {
        int x = 8 + (int)((grain >> 5) & 191u);
        span(pixels, y, x, x + 1 + row / 8, fleck_colors[row]);
        grain = (grain >> 5) | (grain << 27);
      }
      span(pixels, y, center - beam - 4, center + beam + 5, fleck_colors[row]);
      span(pixels, y, center - beam, center + beam + 1, beam_colors[row]);
    }
    span(pixels, y, center - ballast, center + ballast + 1, tie ? 0x68A : 0x554);
    if (tie && row > 11) span(pixels, y, center - gauge - 3, center + gauge + 4, 0x678);
    span(pixels, y, center - gauge, center - gauge + 1, 0xBCC);
    span(pixels, y, center + gauge, center + gauge + 1, 0xBCC);
    if (row > 29) {
      span(pixels, y, center - gauge - 1, center - gauge, 0x665);
      span(pixels, y, center + gauge + 1, center + gauge + 2, 0x665);
    }
  }
}

/* Draw a tapered conifer with a side lit by the passing engine. */
static void tree(unsigned short *pixels, int x, int y, int height) {
  for (int row = 1; row < height; ++row) {
    int half = row / 3 + ((row & 3) == 0);
    int at = y - height + row;
    span(pixels, at, x - half, x + half + 1, ink->trees);
    span(pixels, at, x + 1, x + half + 1, ink->edge);
    if (ink->weather == CAB_SNOW && (row & 3) == 0) {
      span(pixels, at, x - half, x + 1, ink->verge);
    }
  }
  slab(pixels, x, y - height / 4, 1, height / 4, 0x332);
}

/* Project stable scenery markers in far-to-near order along the line. */
static void wayside(unsigned short *pixels, const struct CabPose *pose) {
  int base = pose->distance / TREE_SPACING;
  for (int i = FAR_DEPTH / TREE_SPACING; i >= 0; --i) {
    int marker = base + i;
    int z = marker * TREE_SPACING - pose->distance;
    if (z < NEAR_DEPTH) continue;
    int y = HORIZON + FOCAL_Y / z;
    if (y >= CAB_HEIGHT) continue;
    int center = rail_center(y, pose->bend);
    unsigned hash = (unsigned)marker * 0x45D9F3Bu ^ terrain_key;
    for (int side = -1; side <= 1; side += 2) {
      int lateral = 18 + ((hash >> (side + 2)) & 31u);
      int x = center + (side * lateral * FOCAL_X) / z;
      int size = 602 / z;
      if ((hash >> 13) & 3u) {
        tree(pixels, x, y, size + 2);
      } else {
        int w = 492 / z + 4;
        slab(pixels, x - w / 2, y - size, w, size, ink->trees);
        for (int roof = 0; roof < w / 4 + 1; ++roof) {
          span(pixels, y - size - roof, x - w / 2 + roof, x + w / 2 - roof + 1, ink->ridge);
        }
        slab(pixels, x - w / 3, y - size / 2, w / 5 + 1, size / 4 + 1, 0x69D);
        slab(pixels, x + 1, y - size / 2, w / 5 + 1, size / 4 + 1, 0x7BE);
      }
    }
    if ((marker & 1) == 0) {
      int x = center + 13 * FOCAL_X / z;
    int h = 659 / z;
      slab(pixels, x, y - h, 1 + (h > 16), h, 0x555);
      slab(pixels, x - (h >> 2), y - h + 1, 2 + (h >> 1), 1, 0x665);
    }
  }
}

/* Draw the actual aspect and the lineside fixtures that identify a landmark. */
static void landmark(unsigned short *pixels, const struct CabPose *pose) {
  if (pose->approach > FAR_DEPTH || (pose->yard < 0 && pose->signal < 0 && !pose->points)) return;
  int z = pose->approach;
  int y = HORIZON + FOCAL_Y / z;
  int x = rail_center(y, pose->bend) - 16 * FOCAL_X / z;
  int height = 380 / z + 3;
  if (pose->signal >= 0) {
    unsigned short light = pose->signal ? 0x8F6 : 0x56F;
    slab(pixels, x, y - height, 2, height, 0x887);
    slab(pixels, x - 2, y - height - 4, 6, 7, 0x222);
    slab(pixels, x - 1, y - height - 3, 4, 4, light);
    slab(pixels, x, y - height - 2, 2, 2, 0xEFF);
    if (z < 58) {
      span(pixels, y - height - 5, x - 1, x + 2, light);
      span(pixels, y - height - 2, x - 4, x - 2, light);
      span(pixels, y - height - 2, x + 4, x + 6, light);
    }
  } else if (pose->yard >= 0) {
    int width = 700 / z + 5;
    int wall = x - width;
    int roof = y - height;
    slab(pixels, wall - 2, y, width + 8, 2, 0x786);
    slab(pixels, wall, roof, width, height, 0x655);
    slab(pixels, wall + 2, roof + 3, width - 3, height - 3, 0x766);
    span(pixels, roof - 3, wall + 3, x - 3, 0x554);
    span(pixels, roof - 2, wall, x, 0x665);
    slab(pixels, wall - 2, roof - 1, width + 4, 2, 0x333);
    slab(pixels, wall + 2, roof + 2, width - 4, 2, yard_inks[pose->yard]);
    for (int bay = wall + 3; bay < x - 2; bay += 6) {
      slab(pixels, bay, y - height / 2, 3, 3, 0x323);
      span(pixels, y - height / 2, bay, bay + 2, 0x8DF);
    }
  } else {
    int stand = height / 2 + 2;
    slab(pixels, x, y - stand, 2, stand, 0x766);
    slab(pixels, x - 1, y - stand - 3, 4, 4, 0x332);
    span(pixels, y - stand - 2, x, x + 2, 0x7CD);
  }
}

/* Reflections and blowing precipitation remain visible while the train waits. */
static void weather(unsigned short *pixels, unsigned frame) {
  if (ink->weather == CAB_CLEAR) return;
  for (unsigned i = 0; i < 31; ++i) {
    unsigned start = i * 0x45D9F3Bu ^ terrain_key;
    unsigned travel = frame * (i % 3 + 1);
    int snow = ink->weather == CAB_SNOW;
    int x = (int)((start + (travel >> 1)) % CAB_WIDTH);
    int y = (int)(((start >> 10) + (snow ? travel >> 2 : travel)) % CAB_HEIGHT);
    if (snow) {
      span(pixels, y, x, x + 1 + ((i & 3u) == 0), (i & 1u) ? 0xFEC : 0xCAC);
    } else {
      span(pixels, y, x, x + 1, 0xA97);
      span(pixels, y + 1, x, x + 1, 0x987);
      if ((i & 3u) == 0) span(pixels, y + 2, x + 1, x + 2, 0x876);
    }
  }
}

/* The boiler nose and chimney give the perspective a fixed foreground. */
static void boiler(unsigned short *pixels, const struct CabPose *pose) {
  int x = CAB_MID + (pose->gliding ? ((pose->distance >> 4) & 1) : 0);
  slab(pixels, x - 7, CAB_HEIGHT - 24, 14, 3, 0x212);
  slab(pixels, x - 5, CAB_HEIGHT - 21, 10, 11, 0x323);
  slab(pixels, x - 3, CAB_HEIGHT - 21, 1, 9, 0x564);
  for (int row = 0; row < 12; ++row) {
    int half = 12 + row * 2;
    int y = CAB_HEIGHT - 12 + row;
    span(pixels, y, x - half, x + half + 1, 0x222);
    span(pixels, y, x - half + 3, x + half - 3, row & 1 ? 0x434 : 0x534);
    span(pixels, y, x - half + 5, x - half + 7, 0x655);
  }
}

/* Draw behind the desk's windshield frame, with lighting over the last layer. */
void cab_paint(unsigned short *pixels, const struct Desk *desk) {
  struct CabPose pose;
  cab_pose(&pose, desk);
  track(pixels, &pose);
  wayside(pixels, &pose);
  landmark(pixels, &pose);
  boiler(pixels, &pose);
  weather(pixels, desk->visual_frame);
}
