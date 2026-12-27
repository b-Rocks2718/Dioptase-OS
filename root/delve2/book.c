/* A slate on two brass rings. One spread rehearses the motion of the hand,
 * the other keeps the two kinds of picture in corresponding places. Both
 * the small and the enlarged traces follow the corners used in the world. */
#include "game.h"
#include "nightmare.h"
#include "book.h"
#include "icons.h"
#include "chart.h"
#ifndef DELVE_HOST
#include "../crt/sys.h"
#include "../crt/ps2.h"
#include "plat.h"
#include "crew.h"
#endif

#define SHAPES 8
#define PANELS 12
#define ENTRIES 21
#define OPENING 6
#define STEP 30
#define REST 48

static int bookmark;
static int chosen;
static int since;
static int pointer;
static int mouse_x;
static int mouse_y;
static int to_map;                   /* the key of the map has opened it */

/* The first opening after a discovery goes straight to that picture. */
void book_found(int bit){
  bookmark = bit + 1;
}

/* A blank cell cannot disclose either the picture or its partner. */
static int seen(int i){
  if (i < SHAPES) return sign_known(i * 2);
  if (i == BOOK_MAP) return chart_any();
  int n = i - SHAPES;
  return nightmare_framed(n) || (st.found >> n & 1) || (n < 10 && (st.found >> (n+12) & 1));
}

/* Travel only between marks that exist. HELLO is always known. */
static int next_entry(int i, int direction){
  do {
    i = (i + direction + ENTRIES) % ENTRIES;
  } while (!seen(i));
  return i;
}

/* A change starts a fresh traversal. For a fresh game or a host picture
 * skip any entry that belonged only to the previous save. */
void book_choose(int entry, int beat){
  if (entry < 0 || entry >= ENTRIES) entry = 0;
  chosen = seen(entry) ? entry : next_entry(entry, 1);
  since = fx_max(beat, OPENING);
  if (chosen == BOOK_MAP) chart_make();
}

void book_at_map(void){ to_map = 1; }

/* The three spreads: shapes, pictures, the map. */
static int spread(int i){ return i < SHAPES ? 0 : i < BOOK_MAP ? 1 : 2; }

/* The first entry of the next spread that has any, or -1. */
static int turn_page(int i, int direction){
  for (int k = i + direction; k >= 0 && k < ENTRIES; k += direction)
    if (seen(k) && spread(k) != spread(i)){
      while (direction < 0 && k > 0 && spread(k - 1) == spread(k)) k -= 1;
      while (!seen(k)) k += 1;
      return k;
    }
  return -1;
}

/* The first stroke follows a short stillness, as does the return trip.
 * Its clock drives both the notes and the tip of the line. That a sign can be
 * written from its other end is for the player to find out: until then the
 * hand goes the same way every time. */
static int passage(int i, int beat, int* elapsed){
  int span = g_sign[i*2].strokes*STEP + REST;
  int t = fx_max(0, beat - fx_max(since, OPENING));
  *elapsed = t % span - 12;
  return i*2 + (st.flags & SAVED_BACK ? t / span & 1 : 0);
}

/* All strokes are orthogonal. Thickness grows equally to either side. */
static void line(struct Frame* f, int x, int y, int u, int v, int r, int colour, int fade){
  hud_box(f, fx_min(x,u)-r, fx_min(y,v)-r, fx_abs(x-u)+2*r+1, fx_abs(y-v)+2*r+1, colour, fade);
}

/* Round the ends with a short cross and a glint in the wet chalk. */
static void dot(struct Frame* f, int x, int y, int r, int colour){
  hud_box(f, x-r, y-r+1, 2*r+1, 2*r-1, colour, 0);
  hud_box(f, x-r+1, y-r, 2*r-1, 2*r+1, colour, 0);
  hud_box(f, x, y-1, 1, 1, 0xFFF, 3);
}

/* A dim complete outline stays on the slate while light overtakes it.
 * Reversing the sign number reverses both the geometry and the colours. */
