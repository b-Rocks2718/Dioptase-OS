/* What the game hands to the other processes; see scene.h. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "skin.h"
#include "scene.h"

struct Scene* scene;
static struct Scene* scenes[SCENES];
static int filling = 1;

int scene_init(void){
  for (int i = 0; i < SCENES; i++){
    scenes[i] = (struct Scene*)plat_shared_pages(sizeof(struct Scene));
    if (!scenes[i]) return -1;
  }
  scene = scenes[filling];
  return 0;
}

struct Scene* scene_numbered(int which){
  return scenes[which];
}

struct Scene* scene_last(void){
  return scenes[(filling + SCENES - 1) % SCENES];
}

void scene_turn(void){
  struct Scene* old = scene;
  filling = (filling + 1) % SCENES;
  scene = scenes[filling];
  scene->steps = 1;
  scene->lamps = 0;
  scene->edits = 0;
  scene->specks = 0;
  scene->bodies = 0;
  scene->shows = 0;
  scene->shades = 0;
  scene->blank = 0;
  scene->forget = 0;
  scene->mirror = 0;
  scene->mirror_from = 0;
  scene->mirror_to = 0;
  scene->mirror_wide = 0;
  scene->mirror_day = 0;
  scene->view = old->view;
  for (int i = 0; i < 3; i++) scene->ambient[i] = old->ambient[i];
}

void scene_lamp(int x, int y, int reach, int red, int green, int blue){
  if (scene->lamps >= LAMPS || reach < 1) return;
  struct Lamp* l = &scene->lamp[scene->lamps++];
  l->x = x;
  l->y = y;
  l->reach = num_min(reach, LAMP_REACH);
  l->red = num_clamp(red, 0, LAMP_MOST);
  l->green = num_clamp(green, 0, LAMP_MOST);
  l->blue = num_clamp(blue, 0, LAMP_MOST);
}

void scene_edit(int kind, int x, int y, int r, int a, int b){
  if (scene->edits >= SCENE_EDITS) return;
  struct Edit* e = &scene->edit[scene->edits++];
  e->kind = kind;
  e->x = x;
  e->y = y;
  e->r = r;
  e->a = a;
  e->b = b;
}

void scene_speck(int x, int y, int size, unsigned tone){
  if (scene->specks >= SCENE_MOTES) return;
  struct Speck* s = &scene->speck[scene->specks++];
  s->x = x >> 8;
  s->y = y >> 8;
  s->size = size;
  s->tone = tone;
}

void scene_window(struct Plate* p, int x, int y, int w, int h, int from_x, int from_y, int dim){
  if (!p || scene->shows >= SCENE_SHOWS || dim > 250) return;
  struct Show* s = &scene->show[scene->shows++];
  s->plate = p;
  s->x = x;
  s->y = y;
  s->w = w;
  s->h = h;
  s->from_x = from_x;
  s->from_y = from_y;
  s->dim = dim;
}

void scene_show(struct Plate* p, int x, int y, int dim){
  if (p) scene_window(p, x, y, p->w, p->h, 0, 0, dim);
}

void scene_shade(int x, int y, int w, int h){
  if (scene->shades >= SCENE_SHADES) return;
  struct Shade* s = &scene->shade[scene->shades++];
  s->x = num_clamp(x, 0, SCREEN_W) & ~1;
  s->y = y;
  s->w = num_clamp(w, 0, SCREEN_W - s->x) & ~1;
  s->h = h;
}

/* The region of the world that is simulated around a view is all that is on the
 * screen and some more, so that what is just out of sight goes on. */
void scene_move(struct Scene* s){
  int x0 = num_clamp((s->view.x - 96) & ~31, 32, WORLD_W - 32 - 512);
  int y0 = num_clamp(s->view.y - 96, WORLD_RIM + 8, world->height - WORLD_RIM - 8);
  int y1 = num_min(y0 + 428, world->height - WORLD_RIM - 8);
  edit_apply(s->edit, s->edits);
  sim_listen(s->view.x, s->view.y);
  for (int i = 0; i < s->steps; i++) sim_step(x0, y0, x0 + 512, y1);
}

