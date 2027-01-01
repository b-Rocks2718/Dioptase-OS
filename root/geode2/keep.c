/* What somebody has changed in the endless world (keep.h).
 *
 * The land is made anew whenever one comes by; only what is otherwise is kept. For each tile
 * that is a list of runs, blocks of one kind upwards in a column, a word each and sorted, so
 * that a place is found by halving. A dug-out hall or a wall costs a word for every column
 * then, and even a tile in which nothing is as it was seldom takes more than ten KiB.
 *
 * Lists and notes lie in one stretch of memory, in blocks of 16, 32, 64 ... words. A list
 * that has outgrown its block moves to one twice as large, and the old one goes to those that
 * are free. All of this belongs to the main process alone. */
#include "game.h"
#include "sand.h"
#include "plat.h"
#include "body.h"

#define KEEP_BYTES 8388608
#define KEEP_ROOM 2097152            /* words of it */
static unsigned* room;
static int room_used;
#define SIZES 14                     /* 16 .. 131072 words */
static int free_block[SIZES];        /* the first free one of each size: its place + 1; the next is in its first word */

struct Kept {
  int realm;
  int tx;
  int tz;
  int count;                         /* runs */
  int at;                            /* in `room` */
  int size;                          /* of its block, 16 << size words */
  int next;                          /* the next in the same chain + 1 */
  int stale;                         /* 0, or one of these: */
};
#define STALE 1                      /* it is otherwise in the file */
#define WRITTEN 2                    /* the save that is under way has it */
#define LATER 3                      /* it has changed since that save began, which has it as it was */
#define RUNS_MOST 115200             /* of a tile: every block another one than that below it */
#define KEPT_MAX 8192
static struct Kept* tiles;
static int tile_count;
#define CHAINS 1024
static short tile_chain[CHAINS];     /* number + 1 */
/* Notes: next + 1, X, Z, y | kind << 8 | realm << 16 | count << 24, and NOTE_STALE if the file
 * does not know it, NOTE_WRITTEN if this save has it, both if it has changed since this save began;
 * then the words. One without words says that there is none any more. */
#define NOTE_HEAD 4
#define NOTE_STALE 0x80000000
#define NOTE_WRITTEN 0x40000000
#define NOTE_COUNT(w) ((int)((w) >> 24 & 63))
static int note_chain[CHAINS];       /* place in `room` + 1 */
static int realm;

static int chain_of(int a, int b, int c){
  unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u + (unsigned)c * 2246822519u;
  return (int)((h ^ h >> 15) * 2654435761u >> 22);
}

/* The size that holds so many words. */
static int size_for(int words){
  int size = 0;
  while (16 << size < words) size += 1;
  return size;
}

/* A block of a size: its place, or -1 if there is no room left. */
static int block_new(int size){
  if (size >= SIZES) return -1;
  int at = free_block[size] - 1;
  if (at >= 0){
    free_block[size] = (int)room[at];
    return at;
  }
  if (room_used + (16 << size) > KEEP_ROOM) return -1;
  at = room_used;
  room_used += 16 << size;
  return at;
}

static void block_free(int at, int size){
  room[at] = (unsigned)free_block[size];
  free_block[size] = at + 1;
}

/* Forget everything. */
static int clear(void){
  if (!room){
    room = (unsigned*)plat_alloc(KEEP_BYTES);
    tiles = (struct Kept*)plat_alloc(KEPT_MAX * sizeof(struct Kept));
    if (!room || !tiles) return -1;
  }
  room_used = 0;
  tile_count = 0;
  for (int i = 0; i < SIZES; ++i) free_block[i] = 0;
  for (int i = 0; i < CHAINS; ++i){
    tile_chain[i] = 0;
    note_chain[i] = 0;
  }
  return 0;
}

/* What is kept of a tile, or NULL. */
static struct Kept* kept_of(int tx, int tz){
  for (int i = tile_chain[chain_of(tx, tz, realm)] - 1; i >= 0; i = tiles[i].next - 1){
    struct Kept* k = &tiles[i];
    if (k->tx == tx && k->tz == tz && k->realm == realm) return k;
  }
  return NULL;
}