static void trace(struct Frame* f, int cx, int cy, int size, int sign, int t){
  int x[5];
  int y[5];
  int n = g_sign[sign].strokes;
  if (n < 1 || n > 4) return;
  int colour = g_sign[sign].colour;
  int large = size > 20;
  int k = 0;
  do {
    int u;
    int v;
    sign_corner(sign,k,&u,&v);
    x[k] = cx + size*u/256;
    y[k] = cy - size*v/256;
    if (k){
      line(f,x[k-1],y[k-1],x[k],y[k],1,0x222,4);
      line(f,x[k-1],y[k-1],x[k],y[k],0,0xBCC,4);
    }
  } while (++k <= n);
  int a = x[0];
  int b = y[0];
  for (int k = 0; k < n && t > k*STEP; ++k){
    int part = fx_min(t-k*STEP, STEP);
    a = x[k] + (x[k+1]-x[k])*part/STEP;
    b = y[k] + (y[k+1]-y[k])*part/STEP;
    line(f,x[k],y[k],a,b,1+large,colour,10);
    line(f,x[k],y[k],a,b,large,colour,0);
    if (large) line(f,x[k],y[k],a,b,0,0xFFF,5);
  }
  dot(f,x[0],y[0],2+large,colour);
  dot(f,x[n],y[n],2+large,g_sign[sign^1].colour);
  if (t >= 0 && t < STEP*n){
    line(f,a,b,a,b,3+large,colour,10);
    dot(f,a,b,2+large,0xFFF);
  }
}

/* The next notch on the staff, in the same order as the gains in
 * player.c. An unlit space after the last one promises no further gain. */
static int reward(void){
  if (st.crystals < 12) return ICON_FLAME;
  if (st.crystals < 24) return ICON_BREATH;
  if (st.crystals < 36) return ICON_FLAME;
  if (st.crystals < 40) return ICON_SPARK;
  if (st.crystals < 48) return ICON_BREATH;
  if (st.crystals < 60) return ICON_FLAME;
  if (st.crystals < 75) return ICON_BREATH;
  if (st.crystals < 90) return ICON_FLAME;
  if (st.crystals < 105) return ICON_BREATH;
  return -1;
}

/* Groups of two columns of five can be counted without figures. */
static void account(struct Frame* f, int y){
  int n = st.crystals;
  int next = reward();
  int pitch = n > 130 ? 8 : 9;
  hud_icon(f,ICON_CRYSTAL,181,y+10,0);
  for (int i = 0; i < n/10; ++i) hud_icon(f,ICON_TEN,193+i*pitch,y,2);
  for (int i = 0; i < n%10; ++i) hud_icon(f,ICON_BEAD,193+n/10*pitch+i/5*4,y+i%5*5,0);
  if (next >= 0){
    hud_icon(f,ICON_ARROW_R,288,y+10,4);
    hud_icon(f,next,302,y+10,0);
  }
}

/* A pair of small brass stops marks the entry on either page. */
static void stops(struct Frame* f, int x, int y, int width){
  for (int side = -1; side <= 1; side += 2){
    int a = x + side*width;
    hud_box(f,a-1,y-3,3,7,0x6AD,2);
    hud_box(f,a,y-5,1,11,0x9EF,1);
  }
}

/* Copy the hand at the top of the facing leaf, with the familiar
 * pictures for speaking, keeping or setting down the finished word. */
static void practice(struct Frame* f, int i, int beat, int dy){
  int t;
  int sign = passage(i,beat,&t);
  for (int j = 0; j < SHAPES; ++j){
    int x = 49 + j%2*60;
    int y = 54 + j/2*44 + dy;
    if (i == j) stops(f,x,y,23);
    if (seen(j)) trace(f,x,y,14,i == j ? sign : j*2,i == j ? t : -1);
    else hud_box(f,x-3,y,7,1,0x888,10);
  }
  hud_icon(f,ICON_ORBIT,240,62+dy,0);
  trace(f,240,62+dy,32,sign,t);
  if (!(st.flags & SAVED_STAFF)) return;
  int n = g_sign[sign].strokes;
  int x = 240 - n*9;
  int y = 123+dy;
  hud_icon(f,ICON_MOUSE_RIGHT,x,y,0);
  for (int k = 0; k < n; ++k){
    int d = g_sign[sign].stroke[k];
    int arrow = d == STROKE_U ? ICON_ARROW_U : ICON_ARROW_D+d;
    hud_icon(f,arrow,x+18*(k+1),y,t >= 0 && t/STEP == k ? 0 : 7);
  }
  y += 31;
  for (int j = 0; j < 3; ++j){
    hud_icon(f,j == 0 ? ICON_MOUSE_LEFT : j == 1 ? ICON_KEY_Q : ICON_KEY_E,187+43*j,y,2);
    hud_icon(f,ICON_SAY_SEND+j,206+43*j,y,0);
  }
  account(f,185+dy);
}

