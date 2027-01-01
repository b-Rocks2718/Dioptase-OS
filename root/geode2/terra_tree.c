/* The shapes of trees, great mushrooms, rocks and crystals (terra_in.h).
 *
 * No two are the same: each throws its dice for how high it is, where its limbs go and what
 * hangs on them. A crown is several lumps of leaves at the ends of real limbs, with sky between
 * them, never one ball. The dice are thrown in the same order whether anything of the tree is
 * on the canvas or not, for its neighbours' tiles draw the same tree. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

/* A place so far from another in a direction, rounded. */
static int out_x(int X, int angle, int far){ return X + ((fx_cos(angle) >> 8) * far + 128 >> 8); }
static int out_z(int Z, int angle, int far){ return Z + ((fx_sin(angle) >> 8) * far + 128 >> 8); }

/* Roots that come out of a trunk: a block or two high beside it, lower further out. */
static void roots(int X, int y, int Z, int wide, int far, int type){
  int turn = roll(1024);
  for (int i = 0; i < 4 + wide / 2; ++i){
    int a = turn + i * 4096 / (4 + wide / 2) + roll(300);
    int len = 1 + wide / 2 + roll(far);
    for (int d = 1; d <= len; ++d){
      int rx = out_x(X + wide / 2, a, d + wide / 2);
      int rz = out_z(Z + wide / 2, a, d + wide / 2);
      if (!draws_near(rx, rz, 0)) continue;
      int g = ground_at(rx, rz);
      if (fx_abs(g - y) > 3 || wet_at(rx, rz)) break;
      for (int k = 0; k < (len - d) / 2 + 1; ++k) draw_wood(rx, g + k, rz, type);
    }
  }
}

void tree_broad(int X, int y, int Z, int size, int leaf){
  int high = size == 0 ? 4 + roll(3) : size == 1 ? 7 + roll(5) : 15 + roll(5);      /* to where it forks */
  int wide = size == 0 ? 1 : size == 1 ? (high > 9 ? 2 : 1) : 3;
  int limbs = size == 0 ? 2 + roll(2) : size == 1 ? 3 + roll(3) : 6 + roll(3);
  int turn = roll(4096);
  int mid = wide / 2;
  if (size == 1) roots(X, y, Z, wide, 2, BLOCK_LOG);
  if (size == 2) roots(X, y, Z, wide, 5, BLOCK_LOG);
  draw_trunk(X, y, Z, high, wide, BLOCK_LOG);
  for (int i = 0; i < limbs; ++i){
    int a = turn + i * 4096 / limbs + roll(500);
    int far = size == 0 ? 1 + roll(2) : size == 1 ? 2 + roll(3) : 4 + roll(4);
    int from = high - 1 - roll(size == 2 ? 6 : 2);
    int to = high + (size == 2 ? roll(6) - 1 : roll(4) - 1);
    int r = size == 0 ? 2 : size == 1 ? 2 + roll(2) : 3 + roll(2);
    int up = size == 0 ? 1 + roll(2) : 2 + roll(2);
    int lx = out_x(X + mid, a, far);
    int lz = out_z(Z + mid, a, far);
    draw_limb(X + mid, y + from, Z + mid, lx, y + to, lz, BLOCK_LOG);
    draw_clump(lx, y + to + 1, lz, r, up, 1, leaf);
  }
  /* The top. */
  int r = size == 0 ? 2 : size == 1 ? 3 : 4;
  int up = high + (size == 2 ? 6 : 3);
  draw_limb(X + mid, y + high, Z + mid, X + mid, y + up - 1, Z + mid, BLOCK_LOG);
  draw_clump(X + mid, y + up, Z + mid, r, size == 0 ? 2 : 3, 2, leaf);
}

void tree_pine(int X, int y, int Z, int size){
  int high = size == 0 ? 6 + roll(4) : size == 1 ? 11 + roll(6) : 19 + roll(8);
  int wide = size == 2 ? 2 : 1;
  int bare = 1 + roll(size + 2) + (size == 2 ? 2 : 0);
  int most = size == 0 ? 2 : size == 1 ? 3 : 4;
  int step = size == 0 ? 2 : 3;      /* layers from one row of branches to the next */
  draw_trunk(X, y, Z, wide == 2 ? high - 8 : high - 1, wide, BLOCK_PINE_LOG);
  if (wide == 2) draw_trunk(X, y + high - 8, Z, 7, 1, BLOCK_PINE_LOG);
  if (size == 2) roots(X, y, Z, wide, 2, BLOCK_PINE_LOG);
  int crown = high - bare;
  if (draws_near(X, Z, most + 2)) for (int k = 0; k < crown; ++k){
    /* Each row of branches is wide below and draws in towards the next one. */
    int r = (most * 2 * (crown - k) + crown) / (crown * 2) - (k % step == step - 1 ? 1 : 0) + (k % step == 0 && k + step < crown ? 1 : 0);
    if (r > most) r = most;
    if (r <= 0) draw_leaf(X, y + bare + k, Z, BLOCK_PINE);
    else draw_disc(X, y + bare + k, Z, r, BLOCK_PINE);
    if (wide == 2 && r > 0) draw_disc(X + 1, y + bare + k, Z + 1, r > 1 ? r - 1 : r, BLOCK_PINE);
  }
  draw_leaf(X, y + high, Z, BLOCK_PINE);
  draw_leaf(X, y + high + 1, Z, BLOCK_PINE);
}