/* The same, begun if there is nothing yet; NULL if there is no room. */
static struct Kept* kept_new(int tx, int tz){
  struct Kept* k = kept_of(tx, tz);
  if (k) return k;
  int at = tile_count < KEPT_MAX ? block_new(0) : -1;
  if (at < 0) return NULL;
  int chain = chain_of(tx, tz, realm);
  k = &tiles[tile_count];
  tile_count += 1;
  k->realm = realm;
  k->tx = tx;
  k->tz = tz;
  k->count = 0;
  k->at = at;
  k->size = 0;
  k->stale = 0;
  k->next = tile_chain[chain];
  tile_chain[chain] = (short)tile_count;
  return k;
}

/* The number of the first run of a list that is not before `key`. */
static int first_from(struct Kept* k, unsigned key){
  int low = 0;
  int high = k->count;
  while (low < high){
    int middle = (low + high) >> 1;
    if (room[k->at + middle] < key) low = middle + 1;
    else high = middle;
  }
  return low;
}

#define COLUMN_KEY(cx, cz) ((unsigned)(cz) << 27 | (unsigned)(cx) << 22)

/* The run that a place is in: its number, or -1. */
static int run_at(struct Kept* k, unsigned key, int y){
  int i = first_from(k, key | (unsigned)(y + 1) << 15) - 1;
  if (i < 0) return -1;
  unsigned e = room[k->at + i];
  return e >> 22 == key >> 22 && y < KEPT_Y(e) + KEPT_COUNT(e) ? i : -1;
}

static void tile_first(struct Kept* k);
static void note_first(unsigned* n);
static int saving;                   /* 0 nothing, else SAVE_* + 1 */

void keep_put(int X, int y, int Z, int type){
  int tx = TILE_OF(X);
  int tz = TILE_OF(Z);
  static short column[WORLD_H];
  static unsigned runs[WORLD_H];
  struct Kept* k = kept_new(tx, tz);
  if (!k) return;
  unsigned key = COLUMN_KEY(X - tx * TILE_CELLS, Z - tz * TILE_CELLS);
  int i = run_at(k, key, y);
  if (i >= 0 && KEPT_TYPE(room[k->at + i]) == type) return;
  if (saving) tile_first(k);
  else k->stale = STALE;
  /* The runs of this column [from, to) taken apart, and put together again. */
  int from = first_from(k, key);
  int to = from;
  for (i = 0; i < WORLD_H; ++i) column[i] = -1;
  for (; to < k->count && room[k->at + to] >> 22 == key >> 22; ++to){
    unsigned e = room[k->at + to];
    int end = KEPT_Y(e) + KEPT_COUNT(e);
    for (i = KEPT_Y(e); i < end; ++i) column[i] = (short)KEPT_TYPE(e);
  }
  column[y] = (short)type;
  int n = 0;
  for (i = 0; i < WORLD_H; ++i){
    int begin = i;
    if (column[i] < 0) continue;
    while (i + 1 < WORLD_H && column[i + 1] == column[begin]) i += 1;
    runs[n++] = key | (unsigned)begin << 15 | (unsigned)(i - begin) << 8 | (unsigned)column[begin];
  }
  int grows = n - (to - from);
  if (k->count + grows > 16 << k->size){
    int at = block_new(k->size + 1);
    if (at < 0) return;
    copy_words(room + at, room + k->at, (unsigned)k->count);
    block_free(k->at, k->size);
    k->at = at;
    k->size += 1;
  }
  unsigned* list = room + k->at;
  if (grows > 0) for (i = k->count - 1; i >= to; --i) list[i + grows] = list[i];
  if (grows < 0) for (i = to; i < k->count; ++i) list[i + grows] = list[i];
  for (i = 0; i < n; ++i) list[from + i] = runs[i];
  k->count += grows;
}

int keep_made(int X, int y, int Z){
  int tx = TILE_OF(X);
  int tz = TILE_OF(Z);
  struct Kept* k = kept_of(tx, tz);
  return k && run_at(k, COLUMN_KEY(X - tx * TILE_CELLS, Z - tz * TILE_CELLS), y) >= 0;
}

unsigned* keep_tile(int tx, int tz, int* count){
  struct Kept* k = kept_of(tx, tz);
  *count = k ? k->count : 0;
  return k ? room + k->at : NULL;
}

