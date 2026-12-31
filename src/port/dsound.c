/* The DirectSound layer: the device (dsound.dll loaded by hand), the
   primary buffer's format and 32 channels, each a secondary buffer
   playing one sample (duplicated from a playing copy of the same sample
   when there is one). Ported from the assembly.

   Channel (0x20, at 0x4aad08): +0 sample id, +4 data, +8 buffer, +0xc
   pan, +0x10 volume, +0x14 length, +0x18 flags (1 playing, 2 looping),
   +0x1c from the request. Request: +0 id, +4 data, +0xc pan, +0x10
   volume, +0x14 length, +0x18 flags (2 loop, 4 static), +0x1c. Errors go
   to 0x4a2658. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
/* COM: stdcall, this first */
#define COM(o, off, T) ((T)(*(void *P32 *P32 *)(o))[(off) / 4])
typedef s32(__stdcall *Com1)(u8 *);
typedef s32(__stdcall *Com2)(u8 *, u32);
typedef s32(__stdcall *Com3)(u8 *, u32, u32);
typedef s32(__stdcall *Com4)(u8 *, u32, u32, u32);
typedef s32(__stdcall *Com5)(u8 *, u32, u32, u32, u32);
typedef s32(__stdcall *Com8)(u8 *, u32, u32, u32, u32, u32, u32, u32);
#define X_ReapFinished ORIG(0x0041e410, void(__cdecl *)(void))
#define X_LoadDirectSound ORIG(0x0041e190, u8(__cdecl *)(void))
#define X_UnloadLibrary ORIG(0x0041e270, void(__cdecl *)(void))
#define X_Release ORIG(0x0041e3a0, void(__cdecl *)(u8 *))
#define X_Start ORIG(0x0041e6d0, u8 *(__cdecl *)(u8 *, const u8 *))

#define g_DS GLOBAL(0x004a2650, u8 *P32)
#define g_Primary GLOBAL(0x004a2654, u8 *P32)
#define g_DSError GLOBAL(0x004a2658, s32)
typedef s32(__stdcall *DSCreateFn)(u32, u8 *P32 *, u32);
#define g_DSCreate GLOBAL(0x004a265c, DSCreateFn P32)
#define g_DSModule GLOBAL(0x004a2660, u32)
#define k_LoadLibraryA_ NAT(*(u32(__stdcall *P32 *)(const char *))0x004b5338)
#define k_GetModuleHandleA NAT(*(u32(__stdcall *P32 *)(const char *))0x004b5368)
#define k_GetProcAddress NAT(*(void *(__stdcall *P32 *)(u32, const char *))0x004b536c)
#define k_FreeLibrary NAT(*(s32(__stdcall *P32 *)(u32))0x004b533c)
#define CH0 ((u8 *)0x004aad08)
#define CHEND ((u8 *)0x004ab108)

/* 0041e0c0 */
u8 *__fastcall SoundChannel_ctor(u8 *c) { for (int k = 0; k < 8; k++) U32(c, 4 * k) = 0; return c; }
/* 0041e0e0 */
u8 *__cdecl DSound_GetDevice(void) { return g_DS; }
/* 0041e0f0 */
u8 *__cdecl DSound_GetPrimaryBuffer(void) { return g_Primary; }

/* 0041e100: the device for the window (priority level) */
u8 __cdecl DSound_Init(u32 hwnd) {
  if (!g_DSCreate && !X_LoadDirectSound()) return 0;
  if (g_DS) { g_DSError = 2; return 0; }
  if (!NAT(g_DSCreate)(0, &g_DS, 0)) {
    if (!COM(g_DS, 0x18, Com3)(g_DS, hwnd, 3)) return 1;
    g_DSError = 1;
  } else g_DSError = 5;
  if (g_DS) COM(g_DS, 8, Com1)(g_DS);
  g_DS = 0;
  return 0;
}

/* 0041e190: dsound.dll loaded (LoadLibraryA's handle kept, to free), then
   GetModuleHandleA's searched for DirectSoundCreate */
