/*
 * Boot the shipping OVERDRIVE binary with its deterministic guest self-test.
 * Exercises exec, hardware mulh fixmul, 6-biome procedural highways & Y-forks,
 * 60 Hz drift/nitro/AI physics, 3-core parallel 3D rendering, VGA MMIO display
 * mappings, ext2 records persistence, and 4th-core 25 kHz PCM audio.
 */

#include "../../../root/crt/unistd.h"
#include "../../../root/crt/print.h"
#include "../../../root/crt/stddef.h"

/* Replace the test init image with the packaged OVERDRIVE self-check. */
int main(void) {
  char* args[3];
  args[0] = "overdrive";
  args[1] = "--selftest";
  args[2] = NULL;
  execv("/sbin/overdrive", 2, args);
  puts("***FAIL overdrive guest exec /sbin/overdrive\n");
  return 1;
}