/* Two screen colours added up, each channel stopping at full. */
static int glare(int a, int b){
  int r = (a & 0x00F) + (b & 0x00F);
  int g = (a & 0x0F0) + (b & 0x0F0);
  int l = (a & 0xF00) + (b & 0xF00);
  if (r > 0x00F) r = 0x00F;
  if (g > 0x0F0) g = 0x0F0;
  if (l > 0xF00) l = 0xF00;
  return r | g | l;
}

/* The rows from..to of a plate. */
static void draw_show(struct Show* s, struct View* view, unsigned short* picture, int from, int to){
  struct Plate* p = s->plate;
  unsigned* tones = (unsigned*)((char*)p + p->tones);
  unsigned char* pixels = (unsigned char*)p + p->pixels;
  static unsigned faded[256];
  int x0 = num_max(s->x, 0);
  int x1 = num_min(s->x + s->w, SCREEN_W);
  int y0 = num_max(s->y, from);
  int y1 = num_min(s->y + s->h, to);
  if (x0 >= x1 || y0 >= y1) return;
  if (s->dim){
    for (int i = 0; i < 256; i++) faded[i] = shade_dimmed(tones[i], s->dim);
    tones = faded;
  }
  for (int y = y0; y < y1; y++){
    unsigned char* in = pixels + (y - s->y + s->from_y) * p->w + x0 - s->x + s->from_x;
    unsigned short* out = picture + y * PICTURE_W + PICTURE_X + x0;
    int* noise = shade_noise_row(view->frame, y) + x0;
    if (p->add){
      for (int x = x0; x < x1; x++, in++, out++, noise++)
        if (*in) *out = glare(*out, shade_colour(tones[*in], *noise));
    } else {
      for (int x = x0; x < x1; x++, in++, out++, noise++)
        if (*in) *out = shade_colour(tones[*in], *noise);
    }
  }
}

#define HALF 0x07770777              /* what is left of 3 x 4 bits a pixel when a word of two is moved by one bit, */
#define QUARTER 0x03330333           /* and by two */

/* The rows from..to of a part that is darkened: half of its light is left. */
static void draw_shade(struct Shade* s, unsigned short* picture, int from, int to){
  for (int y = num_max(s->y, from); y < num_min(s->y + s->h, to); y++){
    unsigned* p = (unsigned*)(picture + y * PICTURE_W + PICTURE_X + s->x);
    unsigned* end = p + s->w / 2;
    for (; p < end; p++) *p = *p >> 1 & HALF;
  }
}

void scene_paint(struct Scene* s, unsigned short* picture, int from, int to){
  if (!s->blank){
    shade_rows(&s->view, picture, from, to);
    skin_play(s->body, s->bodies, &s->view, picture, from, to);
  }
  for (int i = 0; i < s->shows; i++) draw_show(&s->show[i], &s->view, picture, from, to);
  for (int i = 0; i < s->shades; i++) draw_shade(&s->shade[i], picture, from, to);
}

/* A row of a mirror: a part of the light of `in` is added to that of `out`, two
 * pixels at a time, for n words. What is there is nearly black, and what shines on
 * it nevertheless, a spark, keeps its brightest bit: then no sum can run over into
 * the colour beside it. */
#define SHINES 0x08880888
static void reflect(unsigned* out, unsigned* in, int n, int dim){
  unsigned* end = out + n;
  if (dim){
    while (out < end){
      unsigned a = out[0];
      unsigned b = out[1];
      out[0] = (a & HALF) + (in[0] >> 2 & QUARTER) | a & SHINES;
      out[1] = (b & HALF) + (in[1] >> 2 & QUARTER) | b & SHINES;
      out += 2;
      in += 2;
    }
  } else {
    while (out < end){
      unsigned a = out[0];
      unsigned b = out[1];
      out[0] = (a & HALF) + (in[0] >> 1 & HALF) | a & SHINES;
      out[1] = (b & HALF) + (in[1] >> 1 & HALF) | b & SHINES;
      out += 2;
      in += 2;
    }
  }
}

