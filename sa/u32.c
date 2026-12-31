/* user32 over SDL: one window (the SDL window), a message queue fed from
   SDL events, the window procedure called for dispatched and sent
   messages. Keys arrive as WM_KEYDOWN/UP (WM_SYSKEYDOWN/UP with Alt) with
   the PC set-1 scan code in lParam, as the game reads them; typed text as
   WM_CHAR; the mouse in 640x480 client coordinates. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sdl.h"

typedef int BOOL;
typedef u32 DWORD;
typedef s32(__stdcall *WNDPROC)(u32, u32, u32, u32);

#define HWND_MAIN 0x00010010u
extern void *sa_window;
int sa_video_open(void);
void sa_video_toggle_fullscreen(void);
void sa_video_close(void);
int sa_load_string(u32 id, char *buf, int n);

typedef struct { u32 hwnd, msg, wp, lp, time; s32 x, y; } MSG;
static WNDPROC g_wndproc;
static s32 g_style, g_exstyle;

/* ---- the queue */
enum { QN = 1024 };
static MSG g_q[QN];
static int g_qh, g_qt;
static s32 g_mx, g_my;
static void post(u32 msg, u32 wp, u32 lp) {
  int n = (g_qt + 1) % QN;
  if (n == g_qh) return;   /* full: dropped */
  MSG *m = &g_q[g_qt];
  m->hwnd = HWND_MAIN; m->msg = msg; m->wp = wp; m->lp = lp; m->time = SDL_GetTicks(); m->x = g_mx; m->y = g_my;
  g_qt = n;
}

/* SDL scancode -> set-1 scan code (| 0x100 extended), Windows virtual key */
typedef struct { u16 sc, vk; } KeyMap;
static KeyMap keymap(int s) {
  static const u8 letters[26] = {0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c};
  static const u8 kp[10] = {0x4f, 0x50, 0x51, 0x4b, 0x4c, 0x4d, 0x47, 0x48, 0x49, 0x52};   /* KP1..KP9, KP0 */
  KeyMap k = {0, 0};
  if (s >= 4 && s <= 29) { k.sc = letters[s - 4]; k.vk = 'A' + s - 4; return k; }
  if (s >= 30 && s <= 38) { k.sc = 2 + s - 30; k.vk = '1' + s - 30; return k; }
  if (s >= 58 && s <= 67) { k.sc = 0x3b + s - 58; k.vk = 0x70 + s - 58; return k; }
  if (s >= 89 && s <= 98) { k.sc = kp[s - 89]; k.vk = s == 98 ? 0x60 : 0x61 + s - 89; return k; }
  switch (s) {
    case 39: k.sc = 0x0b; k.vk = '0'; break;
    case 40: k.sc = 0x1c; k.vk = 0x0d; break;
    case 41: k.sc = 0x01; k.vk = 0x1b; break;
    case 42: k.sc = 0x0e; k.vk = 0x08; break;
    case 43: k.sc = 0x0f; k.vk = 0x09; break;
    case 44: k.sc = 0x39; k.vk = 0x20; break;
    case 45: k.sc = 0x0c; k.vk = 0xbd; break;
    case 46: k.sc = 0x0d; k.vk = 0xbb; break;
    case 47: k.sc = 0x1a; k.vk = 0xdb; break;
    case 48: k.sc = 0x1b; k.vk = 0xdd; break;
    case 49: case 50: k.sc = 0x2b; k.vk = 0xdc; break;
    case 51: k.sc = 0x27; k.vk = 0xba; break;
    case 52: k.sc = 0x28; k.vk = 0xde; break;
    case 53: k.sc = 0x29; k.vk = 0xc0; break;
    case 54: k.sc = 0x33; k.vk = 0xbc; break;
    case 55: k.sc = 0x34; k.vk = 0xbe; break;
    case 56: k.sc = 0x35; k.vk = 0xbf; break;
    case 57: k.sc = 0x3a; k.vk = 0x14; break;
    case 68: k.sc = 0x57; k.vk = 0x7a; break;
    case 69: k.sc = 0x58; k.vk = 0x7b; break;
    case 70: k.sc = 0x137; k.vk = 0x2c; break;
    case 71: k.sc = 0x46; k.vk = 0x91; break;
    case 72: k.sc = 0x45; k.vk = 0x13; break;
    case 73: k.sc = 0x152; k.vk = 0x2d; break;
    case 74: k.sc = 0x147; k.vk = 0x24; break;
    case 75: k.sc = 0x149; k.vk = 0x21; break;
    case 76: k.sc = 0x153; k.vk = 0x2e; break;
    case 77: k.sc = 0x14f; k.vk = 0x23; break;
    case 78: k.sc = 0x151; k.vk = 0x22; break;
    case 79: k.sc = 0x14d; k.vk = 0x27; break;
    case 80: k.sc = 0x14b; k.vk = 0x25; break;
    case 81: k.sc = 0x150; k.vk = 0x28; break;
    case 82: k.sc = 0x148; k.vk = 0x26; break;
    case 83: k.sc = 0x145; k.vk = 0x90; break;
    case 84: k.sc = 0x135; k.vk = 0x6f; break;
    case 85: k.sc = 0x37; k.vk = 0x6a; break;
    case 86: k.sc = 0x4a; k.vk = 0x6d; break;
    case 87: k.sc = 0x4e; k.vk = 0x6b; break;
    case 88: k.sc = 0x11c; k.vk = 0x0d; break;
    case 99: k.sc = 0x53; k.vk = 0x6e; break;
    case 224: k.sc = 0x1d; k.vk = 0x11; break;
    case 225: k.sc = 0x2a; k.vk = 0x10; break;
    case 226: k.sc = 0x38; k.vk = 0x12; break;
    case 228: k.sc = 0x11d; k.vk = 0x11; break;
    case 229: k.sc = 0x36; k.vk = 0x10; break;
    case 230: k.sc = 0x138; k.vk = 0x12; break;
  }
  return k;
}

