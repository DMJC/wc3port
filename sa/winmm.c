/* winmm: joystick 1 from SDL's first joystick. Axes 0-3 as X, Y, Z
   (throttle) and R (rudder), 0-65535 with the centre at 32768; buttons
   1-4; the first hat as the point-of-view in hundredths of a degree.
   WC3SA_NOJOY=1: no joystick (every call answers "unplugged"). */
#include <string.h>
#include "sa.h"
#include "sdl.h"

static void *g_joy;
static int g_joy_tried;
static void *joy(void) {
  if (g_joy_tried) return g_joy;
  g_joy_tried = 1;
  if (sa_env("WC3SA_NOJOY") || SDL_Init(SDL_INIT_JOYSTICK) != 0 || SDL_NumJoysticks() < 1) return 0;
  g_joy = SDL_JoystickOpen(0);
  if (g_joy) sa_log("joystick: %s, %d axes, %d buttons, %d hats\n", SDL_JoystickName(g_joy), SDL_JoystickNumAxes(g_joy),
                    SDL_JoystickNumButtons(g_joy), SDL_JoystickNumHats(g_joy));
  return g_joy;
}

/* JOYCAPSA (0x194 bytes) */
SA_WINAPI u32 m_joyGetDevCapsA(u32 id, u8 *caps, u32 size) {
  void *j = id == 0 ? joy() : 0;
  if (!j) return 167;   /* JOYERR_UNPLUGGED */
  if (!caps || size < 0x194) return 165;   /* JOYERR_PARMS */
  memset(caps, 0, 0x194);
  const char *n = SDL_JoystickName(j);
  strncpy((char *)caps + 4, n ? n : "joystick", 31);
  int axes = SDL_JoystickNumAxes(j), buttons = SDL_JoystickNumButtons(j);
  u32 *c = (u32 *)caps;
  static const u8 maxes[] = {0x28, 0x30, 0x38, 0x4c, 0x54, 0x5c};   /* X, Y, Z, R, U, V: 0 to 0xffff */
  for (int k = 0; k < 6; k++) c[maxes[k] / 4] = 0xffff;
  c[0x3c / 4] = (u32)(buttons < 32 ? buttons : 32);
  c[0x40 / 4] = 10; c[0x44 / 4] = 1000;                                       /* poll periods */
  c[0x60 / 4] = (axes > 2 ? 1u : 0u) | (axes > 3 ? 2u : 0u) | (SDL_JoystickNumHats(j) ? 0x10u | 0x20u : 0u);   /* HASZ, HASR, HASPOV, POV4DIR */
  c[0x64 / 4] = 6; c[0x68 / 4] = (u32)(axes < 6 ? axes : 6); c[0x6c / 4] = 32;
  return 0;
}
/* JOYINFOEX: size, flags, X, Y, Z, R, U, V, buttons, button number, POV */
SA_WINAPI u32 m_joyGetPosEx(u32 id, u32 *ji) {
  void *j = id == 0 ? joy() : 0;
  if (!j) return 167;
  SDL_JoystickUpdate();
  int axes = SDL_JoystickNumAxes(j), buttons = SDL_JoystickNumButtons(j);
  for (int a = 0; a < 6; a++) ji[2 + a] = a < axes ? (u32)(SDL_JoystickGetAxis(j, a) + 32768) : 32768;
  u32 b = 0, nb = 0;
  for (int i = 0; i < buttons && i < 32; i++) if (SDL_JoystickGetButton(j, i)) { b |= 1u << i; nb++; }
  ji[8] = b; ji[9] = nb;
  u32 pov = 0xffff;   /* JOY_POVCENTERED */
  if (SDL_JoystickNumHats(j)) {
    static const u16 dir[16] = {0xffff, 0, 9000, 4500, 18000, 0xffff, 13500, 0xffff, 27000, 31500, 0xffff, 0xffff, 22500};
    u8 h = SDL_JoystickGetHat(j, 0) & 0xf;   /* SDL: up 1, right 2, down 4, left 8 */
    pov = dir[h];
  }
  ji[10] = pov;
  return 0;
}
const SaImport sa_mm_imports[] = {
  {"WINMM.dll", "joyGetDevCapsA", (void *)m_joyGetDevCapsA},
  {"WINMM.dll", "joyGetPosEx", (void *)m_joyGetPosEx},
  {0, 0, 0}};
