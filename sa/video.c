/* The SDL window: the game's 640x480 8-bit frame converted through its
   palette into a streaming texture, scaled to the window with the aspect
   kept.

   Fullscreen by default (the desktop's resolution, letterboxed); Alt+Enter
   switches between fullscreen and a window (u32.c).

   Environment: WC3SA_FULLSCREEN=0 starts in a window; WC3SA_SCALE (the
   window's size, default 2). */
#include <stdlib.h>
#include <string.h>
#include "sdl.h"

int sa_hd_present(void *ren, const u8 *bits, int w, int h, int pitch, const u32 *lut);
void sa_hd_init(void);
void sa_hd_comm_draw(void *ren, const u8 *bits, int w, int h, int pitch);

void *sa_window;
static void *g_ren, *g_tex;
static u32 g_rgb[640 * 480];

int sa_video_open(void) {
  if (sa_window) return 1;
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0) { sa_log("SDL_Init: %s\n", SDL_GetError()); return 0; }
  const char *sc = getenv("WC3SA_SCALE");
  int s = sc ? atoi(sc) : 2;
  if (s < 1) s = 1;
  SDL_SetHint("SDL_RENDER_SCALE_QUALITY", "nearest");
  const char *fs = getenv("WC3SA_FULLSCREEN");
  u32 flags = SDL_WINDOW_RESIZABLE | (fs && !strcmp(fs, "0") ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
  sa_window = SDL_CreateWindow("Wing Commander III", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 640 * s, 480 * s, flags);
  if (!sa_window) { sa_log("SDL_CreateWindow: %s\n", SDL_GetError()); return 0; }
  g_ren = SDL_CreateRenderer(sa_window, -1, SDL_RENDERER_ACCELERATED);
  if (!g_ren) g_ren = SDL_CreateRenderer(sa_window, -1, 0);
  if (!g_ren) { sa_log("SDL_CreateRenderer: %s\n", SDL_GetError()); return 0; }
  SDL_RenderSetLogicalSize(g_ren, 640, 480);   /* (mouse events come in 640x480 too) */
  g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 640, 480);
  if (!g_tex) { sa_log("SDL_CreateTexture: %s\n", SDL_GetError()); return 0; }
  SDL_StartTextInput();
  sa_hd_init();
  return 1;
}

/* w x h 8-bit pixels (rows `pitch` apart, bottom-up when pitch < 0) through
   a BGRX colour table */
void sa_video_present8(const u8 *bits, int w, int h, int pitch, const u8 *bgrx) {
  if (!g_tex || !bits) return;
  if (w > 640) w = 640;
  if (h > 480) h = 480;
  u32 lut[256];
  for (int i = 0; i < 256; i++) lut[i] = 0xff000000u | bgrx[4 * i + 2] << 16 | bgrx[4 * i + 1] << 8 | bgrx[4 * i];
  if (sa_hd_present(g_ren, bits, w, h, pitch, lut)) return;   /* an HD cutscene frame */
  for (int y = 0; y < h; y++) {
    const u8 *s = bits + (pitch < 0 ? (h - 1 - y) * -pitch : y * pitch);
    u32 *d = g_rgb + y * 640;
    for (int x = 0; x < w; x++) d[x] = lut[s[x]];
  }
  SDL_UpdateTexture(g_tex, 0, g_rgb, 640 * 4);
  SDL_RenderClear(g_ren);
  SDL_RenderCopy(g_ren, g_tex, 0, 0);
  sa_hd_comm_draw(g_ren, bits, w, h, pitch);   /* an HD comm clip on the VDU */
  SDL_RenderPresent(g_ren);
}

/* Alt+Enter: fullscreen <-> window (the window gets back its size) */
void sa_video_toggle_fullscreen(void) {
  if (!sa_window) return;
  int full = (SDL_GetWindowFlags(sa_window) & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP;
  if (SDL_SetWindowFullscreen(sa_window, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)
    sa_log("fullscreen: %s\n", SDL_GetError());
  int w, h;
  SDL_GetWindowSize(sa_window, &w, &h);
  sa_log("fullscreen %s: window %dx%d\n", full ? "off" : "on", w, h);
}

void sa_video_close(void) {
  if (sa_window) SDL_DestroyWindow(sa_window);
  sa_window = 0;
}
