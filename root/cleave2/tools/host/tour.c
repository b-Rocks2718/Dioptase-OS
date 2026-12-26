/* tour: go through the game from its beginning to its end, as somebody would who
 * makes no mistake.
 *
 *   tour ROUTE DIR [-v]
 *
 * tools/tour.py writes ROUTE. Each line of it is a visit:
 *
 *   REGION IN OUT [= COMMANDS]
 *
 * The visitor comes in by gate IN (- at the start mark), does what the region's
 * own script DIR/REGION.play says (DIR/REGION_gIN.play if there is one; or
 * COMMANDS, separated by semicolons, in the language of play.c), walks out by
 * gate OUT and has to arrive in the region of the next line, at its gate IN. The
 * regions behind both gates are there and running, as in the game; what they have
 * in their hands, the number on their wrist and what the regions remember goes
 * along. So this finds what no region shows by itself: a door that stays shut
 * because something else is not known yet, a tool that is missing, a region that
 * reaches through a gate, a script that only works from the start mark.
 *
 * Exit status 0 means that the end was reached without a failure.
 *
 * For playing the whole game by turns there are two more ways to call it. Both
 * begin where STATE says: "region NAME", "gate N", "tools N", "number N", "last N"
 * and "memory REGION BITS" lines, and if a gate has been passed they write what
 * holds behind it to STATE.next.
 *
 *   tour -play STATE SCRIPT DIR    follow a script like play -p, with pictures in
 *                                  DIR, up to a gate or its end
 *   tour -pass STATE LEVELS OUT    have the region's own script solve it, and leave
 *                                  by gate OUT
 */
#define main play_main
#include "play.c"
#include "../../body.h"
#undef main
#include "../../plat.h"
#include "../../regions.h"

/* regions.c puts paths together with this one of hud.c. */
char* hud_put(char* to, char* s){
  while (*s) *to++ = *s++;
  *to = 0;
  return to;
}

/* One line of the route. in is -1 for the start mark, out -1 for the last visit. */
struct Visit {
  int region;
  int in;
  int out;
  char commands[1024];
};
#define MAX_VISITS 200
static struct Visit visit[MAX_VISITS];
static int nvisits;
static int region_in[SLOTS];         /* what is in each slot, or -1 */

/* The number of a region by its name; the program ends if there is none. */
static int region_named(char* name){
  for (int i = 0; i < region_count; i++) if (!strcmp(name, region_list[i].name)) return i;
  printf("tour: there is no region \"%s\"\n", name);
  exit(2);
  return -1;
}

/* Read the route. */
static void read_route(char* path){
  void* f = fopen(path, "rb");
  static char text[65536];
  if (!f){ printf("tour: cannot read %s\n", path); exit(2); }
  int n = fread(text, 1, sizeof text - 1, f);
  fclose(f);
  text[n] = 0;
  for (char* p = text; *p; ){
    char line[1200], name[64], in[8], out[8];
    int k = 0;
    while (*p && *p != '\n'){ if (k < 1199) line[k++] = *p; p++; }
    if (*p) p++;
    line[k] = 0;
    if (sscanf(line, "%63s %7s %7s", name, in, out) != 3) continue;
    if (nvisits == MAX_VISITS){ printf("tour: more than %d visits\n", MAX_VISITS); exit(2); }
    struct Visit* v = &visit[nvisits++];
    char* own = strchr(line, '=');
    v->region = region_named(name);
    v->in = in[0] == '-' ? -1 : atoi(in);
    v->out = out[0] == '-' ? -1 : atoi(out);
    hud_put(v->commands, own ? own + 1 : "");
  }
}

/* Read a region into a slot, with its machines, as stream.c does it. */
static void put(int slot, int region){
  char path[64] = "";
  world_close(slot);
  region_in[slot] = -1;
  if (region < 0 || region >= region_count) return;
  region_path(path, region, ".lvl");
  if (level_read(slot, region, path) || stage_paint(slot)){ printf("tour: cannot read %s\n", region_list[region].name); exit(2); }
  region_in[slot] = region;
  cleft_windows(slot);
  world_open(slot);
  world_settle(slot, 150);
}

