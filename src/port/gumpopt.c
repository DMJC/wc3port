/* The options screen: its two-state buttons (GumpT200, vtable 49ba28, on
   the animated button: frame 0 / last by +74, set by messages 13 / 14)
   and the panel (GumpT201, vtable 49ba78, on the plain gump): the option
   messages 15..38 (sound, volumes, music, detail, language, toggles) and
   the buttons' states sent through Gameflow_RunInline when 4a11cc is set.
   Ported from the assembly (WC3W.EXE 415f90-416b72). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(g, o) (*(void *P32 *P32 *)(g))[(o) / 4]

#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define LANGUAGE GLOBAL(0x004a9720, s32)
#define FONTS GLOBAL(0x004a95d0, u8 *P32)
#define SND ((u8 *)0x004a9580)
#define SND_MUTED GLOBAL(0x0049f280, s32)
#define SND_VOLUME GLOBAL(0x0049f278, s32)
#define MUSIC_VOLUME GLOBAL(0x0049f27c, s32)
#define MUSIC_ON GLOBAL(0x004a3a94, u8)
#define NO_MUSIC_HW GLOBAL(0x004a3a48, u8)
#define DETAIL GLOBAL(0x0049f744, u32)
#define OPT_DIRTY GLOBAL(0x004a11cc, s32)
#define EVQ GLOBAL(0x004a7b48, u8 *P32)
#define CAPTURING GLOBAL(0x004a7b60, s32)
#define FOCUS_ID GLOBAL(0x004ab858, s32)
#define STACK_TOP GLOBAL(0x004a7b4c, s32)
#define STACK ((u8 *P32 *)0x004b2000)

#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define DrawText ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u32, const char *, u8 *))
#define GumpEvent_IsButton1Down ORIG(0x004826a0, s32(__fastcall *)(u32 *))
#define Gump_ContainsPoint ORIG(0x004813c0, s32(__thiscall *)(u8 *, u32 *))
#define Dispatcher_SetCapture ORIG(0x00482350, void(__thiscall *)(u8 *, u8 *))
#define Dispatcher_ReleaseCapture ORIG(0x00482360, void(__fastcall *)(u8 *))
#define GumpEvent_Set ORIG(0x00482650, u8 *(__thiscall *)(u8 *, u32, u32, u32, u32, u32, u32, u32))
#define GumpEvent_dtor ORIG(0x00482690, void(__fastcall *)(u8 *))
typedef struct { u32 w[8]; } GEv;
#define GumpEvent_Send ORIG(0x00481ad0, void(__thiscall *)(u8 *, GEv))
#define Mission_Command45df30 ORIG(0x0045df30, void(__cdecl *)(s32, s32))
#define Snd_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, s32, u32, s32, s32))
#define Gameflow_RunInline ORIG(0x00436480, void(__cdecl *)(u32, ...))
#define Music_IsActive ORIG(0x00439190, u8(__thiscall *)(u8 *))
#define Music_SetVolume ORIG(0x00439370, void(__thiscall *)(u8 *, s32))
#define Music_ResumePrevious ORIG(0x004397e0, void(__cdecl *)(void))
#define WaveStream_StopAll ORIG(0x004393f0, void(__fastcall *)(u8 *))
#define Keymap_Load ORIG(0x00403d40, void(__cdecl *)(void))
#define Video_BuildGammaTable ORIG(0x0041db50, void(__cdecl *)(s32))
#define Palette_ApplyFull ORIG(0x0046c6e0, void(__fastcall *)(u8 *))
#define GumpPlain_ctor ORIG(0x00401360, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define GumpPlain_dtor ORIG(0x004013c0, void(__fastcall *)(u8 *))
#define X_T002Ctor ORIG(0x00402a40, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32))
#define X_T002Dtor ORIG(0x00402c30, void(__fastcall *)(u8 *))
#define X_T200Dtor ORIG(0x00415fe0, void(__fastcall *)(u8 *))
#define X_T201Dtor ORIG(0x00416280, void(__fastcall *)(u8 *))
#define END 0xface7fff

static void anim_frame(u8 *g, s32 n) { ((void(__thiscall *)(u8 *, s32))VT(g, 0x48))(g, n); }
static void click_sound(u8 *g) { if (!SND_MUTED && I32(g, 0x9c)) Snd_Play(SND, I32(g, 0x9c), 0x8000, SND_VOLUME, 0); }

/* 00415f90 */
u8 *__thiscall GumpT200_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask) {
  X_T002Ctor(g, f, f2, parent, id, mask);
  *(u32 *)g = 0x0049ba28;
  return g;
}
/* 00415fe0 */
void __fastcall GumpT200_dtor(u8 *g) { *(u32 *)g = 0x0049ba28; X_T002Dtor(g); }
/* 00415fc0 */
u8 *__thiscall GumpT200_Destroy(u8 *g, u32 flags) {
  X_T200Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00415ff0: pressed shows the other state */
void __thiscall GumpT200_OnButton1Down(u8 *g, u32 *ev) {
  if (!GumpEvent_IsButton1Down(ev) || !Gump_ContainsPoint(g, ev) || I32(g, 0x90)) return;
  click_sound(g);
  I32(g, 0x90) = 1;
  Dispatcher_SetCapture(EVQ, g);
  CAPTURING = 1;
  I32(g, 0x20) |= 0x60;
  anim_frame(g, I32(g, 0x74) == 0);
}
/* 00416080 */
void __thiscall GumpT200_OnPointerMove(u8 *g, u32 *ev) {
  if (Gump_ContainsPoint(g, ev) && !I32(g, 0x90)) {
    I32(g, 0x90) = 1;
    anim_frame(g, I32(g, 0x74) == 0);
    click_sound(g);
    return;
  }
  if (!Gump_ContainsPoint(g, ev) && I32(g, 0x90)) {
    I32(g, 0x90) = 0;
    anim_frame(g, I32(g, 0x74) == 0);
  }
}
/* 00416120 */
void __thiscall GumpT200_OnButtonUp(u8 *g, u32 *ev) {
  if ((ev[3] & 0xffff) != 1) return;
  if (I32(g, 0x90) && Gump_ContainsPoint(g, ev)) {
    u8 e[0x20];
    GumpEvent_Send(EVQ, *(GEv *)GumpEvent_Set(e, 0x100, 0, 0, 0, (u32)g, (u32)P(g, 0x10), 0));
    GumpEvent_dtor(e);
    FOCUS_ID = I32(g, 0xc);
    if (I32(g, 0x44) != -1) Mission_Command45df30(I32(g, 0x44), -1);
  }
  I32(g, 0x90) = 0;
  CAPTURING = 0;
  Dispatcher_ReleaseCapture(EVQ);
  I32(g, 0x20) &= ~0x60;
}
/* 004161e0: 13 on, 14 off */
void __thiscall GumpT200_OnMessage(u8 *g, u32 *ev) {
  if (ev[3] != 0xffffffffu) return;
  if (ev[1] == 0xd) anim_frame(g, I32(g, 0x8c));
  else if (ev[1] == 0xe) anim_frame(g, 0);
}
/* 00416220 */
void __thiscall GumpT200_OnBroadcast(u8 *g, u32 *ev) { ((void(__thiscall *)(u8 *, u32 *))VT(g, 0x24))(g, ev); }

/* 00416230 */
u8 *__thiscall GumpT201_ctor(u8 *g, u8 *parent, s32 id, u32 mask) {
  GumpPlain_ctor(g, parent, id, mask);
  *(u32 *)g = 0x0049ba78;
  OPT_DIRTY = 1;
  return g;
}
/* 00416280 */
void __fastcall GumpT201_dtor(u8 *g) { *(u32 *)g = 0x0049ba78; GumpPlain_dtor(g); }
/* 00416260 */
u8 *__thiscall GumpT201_Destroy(u8 *g, u32 flags) {
  X_T201Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00416290: the two volumes (when there is music hardware) */
void __thiscall GumpT201_Draw(u8 *g, s32 x_, s32 y_) {
  char buf[0x50];
  if (!NO_MUSIC_HW) return;
  u32 font = I32(FONTS, 0x1c);
  crt_sprintf(buf, (const char *)0x004a1428, SND_VOLUME);
  DrawText(SCREEN, LANGUAGE == 1 ? 0x1be : 0x196, 0x84, font, buf, (u8 *)0x004aa650);
  crt_sprintf(buf, (const char *)0x004a1428, MUSIC_VOLUME);
  DrawText(SCREEN, LANGUAGE == 0 ? 0x196 : 0x1be, 0x70, font, buf, (u8 *)0x004aa650);
  if (MUSIC_ON && !Music_IsActive(SND)) Music_ResumePrevious();
  I32(g, 0x40) = 0;
}
static void top_dirty(void) {
  u8 *t = STACK_TOP == -1 ? 0 : STACK[STACK_TOP];
  I32(t, 0x40) = 1;
}
static void set_language(s32 l, u8 b710, u8 b714) {
  if (LANGUAGE != l) {
    LANGUAGE = l;
    GLOBAL(0x0049f710, u8) = b710;
    GLOBAL(0x0049f714, u8) = b714;
    Keymap_Load();
    GLOBAL(0x004ab920, s32) = 1;
    GLOBAL(0x004a3580, s32) = 4;
    GLOBAL(0x004a3590, s32) = 4;
    GLOBAL(0x004a3594, s32) = 1;
  }
  OPT_DIRTY = 1;
}
static void set_detail(u32 d) {
  DETAIL = d;
  Video_BuildGammaTable((s32)d);
  Palette_ApplyFull((u8 *)0x004b0608);
  OPT_DIRTY = 1;
}
/* 00416370 */
void __thiscall GumpT201_OnMessage(u8 *g, u32 *ev) {
  if (ev[3] != 0xffffffffu) return;
  switch (ev[1]) {
    case 15:
      SND_MUTED = SND_MUTED == 0;
      Gameflow_RunInline(SND_MUTED ? 0xface0034 : 0xface0035, -1, END);
      break;
    case 16:
      if (SND_VOLUME > 1) { SND_VOLUME--; Gameflow_RunInline(0xface0036, -1, 0, END); }
      top_dirty();
      break;
    case 17:
      if (SND_VOLUME < 10) { SND_VOLUME++; Gameflow_RunInline(0xface0036, -1, 0, END); }
      top_dirty();
      break;
    case 18:
      MUSIC_ON = MUSIC_ON == 0;
      if (!MUSIC_ON) WaveStream_StopAll(SND);
      else Music_ResumePrevious();
      top_dirty();
      break;
    case 19:
      if (MUSIC_VOLUME > 1) MUSIC_VOLUME--;
      GLOBAL(0x004ab7b0, s32) = MUSIC_VOLUME;
      Music_SetVolume(SND, MUSIC_VOLUME);
      top_dirty();
      break;
    case 20:
      if (MUSIC_VOLUME < 10) MUSIC_VOLUME++;
      GLOBAL(0x004ab7b0, s32) = MUSIC_VOLUME;
      Music_SetVolume(SND, MUSIC_VOLUME);
      top_dirty();
      break;
    case 21: case 22: case 23: case 24: OPT_DIRTY = 1; break;
    case 25: set_detail(0x41); break;
    case 26: set_detail(0x50); break;
    case 27: set_detail(0x64); break;
    case 28: GLOBAL(0x004a0fdc, s32) = GLOBAL(0x004a0fdc, s32) == 0; break;
    case 29: set_language(0, 0, 0); break;
    case 30: set_language(2, 0, 1); break;
    case 31: set_language(1, 1, 0); break;
    case 32: GLOBAL(0x004ab860, s32) = GLOBAL(0x004ab860, s32) == 0; break;
    case 33: GLOBAL(0x004ab8d0, s32) = GLOBAL(0x004ab8d0, s32) == 0; break;
    case 38: GLOBAL(0x004a11c0, s32) = GLOBAL(0x004a11c0, s32) == 0; break;
  }
}
/* 004167a0 */
void __thiscall GumpT201_OnBroadcast(u8 *g, u32 *ev) { ((void(__thiscall *)(u8 *, u32 *))VT(g, 0x24))(g, ev); }
static void hide(u32 id) { Gameflow_RunInline(0xface0037, id, END); }
static void state(u32 id, int on) { Gameflow_RunInline(0xface002c, id, on ? 0xd : 0xe, -1, END); }
/* 004167b0: every option button set to its state */
void __thiscall GumpT201_OnTick(u8 *g, u32 *ev) {
  if (!OPT_DIRTY) return;
  if (!NO_MUSIC_HW) {
    hide(0x1c); hide(0x1f); hide(0x20); hide(0x1b); hide(0x1d); hide(0x1e);
    if (!NO_MUSIC_HW) { hide(0x1b); hide(0x1d); hide(0x1e); }
  }
  state(0x1c, !SND_MUTED);
  state(0x1b, MUSIC_ON);
  state(0x22, 1); state(0x21, 0); state(0x24, 1); state(0x23, 0);
  if (DETAIL >= 0x64) { state(0x27, 1); state(0x25, 0); state(0x26, 0); }
  else if (DETAIL <= 0x41) { state(0x25, 1); state(0x27, 0); state(0x26, 0); }
  else { state(0x26, 1); state(0x25, 0); state(0x27, 0); }
  state(0x2c, !GLOBAL(0x004ab860, s32));
  if (GLOBAL(0x004ab8d0, s32)) state(0x2d, 1);
  if (GLOBAL(0x004a11c0, s32)) state(0x2e, 1);
  if (GLOBAL(0x004a0fdc, s32)) state(0x28, 1);
  if (LANGUAGE == 0) { state(0x29, 1); state(0x2a, 0); state(0x2b, 0); }
  else if (LANGUAGE == 2) { state(0x2a, 1); state(0x29, 0); state(0x2b, 0); }
  else { state(0x2b, 1); state(0x29, 0); state(0x2a, 0); }
  OPT_DIRTY = 0;
  top_dirty();
}

const Hook gumpopt_hooks[] = {
  {0x00415f90, (void *)GumpT200_ctor, "GumpT200_ctor"},
  {0x00415fc0, (void *)GumpT200_Destroy, "GumpT200_Destroy"},
  {0x00415fe0, (void *)GumpT200_dtor, "GumpT200_dtor"},
  {0x00415ff0, (void *)GumpT200_OnButton1Down, "GumpT200_OnButton1Down"},
  {0x00416080, (void *)GumpT200_OnPointerMove, "GumpT200_OnPointerMove"},
  {0x00416120, (void *)GumpT200_OnButtonUp, "GumpT200_OnButtonUp"},
  {0x004161e0, (void *)GumpT200_OnMessage, "GumpT200_OnMessage"},
  {0x00416220, (void *)GumpT200_OnBroadcast, "GumpT200_OnBroadcast"},
  {0x00416230, (void *)GumpT201_ctor, "GumpT201_ctor"},
  {0x00416260, (void *)GumpT201_Destroy, "GumpT201_Destroy"},
  {0x00416280, (void *)GumpT201_dtor, "GumpT201_dtor"},
  {0x00416290, (void *)GumpT201_Draw, "GumpT201_Draw"},
  {0x00416370, (void *)GumpT201_OnMessage, "GumpT201_OnMessage"},
  {0x004167a0, (void *)GumpT201_OnBroadcast, "GumpT201_OnBroadcast"},
  {0x004167b0, (void *)GumpT201_OnTick, "GumpT201_OnTick"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_go_seed, g_go_fold, g_go_ev[8], g_go_vt[24];
static u8 g_go_g[0xb0], g_go_f[0xa0], g_go_f2[0xa0], g_go_top[0x60], g_go_fonts[0x20], g_go_parent[4];
static u32 go_rand(void) { g_go_seed = g_go_seed * 1103515245u + 12345u; return g_go_seed >> 8; }
static s32 go_r(s32 lo, s32 hi) { return lo + (s32)(go_rand() % (u32)(hi - lo + 1)); }
static u32 go_word(void) { return ((go_rand() << 8) ^ go_rand()) | 0x10000000u; }
static u32 go_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void go_mix(u32 v) { g_go_fold = g_go_fold * 31 + v; }
static s32 go_fold_n(u32 ecx, const u32 *a, int n) { u32 v = go_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + go_canon(a[i]); go_mix(v); return (s32)go_word(); }
static s32 go_f0(u32 ecx, const u32 *a) { return go_fold_n(ecx, a, 0); }
static s32 go_f1(u32 ecx, const u32 *a) { return go_fold_n(ecx, a, 1); }
static s32 go_f2(u32 ecx, const u32 *a) { return go_fold_n(ecx, a, 2); }
static s32 go_f4(u32 ecx, const u32 *a) { return go_fold_n(ecx, a, 4); }
static s32 go_this3(u32 ecx, const u32 *a) { go_fold_n(ecx, a, 3); return (s32)ecx; }
static s32 go_this5(u32 ecx, const u32 *a) { go_fold_n(ecx, a, 5); I32(ecx, 0x8c) = go_r(0, 12); I32(ecx, 0x74) = go_r(0, 12); return (s32)ecx; }
static s32 go_bool(u32 ecx, const u32 *a) { go_mix(go_canon(ecx) + 3 * go_canon(a[0])); return go_rand() % 3 ? (s32)go_word() : 0; }
static s32 go_bool0(u32 ecx, const u32 *a) { go_mix(go_canon(ecx)); return go_rand() % 3 ? (s32)go_word() : 0; }
static s32 go_byte(u32 ecx, const u32 *a) { go_mix(go_canon(ecx)); return (s32)(go_word() & ~0xffu) | (go_rand() & 1); }
static s32 go_set(u32 ecx, const u32 *a) { go_mix(go_canon(ecx)); for (int i = 0; i < 7; i++) { go_mix(go_canon(a[i])); ((u32 *)ecx)[i] = a[i]; } return (s32)ecx; }
static s32 go_send(u32 ecx, const u32 *a) { go_mix(go_canon(ecx) + 3 * a[6]); return 0; }
static s32 go_sprintf(u32 ecx, const u32 *a) { go_mix(go_canon(a[0]) + 3 * a[1] + 5 * a[2]); return 0; }
static s32 go_text(u32 ecx, const u32 *a) { go_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * go_canon(a[4]) + 13 * a[5]); return 0; }
/* the script runner: its words up to the end mark */
static s32 go_run(u32 ecx, const u32 *a) { for (int i = 0; i < 8; i++) { go_mix(a[i]); if (a[i] == END) break; } return 0; }
static const struct { u32 a; u8 n; } go_globs[] = {
  {0x0049f280, 4}, {0x0049f278, 4}, {0x0049f27c, 4}, {0x004a3a94, 1}, {0x004a3a48, 1}, {0x0049f744, 4}, {0x004a11cc, 4},
  {0x004a7b60, 4}, {0x004ab858, 4}, {0x004a7b4c, 4}, {0x004ab7b0, 4}, {0x004a0fdc, 4}, {0x004a9720, 4}, {0x0049f710, 1},
  {0x0049f714, 1}, {0x004ab920, 4}, {0x004a3580, 4}, {0x004a3590, 4}, {0x004a3594, 4}, {0x004ab860, 4}, {0x004ab8d0, 4},
  {0x004a11c0, 4}, {0x004a95d0, 4}, {0x0049f97c, 4}, {0x004b2000, 4}, {0x004b2004, 4}, {0x004b2008, 4}, {0x004b200c, 4},
};
enum { NG = sizeof go_globs / sizeof go_globs[0] };
static u32 go_state(void) {
  u32 h = 0;
  for (int i = 0; i < NG; i++) h = h * 31 + (go_globs[i].n == 1 ? *(u8 *)go_globs[i].a : *(u32 *)go_globs[i].a);
  for (int i = 0; i < 0xb0; i += 4) h = h * 31 + *(u32 *)(g_go_g + i);
  for (int i = 0; i < 0x60; i += 4) h = h * 31 + *(u32 *)(g_go_top + i);
  return h;
}
static int t_gumpopt(void) {
  static const TraceDef defs[] = {
    {0x00490810, 1, 0, 1, 0, 0, go_f1}, {0x00490820, 3, 0, 1, 0, 0, go_sprintf}, {0x004753e1, 6, 0, 1, 0, 0, go_text},
    {0x004826a0, 0, 1, 0, 0, 0, go_bool0}, {0x004813c0, 1, 1, 0, 0, 0, go_bool}, {0x00482350, 1, 1, 0, 0, 0, go_f1},
    {0x00482360, 0, 1, 0, 0, 0, go_f0}, {0x00482650, 7, 1, 0, 0, 0, go_set}, {0x00482690, 0, 1, 0, 0, 0, go_f0},
    {0x00481ad0, 8, 1, 0, 0, 0, go_send}, {0x0045df30, 2, 0, 1, 0, 0, go_f2}, {0x00438f60, 4, 1, 0, 0, 0, go_f4},
    {0x00436480, 0, 0, 1, 0, 0, go_run}, {0x00439190, 0, 1, 0, 0, 0, go_byte}, {0x00439370, 1, 1, 0, 0, 0, go_f1},
    {0x004397e0, 0, 0, 1, 0, 0, go_f0}, {0x004393f0, 0, 1, 0, 0, 0, go_f0}, {0x00403d40, 0, 0, 1, 0, 0, go_f0},
    {0x0041db50, 1, 0, 1, 0, 0, go_f1}, {0x0046c6e0, 0, 1, 0, 0, 0, go_f0}, {0x00401360, 3, 1, 0, 0, 0, go_this3},
    {0x004013c0, 0, 1, 0, 0, 0, go_f0}, {0x00402a40, 5, 1, 0, 0, 0, go_this5}, {0x00402c30, 0, 1, 0, 0, 0, go_f0},
    {0x00415fe0, 0, 1, 0, 0, 0, go_f0}, {0x00416280, 0, 1, 0, 0, 0, go_f0},
    {0, 1, 1, 0, 0, 0, go_f1}, {0, 1, 1, 0, 0, 0, go_f1},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumpopt_hooks / sizeof gumpopt_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_go_vt[0x48 / 4] = (u32)g_trace_thunks[ND - 1];
  g_go_vt[0x24 / 4] = (u32)g_trace_thunks[ND - 2];
  u32 keep[NG];
  for (int i = 0; i < NG; i++) keep[i] = go_globs[i].n == 1 ? *(u8 *)go_globs[i].a : *(u32 *)go_globs[i].a;
  int bad = 0;
  for (int it = 0; it < 6000; it++) {
    const Hook *hk = &gumpopt_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_go_seed = seed; g_go_fold = 0;
      for (int i = 0; i < 0xb0; i += 4) *(u32 *)(g_go_g + i) = go_rand() & 1 ? (u32)go_r(-1, 9) : go_word();
      *(u32 *P32 *)g_go_g = g_go_vt;
      I32(g_go_g, 0x74) = go_r(0, 3); I32(g_go_g, 0x90) = go_rand() & 1 ? 0 : (s32)go_word();
      for (int i = 0; i < 0x60; i += 4) *(u32 *)(g_go_top + i) = go_word();
      for (int i = 0; i < 0x20; i += 4) *(u32 *)(g_go_fonts + i) = go_word();
      for (int i = 0; i < NG; i++) {
        u32 v = go_rand() & 1 ? (u32)go_r(-1, 11) : go_word();
        if (go_globs[i].n == 1) *(u8 *)go_globs[i].a = (u8)(go_rand() % 3 ? go_r(0, 1) : go_word());
        else *(u32 *)go_globs[i].a = v;
      }
      DETAIL = go_rand() & 1 ? (u32)go_r(0x40, 0x65) : go_word();
      LANGUAGE = go_r(0, 3); FONTS = g_go_fonts; SCREEN = (u8 *)g_go_parent;
      STACK_TOP = go_r(0, 3); STACK[STACK_TOP] = g_go_top;
      for (int i = 0; i < 8; i++) g_go_ev[i] = go_rand() & 1 ? (u32)go_r(-1, 3) : go_word();
      if (go_rand() & 1) g_go_ev[3] = go_rand() & 1 ? 0xffffffffu : (go_rand() & 1 ? go_word() & 0xffff0000u : 0) | (u32)go_r(0, 2);
      if (go_rand() & 1) g_go_ev[1] = (u32)go_r(12, 40);
      if (x == 0x00416370 && go_rand() % 3) {   /* the messages, near the volume limits */
        g_go_ev[3] = 0xffffffffu; g_go_ev[1] = (u32)go_r(15, 38);
        SND_VOLUME = go_r(0, 2); MUSIC_VOLUME = go_r(9, 11); LANGUAGE = go_r(0, 3);
      }
      s32 a0 = go_r(-1, 9);
      u32 w1 = go_word();
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00415f90: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32))fn)(g_go_g, g_go_f, g_go_f2, g_go_parent, a0, w1); break;
        case 0x00416230: r = ((u32(__thiscall *)(u8 *, u8 *, s32, u32))fn)(g_go_g, g_go_parent, a0, w1); break;
        case 0x00415fc0: case 0x00416260: r = ((u32(__thiscall *)(u8 *, u32))fn)(g_go_g, (u32)go_r(0, 3)); break;
        case 0x00415fe0: case 0x00416280: ((void(__fastcall *)(u8 *))fn)(g_go_g); break;
        case 0x00416290: ((void(__thiscall *)(u8 *, s32, s32))fn)(g_go_g, go_r(0, 300), go_r(0, 200)); break;
        default: ((void(__thiscall *)(u8 *, u32 *))fn)(g_go_g, g_go_ev); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = go_state(); rv[s] = r; fo[s] = g_go_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = 0; i < NG; i++) { if (go_globs[i].n == 1) *(u8 *)go_globs[i].a = (u8)keep[i]; else *(u32 *)go_globs[i].a = keep[i]; }
  return bad;
}
const Test gumpopt_tests[] = {{"options gumps", t_gumpopt}, {0}};
#else
const Test gumpopt_tests[] = {{0}};
#endif