/* ---- lists ----
 *
 * Words that belong to a realm and to no tile lie in the same store, as the tiles of a realm that
 * there is not. */
#define LISTS 8                      /* the number of a realm and this: its lists */

unsigned* keep_list(int n, int* count){
  realm += LISTS;
  unsigned* words = keep_tile(n, 0, count);
  realm -= LISTS;
  return words;
}

unsigned* keep_list_new(int n, int count){
  realm += LISTS;
  struct Kept* k = kept_new(n, 0);
  realm -= LISTS;
  int size = size_for(count);
  if (!k) return NULL;
  if (saving) tile_first(k);
  else k->stale = STALE;
  if (size != k->size){
    int at = block_new(size);
    if (at >= 0){
      block_free(k->at, k->size);
      k->at = at;
      k->size = size;
    } else if (size > k->size) return NULL;
  }
  k->count = count;
  return room + k->at;
}

/* ---- notes ---- */

/* Where the word is that leads to the note of a kind at a place: its place in `room` + 1 is
 * in it, or 0 if there is none. */
static int* note_link(int X, int y, int Z, int kind){
  int* link = &note_chain[chain_of(X, Z, y | kind << 8)];
  while (*link){
    unsigned* n = room + *link - 1;
    if ((int)n[1] == X && (int)n[2] == Z && (n[3] & 0xFFFFFF) == (unsigned)(y | kind << 8 | realm << 16)) break;
    link = (int*)n;
  }
  return link;
}

int keep_note(int X, int y, int Z, int kind, unsigned* words, int count){
  int* link = note_link(X, y, Z, kind);
  if (*link){
    /* It goes, and comes again if there is something to say. */
    int at = *link - 1;
    if (saving) note_first(room + at);
    int size = size_for(NOTE_HEAD + NOTE_COUNT(room[at + 3]));
    *link = (int)room[at];
    block_free(at, size);
  } else if (!count) return 0;
  int at = block_new(size_for(NOTE_HEAD + count));
  if (at < 0) return -1;
  int chain = chain_of(X, Z, y | kind << 8);
  room[at] = (unsigned)note_chain[chain];
  room[at + 1] = (unsigned)X;
  room[at + 2] = (unsigned)Z;
  room[at + 3] = (unsigned)(y | kind << 8 | realm << 16) | (unsigned)count << 24 | NOTE_STALE | (saving ? NOTE_WRITTEN : 0);
  for (int i = 0; i < count; ++i) room[at + NOTE_HEAD + i] = words[i];
  note_chain[chain] = at + 1;
  return 0;
}

int keep_noted(int X, int y, int Z, int kind, unsigned* words){
  int* link = note_link(X, y, Z, kind);
  if (!*link) return 0;
  unsigned* n = room + *link - 1;
  int count = NOTE_COUNT(n[3]);
  for (int i = 0; i < count; ++i) words[i] = n[NOTE_HEAD + i];
  return count;
}

/* ---- the file ----
 *
 * A saved world is one file that only grows: every save writes behind what is there the
 * tiles and notes that have changed since the last one, and then a record that says that the
 * save is whole. Whoever reads it takes nothing after the last such record, so a save that has
 * been cut off, wherever that was, leaves the world as it was before. A record that comes later
 * takes the place of an earlier one.
 *
 * When more than half of the file is out of date, all of it is written into a second file
 * with a higher number, and only when that is whole does the next save go on there. The two
 * take turns. (The system cannot give a file another name.)
 *
 * A save is written a little at a time, so that the game goes on meanwhile: the machine takes
 * six milliseconds for 4 KiB. All of it is of the tick in which it began, or a block somebody digs
 * a moment later would be neither in the pack that is saved nor in the ground: so what this save has
 * still to write is written before it changes (tile_first, note_first).
 *
 * When it is whole, one of two places in the file's head is written with where it ends. That is
 * only a hint, so that nobody has to read all of the file twice to find that out: reading checks
 * every record, and takes the last whole save before the first one that is damaged. */
