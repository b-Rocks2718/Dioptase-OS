/* Check the bounded windshield buffer and confirm that rail motion drives its scenery. */
#include <assert.h>
#include <stdio.h>

#include "../cab.h"

static unsigned short image[CAB_WIDTH * CAB_HEIGHT + 2];

/* Hash the RGB444 camera image without relying on any VGA or host display API. */
static unsigned paint(struct Desk *desk) {
  image[0] = 0x5555;
  image[CAB_WIDTH * CAB_HEIGHT + 1] = 0xAAAA;
  cab_paint(image + 1, desk);
  unsigned hash = 0;
  for (int i = 1; i <= CAB_WIDTH * CAB_HEIGHT; ++i) {
    assert(image[i] <= 0xFFF && "windshield pixels must stay in RGB444 range");
    hash = hash * 17u ^ image[i];
  }
  assert(image[0] == 0x5555 && image[CAB_WIDTH * CAB_HEIGHT + 1] == 0xAAAA);
  return hash;
}

/* The title district has still air. Different ticks only matter once it moves. */
int main(void) {
  struct Desk desk = {0};
  rail_start(&desk.rail, 0);
  desk.focus = 0;
  cab_prepare(0, 0);
  unsigned parked = paint(&desk);
  desk.visual_frame = 200;
  assert(parked == paint(&desk));
  for (int tick = 0; tick < 27; ++tick) rail_step(&desk.rail);
  assert(parked != paint(&desk) && "moving down the line must change the view");
  for (int district = 0; district < 6; ++district) {
    cab_prepare(district, 4317);
    for (int angle = 0; angle < 6; ++angle) {
      desk.tick_phase = angle;
      paint(&desk);
    }
  }
  puts("NIGHT POST: cab motion and all six windshield palettes passed");
  return 0;
}
