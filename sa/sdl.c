/* SDL2 loaded at run time: WC3SA_SDL2 if set, the system's
   libSDL2-2.0.so.0, then lib32/ beside the executable. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "sdl.h"

#define SDL_DEF(name, ret, args) ret(*name) args;
SDL_FUNCS(SDL_DEF)
#undef SDL_DEF

int sa_sdl_load(void) {
  char here[PATH_MAX], beside[PATH_MAX + 32];
  ssize_t n = readlink("/proc/self/exe", here, sizeof here - 1);
  here[n > 0 ? n : 0] = 0;
  char *sl = strrchr(here, '/');
  if (sl) *sl = 0;
  snprintf(beside, sizeof beside, "%s/lib32/libSDL2-2.0.so.0", here);
  const char *tries[] = {getenv("WC3SA_SDL2"), "libSDL2-2.0.so.0", beside};
  void *h = 0;
  for (int i = 0; i < 3 && !h; i++)
    if (tries[i]) {
      h = dlopen(tries[i], RTLD_NOW | RTLD_GLOBAL);
      if (h) sa_log("SDL2: %s\n", tries[i]);
    }
  if (!h) return 0;
#define SDL_LOAD(name, ret, args) \
  if (!(name = (ret(*) args)dlsym(h, #name))) { sa_log("SDL2: no %s\n", #name); return 0; }
  SDL_FUNCS(SDL_LOAD)
#undef SDL_LOAD
  return 1;
}