/* The gate of a loaded region that has a number, or 0. */
static struct Thing* gate_of(int slot, int number){
  for (int i = 0; i < worlds[slot].nthings; i++){
    struct Thing* t = &worlds[slot].thing[i];
    if (t->type == ENT_GATE && t->def->p[0] == number) return t;
  }
  return 0;
}

/* Join all gates of the loaded regions that belong together. */
static void join_gates(void){
  for (int s = 0; s < SLOTS; s++) for (int i = 0; region_in[s] >= 0 && i < worlds[s].nthings; i++){
    struct Thing* t = &worlds[s].thing[i];
    if (t->type != ENT_GATE || t->end < 0 || cleft[t->end].mate >= 0) continue;
    for (int o = 0; o < SLOTS; o++){
      if (o == s || region_in[o] != t->def->p[1]) continue;
      struct Thing* u = gate_of(o, t->def->p[2]);
      if (u && u->end >= 0 && u->def->p[1] == region_in[s]) cleft_join(t->end, u->end);
    }
  }
}

/* Read the region of a visit and those behind its two gates, and stand in it
 * where somebody arrives. */
static void arrive(struct Visit* v){
  int had = tools;
  for (int s = 0; s < SLOTS; s++) put(s, -1);
  put(0, v->region);
  struct Thing* in = gate_of(0, v->in);
  struct Thing* out = gate_of(0, v->out);
  int behind_in = in ? in->def->p[1] : -1;
  int behind_out = out ? out->def->p[1] : -1;
  put(1, behind_in);
  if (behind_out != behind_in) put(2, behind_out);
  join_gates();
  world_enter_by(0, v->in);
  tools = had;
  things_reset();
  tool_reset();
  memset(seen_event, 0, sizeof seen_event);
  turn_hold = film_left = 0;
}

/* Follow commands that are separated by `end`. */
static void follow(char* text, char end){
  char line[256];
  line_no = 0;
  for (char* p = text; *p; ){
    int k = 0;
    while (*p == ' ') p++;
    while (*p && *p != end){ if (k < 254) line[k++] = *p; p++; }
    if (*p) p++;
    line[k++] = '\n';
    line[k] = 0;
    line_no++;
    if (!strncmp(line, "gate", 4)) return;       /* what follows is about another arrival */
    /* Pictures are for play. */
    if (!strncmp(line, "shot", 4) || !strncmp(line, "cam", 3) || !strncmp(line, "film", 4)) continue;
    run(line);
  }
}

/* What the region's own script says for somebody who comes in by this gate. */
static void follow_script(char* dir, struct Visit* v){
  static char text[65536];
  char path[256];
  sprintf(path, "%s/%s_g%d.play", dir, region_list[v->region].name, v->in);
  void* f = fopen(path, "rb");
  if (!f){
    sprintf(path, "%s/%s.play", dir, region_list[v->region].name);
    f = fopen(path, "rb");
  }
  if (!f){ printf("tour: cannot read %s\n", path); exit(2); }
  int n = fread(text, 1, sizeof text - 1, f);
  fclose(f);
  text[n] = 0;
  follow(text, '\n');
}

/* Walk to a place, whether the region is solved or not. Returns whether they got
 * there. */
static int stroll(int* to){
  turn_hold = 0;
  for (int i = 0; i < 900; i++){
    int dx, dy;
    way_to(to, &dx, &dy);
    dx = sized(dx, -me()->size);
    dy = sized(dy, -me()->size);
    if (fx_max(fx_abs(dx), fx_abs(dy)) < 12000) return 1;
    if (me()->dead || SLOT_OF(you[0].pos[0])) return 0;
    steer_view(fx_atan2(dy, dx), 0);
    int b = fx_abs(wrap(fx_atan2(dy, dx) - me()->yaw)) < 5000 ? IN_FORWARD : 0;
    tick(b, turn_rate, look_rate);
  }
  return 0;
}

/* Go out by a gate. Returns the slot in which they are then; 0 if they are not
 * through. */
