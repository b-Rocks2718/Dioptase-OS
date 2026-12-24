/* torn <game> <file>
 *
 * Saves a game again and again as <file>, and each time the machine stops after so many
 * bytes. What is read afterwards has to be the game that was being saved, or the one
 * from the time before (pair_write in save.c). At last there is room for one file only,
 * and games are to be saved all the same.
 *
 * A machine that stops is a process that ends: every attempt has one of its own. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "../../plat.h"
#include "../../num.h"
#include "../../game.h"
#include "../../save.h"
#include "host.h"

#define STEP 100                     /* bytes; the guest writes 1024 at a time */

/* Save a game that can be told from the others by its embers. The machine stops after
 * `cut` bytes, or not at all if that is negative. */
static void save_as(int embers, int cut){
  fflush(NULL);
  int child = fork();
  if (child == 0){
    host_cut = cut;
    save_read();
    saved.embers = embers;
    save_write();
    _exit(0);
  }
  waitpid(child, NULL, 0);
}

/* The embers of the game that a machine finds when it is started again; -1 for none. */
static int found(void){ return save_read() ? -1 : saved.embers; }

/* Cut a save short after every STEP bytes, and see which game is found afterwards. */
int main(int argc, char** argv){
  if (argc != 3){
    fprintf(stderr, "torn <game> <file>\n");
    return 1;
  }
  host_root = argv[1];
  host_save = argv[2];
  host_apart = 1;
  if (save_init()) return 1;
  save_fresh();
  int embers = 1;
  save_as(embers, -1);
  if (found() != embers){
    printf("a game that was saved is not read: %d embers, not %d\n", found(), embers);
    return 1;
  }
  int before = embers;
  int bytes = sizeof(struct Saved);
  for (int cut = 0; cut < bytes; cut += STEP){
    save_as(++embers, cut);
    int now = found();
    if (now != before && now != embers){
      printf("cut short after %d of %d bytes: %d embers, neither %d nor %d\n", cut, bytes, now, before, embers);
      return 1;
    }
    before = now;
    /* Every third time the next one is cut short as well. */
    if (cut % (3 * STEP) == 0) continue;
    save_as(++embers, -1);
    if (found() != embers){
      printf("after a cut at %d bytes the next game is not saved: %d embers, not %d\n", cut, found(), embers);
      return 1;
    }
    before = embers;
  }
  /* A directory in the place of the second file: nothing can be written there. */
  static char other[600];
  snprintf(other, sizeof other, "%s-save-2", host_save);
  unlink(other);
  if (mkdir(other, 0755)){
    perror(other);
    return 1;
  }
  for (int i = 0; i < 4; i++){
    save_as(++embers, -1);
    if (found() != embers){
      printf("with room for one file only a game is not saved: %d embers, not %d\n", found(), embers);
      return 1;
    }
  }
  rmdir(other);
  return 0;
}
