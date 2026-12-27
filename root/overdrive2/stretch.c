/* Daylight time trials. The two lines carry a compact itinerary so a lap
 * cannot be won by backing across its finish. The watch counts simulation
 * beats. A replay contains only positions, never a participant in physics. */
#include "stretch.h"
#include "rival.h"
#include "things.h"
#include "figures.h"
#include "figure_format.h"
#include "plat.h"
#include "hud.h"
#include "icons.h"

#define INTERVAL 6                   /* ten samples per second */
#define SAMPLES 2401                 /* four minutes including both crossings */
#define LONG_RUN ((SAMPLES-1)*INTERVAL)
#define RESULT (4*60)
#define RUN_MAGIC 0x3152444F         /* ODR1, the game's 32-bit words */

/* One file per course. Header followed by ceil(beats/6)+1 road spots.
 * The last one is always the finish, even on a partial interval. */
struct Run {
  int magic;
  int number;
  int beats;
  struct Spot spots[SAMPLES];
  int guard;
};

static struct Run mine;
static struct Run other;
static struct Thing* lines[STRETCHES][2];
static int stopped, last_time, active, elapsed, result, leg, edge, along, replay;
/* Replay beats plus the measured margin, reproduced by tools/host/record_day.py. */
static int times[STRETCHES] = {4393, 5904, 3784, 4590, 4345, 3909, 4516, 6159, 4996, 5600, 4249, 5304};

/* The board is a little kinder than the run delivered with the game. */
int stretch_won(int number){
  if (number < 1 || number > STRETCHES) return 0;
  int best = st.stretch[number-1];
  return best && best < times[number-1];
}

#ifdef HOST_BUILD
/* The host measures from the very same pair of crossings. */
int stretch_active(void){ return active+1; }
/* The stopped time is available while the split is still visible. */
int stretch_elapsed(void){ return result ? last_time : 0; }
/* The test driver needs the right lane at the next fork. */
int stretch_leg(void){ return leg; }
/* 1 is a personal best, 2 the supplied run, 0 a clear road. */
int stretch_replay(void){ return replay; }
#endif

/* Both lines live in the current region. Never retain pointers across a move. */
void stretch_open(void){
  for (int i = 0; i < STRETCHES; ++i) lines[i][0] = lines[i][1] = NULL;
  active = edge = NONE;
  replay = result = elapsed = 0;
  if (st.stage < 9) return;
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind == THING_STRETCH && t->p[0] >= 1 && t->p[0] <= STRETCHES &&
        (t->p[1] == 0 || t->p[1] == 1) && t->p[2] > 0 && t->p[2] <= 5)
      lines[t->p[0]-1][t->p[1]] = t;
  }
}

/* Only the sampled part of the run goes on disk. */
static int run_bytes(int beats){
  return 3*sizeof(int) + (1+(beats+INTERVAL-1)/INTERVAL)*sizeof(struct Spot);
}

/* Use a separate file for the old record so a player cannot overwrite it. */
static void path(char* out, int i, int hers){
  char* p = hers ? "/overdrive2/data/her_" : "/overdrive2/ghost_";
  while (*p) *out++ = *p++;
  *out++ = (char)('0'+(i+1)/10);
  *out++ = (char)('0'+(i+1)%10);
  p = ".dat";
  while (*p) *out++ = *p++;
  *out = 0;
}

/* Reject stale or incomplete files before sampling any road. The spare
 * word also accommodates the host reader's extra byte for overflow. */
static int load_run(int i, int hers){
  if (!st.stretch[i]) return 0;
  char name[48];
  path(name,i,hers);
  int bytes = plat_read_file(name,&other,sizeof other-sizeof(int));
  if (bytes < 12 || other.magic != RUN_MAGIC || other.number != i+1 ||
      other.beats <= 0 || other.beats > LONG_RUN || bytes != run_bytes(other.beats)) return 0;
  if (!hers && other.beats != st.stretch[i]) return 0;
  for (int j = 0; j <= (other.beats+INTERVAL-1)/INTERVAL; ++j){
    struct Spot* s = &other.spots[j];
    if (s->edge < 0 || s->edge >= g_region.head->nedge || s->along < 0 ||
        s->along > edge_length(s->edge) || s->across < -M(512) || s->across > M(512) ||
        s->over < -M(256) || s->over > M(256)) return 0;
  }
  return 1;
}