static int leave(int number){
  struct Thing* t = gate_of(0, number);
  if (!t){ printf("  there is no gate %d\n", number); return 0; }
  int at[3], v[3], ahead[3] = {0, 0, 0};
  for (int a = 0; a < 3; a++) at[a] = t->pos[a];
  step_along(at, t->def->dir ^ 1, ONE_M * 3 / 2);
  stroll(at);
  step_along(ahead, t->def->dir, ONE_M);
  to_frame(me()->up, ahead, v);
  view_to(fx_atan2(v[1], v[0]), 0);
  for (int i = 0; i < 400 && !SLOT_OF(you[0].pos[0]) && !me()->dead; i++) tick(IN_FORWARD, 0, 0);
  return SLOT_OF(you[0].pos[0]);
}

/* Keep the regions behind the two nearest gates that lead to different ones loaded
 * while somebody walks about, as neighbours() of stream.c does. */
static void stream(void){
  int want[2], n = 0, last = -1;
  if (SLOT_OF(you[0].pos[0])) return;
  while (n < 2){
    int best = 2147483647, region = -1;
    for (int i = 0; i < worlds[0].nthings; i++){
      struct Thing* t = &worlds[0].thing[i];
      int d = 0;
      if (t->type != ENT_GATE) continue;
      for (int a = 0; a < 3; a++) d = fx_max(d, fx_abs(t->pos[a] - me()->pos[a]));
      d = (d & ~63) + (i & 63);                  /* no two of them count as equally far */
      if (d <= last || d >= best) continue;
      best = d;
      region = t->def->p[1];
    }
    if (region < 0) break;
    last = best;
    if (region < region_count && region != region_in[0] && !(n && want[0] == region)) want[n++] = region;
  }
  for (int i = 0; i < n; i++){
    if (region_in[1] == want[i] || region_in[2] == want[i]) continue;
    int kept = n > 1 ? want[1 - i] : -1;
    put(region_in[1] == kept && kept >= 0 ? 2 : 1, want[i]);
    join_gates();
  }
}

/* Begin where a state says. Returns the visit that it is. */
static struct Visit* begin_at(char* path, int out){
  void* f = fopen(path, "rb");
  static char text[16384];
  struct Visit* v = &visit[0];
  char name[64];
  int a, b, n = 0;
  if (!f){ printf("tour: cannot read %s\n", path); exit(2); }
  n = fread(text, 1, sizeof text - 1, f);
  fclose(f);
  text[n] = 0;
  world_new();
  world_alone = 0;
  tools = 0;
  v->in = -1;
  v->out = out;
  for (char* p = text; *p; ){
    if (sscanf(p, "region %63s", name) == 1) v->region = region_named(name);
    else if (sscanf(p, "gate %d", &a) == 1) v->in = a;
    else if (sscanf(p, "tools %d", &a) == 1) tools = a;
    else if (sscanf(p, "number %d", &a) == 1) you[0].number = a;
    else if (sscanf(p, "last %d", &a) == 1) last_number = a;
    else if (sscanf(p, "memory %d %d", &a, &b) == 2 && a >= 0 && a < MAX_REGIONS) world_memory[a] = b;
    while (*p && *p != '\n') p++;
    if (*p) p++;
  }
  return v;
}

/* Write the state behind the gate by which the player has come into a slot. */
static void end_behind(char* path, int slot){
  char next[300];
  int gate = -1, best = 2147483647;
  for (int i = 0; i < worlds[slot].nthings; i++){
    struct Thing* t = &worlds[slot].thing[i];
    int d = 0;
    if (t->type != ENT_GATE) continue;
    for (int a = 0; a < 3; a++) d = fx_max(d, fx_abs(t->pos[a] - you[0].pos[a]));
    if (d < best){ best = d; gate = t->def->p[0]; }
  }
  sprintf(next, "%s.next", path);
  void* f = fopen(next, "wb");
  if (!f){ printf("tour: cannot write %s\n", next); exit(2); }
  fprintf(f, "region %s\ngate %d\ntools %d\nnumber %d\nlast %d\n", region_list[region_in[slot]].name, gate, tools, you[0].number, last_number);
  for (int i = 0; i < MAX_REGIONS; i++) if (world_memory[i]) fprintf(f, "memory %d %d\n", i, world_memory[i]);
  fclose(f);
  printf("tour: through to %s, gate %d\n", region_list[region_in[slot]].name, gate);
}