/* A painting and its chalk drawing share a row and a column. The last
 * two chalk drawings have no painted equivalents. */
static void gallery(struct Frame* f, int i, int dy){
  for (int j = 0; j < PANELS; ++j){
    int x = 32 + 48*(j%3);
    int y = 42 + 52*(j/3) + dy;
    if (j < 10 && ((st.found >> (12+j) & 1) || nightmare_framed(j))){
      if (nightmare_framed(j)) hud_box(f,x-22,y-22,44,44,0x4CF,0);
      hud_icon(f,ICON_MYTH+j,x,y,0);
      if (i == j+SHAPES) stops(f,x,y,22);
    }
    if (st.found >> j & 1){
      hud_icon(f,ICON_FOUND+j,x+160,y,0);
      if (i == j+SHAPES) stops(f,x+160,y,22);
    }
  }
}

/* A fresh frame can be drawn without a region, including by the host.
 * Lift the board and all its marks together over six refreshes. */
void book_draw(struct Frame* f, int beat){
  int i = seen(chosen) ? chosen : next_entry(chosen,1);
  int lift = fx_clamp(OPENING-1-beat,0,OPENING-1);
  int dy = lift*lift*8;
  f->figures = f->glows = f->strokes = f->flats = 0;
  f->fade = f->tint_by = f->scene.nglim = 0;
  f->scene.cam.zone = -1;
  f->scene.cam.focal = FOCAL;
  f->scene.cam.x = f->scene.cam.y = f->scene.cam.z = 0;
  f->scene.cam.yaw = f->scene.cam.pitch = f->scene.cam.roll = 0;
  hud_icon(f,i == BOOK_MAP && st.region != REGION_SHAFT ? ICON_BOOK_SHEET : ICON_BOOK_PAGE,160,120+dy,0);
  if (i < SHAPES) practice(f,i,beat,dy);
  else if (i < BOOK_MAP) gallery(f,i,dy);
  else chart_draw(f,beat,dy);
  if (turn_page(i,1) >= 0) hud_icon(f,ICON_ARROW_R,299,224+dy,2);
  if (turn_page(i,-1) >= 0) hud_icon(f,ICON_ARROW_L,21,224+dy,2);
  if (pointer) hud_icon(f,ICON_SPARK,mouse_x/2,mouse_y/2,0);
}

#ifndef DELVE_HOST
/* A horizontal step follows the reading order. Vertical steps try
 * the same column first, even with very few entries in the book. */
static int move(int key){
  int step = key == KEY_LEFT || key == KEY_UP ? -1 : 1;
  if (chosen == BOOK_MAP && step > 0) return chosen;
  if (key == KEY_UP || key == KEY_DOWN){
    int cols = chosen < SHAPES ? 2 : 3;
    for (int i = chosen + step*cols; i >= 0 && i < ENTRIES && (i < SHAPES) == (chosen < SHAPES); i += step*cols){
      if (seen(i)) return i;
    }
  }
  return next_entry(chosen,step);
}

/* Point at either member of a pair. A click on the turned corner
 * changes spreads without working through the intervening entries. */
