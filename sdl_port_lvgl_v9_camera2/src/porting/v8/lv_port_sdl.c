#include "lv_port_sdl.h"
#include "SDL3/SDL_timer.h"
#include "lv_port_disp.h"
#include "lv_port_indev.h"
#include "sdl_port_event.h"

void lv_port_sdl_init() {
  lv_init();
  lv_port_disp_init();
  lv_port_indev_init();
}

void lv_port_sdl_run_loop(update_callback_t update_callback) {
  uint64_t tick = SDL_GetTicks();
  int running = 1;
  while (running) {
    sdl_port_event_loop();
    uint32_t delta = SDL_GetTicks() - tick;
    if (update_callback != NULL){
      update_callback(delta);
    }
    tick = SDL_GetTicks();
    lv_tick_inc(delta); // lvgl时钟心跳，也可以用lv_tick_set_cb的方式
    lv_timer_handler();
    SDL_Delay(1);
  }
}