/* One region of a game that is played by turns; see the top. */
static int one_visit(char** argv){
  int pictures = !strcmp(argv[1], "-play");
  if (stage_init(pictures)) return 2;
  for (int s = 0; s < SLOTS; s++) region_in[s] = -1;
  struct Visit* v = begin_at(argv[2], pictures ? -1 : atoi(argv[4]));
  int number = you[0].number;
  arrive(v);
  you[0].number = number;
  if (!pictures){
    follow_script(argv[3], v);
    int slot = leave(v->out);
    if (slot) end_behind(argv[2], slot);
    return !slot;
  }
  person = 1;
  out_dir = argv[4];
  stream();
  after_tick = stream;
  world_store();
  void* f = fopen(argv[3], "rb");
  static char text[65536];
  if (!f){ printf("tour: cannot read %s\n", argv[3]); return 2; }
  int n = fread(text, 1, sizeof text - 1, f);
  fclose(f);
  text[n] = 0;
  line_no = 0;
  for (char* p = text; *p; ){
    char line[256];
    int k = 0;
    while (*p && *p != '\n'){ if (k < 254) line[k++] = *p; p++; }
    if (*p) p++;
    line[k++] = '\n';
    line[k] = 0;
    line_no++;
    run(line);
    if (nyou == 1 && !me()->dead && SLOT_OF(you[0].pos[0])){
      end_behind(argv[2], SLOT_OF(you[0].pos[0]));
      return 0;
    }
  }
  printf("tour: %d ticks\n", worlds[0].time);
  return 0;
}

/* Go the whole way; report each visit with -v, and whatever goes wrong. */
int main(int argc, char** argv){
  int done = 0, ticks = 0;
  if (argc == 5 && (!strcmp(argv[1], "-play") || !strcmp(argv[1], "-pass"))) return one_visit(argv);
  if (argc < 3){ printf("usage: tour ROUTE DIR [-v] | tour -play STATE SCRIPT DIR | tour -pass STATE LEVELS OUT\n"); return 2; }
  verbose = 0;
  int loud = argc > 3 && !strcmp(argv[3], "-v");
  if (stage_init(0)) return 1;
  read_route(argv[1]);
  for (int s = 0; s < SLOTS; s++) region_in[s] = -1;
  world_new();
  world_alone = 0;
  tools = 0;
  for (int i = 0; i < nvisits; i++){
    struct Visit* v = &visit[i];
    int before = failures;
    arrive(v);
    if (v->commands[0]) follow(v->commands, ';');
    else follow_script(argv[2], v);
    ticks += worlds[0].time;
    int solved = worlds[0].done != 0;
    done += solved;
    if (loud || failures != before) printf("tour: %s, in by %d: %s, %d ticks, tools %d, %d failures\n", region_list[v->region].name, v->in,
      solved ? "solved" : "through", worlds[0].time, tools, failures - before);
    if (v->out < 0) break;
    int slot = leave(v->out);
    if (!slot){
      printf("tour: %s: no way out by gate %d, at %.2f %.2f %.2f\n", region_list[v->region].name, v->out,
        metres(you[0].pos[0]), metres(you[0].pos[1]), metres(you[0].pos[2]));
      failures++;
      if (failures > 40) break;
      continue;
    }
    if (i + 1 < nvisits && region_in[slot] != visit[i+1].region){
      printf("tour: %s:%d leads to %s, not to %s\n", region_list[v->region].name, v->out, region_list[region_in[slot]].name, region_list[visit[i+1].region].name);
      failures++;
    }
  }
  printf("tour: %d visits, %d regions solved, %d minutes, %d failures\n", nvisits, done, ticks / 3600, failures);
  return failures != 0;
}