static u8 g_down[512];
static u32 g_buttons;   /* MK_ bits */
static u32 mk(void) {
  u32 m = g_buttons, mod = SDL_GetModState();
  if (mod & (KMOD_LSHIFT | KMOD_RSHIFT)) m |= 4;
  if (mod & (KMOD_LCTRL | KMOD_RCTRL)) m |= 8;
  return m;
}
static int g_keylog = -1;   /* WC3SA_KEYLOG: the key messages logged */
static void on_event(const SDL_Event *e) {
  if (g_keylog < 0) g_keylog = sa_env("WC3SA_KEYLOG") != 0;
  switch (e->type) {
    case SDL_QUIT: post(0x10, 0, 0); break;   /* WM_CLOSE */
    case SDL_WINDOWEVENT:
      if (e->window.event == SDL_WINDOWEVENT_FOCUS_GAINED || e->window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
        static int keep = -1;   /* WC3SA_KEEPFOCUS: focus changes ignored (the game never told it lost the focus) */
        if (keep < 0) keep = sa_env("WC3SA_KEEPFOCUS") != 0;
        int gained = e->window.event == SDL_WINDOWEVENT_FOCUS_GAINED;
        if (g_keylog) sa_log("%u focus %s%s\n", SDL_GetTicks(), gained ? "gained" : "lost", keep ? " (ignored)" : "");
        if (keep) break;
        if (gained) { post(0x1c, 1, 0); post(7, 0, 0); }
        else { post(8, 0, 0); post(0x1c, 0, 0); }
      }
      break;
    case SDL_KEYDOWN: case SDL_KEYUP: {
      /* Alt+Enter (either Enter) switches fullscreen / window; the game
         does not see it */
      static int alt_enter;
      int sc = e->key.keysym.scancode;
      if (sc == 40 || sc == 88) {
        u32 m = e->key.keysym.mod;
        if (e->type == SDL_KEYDOWN && (m & (KMOD_LALT | KMOD_RALT)) && !(m & (KMOD_LCTRL | KMOD_RCTRL))) {
          if (!e->key.repeat) sa_video_toggle_fullscreen();
          alt_enter = 1;
          break;
        }
        if (e->type == SDL_KEYUP && alt_enter) { alt_enter = 0; break; }
      }
      KeyMap k = keymap(e->key.keysym.scancode);
      if (!k.sc) break;
      int up = e->type == SDL_KEYUP;
      u32 mod = e->key.keysym.mod;
      int alt = (mod & (KMOD_LALT | KMOD_RALT)) != 0, ctl = (mod & (KMOD_LCTRL | KMOD_RCTRL)) != 0;
      int was = g_down[k.sc];
      g_down[k.sc] = !up;
      u32 lp = 1 | (k.sc & 0xff) << 16 | (k.sc & 0x100 ? 1u << 24 : 0) | (alt ? 1u << 29 : 0) | (was ? 1u << 30 : 0) | (up ? 3u << 30 : 0);
      int sys = (alt && !ctl) || k.vk == 0x79 || (k.vk == 0x12 && !ctl);
      if (g_keylog) sa_log("%u key %s sdl %d sym %x rep %d vk %x lp %08x\n", SDL_GetTicks(), up ? "up" : "down", (int)e->key.keysym.scancode, (u32)e->key.keysym.sym, e->key.repeat, k.vk, lp);
      post(sys ? (up ? 0x105 : 0x104) : (up ? 0x101 : 0x100), k.vk, lp);
      if (!up && !alt && (k.vk == 0x0d || k.vk == 0x08 || k.vk == 0x1b || k.vk == 0x09)) post(0x102, k.vk, lp);   /* WM_CHAR for keys with no text */
      if (!up && ctl && k.vk >= 'A' && k.vk <= 'Z') post(0x102, k.vk - 'A' + 1, lp);
      break;
    }
    case SDL_TEXTINPUT:
      for (const u8 *c = (const u8 *)e->text.text; *c; c++) if (*c < 0x80) post(0x102, *c, 1);
      break;
    case SDL_MOUSEMOTION:
      g_mx = e->motion.x; g_my = e->motion.y;
      post(0x200, mk(), (u32)(g_my & 0xffff) << 16 | (g_mx & 0xffff));
      break;
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
      int down = e->type == SDL_MOUSEBUTTONDOWN, b = e->button.button;
      u32 bit = b == 1 ? 1 : b == 3 ? 2 : b == 2 ? 0x10 : 0;
      u32 msg = b == 1 ? 0x201 : b == 3 ? 0x204 : b == 2 ? 0x207 : 0;
      if (!msg) break;
      if (down) g_buttons |= bit; else g_buttons &= ~bit;
      g_mx = e->button.x; g_my = e->button.y;
      post(msg + !down, mk(), (u32)(g_my & 0xffff) << 16 | (g_mx & 0xffff));
      break;
    }
  }
}
static void pump(void) {
  SDL_Event e;
  if (!sa_window) return;
  while (SDL_PollEvent(&e)) on_event(&e);
}

