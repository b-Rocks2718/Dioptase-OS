/* Bedside regression helpers. Only setup and the forced final events
 * edit play. The tour enters each arena through the actual bed menu.
 * Compare at the exact transition, before another tick changes st. */
#include "../../nightmare.h"
#include "../../chart.h"

static struct Saved before_sleep;
static struct Saved after_sleep;
static struct Chart old_sheet;
static int returned;
static int old_flames;
static int old_breath;

/* Find the first unexpected byte rather than hiding a mismatched field. */
static int identical(char* label, unsigned char* a, unsigned char* b, int bytes){
  for (int i = 0; i < bytes; ++i) if (a[i] != b[i]){
    printf("%s byte %d expected %d, found %d\n", label, i, a[i], b[i]);
    return 0;
  }
  return 1;
}

/* Compare all saved words and the map, including each region's counts. */
static int restored(int medals){
  if (g_harder || !returned) return 0;
  before_sleep.spare[NIGHT_WINS] = medals;
  return identical("progress", (unsigned char*)&before_sleep, (unsigned char*)&after_sleep, sizeof(struct Saved)) &&
    identical("chart", (unsigned char*)&old_sheet, (unsigned char*)&g_chart, sizeof(struct Chart));
}

/* Mark one known bed per row and all four real completion flags.
 * Finishes use the same callbacks as the last hit and the last reply. */
static void night_event(char* name){
  if (!g_harder && !strcmp(name, "setup")){
    st.own[REGION_MINE * 16 + 2] = 1;
    st.own[REGION_HALLS * 16 + 4] = 1;
    st.flags |= SAVED_SEA | SAVED_WOOD | SAVED_RING;
    for (int r = REGION_MINE; r <= REGION_HOUSE; ++r) st.spare[2 + r] = 2;
    st.crystals = 76;
    st.deaths = 7;
    st.spare[NIGHT_WINS] = 0;       /* test the other route independently */
    chart_count();
    return;
  }
  if (!g_harder && !strcmp(name, "remember")){
    before_sleep = st;
    old_sheet = g_chart;
    old_flames = pl.flames;
    old_breath = pl.breath;
    returned = 0;
    return;
  }
  if (g_harder){
    struct Beast* b = beast_find(BEAST_BIGDOG + st.region - REGION_MINE);
    if (!strcmp(name, "die")) game_die();
    else if (!strcmp(name, "fall")) game_fall();
    else if (b && !strcmp(name, "kill")) beast_kill(b);
    else if (b && !strcmp(name, "calm")) beast_calm(b);
    else goto bad;
    return;
  }
bad:
  printf("Invalid night event %s in region %d, rematch %d\n", name, st.region, g_harder);
  ++failures;
}

/* Sample the first waking beat, even inside a multi-beat command. */
static void night_return(void){
  after_sleep = st;
  returned = 1;
  if (pl.flames != old_flames || pl.breath != old_breath || pl.dead){
    printf("Woke with %d/%d quarters and %d/%d breath, death timer %d\n",
           pl.flames, old_flames, pl.breath, old_breath, pl.dead);
    ++failures;
  }
}