/* The clock stops before any file operation. A missing replay need
 * never cost a player the time that belongs in the ordinary save. */
static void finish(int i){
  last_time = elapsed;
  stopped = i;
  result = RESULT;
  active = NONE;
  if (st.stretch[i] && elapsed >= st.stretch[i]) return;
  st.stretch[i] = elapsed;
  g_keep = 1;
  mine.magic = RUN_MAGIC;
  mine.number = i+1;
  mine.beats = elapsed;
  mine.spots[(elapsed+INTERVAL-1)/INTERVAL] = me.car.at;
  char name[48];
  path(name,i,0);
  if (plat_write_file(name,&mine,run_bytes(elapsed))){
    int args[1];
    args[0] = i+1;
    plat_log("overdrive2: cannot save ghost for stretch %d, check disk space\n",args);
  }
}

/* Compare consecutive positions on one edge so a fast approach cannot
 * jump the line and a car parked on it cannot restart the clock. */
static int crossed(struct Thing* t, int sign){
  struct Spot* s = &me.car.at;
  int mark = FROM_UNITS(t->along);
  return edge == t->edge && s->edge == edge &&
         (sign > 0 ? along < mark && s->along >= mark : along > mark && s->along <= mark);
}

/* An edge can occur twice in a lap. Count the intervening legs even
 * where the finishing stripe is only a few metres before the start. */
static void tick(struct Spot* s){
  if (result) --result;
  if (me.dark || me.car.fall || me.scene || me.leave || rival_duel()){
    active = NONE;
    result = 0;
    return;
  }
  if (active < 0){
    for (int i = 0; i < STRETCHES; ++i){
      struct Thing* start = lines[i][0];
      if (!start || !lines[i][1] || !crossed(start,start->p[3])) continue;
      active = i;
      leg = elapsed = 0;
      mine.spots[0] = *s;
      int won = stretch_won(i+1);
      replay = load_run(i,won) ? 1+won : 0;
      break;
    }
    return;
  }
  int i = active;
  struct Thing* a = lines[i][0];
  struct Thing* b = lines[i][1];
  if (s->edge != edge){
    int last = b->p[3+leg];
    int next = edge+(last > 0 ? 1 : -1);
    if (edge+1 == fx_abs(last)){
      ++leg;
      next = leg < a->p[2] ? fx_abs(a->p[3+leg])-1 : NONE;
    }
    if (s->edge != next){
      active = NONE;
      return;
    }
  }
  if (++elapsed > LONG_RUN){
    active = NONE;
    return;
  }
  if (!(elapsed % INTERVAL)) mine.spots[elapsed/INTERVAL] = *s;
  if (leg+1 == a->p[2] && crossed(b,b->p[3+leg])) finish(i);
}

/* Called once after the region has applied its local driving rules. */
void stretch_beat(void){
  if (st.stage < 9) return;
  struct Spot* s = &me.car.at;
  tick(s);
  edge = s->edge;
  along = s->along;
}

/* Bring the next sample into the departing road's coordinates before
 * interpolating. A reversed link changes yaw and both road axes. */
