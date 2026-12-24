/* What the whole game is about; see game.h. Every process has its own, but only the
 * main one's counts.
 *
 * They have a file to themselves, one of the first of the program, for the sake of
 * where its data lie: behind all of its code, in the order of the files, and behind
 * those the large objects that begin as zeros. A single instruction reads or writes a
 * number there, and it reaches one megabyte. The code of seven strata is nearly that
 * long, and these are looked at from all over it. So they come early, and a number in
 * each that is set before anybody reads it is not zero here, which keeps them from
 * being put with the zeros. */
#include "hero.h"
#include "game.h"
#include "crucible.h"
#include "input.h"
#include "thing.h"

struct Saved saved = {0, 1};
struct Play play = {0, 1};
struct Hero wick = {1};
int thing_boss = -1;
unsigned char input_held[256] = {1};
int crucible_counts[64] = {1};