#define FILE_MAGIC 0x3150454B        /* "KEP1" */
#define FILE_HEAD 24                 /* bytes: that, which writing of the world it is, twice an end and a sum */
#define HEAD_WORDS 6
#define RECORD_TILE 0x4C495401
#define RECORD_NOTE 0x45544F02
#define RECORD_SHIPS 0x50494803
#define RECORD_STATE 0x54415404
#define RECORD_WHOLE 0x4C485705
#define RECORD_HEAD 7                /* words: kind, three that say what of, how many words, sum of those, sum of these */
#define PART_WORDS 1024              /* what goes into the file at a time */
#define TICK_WORDS 1024              /* and in every second tick */
#define SPARE_WORDS 32768            /* so much out of date is never worth a new file */

static char file_name[] = "/geode2/keep0.dat";
static int file;                     /* + 1; 0: none is open */
static int second;                   /* 1: it is the one that ends in .new */
static int writing;                  /* which writing it is */
static int end;                      /* bytes in it up to the last whole save */
static int saved_slot;
static int old_file;                 /* the other one, as long as the new one is not whole */
static int old_end;
static int old_writing;
static int failed;                   /* 1: the last save did not come to its end */

/* What is being saved. */
#define SAVE_STATE 1
#define SAVE_TILES 2
#define SAVE_NOTES 3
#define SAVE_SHIPS 4
#define SAVE_WHOLE 5
static int save_all;                 /* 1: into a new file */
static int save_at;                  /* how far this part of it has come */
static int save_to;                  /* byte of the file */
static int hints;                    /* which of the two is next */
static unsigned part[PART_WORDS];
static int part_words;
static int left_words;               /* that this tick may write */
static unsigned running;             /* the sum of all that this save has written */
static void* state;
static int state_bytes;
static unsigned* ships;              /* room for them, and for a record that is read, [RUNS_MOST] */
static unsigned* ships_back;         /* those that have been read and are not in the world yet: */
static int ships_words;              /* so many words, 0: there are none */
static int ships_realm;
static int ships_x;
static int ships_z;
static int out_words;                /* of those that the save under way writes, and where the window was then */
static int out_realm;
static int out_x;
static int out_z;

/* The name of one of the two files of the saved world. */
static char* name_of(int which){
  char* ending = which ? "new" : "dat";
  file_name[12] = (char)('0' + saved_slot);
  for (int i = 0; i < 3; ++i) file_name[14 + i] = ending[i];
  return file_name;
}

static unsigned sum_of(unsigned sum, unsigned* words, int count){
  for (int i = 0; i < count; ++i) sum = (sum ^ words[i]) * 16777619u + (sum >> 15);
  return sum;
}

/* What this save has written is in the file, or it is not. */
static void settle(int whole){
  for (int i = 0; i < tile_count; ++i){
    if (tiles[i].stale == WRITTEN) tiles[i].stale = whole ? 0 : STALE;
    else if (tiles[i].stale == LATER) tiles[i].stale = STALE;
  }
  for (int i = 0; i < CHAINS; ++i){
    int* link = &note_chain[i];
    while (*link){
      int at = *link - 1;
      unsigned* n = room + at;
      int written = (n[3] & NOTE_WRITTEN) != 0;
      n[3] &= ~NOTE_WRITTEN;
      if (written && !whole) n[3] |= NOTE_STALE;
      /* One that says nothing any more has said so now, and goes. */
      if (written && whole && !NOTE_COUNT(n[3]) && !(n[3] & NOTE_STALE)){
        *link = (int)n[0];
        block_free(at, 0);
      } else link = (int*)n;
    }
  }
}

/* The disk is full, most likely. What this save has written goes away again, the file is as
 * it was before, and the next save has everything to write that this one had. */
static void save_fails(void){
  saving = 0;
  part_words = 0;
  failed = 1;
  settle(0);
  if (save_all){
    if (file){
      plat_file_cut(file - 1, 0);
      plat_file_close(file - 1);
    }
    file = old_file;
    end = old_end;
    writing = old_writing;
    if (old_file) second = !second;
    old_file = 0;
  } else plat_file_cut(file - 1, end);
  plat_text_wipe();
}

/* Write what has been gathered. */
static void part_out(void){
  if (!part_words || !saving) return;
  if (plat_file_write(file - 1, save_to, part, part_words * 4)){
    save_fails();
    return;
  }
  save_to += part_words * 4;
  part_words = 0;
}

