/* Finding pictures by name; see ui.h. */
#include "plat.h"
#include "ui.h"

/* Whether two names are the same; a name of 16 letters has no zero at its end. */
static int same(char* a, char* b){
  for (int i = 0; i < 16; i++){
    if (a[i] != b[i]) return 0;
    if (!a[i]) return 1;
  }
  return 1;
}

struct Plate* ui_plate(struct Ui* ui, char* name){
  if (!ui) return NULL;
  struct Plate* p = (struct Plate*)((char*)ui + ui->plate_list);
  for (int i = 0; i < ui->plates; i++) if (same(p[i].name, name)) return &p[i];
  return NULL;
}

struct Icon* ui_icon(struct Ui* ui, char* name){
  if (!ui) return NULL;
  struct Icon* p = (struct Icon*)((char*)ui + ui->icon_list);
  for (int i = 0; i < ui->icons; i++) if (same(p[i].name, name)) return &p[i];
  return NULL;
}
