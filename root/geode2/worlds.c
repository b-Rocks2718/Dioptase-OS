/* Which world's own code is asked: w_*.c each have some of these functions. */
#include "game.h"
#include "sand.h"

/* Per-world lifecycle and event hooks implemented in w_*.c:
 *   X_prepare runs during load before column/light tables exist to apply saved progress directly to VOX;
 *   X_begin resets per-world runtime state after marks, bodies, and things are loaded;
 *   X_tick advances world-specific logic once per game tick and X_draw appends per-world models and spots;
 *   X_heart handles activating the world's heart (granting its gift and waking region 0);
 *   X_use, X_lamp, X_call, X_noise, X_bell, X_body, X_root, X_water, X_current, X_changed, and X_leave
 *   handle world-specific interactions, events, and cleanup. */
void island_prepare(void);
void island_begin(void);
void island_tick(void);
void island_draw(struct Frame* f);
void island_use(struct Thing* t);
void underwood_begin(void);
void underwood_tick(void);
void underwood_draw(struct Frame* f);
void underwood_root(int x, int y, int z);
int underwood_root_longs(int x, int y, int z);
void underwood_heart(void);
void sea_prepare(void);
void sea_begin(void);
void sea_tick(void);
void sea_draw(struct Frame* f);
void sea_water(int x, int y, int z);
void sea_heart(void);
void drift_begin(void);
void drift_tick(void);
void drift_body(int which);
void drift_heart(void);
void works_changed(int x, int y, int z, int before);
void works_prepare(void);
void works_begin(void);
void works_tick(void);
void works_draw(struct Frame* f);
int drift_catches(int* x, int* y, int* z, int* yaw);
void works_current(int x, int y, int z);
void works_heart(void);
void nursery_begin(void);
void nursery_tick(void);
void nursery_heart(void);
void ember_begin(void);
void ember_tick(void);
void ember_heart(void);
void obsidian_begin(void);
void obsidian_tick(void);
void obsidian_heart(void);
void hush_begin(void);
void hush_leave(void);
void hush_tick(void);
void hush_draw(struct Frame* f);
void hush_lamp(struct Thing* lamp);
void hush_bell(int pitch, int x, int y, int z);
void hush_noise(int x, int y, int z, int loud);
void hush_call(void);
void hush_heart(void);
void hush_own_bell(void);
void hush_gift_tick(void);
void rind_begin(void);
void rind_tick(void);
void rind_draw(struct Frame* f);
void rind_heart(void);
void garden_prepare(void);
void garden_begin(void);
void garden_tick(void);
void garden_draw(struct Frame* f);
void garden_root(int x, int y, int z);
void meadow_prepare(void);
void meadow_begin(void);
void meadow_tick(void);
void meadow_draw(struct Frame* f);
void meadow_call(void);

/* Three stars in a lintel, with the middle one at x,y,z. During loading
 * the light and column tables do not exist yet. Later only the newly
 * woken star needs a light update. The saved sun bits own the sockets. */
static void sockets(int x, int y, int z, int dx, int dz, int region){
  for (int r = 1; r <= 3; ++r){
    int bx = x + (r - 2) * dx;
    int bz = z + (r - 2) * dz;
    if (!region) VOX(bx, y, bz) = (HERE->suns & (1 << r)) ? BLOCK_STAR : BLOCK_STAR_OUT;
    else if (r == region) set_passing(bx, y, bz, BLOCK_STAR);
  }
}

/* Region zero reconstructs all three sockets before the light pass.
 * All three Works doors wait for the same three inputs. */
void world_sun(int region){
  if (st.free) return;
  if (st.world == WORLD_UNDERWOOD) sockets(120, 33, 126, 1, 0, region);
  if (st.world == WORLD_STILL_SEA){
    /* The high stars face the landing. A second set marks the floodgate. */
    if (region) edit_begin();
    sockets(120, 43, 135, 1, 0, region);
    for (int j = -1; j <= 1; ++j){
      sockets(120 + j, 55, 133, 6, 0, region);
      if (j) sockets(120, 55 + j, 133, 6, 0, region);
    }
    if (region) edit_end();
  }
  if (st.world == WORLD_WORKS){
    /* Read the large cross-shaped stars from the other end of the yard. */
    if (region) edit_begin();
    for (int j = -1; j <= 1; ++j){
      sockets(120 + j, 42, 152, 6, 0, region);
      if (j) sockets(120, 42 + j, 152, 6, 0, region);
    }
    if (region) edit_end();
    sockets(90, 36, 120, 0, 1, region);
    sockets(150, 36, 120, 0, -1, region);
  }
  if (st.world == WORLD_HUSH){
    /* In the gates themselves, and gone with them (w_hush.c). */
    sockets(120, 39, 95, 2, 0, region);
    sockets(120, 39, 145, 2, 0, region);
  }
}

/* Reconstruct changes that can be derived from progress before lighting. */
void world_prepare(void){
  if (st.free) return;
  world_sun(0);
  if (st.world == WORLD_ISLAND){
    island_prepare();
    garden_prepare();
  }
  if (st.world == WORLD_WORKS) works_prepare();
  if (st.world == WORLD_STILL_SEA) sea_prepare();
  if (st.world == WORLD_MEADOW) meadow_prepare();
}

