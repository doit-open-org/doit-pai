extern "C" {
#include "app/app.h"
#include "porting/v9/lv_port_sdl.h"
}
#include <stdbool.h>
#include <stdio.h>
#ifdef ANDROID
#include "SDL3/SDL_main.h"
#endif

int main(int argc, char *argv[]) {
  lv_port_sdl_init();

  app_init();

  lv_port_sdl_run_loop(NULL);
  return 0;
}

#ifdef _WIN32
int WinMain() { return main(0, NULL); }
#endif