static int point(int click){
  int x = mouse_x/2;
  int y = mouse_y/2;
  int i;
  if (click && y > 210 && (x > 277 || x < 43)){
    i = turn_page(chosen,x > 277 ? 1 : -1);
    if (i >= 0) return i;
  }
  if (chosen == BOOK_MAP){
    /* The arrows over and under the ladder of storeys. */
    if (click && x > 280 && y > 25 && y < 160 && chart_storey(y < 90 ? 1 : -1)) audio_effect(SFX_MAP_CHALK, 110);
    return chosen;
  }
  if (chosen < SHAPES){
    if (x < 19 || x >= 139 || y < 32 || y >= 208) return chosen;
    i = (x-19)/60 + (y-32)/44*2;
  } else {
    x %= 160;
    if (x < 8 || x >= 152 || y < 16 || y >= 224) return chosen;
    i = SHAPES + (x-8)/48 + (y-16)/52*3;
  }
  return seen(i) ? i : chosen;
}

/* Turn back to a discovered picture, or sound a shape from its first dot. */
static void select_entry(int i, int beat){
  if (i == chosen) return;
  if (spread(i) != spread(chosen)){
    if (i == BOOK_MAP){
      audio_effect(SFX_PAGE_TURN, 165);
      audio_effect(SFX_MAP_CHALK, 195);
    } else audio_effect(SFX_PAGE_TURN, 215);
  } else audio_effect(SFX_MENU_MOVE, 65);
  book_choose(i, beat);
}

/* No game beats elapse here. Motion is measured in the input layer's
 * doubled pixels so that the smallest mouse movements still accumulate. */
void book_show(void){
  struct Input in;
  int beat = 0;
  int last = get_vga_frame_counter();
  int bit = bookmark-1;
  book_choose(to_map && chart_any() ? BOOK_MAP : bit >= 0 && (st.found >> bit & 1) ? SHAPES + bit%PANELS : chosen,0);
  to_map = 0;
  bookmark = 0;
  mouse_x = 2*(49+chosen%2*60);
  mouse_y = 2*(54+chosen/2*44);
  if (chosen >= SHAPES && chosen < BOOK_MAP){
    mouse_x = 2*(192+(chosen-SHAPES)%3*48);
    mouse_y = 2*(42+(chosen-SHAPES)/3*52);
  }
  pointer = 0;
  input_calm();
  hums_clear();
  if (chosen == BOOK_MAP) audio_effect(SFX_MAP_CHALK, 215);
  else audio_effect(SFX_PAGE_TURN, 220);
  while (!plat_interrupted){
    while ((int)get_vga_frame_counter() == last) sleep(1);
    last = get_vga_frame_counter();
    input_poll();
    input_tick(&in);
    int key = input_key();
    while (key){
      if (key == KEY_TAB || key == 'm' || key == KEY_BACKSPACE || key == KEY_CLICK_RIGHT){
        audio_effect(SFX_PAGE_TURN,160);
        pointer = 0;
        return;
      }
      if (chosen == BOOK_MAP && (key == KEY_UP || key == KEY_DOWN || key == 'w' || key == 's')){
        /* Another storey. */
        if (chart_storey(key == KEY_UP || key == 'w' ? 1 : -1)) audio_effect(SFX_MAP_CHALK, 110);
      } else if (key == KEY_LEFT || key == KEY_RIGHT || key == KEY_UP || key == KEY_DOWN){
        pointer = 0;
        select_entry(move(key),beat);
      }
      key = input_key();
    }
    if (in.scroll){
      pointer = 0;
      if (chosen != BOOK_MAP) select_entry(next_entry(chosen,in.scroll > 0 ? 1 : -1),beat);
      else if (chart_storey(in.scroll > 0 ? -1 : 1)) audio_effect(SFX_MAP_CHALK, 110);
    }
    if (in.hand_x || in.hand_y || in.pressed & IN_SEND){
      pointer = 1;
      mouse_x = fx_clamp(mouse_x+in.hand_x,0,639);
      mouse_y = fx_clamp(mouse_y+in.hand_y,0,479);
      select_entry(point(in.pressed & IN_SEND),beat);
    }
    if (chosen < SHAPES){
      int t;
      int sign = passage(chosen,beat,&t);
      if (t >= 0 && t%STEP == 0 && t/STEP < g_sign[sign].strokes)
        audio_stroke(WHO_STAFF,g_sign[sign].stroke[t/STEP]);
    }
    book_draw(crew_frame(),beat++);
    crew_draw();
    audio_turn();
  }
}
#endif