SA_WINAPI BOOL u_PeekMessageA(MSG *m, u32 hwnd, u32 lo, u32 hi, u32 remove) {
  pump();
  if (g_qh == g_qt) return 0;
  *m = g_q[g_qh];
  if (remove & 1) g_qh = (g_qh + 1) % QN;
  return 1;
}
SA_WINAPI BOOL u_GetMessageA(MSG *m, u32 hwnd, u32 lo, u32 hi) {
  for (;;) {
    pump();
    if (g_qh != g_qt) break;
    SDL_Event e;
    if (sa_window && SDL_WaitEventTimeout(&e, 20)) on_event(&e);
    else if (!sa_window) SDL_Delay(5);
  }
  *m = g_q[g_qh];
  g_qh = (g_qh + 1) % QN;
  return m->msg != 0x12;
}
SA_WINAPI BOOL u_PostMessageA(u32 hwnd, u32 msg, u32 wp, u32 lp) { post(msg, wp, lp); return 1; }
SA_WINAPI void u_PostQuitMessage(int code) { post(0x12, (u32)code, 0); }
SA_WINAPI s32 u_SendMessageA(u32 hwnd, u32 msg, u32 wp, u32 lp) { return g_wndproc ? g_wndproc(HWND_MAIN, msg, wp, lp) : 0; }
SA_WINAPI s32 u_DispatchMessageA(const MSG *m) { return m->msg == 0x12 || !g_wndproc ? 0 : g_wndproc(m->hwnd, m->msg, m->wp, m->lp); }
SA_WINAPI BOOL u_TranslateMessage(const MSG *m) { return 0; }   /* (WM_CHAR comes from the text events) */
SA_WINAPI int u_TranslateAcceleratorA(u32 hwnd, u32 acc, MSG *m) { return 0; }
SA_WINAPI s32 u_DefWindowProcA(u32 hwnd, u32 msg, u32 wp, u32 lp) {
  if (msg == 0x10) { if (g_wndproc) g_wndproc(HWND_MAIN, 2, 0, 0); return 0; }   /* WM_CLOSE: destroyed */
  if (msg == 0x104 && wp == 0x73) { post(0x10, 0, 0); return 0; }               /* Alt-F4 */
  return 0;
}