/* The same by day, when the stone is not black by itself and what it shows is
 * bright: of the stone only what shines is kept. less: 0 three quarters of the light,
 * 1 five eighths, 2 half, 3 three eighths. */
#define EIGHTH 0x01110111
static void reflect_day(unsigned* out, unsigned* in, int n, int less){
  unsigned* end = out + n;
  unsigned half = less < 3 ? HALF : 0;
  unsigned quarter = less == 0 || less == 3 ? QUARTER : 0;
  unsigned eighth = less & 1 ? EIGHTH : 0;
  while (out < end){
    unsigned a = in[0];
    unsigned b = in[1];
    out[0] = out[0] & SHINES | (a >> 1 & half) + (a >> 2 & quarter) + (a >> 3 & eighth);
    out[1] = out[1] & SHINES | (b >> 1 & half) + (b >> 2 & quarter) + (b >> 3 & eighth);
    out += 2;
    in += 2;
  }
}

/* Whoever is in the mirror has a fire of another colour: red and blue change
 * places where one of them is much stronger. n pixels. */
static void other_fire(unsigned short* p, int n){
  unsigned short* end = p + n;
  while (p < end){
    int c = *p;
    int more = (c >> 8 & 15) - (c & 15);
    if (more > 4 || more < -4) *p = c & 0xF0 | (c & 15) << 8 | c >> 8 & 15;
    p++;
  }
}

/* Everything above a still surface once more below it, a little flatter, darker
 * with every row, and never quite at rest. */
#define MIRROR_CLEAR 12              /* rows that show half of the light; then more and more of them show less, in bands that move */
#define MIRROR_DIM 52                /* and from here on all of them */
#define MIRROR_NOT 26                /* rows in which somebody is missing, or by day another */
static void mirror(struct Scene* s, unsigned short* picture){
  int top = s->mirror - s->view.y;
  if (!s->mirror || top < 2 || top >= SCREEN_H) return;
  /* Not over a frame with text. */
  for (int i = 0; i < s->shows; i++) if (!s->show[i].plate->add && s->show[i].y + s->show[i].h > top) return;
  /* All of these count words, always an even number of them. */
  int left = num_clamp((s->mirror_from - s->view.x) / 4, 0, SCREEN_W / 4) * 2;
  int right = s->mirror_to ? num_clamp((s->mirror_to - s->view.x) / 4, 0, SCREEN_W / 4) * 2 : SCREEN_W / 2;
  int from = (s->mirror_not - s->mirror_wide - s->view.x) / 4;
  int to = (s->mirror_not + s->mirror_wide - s->view.x) / 4;
  if (right - left < 4) return;
  for (int k = 0; top + k < SCREEN_H; k++){
    int above = top - 1 - k - (k >> 2);
    if (above < 0) return;
    int sway = num_sin(s->view.frame * 5 + k * 70) * (k + 10) >> 17;
    unsigned* out = (unsigned*)(picture + (top + k) * PICTURE_W + PICTURE_X);
    unsigned* in = (unsigned*)(picture + above * PICTURE_W + PICTURE_X) + num_clamp(sway, -2, 2);
    int band = num_sin(k * 330 + (k & 7) * 90 - s->view.frame * 6) >> 7;     /* -32 .. 32 */
    int dim = k >= MIRROR_CLEAR && band * (MIRROR_DIM - MIRROR_CLEAR) < (k * 2 - MIRROR_CLEAR - MIRROR_DIM) * 32;
    int a = right;
    int b = right;
    if (s->mirror_wide && k < MIRROR_NOT){
      /* The gap is an oval. */
      int in_by = k * k / 90;
      a = num_clamp((from + in_by) * 2, left, right);
      b = num_clamp((to - in_by) * 2, a, right);
    }
    if (s->mirror_day){
      reflect_day(out + left, in + left, right - left, num_clamp(k * 2 + band / 2 >> 5, 0, 3));
      /* Beyond the edge there is nothing to show. */
      for (int i = 0; i < -sway && i < 2; i++) out[left + i] = out[left + 2];
      for (int i = 0; i < sway && i < 2; i++) out[right - 1 - i] = out[right - 3];
      if (a < b) other_fire((unsigned short*)(out + a), (b - a) * 2);
    } else {
      reflect(out + left, in + left, a - left, dim);
      if (b < right) reflect(out + b, in + b, right - b, dim);
    }
  }
  /* Nothing is mirrored where a text stands. */
  for (int i = 0; i < s->shades; i++) draw_shade(&s->shade[i], picture, top, SCREEN_H);
}

