/* alike <game> FROM TO
 *
 * Prints the numbers of worlds.c for the strata FROM..TO as this machine finds them.
 * tools/check.py worlds compares them with those the guest has to print. */
#include <stdio.h>
#include <stdlib.h>
#include "../../plat.h"
#include "../../crew.h"
#include "../../game.h"
#include "host.h"
#include "worlds.h"

/* See above. */
int main(int argc, char** argv){
  if (argc != 4){
    fprintf(stderr, "alike <game> FROM TO\n");
    return 1;
  }
  host_root = argv[1];
  if (game_init() || worlds_init()){
    fprintf(stderr, "alike: not enough memory, or the data of the game is not complete\n");
    return 1;
  }
  crew_start();
  worlds_check(atoi(argv[2]), atoi(argv[3]));
  return 0;
}
