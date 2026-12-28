/* What is remembered of the Grand Prix (gp_page.h): one small file beside the night's two, so that neither can spoil the
 * other. A file that is cut off or comes from somewhere else counts as none. */
#include "gp_page.h"
#include "plat.h"

#define PRIX_FILE "/overdrive2/prix.dat"
#define PRIX_MAGIC 0x3150474F        /* "OGP1" */
#define PRIX_VERSION 1

struct PrixSave g_prix_save;

/* Over all words but the last one, which holds it. */
static unsigned sum_of(struct PrixSave* s){
  unsigned* w = (unsigned*)s;
  unsigned sum = 0x9E3779B9u;
  for (int i = 0; i < (int)(sizeof(struct PrixSave) / 4) - 1; ++i) sum = (sum << 5 | sum >> 27) ^ w[i];
  return sum;
}

/* What cannot be believed is as if nothing had been driven yet; the class in the middle is chosen then. */
void prix_save_read(void){
  struct PrixSave* s = &g_prix_save;
  if (plat_read_file(PRIX_FILE, s, sizeof(struct PrixSave)) == (int)sizeof(struct PrixSave) && s->magic == PRIX_MAGIC && s->version == PRIX_VERSION && s->sum == sum_of(s)) return;
  fill_words((unsigned*)s, 0, sizeof(struct PrixSave) / 4);
  s->magic = PRIX_MAGIC;
  s->version = PRIX_VERSION;
  s->class = 1;
}

void prix_save_write(void){
  g_prix_save.sum = sum_of(&g_prix_save);
  if (plat_write_file(PRIX_FILE, &g_prix_save, sizeof(struct PrixSave)))
    plat_log("overdrive2: saving the Grand Prix to /overdrive2/prix.dat failed; is the disk full?\n", NULL);
}

int prix_has(int who){
  int cup = g_drivers[who].prize;
  if (!cup) return 1;
  for (int c = 0; c < CLASSES; ++c) if (g_prix_save.trophy[c * CUPS + cup - 1] == 1) return 1;
  return 0;
}
