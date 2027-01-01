/* What the player sees, without the machine: reads a world, lights it and draws
 * pictures of it from any place.
 *
 *   view [options] WORLD.geo OUT.png X Y Z YAW PITCH      one picture
 *   view [options] WORLD.geo -list                         views from standard input,
 *                                                          a line each: OUT.png X Y Z YAW PITCH
 *   view [options] WORLD.geo -marks DIR                    one from every mark
 *
 * X, Y, Z are blocks (the eye, 1.62 over the ground), angles degrees: yaw 0 looks east,
 * 90 south; pitch up is positive, 49 at most.
 *   -data DIR       where textures.dat is (default: data beside the world file)
 *   -day A B C D    how far regions 0 to 3 are awake, 0 to 100 (default 0)
 *   -lamp R         radius of the player's lamp in blocks (default 12, 0: none)
 *   -posts          lamp posts burn (every mark of the kind lamp)
 *   -world NAME     whose colours: island underwood sea drift works hush red opal black
 *   -model N POSE X Y Z YAW    put a model there (models.h); as often as you like
 *   -props          the things that the marks of the kind prop name
 *   -zoom N         pixels of the file for one of the screen (default 3)
 *   -faces          every face in a colour of its own */
#include "host.h"
#include "../../geo.h"
#include "../../air.h"
#include "../../assets.h"
#include "../../worlds.h"
#include "../../frame.h"
#include "../../body.h"
#include "../../models.h"

int atoi(const char* s);
char* fgets(char* s, int n, void* f);
void* fdopen(int fd, const char* mode);
double strtod(const char* s, char** end);

static unsigned short picture[VIEW_W * VIEW_H];
static int zoom = 3;
static struct Frame frame;

/* Draw the view from a place into a file. */
static void shoot(const char* path, double x, double y, double z, double yaw, double pitch){
  struct Camera cam;
  cam.x = (int)(x * 65536);
  cam.y = (int)(y * 65536);
  cam.z = (int)(z * 65536);
  cam.yaw = (int)(yaw * 4096 / 360) & ANGLE_MASK;
  cam.pitch = fx_clamp((int)(pitch * 4096 / 360), -PITCH_MAX, PITCH_MAX);
  int bx = cam.x >> 16;
  int bz = cam.z >> 16;
  air_water(bx >= 0 && bz >= 0 && bx < WORLD_W && bz < WORLD_W && world_get(bx, cam.y >> 16, bz) == BLOCK_WATER);
  g_view = tables_view(cam.y, cam.pitch);
  tables_sky(g_view);
  g_sky_pix = g_view->sky;
  frame.cam = cam;
  frame.view = g_view;
  render_begin(&cam);
  models_begin(&frame);
  for (int i = 0; i < g_view->item_count; ++i){
    render_item(i);
    models_item(i);
  }
  render_present(picture, 0, VIEW_H);
  overlay_begin(&frame);
  overlay_rows(&frame, picture, 0, VIEW_H);
  host_png(path, picture, VIEW_W, VIEW_H, zoom);
}

/* Put a model into the picture. */
static void put_model(int model, int pose, int x, int y, int z, int yaw){
  if (frame.models == DRAWN_MODELS) return;
  struct ModelDraw* m = &frame.model[frame.models++];
  m->model = (short)model;
  m->pose = (short)pose;
  m->x = x;
  m->y = y;
  m->z = z;
  m->yaw = (short)yaw;
  m->hue = HUE_OWN;
  m->bright = 0;
}

/* Milliseconds since some time. */
static double now(void){
  int t[4] = {0, 0, 0, 0};
  clock_gettime(1, t);
  return t[0] * 1000.0 + t[1] / 1000000.0;
}