static void words_out(unsigned* words, int count){
  left_words -= count;
  while (count > 0 && saving){
    int n = fx_min(count, PART_WORDS - part_words);
    copy_words(part + part_words, words, (unsigned)n);
    part_words += n;
    words += n;
    count -= n;
    if (part_words == PART_WORDS) part_out();
  }
}

static void record_out(int kind, int a, int b, int c, unsigned* words, int count){
  unsigned head[RECORD_HEAD];
  head[0] = (unsigned)kind;
  head[1] = (unsigned)a;
  head[2] = (unsigned)b;
  head[3] = (unsigned)c;
  head[4] = (unsigned)count;
  head[5] = sum_of((unsigned)writing, words, count);
  head[6] = sum_of(1, head, RECORD_HEAD - 1);
  running = sum_of(running, head + 5, 2);
  words_out(head, RECORD_HEAD);
  words_out(words, count);
}

static void tile_out(struct Kept* k){
  k->stale = WRITTEN;
  record_out(RECORD_TILE, k->realm, k->tx, k->tz, room + k->at, k->count);
}

static void note_out(unsigned* n){
  n[3] = (n[3] & ~NOTE_STALE) | NOTE_WRITTEN;
  record_out(RECORD_NOTE, (int)n[1], (int)n[2], (int)(n[3] & 0xFFFFFF), n + NOTE_HEAD, NOTE_COUNT(n[3]));
}

/* A tile is about to change while a save is under way: what this save has to write of it goes out now,
 * and what it becomes is for the next one. */
static void tile_first(struct Kept* k){
  if (k->stale == STALE || (save_all && k->stale == 0)) tile_out(k);
  /* If the disk was full just now there is no save any more. */
  k->stale = saving ? LATER : STALE;
}

/* The same for a note, which goes after this. */
static void note_first(unsigned* n){
  if (n[3] & NOTE_WRITTEN) return;
  if (save_all || (n[3] & NOTE_STALE)) note_out(n);
}

/* So many words the world would take in a new file. */
static int live_words(void){
  int n = 0;
  for (int i = 0; i < tile_count; ++i) n += RECORD_HEAD + tiles[i].count;
  for (int i = 0; i < CHAINS; ++i) for (int at = note_chain[i] - 1; at >= 0; at = (int)room[at] - 1) n += RECORD_HEAD + NOTE_COUNT(room[at + 3]);
  return n;
}

int keep_saving(void){ return saving != 0; }
int keep_failed(void){ return failed; }

static void save_step(void);

int keep_write(void* s, int bytes){
  /* One after the other. */
  keep_flush();
  if (saved_slot < 0) return -1;
  state = s;
  state_bytes = bytes;
  save_all = !file || end / 8 > live_words() + SPARE_WORDS;
  if (save_all){
    unsigned head[HEAD_WORDS];
    old_file = file;
    old_end = end;
    old_writing = writing;
    if (file) second = !second;
    file = plat_file_open(name_of(second), 1) + 1;
    writing += 1;
    save_to = 0;
    saving = SAVE_STATE;
    head[0] = FILE_MAGIC;
    head[1] = (unsigned)writing;
    for (int i = 2; i < HEAD_WORDS; ++i) head[i] = 0;
    if (!file || plat_file_cut(file - 1, 0)){
      save_fails();
      return -1;
    }
    words_out(head, HEAD_WORDS);
  } else {
    save_to = end;
    saving = SAVE_STATE;
  }
  save_at = 0;
  running = 1;
  /* Those that have not come back into the world yet are still what they were. */
  out_words = ships_words ? ships_words : body_save(ships, BODY_SAVE_WORDS);
  out_realm = ships_words ? ships_realm : win_realm;
  out_x = ships_words ? ships_x : win_x;
  out_z = ships_words ? ships_z : win_z;
  copy_words(ships, ships_back, (unsigned)ships_words);
  save_step();
  return saving ? 0 : -1;
}