void tree_pale(int X, int y, int Z, int size){
  /* The trunk leans, and then thinks better of it. */
  int a = roll(4096);
  int first = 3 + size + roll(2);
  int lean = 1 + roll(2) + (size > 1);
  int kx = out_x(X, a, lean);
  int kz = out_z(Z, a, lean);
  if (size > 1) draw_trunk(X, y, Z, first, 2, BLOCK_PALEWOOD);
  else draw_trunk(X, y, Z, 2, 1, BLOCK_PALEWOOD);
  if (size) roots(X, y, Z, size > 1 ? 2 : 1, 2, BLOCK_PALEWOOD);
  draw_limb(X, y + 1, Z, kx, y + first, kz, BLOCK_PALEWOOD);
  int limbs = 2 + size + roll(2);
  int turn = roll(4096);
  for (int i = 0; i < limbs; ++i){
    int b = turn + i * 4096 / limbs + roll(600);
    int far = 2 + size + roll(2);
    int to = first + 1 + size + roll(3);
    int lx = out_x(kx, b, far);
    int lz = out_z(kz, b, far);
    int r = 2 + size / 2 + roll(2);
    draw_limb(kx, y + first, kz, lx, y + to, lz, BLOCK_PALEWOOD);
    draw_clump(lx, y + to + 1, lz, r, 1 + (r > 3), 1, BLOCK_BLOSSOM);
    /* A few strings of blossom hang from the rim. */
    for (int k = 0; k < 3; ++k){
      int c = b - 700 + roll(1400);
      int len = 1 + roll(3);
      draw_run(out_x(lx, c, r - 1), out_z(lz, c, r - 1), y + to - len, y + to + 2, BLOCK_BLOSSOM);
    }
  }
  draw_limb(kx, y + first, kz, kx, y + first + 2 + size, kz, BLOCK_PALEWOOD);
  draw_clump(kx, y + first + 3 + size, kz, 2 + size, 2, 1, BLOCK_BLOSSOM);
}

void tree_amber(int X, int y, int Z, int size){
  /* A short trunk that forks into tables of leaves at different heights. */
  int high = 2 + size + roll(3);
  int limbs = 2 + roll(2) + (size > 1);
  int turn = roll(4096);
  draw_trunk(X, y, Z, high, size > 1 ? 2 : 1, BLOCK_AMBER_LOG);
  for (int i = 0; i < limbs; ++i){
    int a = turn + i * 4096 / limbs + roll(600);
    int far = 2 + size + roll(2);
    int up = high + 2 + roll(2 + size) + (i == 0 ? 1 : 0);
    int lx = out_x(X, a, far);
    int lz = out_z(Z, a, far);
    draw_limb(X, y + high - 1, Z, lx, y + up - 1, lz, BLOCK_AMBER_LOG);
    draw_clump(lx, y + up, lz, 2 + (size + 1) / 2 + roll(2), 1, 0, BLOCK_AMBER_LEAVES);
  }
}

/* A cap: a dome or a wide hat, thick enough to have no holes, with a pale rim below. */
static void cap(int X, int y, int Z, int r, int up, int type){
  if (!draws_near(X, Z, r)) return;
  int most = r * r + r - 1;
  for (int z = -r; z <= r; ++z) for (int x = -r; x <= r; ++x){
    int d = x * x + z * z;
    if (d > most) continue;
    int top = up - up * d / most;
    int low = d > most * 2 / 3 ? -1 : 0;
    draw_run(X + x, Z + z, y + fx_min(low, top), y + top + 1, type);
    if (d < most / 2 && r > 2) draw_run(X + x, Z + z, y - 1, y, BLOCK_CAP_PALE);
  }
}