int main(int argc, char** argv){
  static char data[512];
  static const char* names[] = {"island", "underwood", "sea", "drift", "works", "hush", "sampler", "red", "opal", "black", "sky"};
  char* rest[16];
  int count = 0;
  int world = -1;
  int day[4] = {0, 0, 0, 0};
  int lamp = 12 << FIX_SHIFT;
  int posts = 0;
  int faces = 0;
  int props = 0;
  data[0] = 0;
  for (int i = 1; i < argc; ++i){
    if (!strcmp(argv[i], "-data") && i + 1 < argc) sprintf(data, "%s", argv[++i]);
    else if (!strcmp(argv[i], "-day") && i + 4 < argc) for (int k = 0; k < 4; ++k) day[k] = atoi(argv[++i]) * 256 / 100;
    else if (!strcmp(argv[i], "-lamp") && i + 1 < argc) lamp = (int)(strtod(argv[++i], 0) * 65536);
    else if (!strcmp(argv[i], "-posts")) posts = 1;
    else if (!strcmp(argv[i], "-props")) props = 1;
    else if (!strcmp(argv[i], "-model") && i + 6 < argc){
      int place[3];
      for (int k = 0; k < 3; ++k) place[k] = (int)(strtod(argv[i + 3 + k], 0) * 65536);
      put_model(atoi(argv[i + 1]), atoi(argv[i + 2]), place[0], place[1], place[2], atoi(argv[i + 6]) * 4096 / 360);
      i += 6;
    }
    else if (!strcmp(argv[i], "-faces")) faces = 1;
    else if (!strcmp(argv[i], "-zoom") && i + 1 < argc) zoom = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-world") && i + 1 < argc){
      ++i;
      for (int k = 0; k < 11; ++k) if (!strcmp(argv[i], names[k])) world = k;
    } else if (count < 16) rest[count++] = argv[i];
  }
  if (count < 2){
    printf("usage: view [options] WORLD.geo OUT.png X Y Z YAW PITCH | -list | -marks DIR   (see tools/host/view.c)\n");
    return 1;
  }
  if (!data[0]){
    sprintf(data, "%s", rest[0]);
    int n = (int)strlen(data);
    while (n > 0 && data[n - 1] != '/') n -= 1;
    data[n] = 0;
    if (!n) sprintf(data, ".");
  }
  if (world < 0){
    world = 1;
    for (int k = 0; k < 11; ++k){
      int n = (int)strlen(names[k]);
      for (char* p = rest[0]; *p; ++p) if (!strncmp(p, names[k], n)) world = k;
    }
  }
  static char path[600];
  double t0 = now();
  fx_init();
  if (world_init() || light_init() || tables_init() || render_init()) return 1;
  sprintf(path, "%s/textures.dat", data);
  if (textures_load(SET_STORY, path) || world_read(rest[0])) return 1;
  sprintf(path, "%s/models.dat", data);
  if (models_load(path)) return 1;
  sprintf(path, "%s/icons.dat", data);
  if (icons_load(path) || overlay_init() || body_init()) return 1;
  world_rows(0, WORLD_W);
  double t1 = now();
  air_world(world);
  air_lamp(lamp);
  for (int k = 0; k < 4; ++k) g_lighting->awake[k] = day[k];
  int most = 0;
  for (int k = 0; k < 4; ++k) most = fx_max(most, day[k]);
  while (air_day(most));
  for (int k = 0; k < 8; ++k) air_crystal(k, 90 + most * 166 / 256);
  while (air_step());
  double t2 = now();
  light_begin();
  light_world();
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind == MARK_LAMP){
      if (posts) light_add(m->x >> 16, (m->y >> 16) + 2, m->z >> 16, 16, HUE_WARM);
      put_model(MODEL_LAMP_POST, posts, m->x, m->y, m->z, m->yaw);
      if (posts){
        struct Spot* s = &frame.spot[frame.spots++];
        s->x = m->x;
        s->y = m->y + 180000;
        s->z = m->z;
        s->size = 40;
        s->colour = 0x6BF;
        s->glow = 5;
      }
    }
    if (m->kind == MARK_PROP && props) put_model(m->name, 0, m->x, m->y, m->z, m->yaw);
  }
  while (light_waiting()) light_work();
  double t3 = now();
  if (faces) g_render_plain = 2;
  if (!strcmp(rest[1], "-list")){
    void* in = fdopen(0, "r");
    char line[512];
    while (fgets(line, 512, in)){
      char out[256];
      char* p = strchr(line, ' ');
      if (!p) continue;
      int n = p - line;
      memcpy(out, line, n);
      out[n] = 0;
      double v[5] = {0, 0, 0, 0, 0};
      for (int k = 0; k < 5; ++k) v[k] = strtod(p, &p);
      shoot(out, v[0], v[1], v[2], v[3], v[4]);
    }
  } else if (!strcmp(rest[1], "-marks") && count > 2){
    for (int i = 0; i < g_mark_count; ++i){
      struct Mark* m = &g_marks[i];
      static char out[700];
      sprintf(out, "%s/%03d_%d_%d.png", rest[2], i, m->kind, m->p[0]);
      shoot(out, m->x / 65536.0, m->y / 65536.0 + 1.62, m->z / 65536.0, m->yaw * 360.0 / 4096, 0);
    }
  } else if (count >= 7){
    shoot(rest[1], strtod(rest[2], 0), strtod(rest[3], 0), strtod(rest[4], 0), strtod(rest[5], 0), strtod(rest[6], 0));
  }
  double t4 = now();
  if (count >= 7) printf("read %.0f ms, tables %.0f, light %.0f, picture %.1f\n", t1 - t0, t2 - t1, t3 - t2, t4 - t3);
  return 0;
}