/* The next record, or the next part of the save. */
static void save_step(void){
  if (saving == SAVE_STATE){
    record_out(RECORD_STATE, state_bytes, 0, 0, (unsigned*)state, state_bytes / 4);
    saving += saving > 0;
  } else if (saving == SAVE_TILES){
    while (save_at < tile_count && tiles[save_at].stale != STALE && !(save_all && tiles[save_at].stale == 0)) save_at += 1;
    if (save_at < tile_count){
      tile_out(&tiles[save_at++]);
      return;
    }
    save_at = 0;
    saving += saving > 0;
  } else if (saving == SAVE_NOTES){
    if (save_at == CHAINS){
      saving += 1;
      return;
    }
    /* A chain at a time. */
    int at = note_chain[save_at] - 1;
    save_at += 1;
    while (at >= 0 && saving){
      unsigned* n = room + at;
      if (!(n[3] & NOTE_WRITTEN) && (save_all || (n[3] & NOTE_STALE))) note_out(n);
      at = (int)n[0] - 1;
    }
  } else if (saving == SAVE_SHIPS){
    record_out(RECORD_SHIPS, out_realm, out_x, out_z, ships, out_words);
    saving += saving > 0;
  } else {
    /* The sum of this save's sums: it is whole. */
    record_out(RECORD_WHOLE, (int)running, 0, 0, NULL, 0);
    part_out();
    if (!saving) return;
    end = save_to;
    saving = 0;
    failed = 0;
    if (old_file) plat_file_close(old_file - 1);
    old_file = 0;
    settle(1);
    unsigned hint[2];
    hint[0] = (unsigned)end;
    hint[1] = sum_of((unsigned)writing, hint, 1);
    hints += 1;
    plat_file_write(file - 1, 8 + (hints & 1) * 8, hint, 8);
  }
}

void keep_tick(void){
  static int turn;
  turn ^= 1;
  left_words = turn ? TICK_WORDS : 0;
  while (saving && left_words > 0) save_step();
}

void keep_flush(void){ while (saving) save_step(); }

/* ---- reading it ---- */

static int read_at;                  /* byte of the file */
static int read_end;
static int loose;                    /* records that have been read since the last whole save */
static int state_at;                 /* where the words of the last state are that has been read, or 0 */

/* The next words of the file; 0: there are not so many. */
static int words_in(unsigned* to, int count){
  if (read_at + count * 4 > read_end) return 0;
  /* In pieces that the system likes. */
  for (int done = 0; done < count;){
    int n = fx_min(count - done, 4096);
    if (plat_file_read(file - 1, read_at + done * 4, to + done, n * 4)) return 0;
    done += n;
  }
  read_at += count * 4;
  return 1;
}

/* The next record: its words to `ships`, its head to `head`. 0: there is none, or it is
 * damaged. */
static int record_in(unsigned* head){
  if (!words_in(head, RECORD_HEAD) || head[6] != sum_of(1, head, RECORD_HEAD - 1)) return 0;
  if ((int)head[4] < 0 || (int)head[4] > (head[0] == RECORD_TILE ? RUNS_MOST : BODY_SAVE_WORDS) || !words_in(ships, (int)head[4])) return 0;
  return head[5] == sum_of((unsigned)writing, ships, (int)head[4]);
}

/* Take a record into the world. */
static void take_in(unsigned* head){
  int a = (int)head[1];
  int b = (int)head[2];
  int c = (int)head[3];
  int count = (int)head[4];
  if (head[0] == RECORD_TILE){
    realm = a;
    struct Kept* k = kept_new(b, c);
    if (!k) return;
    int size = size_for(count);
    if (size > k->size){
      int at = block_new(size);
      if (at < 0) return;
      block_free(k->at, k->size);
      k->at = at;
      k->size = size;
    }
    copy_words(room + k->at, ships, (unsigned)count);
    k->count = count;
    k->stale = 0;
  } else if (head[0] == RECORD_NOTE){
    realm = c >> 16;
    keep_note(a, c & 255, b, c >> 8 & 255, ships, count);
    int* link = note_link(a, c & 255, b, c >> 8 & 255);
    if (*link) room[*link - 1 + 3] &= ~NOTE_STALE;
  } else if (head[0] == RECORD_STATE){
    if (a == state_bytes) state_at = read_at - count * 4;
  } else if (head[0] == RECORD_SHIPS){
    ships_words = count;
    ships_realm = a;
    ships_x = b;
    ships_z = c;
    copy_words(ships_back, ships, (unsigned)count);
  }
}

/* Open one of the two files: 1, and which writing of the world it is goes to `writing`; 0 if it is none of
 * ours. How much of it is whole as its head says goes to `to`, 0 if the head does not know. */