void world_begin(void){
  if (st.free){
    hush_leave();
    return;
  }
  if (st.world == WORLD_ISLAND){
    island_begin();
    garden_begin();
  }
  if (st.world == WORLD_WORKS) works_begin();
  if (st.world == WORLD_UNDERWOOD) underwood_begin();
  if (st.world == WORLD_STILL_SEA) sea_begin();
  if (st.world == WORLD_DRIFT) drift_begin();
  if (st.world == WORLD_NURSERY) nursery_begin();
  if (st.world == WORLD_EMBER) ember_begin();
  if (st.world == WORLD_OBSIDIAN) obsidian_begin();
  if (st.world == WORLD_RIND) rind_begin();
  if (st.world == WORLD_MEADOW) meadow_begin();
  if (st.world == WORLD_HUSH) hush_begin();
  else hush_leave();
  boat_begin();
}

void world_tick(void){
  if (st.free){
    if (st.gifts & GIFT_BELL) hush_gift_tick();
    return;
  }
  if (st.world == WORLD_ISLAND){
    island_tick();
    garden_tick();
  }
  if (st.world == WORLD_WORKS) works_tick();
  if (st.world == WORLD_UNDERWOOD) underwood_tick();
  if (st.world == WORLD_STILL_SEA) sea_tick();
  if (st.world == WORLD_DRIFT) drift_tick();
  if (st.world == WORLD_NURSERY) nursery_tick();
  if (st.world == WORLD_EMBER) ember_tick();
  if (st.world == WORLD_OBSIDIAN) obsidian_tick();
  if (st.world == WORLD_RIND) rind_tick();
  if (st.world == WORLD_MEADOW) meadow_tick();
  if (st.world == WORLD_HUSH) hush_tick();
  if (st.gifts & GIFT_BELL) hush_gift_tick();
  boat_tick();
}

void world_draw(struct Frame* f){
  if (st.free) return;
  if (st.world == WORLD_ISLAND){
    island_draw(f);
    garden_draw(f);
  }
  if (st.world == WORLD_WORKS) works_draw(f);
  if (st.world == WORLD_UNDERWOOD) underwood_draw(f);
  if (st.world == WORLD_STILL_SEA) sea_draw(f);
  if (st.world == WORLD_RIND) rind_draw(f);
  if (st.world == WORLD_MEADOW) meadow_draw(f);
  if (st.world == WORLD_HUSH) hush_draw(f);
  boat_draw(f);
}

void world_root(int x, int y, int z){
  if (sand_on) return;
  if (st.free) free_root(x, y, z);
  else if (st.world == WORLD_UNDERWOOD) underwood_root(x, y, z);
  else if (st.world == WORLD_ISLAND) garden_root(x, y, z);
}

int world_root_longs(int x, int y, int z){ return st.world == WORLD_UNDERWOOD && !st.free && underwood_root_longs(x, y, z); }

void world_water(int x, int y, int z){
  if (st.world == WORLD_STILL_SEA) sea_water(x, y, z);
}

/* Forward a changed cell while its old material is still known. */
void world_changed(int x, int y, int z, int before){
  if (st.world == WORLD_WORKS) works_changed(x, y, z, before);
}

void world_current(int x, int y, int z){
  if (st.world == WORLD_WORKS) works_current(x, y, z);
}

int world_catches(int* x, int* y, int* z, int* yaw){ return st.world == WORLD_DRIFT && !st.free && drift_catches(x, y, z, yaw); }

void world_bell(int pitch, int x, int y, int z){
  if (sand_on) return;
  if (st.free) free_bell(pitch, x, y, z);
  else if (st.world == WORLD_HUSH) hush_bell(pitch, x, y, z);
}

void world_body(int which){
  if (st.world == WORLD_DRIFT) drift_body(which);
}

void world_lamp(struct Thing* lamp){
  if (st.world == WORLD_HUSH) hush_lamp(lamp);
  if (lamp->number < 0) return;
}

void world_use(struct Thing* t){
  if (t->kind != THING_SIGNAL) return;
  if (st.world == WORLD_ISLAND) island_use(t);
  boat_use(t);
}

void world_noise(int x, int y, int z, int loud){
  if (st.world == WORLD_HUSH) hush_noise(x, y, z, loud);
}

void world_call(void){
  if (st.world == WORLD_ISLAND && !st.free && island_call()) return;
  if (st.gifts & GIFT_BELL) hush_own_bell();
  else if (st.world == WORLD_HUSH) hush_call();
  if (st.world == WORLD_MEADOW) meadow_call();
}

void world_heart(void){
  if (st.world == WORLD_WORKS) works_heart();
  if (st.world == WORLD_UNDERWOOD) underwood_heart();
  if (st.world == WORLD_STILL_SEA) sea_heart();
  if (st.world == WORLD_DRIFT) drift_heart();
  if (st.world == WORLD_NURSERY) nursery_heart();
  if (st.world == WORLD_EMBER) ember_heart();
  if (st.world == WORLD_OBSIDIAN) obsidian_heart();
  if (st.world == WORLD_RIND) rind_heart();
  if (st.world == WORLD_HUSH) hush_heart();
}
