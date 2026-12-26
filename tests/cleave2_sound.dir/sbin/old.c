/*
 * What CLEAVE's song costs: the yardstick for the sound of CLEAVE 2, which may
 * not take more of core 0 than this song does at its fullest (four voices
 * singing over the band, near its end).
 *
 * init runs this program as /sbin/cleave1. It is built from root/cleave as it
 * shipped and plays the song from beginning to end with synth_block alone, no
 * device and no other process, pinned to core 0 like the game's sound process.
 * Every second of sound (250 blocks of 4 ms) it reads the jiffies, which the
 * test harness counts in emulated ticks of core 0 (3,000 to the second), so the
 * number does not depend on how busy the host is. It prints every second on a
 * line the .ok file does not compare, and exits with the jiffies of its worst
 * second, for init to compare with.
 */
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#include "../../../root/cleave/mix.h"
#include "../../../root/cleave/synth.h"
#include "../../../root/cleave/audio.h"

#define SECONDS 132                  /* the song with its last chord */
#define BLOCKS_PER_SECOND 250

/* Play the song, report every second, and exit with the worst. */
int main(void){
  short pcm[BLOCK];
  int args[3];
  pin_core(0);
  if (synth_init()){
    printf("*** cleave2 sound: the first game's sound did not start: are its voice.dat and music.dat in /cleave/data?\n", 0);
    return 0;
  }
  synth_music(MUSIC_SONG);
  int worst = 0;
  int sum = 0;
  printf("cleave1 song, jiffies per second of sound:", 0);
  for (int s = 0; s < SECONDS; s++){
    unsigned before = get_current_jiffies();
    for (int i = 0; i < BLOCKS_PER_SECOND; i++) synth_block(pcm);
    int took = (int)(get_current_jiffies() - before);
    args[0] = took;
    printf(" %d", args);
    sum += took;
    if (took > worst) worst = took;
  }
  args[0] = worst;
  args[1] = sum * 10 / SECONDS;
  printf("\ncleave1 song: worst second %d jiffies, average %d tenths\n", args);
  return worst;
}