static void ghost(struct Frame* f){
  if (!replay || elapsed >= other.beats) return;
  int index = elapsed/INTERVAL;
  struct Spot* a = &other.spots[index];
  struct Spot* b = &other.spots[index+1];
  int k = elapsed%INTERVAL;
  int span = fx_min(INTERVAL,other.beats-index*INTERVAL);
  struct Spot s = *a;
  int side;
  int distance = road_gap(a,b,&side);
  if (distance != ROAD_FAR){
    int sign = fx_cos(a->yaw) < 0 ? -1 : 1;
    int yaw = b->yaw;
    if (a->edge != b->edge && fx_cos(fx_turn(a->yaw,yaw)) < 0) yaw += ANGLE_HALF;
    s.along += sign*distance/span*k;
    s.across += sign*side/span*k;
    s.over += (b->over-a->over)/span*k;
    s.yaw += fx_turn(a->yaw,yaw)*k/span;
    road_cross(&s);
  } else if (k*2 >= span) s = *b;
  static struct Car c;
  c.at = s;
  road_lie(&c.lie,&s);
  if (fx_near_hypot(c.lie.x-me.car.lie.x,c.lie.y-me.car.lie.y) > M(230)) return;
  struct FigureDraw* d = car_draw(f,&c,FIG_SEVEN,0,-1);
  if (!d) return;
  d->look = LOOK_GHOST;
  d->tint = 0xFFD;
  d->much = 205;
  d->parts = FIG_PARTS_EXPLICIT | SEVEN_PART_WHEEL_SPIN;
}

/* Hundredths are truncated consistently on the watch, board and split. */
static void digits(char* out, int beats){
  int sec = beats / 60;
  int part = beats % 60 * 100 / 60;
  out[0] = (char)('0'+sec/60);
  out[1] = ':';
  out[2] = (char)('0'+sec%60/10);
  out[3] = (char)('0'+sec%10);
  out[4] = '.';
  out[5] = (char)('0'+part/10);
  out[6] = (char)('0'+part%10);
  out[7] = 0;
}

/* On a circuit the next lap can begin before the four seconds are up.
 * Keep the old reading in the split bar under the running watch. */
static void watch(struct Frame* f){
  char text[9];
  digits(text,active < 0 ? last_time : elapsed);
  hud_icon(f,ICON_STOPWATCH,114,5,0);
  int x = 123;
  for (int j = 0; j < 7; ++j){
    int n = text[j] == ':' ? 10 : text[j] == '.' ? 11 : text[j]-'0';
    hud_icon(f,ICON_WATCH_0+n,x,8,0);
    x += n < 10 ? 12 : 8;
  }
  if (!result) return;
  int x0 = active < 0 ? 136 : 160;
  hud_box(f,active < 0 ? 132 : 109,29,active < 0 ? 56 : 102,13,0x211,2);
  digits(text,last_time);
  if (active >= 0) hud_text(f,ICON_LED,113,31,text,FLAT_FULL | 0xDEF,0);
  int lost = last_time-times[stopped];
  text[0] = lost < 0 ? '-' : '+';
  digits(text+1,fx_abs(lost));
  hud_text(f,ICON_LED,x0,31,text,FLAT_FULL | (lost < 0 ? 0x8F6 : 0x4AF),0);
}

/* A close reading of the slate by the road, visible on the approach. */
static void board(struct Frame* f, int i){
  char text[8];
  hud_icon(f,ICON_SLATE,232,6,0);
  digits(text,times[i]);
  hud_text(f,ICON_HAND,258,15,text,FLAT_FULL | 0xBCC,0);
  if (st.stretch[i]){
    digits(text,st.stretch[i]);
    hud_text(f,ICON_HAND,258,31,text,FLAT_FULL | (stretch_won(i+1) ? 0x9F9 : 0xCFF),0);
  }
}

/* Place the marker on the local plane, even on the high banked roads. */
static void point(int* p, struct Lie* l, int across, int up){
  p[0] = l->x + BYDIR(across,l->right[0]) + BYDIR(up,l->up[0]);
  p[1] = l->y + BYDIR(across,l->right[1]) + BYDIR(up,l->up[1]);
  p[2] = l->z + BYDIR(across,l->right[2]) + BYDIR(up,l->up[2]);
}

/* The pennant narrows to one thread at its tip. */
static void flag(struct Frame* f, struct Lie* l, int x, int side, int ink){
  int a[3], b[3];
  point(a,l,x,0);
  point(b,l,x,CM(240));
  stroke_add(f,a,b,10,STROKE_COVERS | 0x323);
  point(a,l,x,CM(65));
  stroke_add(f,a,b,6,STROKE_COVERS | 0xEFF);
  for (int j = -2; j <= 2; ++j){
    point(a,l,x,CM(205+j*12));
    point(b,l,x+side*CM(112-40*fx_abs(j)),CM(205+j*12));
    stroke_add(f,a,b,19,STROKE_COVERS | (j == 1 ? 0xBFF : ink));
  }
}