u8 __cdecl Sound_LoadDirectSound(void) {
  char name[12];
  for (int k = 0; k < 11; k++) name[k] = ((const char *)0x004a2678)[k];
  g_DSModule = k_LoadLibraryA_(name);
  if (!g_DSModule) return 0;
  u32 h = k_GetModuleHandleA(name);
  if (!h) return 0;
  g_DSCreate = (DSCreateFn)k_GetProcAddress(h, (const char *)0x004a2664);
  return g_DSCreate != 0;
}

/* 0041e200 */
u8 __cdecl DSound_Shutdown(void) {
  if (!g_DS) { g_DSError = 3; return 0; }
  for (u8 *c = CH0; c < CHEND; c += 0x20) X_Release(c);
  if (g_Primary) { COM(g_Primary, 8, Com1)(g_Primary); g_Primary = 0; }
  COM(g_DS, 8, Com1)(g_DS);
  g_DS = 0;
  X_UnloadLibrary();
  return 1;
}

/* 0041e270 */
void __cdecl DSound_UnloadLibrary(void) {
  if (!g_DSModule) return;
  g_DSCreate = 0;
  k_FreeLibrary(g_DSModule);
  g_DSModule = 0;
}

/* 0041e2a0: the primary buffer (made once) set to the format */
u8 __cdecl DSound_SetPrimaryFormat(const u8 *wf) {
  if (!g_DS) { g_DSError = 3; return 0; }
  if (!g_Primary) {
    u32 desc[5] = {0x14, 1, 0, 0, 0};
    COM(g_DS, 0xc, Com4)(g_DS, (u32)desc, (u32)&g_Primary, 0);
  }
  if (!g_Primary) { g_DSError = 1; return 0; }
  if (!COM(g_Primary, 0x38, Com2)(g_Primary, (u32)wf)) return 1;
  g_DSError = 4;
  return 0;
}

/* 0041e350 */
u8 __cdecl SoundChannel_SetVolume(u8 *c, s32 v) {
  if (!c || !PTR(c, 8)) { g_DSError = 6; return 0; }
  if (COM(PTR(c, 8), 0x3c, Com2)(PTR(c, 8), (u32)v)) { g_DSError = 5; return 0; }
  I32(c, 0x10) = v;
  return 1;
}

/* 0041e3a0 */
void __cdecl SoundChannel_Release(u8 *c) {
  if (PTR(c, 8)) {
    COM(PTR(c, 8), 0x48, Com1)(PTR(c, 8));
    COM(PTR(c, 8), 8, Com1)(PTR(c, 8));
    PTR(c, 8) = 0;
  }
  U32(c, 0x18) &= ~1u;
}

/* 0041e3d0: fn(channel, channel, ctx) for each playing channel until one
   returns 0; that result */
u8 __cdecl SoundChannels_ForEach(u8(__cdecl *fn)(u8 *, u8 *, s32), s32 ctx) {
  u8 r = 0;
  X_ReapFinished();
  for (u8 *c = CH0; c < CHEND; c += 0x20) {
    if (!(U32(c, 0x18) & 1)) continue;
    r = fn(c, c, ctx);
    if (!r) break;
  }
  return r;
}

/* 0041e410: channels whose buffer stopped marked idle (a lost buffer
   released) */
void __cdecl SoundChannels_ReapFinished(void) {
  for (u8 *c = CH0; c < CHEND; c += 0x20) {
    u32 fl = U32(c, 0x18);
    if (!(fl & 1)) continue;
    u8 *b = PTR(c, 8);
    if (!b) { U32(c, 0x18) = fl & ~1u; continue; }
    u32 st;
    if (!COM(b, 0x24, Com2)(b, (u32)&st)) {
      if (st & 5) continue;
      if (st & 2) { COM(PTR(c, 8), 8, Com1)(PTR(c, 8)); PTR(c, 8) = 0; }
    }
    U32(c, 0x18) &= ~1u;
  }
}