static int open_one(int which, int* to){
  unsigned head[HEAD_WORDS];
  unsigned last[RECORD_HEAD];
  *to = 0;
  read_at = 0;
  read_end = 0;
  if (file) plat_file_close(file - 1);
  file = plat_file_open(name_of(which), 0) + 1;
  if (!file) return 0;
  read_end = plat_file_size(file - 1);
  if (!words_in(head, HEAD_WORDS) || head[0] != FILE_MAGIC) return 0;
  writing = (int)head[1];
  second = which;
  for (int i = 2; i < HEAD_WORDS; i += 2){
    int at = (int)head[i];
    if (at <= *to || head[i + 1] != sum_of((unsigned)writing, head + i, 1) || at < FILE_HEAD + RECORD_HEAD * 4) continue;
    read_at = at - RECORD_HEAD * 4;
    if (words_in(last, RECORD_HEAD) && last[0] == RECORD_WHOLE && last[6] == sum_of(1, last, RECORD_HEAD - 1)) *to = at;
  }
  return 1;
}

/* Go on through the file, save by save, and with `take` take what is read into the world. Returns
 * where the last whole save ends; what has been read of a next one is counted in `loose`. */
static int read_on(int take){
  unsigned head[RECORD_HEAD];
  int whole = read_at;
  running = 1;
  loose = 0;
  while (record_in(head)){
    if (head[0] == RECORD_WHOLE){
      if (head[1] != running) break;
      whole = read_at;
      running = 1;
      loose = 0;
    } else {
      running = sum_of(running, head + 5, 2);
      loose += 1;
      if (take) take_in(head);
    }
  }
  return whole;
}

/* The world has been taken from the file up to `whole`: now the state that belongs to it, too. */
static int taken(int whole){
  read_at = state_at;
  if (state && state_at) words_in((unsigned*)state, state_bytes / 4);
  return whole;
}

/* Take the world out of one of the two files, as the last save in it left it that is whole, with
 * all before it. Returns where that ends, or 0 if there is none. */
static int take_file(int which){
  int to;
  if (!open_one(which, &to)) return 0;
  int size = read_end;
  if (!to) to = size;
  for (;;){
    if (clear()) return 0;
    ships_words = 0;
    state_at = 0;
    read_at = FILE_HEAD;
    read_end = to;
    int whole = read_on(1);
    if (whole == FILE_HEAD) return 0;
    /* Of a save that is cut off or damaged nothing may stay: once more, up to the one before it. */
    if (loose){
      to = whole;
      continue;
    }
    if (whole < to) return taken(whole);
    /* The power may have failed after a save and before the head knew of it. */
    read_at = whole;
    read_end = size;
    to = read_on(0);
    if (to == whole) return taken(whole);
  }
}

void keep_forget(int slot){
  int was = saved_slot;
  saved_slot = slot;
  plat_remove(name_of(0));
  plat_remove(name_of(1));
  saved_slot = was;
}

int keep_open(int slot, int fresh, void* s, int bytes){
  saving = 0;
  part_words = 0;
  if (clear()) return -1;
  if (!ships){
    ships = (unsigned*)plat_alloc(RUNS_MOST * 4);                       /* the longest record there can be */
    ships_back = (unsigned*)plat_alloc(BODY_SAVE_WORDS * 4);
  }
  if (!ships || !ships_back) return -1;
  if (file) plat_file_close(file - 1);
  if (old_file) plat_file_close(old_file - 1);
  file = 0;
  old_file = 0;
  failed = 0;
  second = 0;
  writing = 0;
  end = 0;
  ships_words = 0;
  saved_slot = slot;
  if (slot < 0) return 0;
  if (fresh){
    keep_forget(slot);
    return 0;
  }
  /* Of the two files the one that was written later; if no save in it is whole, the other. */
  int writes[2];
  int broken = 0;
  int to;
  for (int which = 0; which < 2; ++which){
    writes[which] = open_one(which, &to) ? writing : 0;
    broken |= read_end > 0;
  }
  int later = writes[1] > writes[0];
  state = s;
  state_bytes = bytes;
  for (int k = 0; k < 2 && !end; ++k) if (writes[later ^ k]) end = take_file(later ^ k);
  if (end) return 0;
  if (file) plat_file_close(file - 1);
  file = 0;
  second = 0;
  writing = 0;
  ships_words = 0;
  clear();
  return broken ? KEPT_BROKEN : KEPT_NOTHING;
}

