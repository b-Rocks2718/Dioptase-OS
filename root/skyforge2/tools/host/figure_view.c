/* A figure in the actual land, with the same light, occlusion and row
 * boundaries as the game. From root/skyforge2 run
 *   build/host/figure_view OUT.png FIG [POSE DAY YAW BANK FAR X Y ABOVE HEADING PITCH PARTS]
 * Angles are degrees, lengths metres and DAY a stage number. */
#include "host.h"
#include "../../frame.h"
#include "../../figure_format.h"
#include "../../land_load.h"
#include "../../land.h"
#include "../../day.h"

static struct Frame frame;
static unsigned short pic[VIEW_W * VIEW_H];
static unsigned short deep[VIEW_W * VIEW_H];

/* The axes of an eye from its angles. */
static void aim(struct Camera* c, int yaw, int pitch, int roll){
  int cy = fx_cos(yaw), sy = fx_sin(yaw), cp = fx_cos(pitch), sp = fx_sin(pitch), cr = fx_cos(roll), sr = fx_sin(roll);
  int right[3] = {sy, -cy, 0};
  int up[3] = {-(cy * sp >> 14), -(sy * sp >> 14), cp};
  c->ahead[0] = (short)(cy * cp >> 14);
  c->ahead[1] = (short)(sy * cp >> 14);
  c->ahead[2] = (short)sp;
  for (int i = 0; i < 3; ++i){
    c->right[i] = (short)((right[i] * cr - up[i] * sr) >> 14);
    c->up[i] = (short)((up[i] * cr + right[i] * sr) >> 14);
  }
}


/* Orbit the model from above, placing its origin slightly below centre. */
int main(int argc, char** argv){
  if (argc < 3){
    printf("figure_view OUT.png FIG [POSE DAY YAW BANK FAR X Y ABOVE HEADING PITCH PARTS]\n");
    return 1;
  }
  int opt[12] = {0,0,0,0,0,22,1100,3950,20,0,-18,0};
  for (int i = 0; i < argc-2 && i < 12; ++i) opt[i] = atoi(argv[i+2]);
  fx_init();
  if (land_init() || land_open() || relief_init() || sky_init() || march_init() || figures_load()){
    printf("figure_view: cannot open the land and picture buffers under %s\n",host_root);
    return 1;
  }
  land_unpack(0,LAND_BLOCKS);
  struct Camera* c = &frame.cam;
  struct FigureDraw* d = frame.figure;
  struct FigHeader* file = figure_file(opt[0]);
  if (!file || (unsigned)opt[1] >= (unsigned)file->nframe || opt[5] < 1){
    printf("figure_view: expected a valid figure, pose and positive distance, got %d, %d, %d\n",opt[0],opt[1],opt[5]);
    return 1;
  }
  frame.figures = 1;
  frame.effort_most = 1;
  day_light(opt[2]*256,&frame.hour);
  aim(c,DEGREES(opt[3]),0,DEGREES(opt[4]));
  d->fig = opt[0]; d->pose = opt[1]; d->parts = opt[11]; d->casts = 1;
  d->scale = 256; d->paint = -1; d->shine = 256;
  d->x = M(opt[6]); d->y = M(opt[7]);
  d->z = land_surface(d->x,d->y)+M(opt[8]);
  for (int i = 0; i < 3; ++i){
    d->ahead[i] = c->ahead[i]; d->right[i] = c->right[i]; d->up[i] = c->up[i];
  }
  aim(c,DEGREES(opt[9]),DEGREES(opt[10]),0);
  c->focal = FOCAL;
  c->x = d->x-BYDIR(M(opt[5]),c->ahead[0]);
  c->y = d->y-BYDIR(M(opt[5]),c->ahead[1]);
  c->z = d->z-BYDIR(M(opt[5]),c->ahead[2])+FROM_UNITS(file->height/3);
  relief_hour(&frame.hour);
  relief_follow(c,1);
  sky_paint(&frame.hour,RING_TURN,0);
  g_pic = pic; g_deep = deep;
  picture_prepare(&frame);
  march_begin(c,&frame.hour,0);
  march_columns(0,g_columns);
  warp_rows(c,0,VIEW_H);
  for (int y = 0; y < VIEW_H; y += 16) picture_draw(&frame,y,fx_min(y+16,VIEW_H));
  host_png(argv[1],pic,VIEW_W,VIEW_H,3);
  return 0;
}