/* 0041e480 */
u8 __cdecl SoundChannel_Stop(u8 *c) {
  if (!c) { g_DSError = 6; return 0; }
  if (PTR(c, 8)) COM(PTR(c, 8), 0x48, Com1)(PTR(c, 8));
  U32(c, 0x18) &= ~1u;
  return 1;
}

/* 0041e4b0: an idle channel that last played the sample is reused; else
   a free one (preferably without a buffer) gets a duplicate of a playing
   copy, or a new buffer filled from the sample; the channel started (0
   when none is free or DirectSound fails) */
u8 *__cdecl DSound_PlaySample(const u8 *rq, const u8 *wf) {
  u8 *same = 0, *free = 0;
  X_ReapFinished();
  for (u8 *c = CH0; c < CHEND; c += 0x20) {
    if (!(U32(c, 0x18) & 1)) {
      u8 *b = PTR(c, 8);
      if (b && I32(c, 0) == I32(rq, 0)) return X_Start(c, rq);
      if (!free || !b) free = c;
    } else if (I32(c, 0) == I32(rq, 0)) same = c;
  }
  if (!free) {
    if (same) return X_Start(same, rq);
    g_DSError = 7;
    return 0;
  }
  if (PTR(free, 8)) COM(PTR(free, 8), 8, Com1)(PTR(free, 8));
  for (int k = 0; k < 8; k++) U32(free, 4 * k) = 0;
  u8 *P32 nb;   /* (out-parameters the COM calls write as 4 bytes) */
  if (same) {
    if (COM(g_DS, 0x14, Com3)(g_DS, (u32)PTR(same, 8), (u32)&nb)) { g_DSError = 5; return 0; }
    I32(free, 0) = I32(same, 0);
    PTR(free, 4) = PTR(same, 4);
    PTR(free, 8) = nb;
    I32(free, 0x14) = I32(same, 0x14);
    return X_Start(free, rq);
  }
  u32 desc[5] = {0x14, (U32(rq, 0x18) & 4) ? 0xc2u : 0xc0u, U32(rq, 0x14), 0, (u32)wf};
  if (COM(g_DS, 0xc, Com4)(g_DS, (u32)desc, (u32)&nb, 0)) { g_DSError = 5; return 0; }
  I32(free, 0) = I32(rq, 0);
  PTR(free, 4) = PTR(rq, 4);
  PTR(free, 8) = nb;
  I32(free, 0x14) = I32(rq, 0x14);
  u8 *P32 p1, *P32 p2;
  u32 n1, n2;
  if (COM(nb, 0x2c, Com8)(nb, 0, U32(rq, 0x14), (u32)&p1, (u32)&n1, (u32)&p2, (u32)&n2, 0)) { g_DSError = 5; return 0; }
  if (n1 > U32(rq, 0x14)) n1 = U32(rq, 0x14);
  const u8 *s = PTR(rq, 4);
  for (u32 k = 0; k < n1; k++) p1[k] = s[k];
  COM(nb, 0x4c, Com5)(nb, (u32)p1, n1, (u32)p2, 0);
  return X_Start(free, rq);
}

/* 0041e6d0: stopped, panned, set to the volume, rewound and played
   (looping when asked); the flags follow */
u8 *__cdecl SoundChannel_Start(u8 *c, const u8 *rq) {
  COM(PTR(c, 8), 0x48, Com1)(PTR(c, 8));
  if (!COM(PTR(c, 8), 0x40, Com2)(PTR(c, 8), U32(rq, 0xc))) I32(c, 0xc) = I32(rq, 0xc);
  if (!COM(PTR(c, 8), 0x3c, Com2)(PTR(c, 8), U32(rq, 0x10))) I32(c, 0x10) = I32(rq, 0x10);
  COM(PTR(c, 8), 0x34, Com2)(PTR(c, 8), 0);
  COM(PTR(c, 8), 0x30, Com4)(PTR(c, 8), 0, 0, (U32(rq, 0x18) & 2) >> 1);
  u32 fl = (U32(c, 0x18) & ~2u) | 1;
  if (U32(rq, 0x18) & 2) fl |= 2;
  U32(c, 0x18) = fl;
  I32(c, 0x1c) = I32(rq, 0x1c);
  return c;
}