void tree_cap(int X, int y, int Z, int size){
  static short colours[4] = {BLOCK_CAP_BLUE, BLOCK_CAP_RED, BLOCK_CAP_BLUE, BLOCK_CAP_PALE};
  int type = colours[roll(4)];
  int form = roll(3);                /* a dome, a hat, a bell */
  int high = size == 0 ? 3 + roll(3) : size == 1 ? 6 + roll(5) : 13 + roll(8);
  int wide = size == 0 ? 1 : size == 1 ? 1 + (high > 8) : 3;
  int r = size == 0 ? 2 : size == 1 ? 3 + roll(2) : 6 + roll(3);
  int up = form == 0 ? r * 2 / 3 : form == 1 ? 1 + r / 4 : r + 1;
  int a = roll(4096);
  int lean = size == 2 ? 0 : roll(3);
  if (form == 2 && r > 3) r -= 1;
  int lx = out_x(X, a, lean);
  int lz = out_z(Z, a, lean);
  if (lean) draw_limb(X, y, Z, lx, y + high, lz, BLOCK_STEM);
  else draw_trunk(X, y, Z, high, wide, BLOCK_STEM);
  if (size == 2){
    /* The foot is thicker, and half way up there is a collar. */
    for (int k = 0; k < 3; ++k) draw_clump(X + 1, ground_at(X + 1, Z + 1) + k - 1, Z + 1, 3 - k / 2, 1, 1, BLOCK_STEM);
    cap(X + 1, y + high * 3 / 5, Z + 1, 3, 0, BLOCK_CAP_PALE);
    lx = X + 1;
    lz = Z + 1;
  }
  cap(lx, y + high, lz, r, up, type);
  if (size == 2) for (int i = 0; i < 6; ++i){
    /* Lights under the hat. */
    int b = roll(4096);
    int far = 1 + roll(r / 2);
    draw_leaf(out_x(lx, b, far), y + high - 2, out_z(lz, b, far), BLOCK_GLOWCAP);
  }
  if (size > 0 && roll(3) == 0){
    int cx = X + 3 + roll(2);
    int cz = Z + 2 - roll(5);
    tree_cap(cx, ground_at(cx, cz), cz, 0);
  }
}

void tree_willow(int X, int y, int Z){
  int high = 5 + roll(3);
  int a = roll(4096);
  int lx = out_x(X, a, 1);
  int lz = out_z(Z, a, 1);
  roots(X, y, Z, 2, 3, BLOCK_BOG_LOG);
  draw_trunk(X, y, Z, high - 1, 2, BLOCK_BOG_LOG);
  draw_limb(X, y + high - 2, Z, lx, y + high, lz, BLOCK_BOG_LOG);
  for (int i = 0; i < 4; ++i){
    int b = a + i * 1024 + roll(500);
    int far = 2 + roll(2);
    int r = 3;
    int cx = out_x(lx, b, far);
    int cz = out_z(lz, b, far);
    int cy = y + high + roll(2);
    draw_limb(lx, y + high, lz, cx, cy, cz, BLOCK_BOG_LOG);
    draw_clump(cx, cy + 1, cz, r, 2, 1, BLOCK_WILLOW);
    /* Curtains, down to a hand over the ground. */
    for (int k = 0; k < 9; ++k){
      int c = b - 1100 + k * 260;
      int len = 2 + roll(high - 1);
      int wx = out_x(cx, c, r);
      int wz = out_z(cz, c, r);
      draw_run(wx, wz, fx_max(cy - len, y + 1), cy + 2, BLOCK_WILLOW);
    }
  }
}

void tree_dead(int X, int y, int Z, int high, int type){
  int a = roll(4096);
  draw_trunk(X, y, Z, high, high > 9 ? 2 : 1, type);
  for (int i = 0; i < 2 + high / 4; ++i){
    int from = high / 3 + roll(high * 2 / 3);
    int far = 1 + roll(1 + high / 4);
    a += 1200 + roll(700);
    draw_limb(X, y + from, Z, out_x(X, a, far), y + from + 1 + roll(2), out_z(Z, a, far), type);
  }
}

void tree_palm(int X, int y, int Z){
  int high = 6 + roll(4);
  int a = roll(4096);
  int far = 1 + roll(3);
  int lx = out_x(X, a, far);
  int lz = out_z(Z, a, far);
  draw_trunk(X, y, Z, 2, 1, BLOCK_AMBER_LOG);
  draw_limb(X, y + 1, Z, out_x(X, a, far / 2), y + high / 2, out_z(Z, a, far / 2), BLOCK_AMBER_LOG);
  draw_limb(out_x(X, a, far / 2), y + high / 2, out_z(Z, a, far / 2), lx, y + high, lz, BLOCK_AMBER_LOG);
  draw_leaf(lx, y + high + 1, lz, BLOCK_LEAVES);
  for (int i = 0; i < 7; ++i){
    int b = a + i * 585 + roll(200);
    int len = 3 + roll(2);
    for (int d = 1; d <= len; ++d) draw_run(out_x(lx, b, d), out_z(lz, b, d), y + high + 1 - (d > 2 ? d - 2 : 0), y + high + 2 - (d > 3 ? d - 3 : 0), BLOCK_LEAVES);
  }
}

