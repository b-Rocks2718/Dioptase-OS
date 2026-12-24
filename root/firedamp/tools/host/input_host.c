/* input.h on the development machine: keys come from host_key. */
#include "../../num.h"
#include "../../input.h"
#include "host.h"

int input_x = 320;
int input_y = 240;
int input_moved = -100000;
int input_wheel;

static int presses[32];
static int press_in;
static int press_out;

void host_key(int key, int down){
  if (!down){
    input_held[key & 255] = 0;
    return;
  }
  if (input_held[key & 255]) return;
  input_held[key & 255] = 1;
  if ((press_in + 1) % 32 == press_out) return;
  presses[press_in] = key;
  press_in = (press_in + 1) % 32;
}

void input_open(void){}
void input_close(void){}
void input_poll(void){}
void input_calm(void){ press_in = press_out = 0; }

int input_key(void){
  if (press_in == press_out) return 0;
  int key = presses[press_out];
  press_out = (press_out + 1) % 32;
  return key;
}