const Hook dsound_hooks[] = {
  {0x0041e0c0, (void *)SoundChannel_ctor, "SoundChannel_ctor"},
  {0x0041e0e0, (void *)DSound_GetDevice, "DSound_GetDevice"},
  {0x0041e0f0, (void *)DSound_GetPrimaryBuffer, "DSound_GetPrimaryBuffer"},
  {0x0041e100, (void *)DSound_Init, "DSound_Init"},
  {0x0041e190, (void *)Sound_LoadDirectSound, "Sound_LoadDirectSound"},
  {0x0041e200, (void *)DSound_Shutdown, "DSound_Shutdown"},
  {0x0041e270, (void *)DSound_UnloadLibrary, "DSound_UnloadLibrary"},
  {0x0041e2a0, (void *)DSound_SetPrimaryFormat, "DSound_SetPrimaryFormat"},
  {0x0041e350, (void *)SoundChannel_SetVolume, "SoundChannel_SetVolume"},
  {0x0041e3a0, (void *)SoundChannel_Release, "SoundChannel_Release"},
  {0x0041e3d0, (void *)SoundChannels_ForEach, "SoundChannels_ForEach"},
  {0x0041e410, (void *)SoundChannels_ReapFinished, "SoundChannels_ReapFinished"},
  {0x0041e480, (void *)SoundChannel_Stop, "SoundChannel_Stop"},
  {0x0041e4b0, (void *)DSound_PlaySample, "DSound_PlaySample"},
  {0x0041e6d0, (void *)SoundChannel_Start, "SoundChannel_Start"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: the channel table and device globals saved and set per
   case; a fake device and buffers whose vtables are trace thunks; the
   imports swapped for thunks */
static u8 g_ds_ar[0x1000] __attribute__((aligned(16)));
enum { D_DEV = 0x00, D_DVT = 0x20, D_BVT = 0x80, D_BUF = 0x100 /* 8 x 0x10 */, D_RQ = 0x180, D_WF = 0x1c0, D_DATA = 0x200, D_LOCK = 0x600 };
static u32 g_ds_seed, g_ds_n;
static u32 dsh(u32 k) { u32 h = g_ds_seed ^ (k * 0x9e3779b9u); h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; return h ^ (h >> 16); }
static s32 dss(s32 lo, s32 hi) { return lo + (s32)(dsh(g_ds_n++) % (u32)(hi - lo + 1)); }
static s32 dsr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 ds_hr(u32 ecx, const u32 *a) { return dss(0, 4) ? 0 : (s32)0x88780000 + dss(0, 0x100); }
static s32 ds_create(u32 ecx, const u32 *a) {   /* (dev, desc, &buf, 0): the descriptor and a buffer */
  const u32 *d = (const u32 *)a[1];
  s32 r = (s32)(d[0] ^ d[1] * 3 ^ d[2] * 5 ^ d[3] * 7);
  if (d[1] != 1) r ^= *(const s32 *)d[4];   /* (secondary: the format's first word) */
  if (dss(0, 4)) { *(u8 *P32 *)a[2] = g_ds_ar + D_BUF + 0x10 * dss(0, 7); return 0; }
  if (dss(0, 1)) *(u8 *P32 *)a[2] = 0;
  return r | 1;
}
static s32 ds_dup(u32 ecx, const u32 *a) { if (dss(0, 4)) { *(u8 *P32 *)a[2] = g_ds_ar + D_BUF + 0x10 * dss(0, 7); return 0; } return 1; }
static s32 ds_status(u32 ecx, const u32 *a) { *(u32 *)a[1] = (u32)dss(0, 7); return dss(0, 5) ? 0 : 1; }
static s32 ds_lock(u32 ecx, const u32 *a) {   /* (buf, 0, n, &p1, &n1, &p2, &n2, 0) */
  if (!dss(0, 5)) return 1;
  *(u8 *P32 *)a[3] = g_ds_ar + D_LOCK; *(u32 *)a[4] = (u32)(dss(0, 1) ? a[2] : (u32)dss(0, 0x300));
  *(u8 *P32 *)a[5] = 0; *(u32 *)a[6] = (u32)dss(0, 9);
  return 0;
}
static s32 ds_dscreate(u32 ecx, const u32 *a) { if (dss(0, 3)) { *(u8 *P32 *)a[1] = g_ds_ar + D_DEV; return 0; } return 5; }
static s32 ds_module(u32 ecx, const u32 *a) { const char *n = (const char *)a[0]; return dss(0, 4) ? (s32)(0x10000000 + n[0] + n[9]) : 0; }
static s32 ds_proc(u32 ecx, const u32 *a);
static s32 ds_cb(u32 ecx, const u32 *a) { return dss(0, 5) ? 1 : 0; }
static s32 ds_start(u32 ecx, const u32 *a) { return (s32)a[0]; }
static s32 ds_loadds(u32 ecx, const u32 *a);   /* (below: it needs the thunk numbers) */
enum { DT_REL, DT_CREATE, DT_DUP, DT_COOP, DT_STATUS, DT_LOCK, DT_PLAY, DT_POS, DT_FMT, DT_VOL, DT_PAN, DT_STOP, DT_UNLOCK,
       DT_GETMOD, DT_LOADLIB, DT_PROC, DT_FREELIB, DT_DSCREATE, DT_CB, NDT };
static s32 ds_loadds(u32 ecx, const u32 *a) {   /* (success leaves DirectSoundCreate found, as the real one does) */
  if (!dss(0, 5)) return 0;
  GLOBAL(0x004a265c, void *P32) = g_trace_thunks[DT_DSCREATE];
  return 1;
}
static s32 ds_proc(u32 ecx, const u32 *a) { return dss(0, 3) ? (s32)g_trace_thunks[DT_DSCREATE] : 0; }
static int t_dsound(void) {
  int bad = 0;
  static const TraceDef defs[] = {
    {0, 1, 0, 0}, {0, 4, 0, 0, 0, 0, ds_create}, {0, 3, 0, 0, 0, 0, ds_dup}, {0, 3, 0, 0, 0, 0, ds_hr}, {0, 2, 0, 0, 0, 0, ds_status},
    {0, 8, 0, 0, 0, 0, ds_lock}, {0, 4, 0, 0}, {0, 2, 0, 0}, {0, 2, 0, 0, 0, 0, ds_hr}, {0, 2, 0, 0, 0, 0, ds_hr}, {0, 2, 0, 0, 0, 0, ds_hr},
    {0, 1, 0, 0}, {0, 5, 0, 0}, {0, 1, 0, 0, 0, 0, ds_module}, {0, 1, 0, 0, 0, 0, ds_module}, {0, 2, 0, 0, 0, 0, ds_proc}, {0, 1, 0, 0},
    {0, 3, 0, 0, 0, 0, ds_dscreate}, {0, 3, 0, 1, 0, 0, ds_cb},
    {0x0041e410, 0, 0, 1}, {0x0041e190, 0, 0, 1, 0, 0, ds_loadds}, {0x0041e270, 0, 0, 1}, {0x0041e3a0, 1, 0, 1}, {0x0041e6d0, 2, 0, 1, 0, 0, ds_start},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static TraceDef wd[ND];
  static u8 chsave[0x400], chin[0x400], chout[2][0x400], save[sizeof g_ds_ar], mout[2][sizeof g_ds_ar];
  u32 gsave[5], iat[4];
  for (int k = 0; k < 5; k++) gsave[k] = ((u32 *)0x004a2650)[k];
  for (int k = 0; k < 4; k++) iat[k] = ((u32 *)0x004b5338)[k == 0 ? 0 : k == 1 ? 12 : k == 2 ? 13 : 1];
  for (int k = 0; k < 0x400; k++) chsave[k] = CH0[k];
  enum { NH = sizeof dsound_hooks / sizeof dsound_hooks[0] - 1 };
  for (int it = 0; it < 30000; it++) {
    const Hook *hk = &dsound_hooks[it % NH];
    u32 x = hk->addr;
    rng_fill(g_ds_ar, sizeof g_ds_ar);
    #define DB(o) (g_ds_ar + (o))
    PTR(DB(D_DEV), 0) = DB(D_DVT);
    for (int k = 0; k < 8; k++) PTR(DB(D_BUF + 0x10 * k), 0) = DB(D_BVT);
    s32 nid = dsr(1, 6);
    for (int c = 0; c < 32; c++) {
      u8 *ch = chin + 0x20 * c;
      for (int k = 0; k < 0x20; k++) ch[k] = (u8)rng_next();
      I32(ch, 0) = dsr(0, nid);
      U32(ch, 0x18) = (u32)dsr(0, 3) | (rng_next() & 0xfffffff0u & (dsr(0, 3) ? 0 : ~0u));
      PTR(ch, 8) = (U32(ch, 0x18) & 1) || dsr(0, 2) || x == 0x0041e6d0 ? DB(D_BUF + 0x10 * dsr(0, 7)) : 0;   /* (playing ones and Start's are used unchecked) */
    }
    if (dsr(0, 3) == 0) for (int c = 0; c < 32; c++) U32(chin + 0x20 * c, 0x18) |= 1;   /* none free */
    u8 *rq = DB(D_RQ);
    I32(rq, 0) = dsr(0, nid); PTR(rq, 4) = DB(D_DATA); U32(rq, 0x14) = (u32)dsr(0, 0x300); U32(rq, 0x18) = rng_next() & (dsr(0, 1) ? 6 : ~0u);
    u32 gin[5] = {dsr(0, 4) || x == 0x0041e4b0 ? (u32)DB(D_DEV) : 0, dsr(0, 1) ? (u32)DB(D_BUF + 0x10 * dsr(0, 7)) : 0, rng_next(),
                  dsr(0, 1) ? (u32)g_trace_thunks[DT_DSCREATE] : 0, dsr(0, 1) ? 0x10001234u : 0};
    if (x == 0x0041e100 && dsr(0, 1)) gin[0] = 0;
    int cix = dsr(0, 31), pick = dsr(0, 3);
    s32 vol = (s32)rng_next(), ctx = (s32)rng_next();
    u32 seed = rng_next();
    for (u32 i = 0; i < sizeof g_ds_ar; i++) save[i] = g_ds_ar[i];
    u32 ret[2] = {0, 0}, h[2], gout[2][5];
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_ds_ar; i++) g_ds_ar[i] = save[i];
      for (int k = 0; k < 0x400; k++) CH0[k] = chin[k];
      for (int k = 0; k < 5; k++) ((u32 *)0x004a2650)[k] = gin[k];
      g_ds_seed = seed; g_ds_n = 0;
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(wd, ND);
      static const u8 dslot[] = {DT_REL, 8, DT_CREATE, 0xc, DT_DUP, 0x14, DT_COOP, 0x18};
      static const u8 bslot[] = {DT_REL, 8, DT_STATUS, 0x24, DT_LOCK, 0x2c, DT_PLAY, 0x30, DT_POS, 0x34, DT_FMT, 0x38, DT_VOL, 0x3c, DT_PAN, 0x40, DT_STOP, 0x48, DT_UNLOCK, 0x4c};
      for (u32 k = 0; k < sizeof dslot; k += 2) PTR(DB(D_DVT), dslot[k + 1]) = (u8 *)g_trace_thunks[dslot[k]];
      for (u32 k = 0; k < sizeof bslot; k += 2) PTR(DB(D_BVT), bslot[k + 1]) = (u8 *)g_trace_thunks[bslot[k]];
      ((void *P32 *)0x004b5338)[0] = g_trace_thunks[DT_GETMOD]; ((void *P32 *)0x004b5338)[12] = g_trace_thunks[DT_LOADLIB];
      ((void *P32 *)0x004b5338)[13] = g_trace_thunks[DT_PROC]; ((void *P32 *)0x004b5338)[1] = g_trace_thunks[DT_FREELIB];
      if (gin[3]) GLOBAL(0x004a265c, void *P32) = g_trace_thunks[DT_DSCREATE];
      u8 *ch = pick ? CH0 + 0x20 * cix : 0;
      switch (x) {
        case 0x0041e0c0: ret[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(CH0 + 0x20 * cix); break;
        case 0x0041e0e0: case 0x0041e0f0: ret[s] = (u32)((u8 *(__cdecl *)(void))fn)(); break;
        case 0x0041e100: ret[s] = ((u8(__cdecl *)(u32))fn)(0x00ab0000) & 0xff; break;
        case 0x0041e190: case 0x0041e200: ret[s] = ((u8(__cdecl *)(void))fn)() & 0xff; break;
        case 0x0041e270: case 0x0041e410: ((void(__cdecl *)(void))fn)(); break;
        case 0x0041e2a0: ret[s] = ((u8(__cdecl *)(const u8 *))fn)(DB(D_WF)) & 0xff; break;
        case 0x0041e350: ret[s] = ((u8(__cdecl *)(u8 *, s32))fn)(ch, vol) & 0xff; break;
        case 0x0041e3a0: ((void(__cdecl *)(u8 *))fn)(CH0 + 0x20 * cix); break;
        case 0x0041e3d0: ret[s] = ((u8(__cdecl *)(void *, s32))fn)(g_trace_thunks[DT_CB], ctx) & 0xff; break;
        case 0x0041e480: ret[s] = ((u8(__cdecl *)(u8 *))fn)(ch) & 0xff; break;
        case 0x0041e4b0: ret[s] = (u32)((u8 *(__cdecl *)(const u8 *, const u8 *))fn)(rq, DB(D_WF)); break;
        default: ret[s] = (u32)((u8 *(__cdecl *)(u8 *, const u8 *))fn)(CH0 + 0x20 * cix, rq); break;
      }
      trace_end();
      ((u32 *)0x004b5338)[0] = iat[0]; ((u32 *)0x004b5338)[12] = iat[1]; ((u32 *)0x004b5338)[13] = iat[2]; ((u32 *)0x004b5338)[1] = iat[3];
      h[s] = trace_hash();
      for (int k = 0; k < 5; k++) gout[s][k] = ((u32 *)0x004a2650)[k];
      for (int k = 0; k < 0x400; k++) chout[s][k] = CH0[k];
      for (u32 i = 0; i < sizeof g_ds_ar; i++) mout[s][i] = g_ds_ar[i];
    }
    int dd = h[0] != h[1] || ret[0] != ret[1], gd = 0, md = 0, cd = 0;
    for (int k = 0; k < 5; k++) if (gout[0][k] != gout[1][k]) gd = k + 1;
    for (int k = 0; k < 0x400; k++) if (chout[0][k] != chout[1][k]) { cd = k + 1; break; }
    for (u32 i = 0; i < sizeof g_ds_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    dd |= gd || md || cd;
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x global %d chan %x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], gd, cd ? cd - 1 : 0, md ? md - 1 : 0);
    bad += dd;
  }
  for (int k = 0; k < 5; k++) ((u32 *)0x004a2650)[k] = gsave[k];
  for (int k = 0; k < 0x400; k++) CH0[k] = chsave[k];
  return bad;
}
const Test dsound_tests[] = {{"direct sound", t_dsound}, {0}};
#else
const Test dsound_tests[] = {{0}};
#endif