void keep_ships(void){
  if (!ships_words || ships_realm != win_realm) return;
  body_load(ships_back, ships_words);
  for (int i = 0; i < BODIES_MAX; ++i){
    bodies[i].x += (ships_x - win_x) << FIX_SHIFT;
    bodies[i].z += (ships_z - win_z) << FIX_SHIFT;
  }
  ships_words = 0;
}

void keep_realm(int r){ realm = r; }

/* ---- tests ---- */

/* A sum over everything that is kept, whatever order it lies in. */
unsigned keep_sum(void){
  unsigned all = 0;
  for (int i = 0; i < tile_count; ++i) if (tiles[i].count) all += sum_of((unsigned)(tiles[i].tx * 31 + tiles[i].tz * 1009 + tiles[i].realm), room + tiles[i].at, tiles[i].count);
  for (int i = 0; i < CHAINS; ++i){
    for (int at = note_chain[i] - 1; at >= 0; at = (int)room[at] - 1){
      unsigned* n = room + at;
      if (NOTE_COUNT(n[3])) all += sum_of((n[3] & 0xFFFFFF) + n[1] * 31 + n[2] * 1009, n + NOTE_HEAD, NOTE_COUNT(n[3]));
    }
  }
  return all;
}

/* So many of an item are built into the world, in all realms, and in chests. */
int keep_goods(int item){
  int n = 0;
  for (int i = 0; i < tile_count; ++i){
    unsigned* w = room + tiles[i].at;
    if (tiles[i].realm < LISTS) for (int k = 0; k < tiles[i].count; ++k) if (KEPT_TYPE(w[k]) == item) n += KEPT_COUNT(w[k]);
  }
  for (int i = 0; i < CHAINS; ++i){
    for (int at = note_chain[i] - 1; at >= 0; at = (int)room[at] - 1){
      unsigned* w = room + at;
      if ((w[3] >> 8 & 255) != NOTE_CHEST) continue;
      for (int k = 0; k < NOTE_COUNT(w[3]); ++k) if ((int)(w[NOTE_HEAD + k] & 0xFFFF) == item) n += (int)(w[NOTE_HEAD + k] >> 16);
    }
  }
  return n;
}

/* How long saving takes with so many changed tiles: took[0] all of it, [1] again after a
 * change in ten of them, [2] reading it, in jiffies; [3] KiB. 0, or -1 if what is read is not
 * what was written. */
int keep_test(int slot, int many, int* took){
  int body[4] = {1, 2, 3, 4};
  unsigned rng = 1;
  if (keep_open(slot, 1, body, 16)) return -1;
  realm = 0;
  for (int i = 0; i < many; ++i){
    struct Kept* k = kept_new(i % 50 - 25, i / 50);
    int count = 60 + fx_random(&rng, 700);
    int size = size_for(count);
    int at = block_new(size);
    if (!k || at < 0) return -1;
    k->at = at;
    k->size = size;
    k->count = count;
    for (int n = 0; n < count; ++n) room[at + n] = COLUMN_KEY(n / 24 % 30, n / 720) | (unsigned)(n % 24 * 5) << 15 | (unsigned)(n * 7 & 255) | 2 << 8;
    if (i % 4 == 0) keep_note(i * 30, 5, i, NOTE_CHEST, room + at, 27);
  }
  int since = plat_clock();
  keep_write(body, 16);
  keep_flush();
  took[0] = plat_clock() - since;
  took[3] = end >> 10;
  for (int i = 0; i < 1000; ++i) keep_put(i % 300 - 150, 60 + i % 9, i / 40, 7);
  since = plat_clock();
  keep_write(body, 16);
  keep_flush();
  took[1] = plat_clock() - since;
  unsigned sum = keep_sum();
  since = plat_clock();
  body[2] = 0;
  if (keep_open(slot, 0, body, 16)) return -1;
  took[2] = plat_clock() - since;
  return keep_sum() == sum && body[2] == 3 ? 0 : -1;
}