/* Is this a place of the picture that was darkened for words? */
static int is_shaded(struct Scene* s, int x, int y){
  for (int i = 0; i < s->shades; i++){
    struct Shade* d = &s->shade[i];
    if (x >= d->x && y >= d->y && x < d->x + d->w && y < d->y + d->h) return 1;
  }
  return 0;
}

void scene_draw_specks(struct Scene* s, unsigned short* picture){
  int gx = s->view.x - (light->x << BLOCK_SHIFT);
  int gy = s->view.y - (light->y << BLOCK_SHIFT);
  /* They are drawn last, but do not fly in front of a frame with text, the first
   * plate that covers the picture, nor of the words around it. */
  struct Show* cover = NULL;
  for (int i = 0; i < s->shows && !cover; i++) if (!s->show[i].plate->add) cover = &s->show[i];
  for (int i = 0; i < s->specks; i++){
    struct Speck* p = &s->speck[i];
    int x = p->x - s->view.x;
    int y = p->y - s->view.y;
    if (x < 1 || y < 1 || x >= SCREEN_W - 1 || y >= SCREEN_H - 1) continue;
    if (cover && x >= cover->x && y >= cover->y && x < cover->x + cover->w && y < cover->y + cover->h) continue;
    if (cover && is_shaded(s, x, y)) continue;
    unsigned t = p->tone;
    if (!(t & SKIN_GLOWS)) t += light_tone[((gy + y) >> 2) * GRID_W + ((gx + x) >> 2)];
    unsigned short* out = picture + y * PICTURE_W + PICTURE_X + x;
    int noise = shade_noise_row(s->view.frame, y)[x];
    int c = shade_colour(t, noise);
    int size = p->size & 255;
    if (p->size & 256){
      out[0] = glare(out[0], c);
      if (size > 1){
        int dim = c >> 1 & 0x777;
        out[-1] = glare(out[-1], dim);
        out[1] = glare(out[1], dim);
        out[-PICTURE_W] = glare(out[-PICTURE_W], dim);
        out[PICTURE_W] = glare(out[PICTURE_W], dim);
        if (size > 2){
          dim = c >> 2 & 0x333;
          out[-PICTURE_W - 1] = glare(out[-PICTURE_W - 1], dim);
          out[-PICTURE_W + 1] = glare(out[-PICTURE_W + 1], dim);
          out[PICTURE_W - 1] = glare(out[PICTURE_W - 1], dim);
          out[PICTURE_W + 1] = glare(out[PICTURE_W + 1], dim);
        }
      }
    } else {
      out[0] = c;
      if (size > 1){
        out[1] = c;
        out[PICTURE_W] = c;
        out[PICTURE_W + 1] = c;
        if (size > 2){
          out[-1] = c;
          out[-PICTURE_W] = c;
        }
      }
    }
  }
  mirror(s, picture);
}
