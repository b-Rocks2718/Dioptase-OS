/* Which region's own file is asked (region.h). */
#include "region.h"
#include "stretch.h"

void region_opened(void){
  stretch_open();
  switch (st.region){
  case REGION_COAST: coast_open(); break;
  case REGION_CITY: city_open(); break;
  case REGION_HARBOUR: harbour_open(); break;
  case REGION_FLATS: salt_open(); break;
  case REGION_PASS: pass_open(); break;
  case REGION_TIDE: tide_open(); break;
  case REGION_RING: ring_open(); break;
  case REGION_HOME: home_open(); break;
  }
}

void region_beat(void){
  switch (st.region){
  case REGION_COAST: coast_beat(); break;
  case REGION_CITY: city_beat(); break;
  case REGION_HARBOUR: harbour_beat(); break;
  case REGION_FLATS: salt_beat(); break;
  case REGION_PASS: pass_beat(); break;
  case REGION_TIDE: tide_beat(); break;
  case REGION_RING: ring_beat(); break;
  case REGION_HOME: home_beat(); break;
  }
  stretch_beat();
}

void region_draw(struct Frame* f){
  switch (st.region){
  case REGION_COAST: coast_draw(f); break;
  case REGION_CITY: city_draw(f); break;
  case REGION_HARBOUR: harbour_draw(f); break;
  case REGION_FLATS: salt_draw(f); break;
  case REGION_PASS: pass_draw(f); break;
  case REGION_TIDE: tide_draw(f); break;
  case REGION_RING: ring_draw(f); break;
  case REGION_HOME: home_draw(f); break;
  }
}