/* ---- the window */
SA_WINAPI u16 u_RegisterClassA(const u32 *wc) { g_wndproc = (WNDPROC)wc[1]; return 0xc001; }
SA_WINAPI u32 u_CreateWindowExA(u32 ex, const char *cls, const char *title, u32 style, s32 x, s32 y, s32 w, s32 h, u32 parent, u32 menu, u32 inst, void *param) {
  g_style = (s32)style; g_exstyle = (s32)ex;
  if (!sa_video_open()) return 0;
  if (title && *title) SDL_SetWindowTitle(sa_window, title);
  if (g_wndproc) g_wndproc(HWND_MAIN, 1, 0, 0);   /* WM_CREATE */
  return HWND_MAIN;
}
SA_WINAPI BOOL u_ShowWindow(u32 hwnd, int cmd) {
  static int shown;
  if (!shown++) { post(0x1c, 1, 0); post(7, 0, 0); }   /* active, focused */
  return 1;
}
SA_WINAPI BOOL u_SetWindowPos(u32 hwnd, u32 after, s32 x, s32 y, s32 w, s32 h, u32 flags) { return 1; }
SA_WINAPI s32 u_GetWindowLongA(u32 hwnd, int i) { return i == -16 ? g_style : i == -20 ? g_exstyle : 0; }
SA_WINAPI s32 u_SetWindowLongA(u32 hwnd, int i, s32 v) { s32 o = u_GetWindowLongA(hwnd, i); if (i == -16) g_style = v; else if (i == -20) g_exstyle = v; return o; }
SA_WINAPI BOOL u_GetWindowPlacement(u32 hwnd, u32 *wp) { memset(wp + 1, 0, 0x28); wp[2] = 1; wp[9] = 640; wp[10] = 480; return 1; }
SA_WINAPI BOOL u_ValidateRect(u32 hwnd, const void *r) { return 1; }
SA_WINAPI BOOL u_InvalidateRect(u32 hwnd, const void *r, BOOL erase) { return 1; }
SA_WINAPI BOOL u_EnableMenuItem(u32 menu, u32 id, u32 flags) { return 0; }
SA_WINAPI BOOL u_ClientToScreen(u32 hwnd, s32 *pt) { return 1; }
SA_WINAPI BOOL u_SetCursorPos(s32 x, s32 y) {
  if (!sa_window) return 1;
  int w, h;
  SDL_GetWindowSize(sa_window, &w, &h);
  /* the window shows 640x480 scaled to fit (letterboxed) */
  float s = (float)w / 640 < (float)h / 480 ? (float)w / 640 : (float)h / 480;
  int ox = (int)(w - 640 * s) / 2, oy = (int)(h - 480 * s) / 2;
  SDL_WarpMouseInWindow(sa_window, ox + (int)(x * s), oy + (int)(y * s));
  g_mx = x; g_my = y;
  return 1;
}
static int g_cursor;
SA_WINAPI int u_ShowCursor(BOOL show) { g_cursor += show ? 1 : -1; SDL_ShowCursor(g_cursor >= 0); return g_cursor; }
/* the screen is the game's 640x480; a mouse with 3 buttons; no window
   frame or caption (the SDL window is the client area) */