void tree_fallen(int X, int y, int Z, int type){
  int along = roll(2);
  int len = 4 + roll(5);
  for (int i = 0; i < len; ++i) if (fx_abs(ground_at(X + (along ? i : 0), Z + (along ? 0 : i)) - y) > 1) return;
  for (int i = 0; i < len; ++i) draw_wood(X + (along ? i : 0), y, Z + (along ? 0 : i), type);
  /* Something grows on it. */
  draw_leaf(X + (along ? len / 2 : 0), y + 1, Z + (along ? 0 : len / 2), BLOCK_MOSS);
}

void rock_boulder(int X, int y, int Z, int r, int type){
  int stretch = roll(2);
  draw_clump(X, y, Z, r, r - 1 + roll(2), 2, type);
  draw_clump(X + (stretch ? r - 1 : 1), y - 1, Z + (stretch ? 1 : r - 1), r > 2 ? r - 1 : r, r - 1, 2, type);
  /* In three of five a seam comes to light that goes right through it, coal or copper: so somebody
   * who only walks about sees what there is to be dug for. */
  if (roll(5) < 2) return;
  int a = roll(4096);
  int ore = roll(5) < 2 ? BLOCK_COAL_ORE : BLOCK_COPPER_ORE;
  for (int t = -r - 1; t <= r + 1; ++t) for (int j = 0; j < 2; ++j)
    draw_ore(X + (fx_cos(a) * t >> FIX_SHIFT), y - 1 + (t + r + 1) / 2 + j, Z + (fx_sin(a) * t >> FIX_SHIFT), ore);
}

/* A spike of rock, ice or crystal that leans, thin at the top, with a skirt of `foot`. */
void rock_spike(int X, int y, int Z, int high, int r, int lean, int type, int foot){
  int a = roll(4096);
  int cos = fx_cos(a) >> 8;
  int sin = fx_sin(a) >> 8;
  if (!draws_near(X, Z, r + (high * lean >> 8) + 2)) return;
  int start = ground_at(X, Z) == y ? y - 3 - r * lean / 100 : y;
  int was_x = X;
  int was_z = Z;
  for (int k = start; k < y + high; ++k){
    int up = k - y;
    int part = fx_max(up, 0) * 256 / high;
    int out = up * lean >> 8;
    int cx = X + (cos * out + 128 >> 8);
    int cz = Z + (sin * out + 128 >> 8);
    /* Straight for long, then a point. */
    int w = part < 150 ? r * 4 : r * 4 * (256 - part) / 106;           /* quarters */
    int m = (w + 1) >> 2;
    for (int z = -m; z <= m; ++z) for (int x = -m; x <= m; ++x){
      int d = fx_max(fx_abs(x), fx_abs(z)) * 3 + fx_min(fx_abs(x), fx_abs(z)) * 2;     /* eight-sided */
      if (d * 4 <= w * 3 + 6) draw_leaf(cx + x, k, cz + z, type);
    }
    /* Where it moves aside it stays in one piece. */
    if (k > start && (cx != was_x || cz != was_z)){
      draw_leaf(was_x, k, was_z, type);
      draw_leaf(cx, k, was_z, type);
    }
    was_x = cx;
    was_z = cz;
  }
  if (foot) for (int i = 0; i < 3; ++i){
    int b = roll(4096);
    int sx = out_x(X, b, r + 1);
    int sz = out_z(Z, b, r + 1);
    int up = 2 + roll(high / 4 + 1);
    draw_run(sx, sz, ground_at(sx, sz), ground_at(sx, sz) + up, foot);
    draw_run(sx + 1, sz, ground_at(sx + 1, sz), ground_at(sx + 1, sz) + up / 2, foot);
  }
}

int terra_tree(int kind, unsigned dice, int* out, int most){
  int size = (dice >> 9 & 7) == 0 ? 0 : 1;
  draw_on_box();
  roll_from(dice * 2654435761u ^ 0x5BD1E995u);
  if (kind == TREE_PINE) tree_pine(0, 0, 0, size);
  else if (kind == TREE_PALE) tree_pale(0, 0, 0, size);
  else if (kind == TREE_AMBER) tree_amber(0, 0, 0, size);
  else if (kind == TREE_CAP) tree_cap(0, 0, 0, size);
  else tree_broad(0, 0, 0, size, (dice >> 13 & 15) == 0 ? BLOCK_RED_LEAVES : (dice >> 13 & 15) < 3 ? BLOCK_AMBER_LEAVES : BLOCK_LEAVES);
  return draw_list(out, most);
}
