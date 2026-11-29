/*
 * Boot the shipping GEODE binary with its guest self-test: the island is
 * generated and lit; twelve random views, and eight of a column built to
 * take the assembly renderer's one path back into C, are rendered by the
 * assembly renderer and by the C renderer it was written from and compared
 * pixel for pixel; and three small circuits are built and stepped.
 *
 * Why it exists: gfx.s is a hand translation of render.c, and only the guest
 * can run it. A view that differs means the two have drifted apart.
 */

#include "../../../root/crt/unistd.h"
#include "../../../root/crt/print.h"
#include "../../../root/crt/stddef.h"

/* Replace the test init image with the packaged GEODE self-check. */
int main(void){
  char* args[4];
  args[0] = "geode";
  args[1] = "selftest";
  args[2] = "12";
  args[3] = NULL;
  execv("/sbin/geode", 3, args);
  puts("***FAIL geode guest exec /sbin/geode\n");
  return 1;
}