SA_WINAPI int u_GetSystemMetrics(int i) {
  switch (i) {
    case 0: return 640;     /* SM_CXSCREEN */
    case 1: return 480;     /* SM_CYSCREEN */
    case 19: return 1;      /* SM_MOUSEPRESENT */
    case 43: return 3;      /* SM_CMOUSEBUTTONS */
    default: return 0;
  }
}
SA_WINAPI u32 u_GetDC(u32 hwnd) { return 0x00020020u; }
SA_WINAPI int u_ReleaseDC(u32 hwnd, u32 dc) { return 1; }
SA_WINAPI u32 u_LoadIconA(u32 inst, const char *name) { return 0x00030001u; }
SA_WINAPI u32 u_LoadCursorA(u32 inst, const char *name) { return 0x00030002u; }
SA_WINAPI u32 u_LoadAcceleratorsA(u32 inst, const char *name) { return 0x00030003u; }
SA_WINAPI int u_LoadStringA(u32 inst, u32 id, char *buf, int n) { return sa_load_string(id, buf, n); }
SA_WINAPI int u_MessageBoxA(u32 hwnd, const char *text, const char *caption, u32 type) {
  sa_log("MessageBox [%s]: %s\n", caption ? caption : "", text ? text : "");
  if (sa_env("WC3SA_MBTRACE")) sa_backtrace("MessageBox");   /* (debugging: who asked) */
  if (!sa_env("WC3SA_NOMSGBOX")) SDL_ShowSimpleMessageBox(0x10, caption ? caption : "Wing Commander III", text ? text : "", sa_window);
  return (type & 0xf) == 4 || (type & 0xf) == 3 ? 6 : 1;   /* IDYES / IDOK */
}

void sa_dsound_shutdown(void);
void sa_platform_shutdown(void) { sa_dsound_shutdown(); sa_video_close(); }

const SaImport sa_u32_imports[] = {
  {"USER32.dll", "PeekMessageA", (void *)u_PeekMessageA},
  {"USER32.dll", "GetMessageA", (void *)u_GetMessageA},
  {"USER32.dll", "PostMessageA", (void *)u_PostMessageA},
  {"USER32.dll", "PostQuitMessage", (void *)u_PostQuitMessage},
  {"USER32.dll", "SendMessageA", (void *)u_SendMessageA},
  {"USER32.dll", "DispatchMessageA", (void *)u_DispatchMessageA},
  {"USER32.dll", "TranslateMessage", (void *)u_TranslateMessage},
  {"USER32.dll", "TranslateAcceleratorA", (void *)u_TranslateAcceleratorA},
  {"USER32.dll", "DefWindowProcA", (void *)u_DefWindowProcA},
  {"USER32.dll", "RegisterClassA", (void *)u_RegisterClassA},
  {"USER32.dll", "CreateWindowExA", (void *)u_CreateWindowExA},
  {"USER32.dll", "ShowWindow", (void *)u_ShowWindow},
  {"USER32.dll", "SetWindowPos", (void *)u_SetWindowPos},
  {"USER32.dll", "GetWindowLongA", (void *)u_GetWindowLongA},
  {"USER32.dll", "SetWindowLongA", (void *)u_SetWindowLongA},
  {"USER32.dll", "GetWindowPlacement", (void *)u_GetWindowPlacement},
  {"USER32.dll", "ValidateRect", (void *)u_ValidateRect},
  {"USER32.dll", "InvalidateRect", (void *)u_InvalidateRect},
  {"USER32.dll", "EnableMenuItem", (void *)u_EnableMenuItem},
  {"USER32.dll", "ClientToScreen", (void *)u_ClientToScreen},
  {"USER32.dll", "SetCursorPos", (void *)u_SetCursorPos},
  {"USER32.dll", "ShowCursor", (void *)u_ShowCursor},
  {"USER32.dll", "GetSystemMetrics", (void *)u_GetSystemMetrics},
  {"USER32.dll", "GetDC", (void *)u_GetDC},
  {"USER32.dll", "ReleaseDC", (void *)u_ReleaseDC},
  {"USER32.dll", "LoadIconA", (void *)u_LoadIconA},
  {"USER32.dll", "LoadCursorA", (void *)u_LoadCursorA},
  {"USER32.dll", "LoadAcceleratorsA", (void *)u_LoadAcceleratorsA},
  {"USER32.dll", "LoadStringA", (void *)u_LoadStringA},
  {"USER32.dll", "MessageBoxA", (void *)u_MessageBoxA},
  {0, 0, 0}};

SA_WINAPI int LoadStringA(u32, u32, char *, int) __attribute__((alias("u_LoadStringA")));