/* A pair of posts and a chalk line with a slate fastened to the left
 * post at the start. A nearby finish on a circuit belongs to the last leg. */
static void stripe(struct Frame* f, int i, int end){
  struct Thing* t = lines[i][end];
  if (!t) return;
  struct Spot s = {0};
  s.edge = t->edge;
  s.along = FROM_UNITS(t->along);
  int off;
  int gap = road_gap(&me.car.at,&s,&off);
  if (gap < -M(10) || gap > M(155)) return;
  struct Lie l;
  road_lie(&l,&s);
  int a[3], b[3];
  int left = -fx_min(l.left_side,M(10))+CM(20);
  int right = fx_min(l.right_side,M(10))-CM(20);
  point(a,&l,left,CM(4));
  point(b,&l,right,CM(4));
  stroke_add(f,a,b,21,STROKE_COVERS | 0xEFF);
  int ink = end ? 0x2CF : 0x34F;
  flag(f,&l,left,1,ink);
  flag(f,&l,right,-1,ink);
  if (end) return;
  for (int j = 0; j < 8; ++j){
    point(a,&l,left-CM(135),CM(70+j*15));
    point(b,&l,left+CM(35),CM(70+j*15));
    int colour = !j || j == 7 ? 0x458 : 0x322;
    stroke_add(f,a,b,23,STROKE_COVERS | colour);
  }
  for (int j = 0; j < 2; ++j){
    point(a,&l,left-CM(114),CM(142-j*36));
    point(b,&l,left+CM(9),CM(142-j*36));
    stroke_add(f,a,b,8,STROKE_COVERS | 0xBCC);
  }
  if (gap > 0 && active < 0 && fx_cos(me.car.at.yaw) > 0) board(f,i);
}

/* Fasten two streamers to the rear corners. Their tails lift with speed
 * and flutter independently in the car's own axes. */
static void ribbons(struct Frame* f){
  if (me.view == CAMERA_BONNET) return;
  for (int i = 1; i <= STRETCHES; ++i) if (!stretch_won(i)) return;
  struct Lie* l = &me.car.lie;
  int forward[3], right[3], base[3];
  lie_axes(l,me.car.at.yaw,forward,right);
  point(base,l,0,CM(94));
  for (int side = -1; side <= 1; side += 2){
    int a[3], b[3];
    int lift = fx_clamp(me.car.v,0,M(1));
    for (int j = 0; j <= 6; ++j){
      int wide = CM(79+j*8)*side;
      int height = j ? CM(56) + FXMUL(lift,CM(7*j)) +
        FXMUL(fx_sin(g_beats*1920-j*11400+side*9300),CM(2*j)) : 0;
      for (int k = 0; k < 3; ++k){
        b[k] = base[k] + BYDIR(wide,right[k]) + BYDIR(height,l->up[k]) -
               BYDIR(CM(157+j*16),forward[k]);
      }
      if (j) stroke_add(f,a,b,j == 1 ? 6 : 25-j*3,
          STROKE_COVERS | (j == 1 ? 0x234 : j == 3 ? 0xCFF : 0x2CF));
      for (int k = 0; k < 3; ++k) a[k] = b[k];
    }
  }
}

/* A duel owns the driving display. The ribbons stay on the car. */
void stretch_draw(struct Frame* f){
  if (st.stage < 9 || me.scene) return;
  ribbons(f);
  if (rival_duel()) return;
  if (active >= 0){
    ghost(f);
    if (leg+1 == lines[active][0]->p[2]) stripe(f,active,1);
  } else {
    for (int i = 0; i < STRETCHES; ++i) stripe(f,i,0);
  }
  if (active >= 0 || result) watch(f);
}
