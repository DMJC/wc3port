/* Sound control: the channel queries / stops / volume (through
   SoundChannels_ForEach callbacks) and the music state requests (the
   music player's +4 playing tune, +8 the base tune, +0xc the requested
   tune, +0x14 volume; the music thread moves +0xc into +4). Ported from
   the assembly. The ForEach callbacks are passed by their original
   addresses (hooked too), as the original passes them. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define VI32(p, o) (*(volatile s32 *)((u8 *)(p) + (o)))
typedef u8(__cdecl *ChanFn)(u8 *, u8 *, s32);
#define SoundChannel_SetVolume ORIG(0x0041e350, void(__cdecl *)(u8 *, s32))
#define SoundChannels_ForEach ORIG(0x0041e3d0, void(__cdecl *)(void *, s32))
#define SoundChannel_Stop ORIG(0x0041e480, void(__cdecl *)(u8 *))
#define Mission_CountActiveEnemies ORIG(0x00450c20, s32(__cdecl *)(void))
#define Mission_RunSceneEndProgram ORIG(0x00452e80, u8(__fastcall *)(u8 *))
#define Player_HullPercent ORIG(0x00452ee0, s32(__fastcall *)(u8 *))
#define k_Sleep NAT(*(void(__stdcall *P32 *)(u32))0x004b5310)

#define g_SoundOn GLOBAL(0x004a3a48, u8)
#define g_Music GLOBAL(0x004a3a74, u8 *P32)
#define g_ChanCount GLOBAL(0x004b0970, s32)
#define g_ChanVolume GLOBAL(0x004b096c, s32)
#define g_MusicVolume GLOBAL(0x004a3a8c, s32)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)

#define CB_STOP ((void *)0x00439100)
#define CB_STOPLOOP ((void *)0x00439160)
#define CB_COUNT ((void *)0x004391f0)
#define CB_LIMIT ((void *)0x004392a0)
#define CB_VOLUME ((void *)0x00439340)

/* a channel matches a sound id when the id is 0 or the channel's first
   word */
static int match(const u8 *rec, s32 id) { return !id || I32(rec, 0) == id; }

/* 00439100 */
u8 __cdecl SndCb_Stop(u8 *ch, u8 *rec, s32 id) { if (match(rec, id)) SoundChannel_Stop(ch); return 1; }
/* 00439160: looping ones (+0x18 bit 2) */
u8 __cdecl SndCb_StopLooping(u8 *ch, u8 *rec, s32 id) { if (match(rec, id) && U8(rec, 0x18) & 2) SoundChannel_Stop(ch); return 1; }
/* 004391f0 */
u8 __cdecl SndCb_Count(u8 *ch, u8 *rec, s32 id) { if (match(rec, id)) g_ChanCount++; return 1; }
/* 004392a0: all but the first two stopped */
u8 __cdecl SndCb_Limit(u8 *ch, u8 *rec, s32 id) {
  if (match(rec, id)) { g_ChanCount++; if (g_ChanCount >= 3) SoundChannel_Stop(ch); }
  return 1;
}
/* 00439340 */
u8 __cdecl SndCb_Volume(u8 *ch, u8 *rec, s32 id) { if (match(rec, id)) SoundChannel_SetVolume(ch, g_ChanVolume); return 1; }

/* 004390c0: one channel when given (and playing the id), else every
   channel playing it */
void __stdcall Sound_StopChannel(THIS_(void *this_unused) s32 id, u8 *ch) {
  if (!g_SoundOn) return;
  if ((u32)(unsigned long)ch != 0xffffffffu && ch) {   /* (-1 may come as a 32-bit int) */ if (I32(ch, 0) == id) SoundChannel_Stop(ch); return; }
  SoundChannels_ForEach(CB_STOP, id);
}
/* 00439120 */
void __cdecl Sound_StopEvery(void) { if (g_SoundOn) SoundChannels_ForEach(CB_STOP, 0); }
/* 00439140 */
void __stdcall Sound_StopAll(THIS_(void *this_unused) s32 id) { if (g_SoundOn) SoundChannels_ForEach(CB_STOPLOOP, id); }
/* 00439190 */
u8 __cdecl Music_IsActive(void) { return !(I32(g_Music, 0xc) < 0 && I32(g_Music, 4) < 0); }
/* 004391b0 */
u8 __stdcall Sound_IsPlaying(THIS_(void *this_unused) s32 id) {
  g_ChanCount = 0;
  if (g_SoundOn) SoundChannels_ForEach(CB_COUNT, id);
  return g_ChanCount != 0;
}
/* 00439210 */
s32 __cdecl Sound_CountPlaying(s32 id) {
  g_ChanCount = 0;
  if (g_SoundOn) SoundChannels_ForEach(CB_COUNT, id);
  return g_ChanCount;
}
/* 00439240 */
s32 __cdecl Sound_CountAllPlaying(void) {
  g_ChanCount = 0;
  if (g_SoundOn) SoundChannels_ForEach(CB_COUNT, 0);
  return g_ChanCount;
}
/* 00439270 */
void __cdecl Sound_LimitInstances(s32 id) {
  g_ChanCount = 0;
  if (g_SoundOn) SoundChannels_ForEach(CB_LIMIT, id);
}
/* a 0..10 volume as DirectSound hundredths of a dB: 0 silent (-10000),
   else (v * 0x8000 / 10, at most 0x8000) - 0x8000, / 16 */
static s32 db(s32 vol) {
  s32 v = (((vol << 8) / 10) << 15) >> 8;
  if (!v) return -10000;
  if ((u32)v >= 0x8000) v = 0x8000;
  return (v - 0x8000) / 16;
}
/* 004392d0 */
void __stdcall Sound_SetChannelVolume(THIS_(void *this_unused) s32 id, s32 vol) {
  if (!g_SoundOn) return;
  g_ChanVolume = db(vol);
  SoundChannels_ForEach(CB_VOLUME, id);
}
/* 00439370 */
void __stdcall Music_SetVolume(THIS_(void *this_unused) s32 vol) {
  if (!g_Music) return;
  g_MusicVolume = vol;
  s32 v = (((vol << 8) / 10) << 15) >> 8;
  if ((u32)v >= 0x8000) v = 0x8000;
  I32(g_Music, 0x14) = v ? (v - 0x8000) / 16 : -10000;
}
/* 004393f0: the request cleared until the thread has stopped; the
   flight-tune flags and the caller's +0x24 cleared */
void __fastcall WaveStream_StopAll(u8 *o) {
  if (!g_Music) return;
  while (VI32(g_Music, 0xc) >= 0 || VI32(g_Music, 4) >= 0) VI32(g_Music, 0xc) = -1;
  GLOBAL(0x004a3a9c, u8) = 0;
  GLOBAL(0x004a3aa0, u8) = 0;
  GLOBAL(0x004a3aa4, u8) = 0;
  U8(o, 0x24) = 0;
  GLOBAL(0x004a3a70, u8) = 0;
}
/* 00439440: a gameflow tune (0-6), stop (7, 9, 10) or back to the base
   tune (8, 11, 12, when nothing is requested); a new tune is waited for
   until the thread plays it */
void __stdcall Music_Request(THIS_(void *this_unused) u32 kind) {
  u8 *m = g_Music;
  if (!m) return;
  s32 t;
  switch (kind) {
    case 0: t = 0x19; break;
    case 1: t = 0x1b; break;
    case 2: t = 0x18; break;
    case 3: case 4: t = 0x1a; break;
    case 5: t = 0x1c; break;
    case 6: t = 0x1d; break;
    case 7: case 9: case 10: t = -1; I32(m, 0xc) = -1; break;
    case 8: case 11: case 12: t = I32(m, 0xc) == -1 ? I32(m, 8) : -1; break;
    default: t = -1; break;
  }
  m = g_Music;
  if (I32(m, 0xc) == -1) { if (t != -1) I32(m, 0xc) = t; return; }
  if (I32(m, 0xc) == t || t == -1) return;
  I32(m, 0xc) = t;
  while (VI32(g_Music, 4) != t) {}
}
/* 00439520: the in-flight tune: off without music; ejected / dead; the
   victory or defeat tune when no enemies are left; the base tune from the
   hull (combat) or the mission's tune; then one-shot requests and the
   transitions of the current request */
void __cdecl Music_UpdateFlightTune(void) {
  if (!g_SoundOn) return;
  u8 *m = g_Music;
  if (!GLOBAL(0x004a3a94, u8)) { I32(m, 0xc) = -1; return; }
  if (GLOBAL(0x004a2da0, u8)) { I32(m, 0xc) = 0x11; return; }
  if (GLOBAL(0x004a2d90, u8)) { I32(m, 0xc) = 0x12; return; }
  if (GLOBAL(0x004a3aa8, u8) && !Mission_CountActiveEnemies()) {
    if (Mission_RunSceneEndProgram(g_Mission)) { I32(g_Music, 0xc) = 0xf; return; }
    if (!Mission_RunSceneEndProgram(g_Mission)) I32(g_Music, 0xc) = 0x10;
    return;
  }
  if (Mission_CountActiveEnemies()) {
    s32 hp = Player_HullPercent(g_Mission);
    I32(g_Music, 8) = hp > 0x32 ? 9 : hp > 0xf ? 8 : 7;
  } else {
    I32(g_Music, 8) = GLOBAL(0x004a41b0, u8);
    GLOBAL(0x004b0964, u8) = 0;
  }
  if (GLOBAL(0x004a2d74, u8)) {
    GLOBAL(0x004a2d74, u8) = 0;
    if (I32(g_Music, 0xc) == 0xe || I32(g_Music, 0xc) == 0xd) return;
    s32 one = Mission_CountActiveEnemies() == 1;
    I32(g_Music, 0xc) = one ? 0xe : 0xd;
    return;
  }
  if (GLOBAL(0x004a2d78, u8)) {
    GLOBAL(0x004a2d78, u8) = 0;
    if (I32(g_Music, 0xc) == 0xe || I32(g_Music, 0xc) == 0xd) return;
    I32(g_Music, 0xc) = 0xe;
    return;
  }
  if (GLOBAL(0x004ab880, s32) == 1 && !GLOBAL(0x004a3a9c, u8)) { GLOBAL(0x004a3a9c, u8) = 1; I32(g_Music, 0xc) = 0xb; return; }
  if (GLOBAL(0x004ab880, s32) == 2 && !GLOBAL(0x004a3a9c, u8)) { GLOBAL(0x004a3a9c, u8) = 1; I32(g_Music, 0xc) = 0xc; return; }
  m = g_Music;
  switch (I32(m, 0xc)) {
    case -1: I32(m, 0xc) = I32(g_Music, 8); return;
    case 0: case 1: case 2: case 3: case 4: case 5: case 15: case 16:
      if (Mission_CountActiveEnemies()) { I32(g_Music, 0xc) = 6; GLOBAL(0x004b0964, u8) = 1; }
      return;
    case 6: case 7: case 8: case 9: case 11: case 12: case 13: case 14: case 17: case 18:
      if (GLOBAL(0x004a2d7c, u8)) { GLOBAL(0x004a2d7c, u8) = 0; I32(m, 0xc) = 0xa; }
      return;
    default: return;
  }
}
/* 004397a0 */
void __cdecl Music_StopAndWait(void) {
  if (!g_Music) return;
  I32(g_Music, 0xc) = -1;
  while (!(VI32(g_Music, 0xc) < 0 && VI32(g_Music, 4) < 0)) k_Sleep(1);
}
/* 004397e0 */
void __cdecl Music_ResumePrevious(void) {
  if (g_Music && (u32)I32(g_Music, 8) < 0x22) I32(g_Music, 0xc) = I32(g_Music, 8);
}
/* 00439810 */
u8 __cdecl Music_IsPlaying(void) { return g_Music && (u32)I32(g_Music, 4) < 0x22; }

const Hook sndctl_hooks[] = {
  {0x004390c0, (void *)Sound_StopChannel, "Sound_StopChannel"},
  {0x00439100, (void *)SndCb_Stop, "SndCb_Stop"},
  {0x00439120, (void *)Sound_StopEvery, "FUN_00439120"},
  {0x00439140, (void *)Sound_StopAll, "Sound_StopAll"},
  {0x00439160, (void *)SndCb_StopLooping, "SndCb_StopLooping"},
  {0x00439190, (void *)Music_IsActive, "Music_IsActive"},
  {0x004391b0, (void *)Sound_IsPlaying, "Sound_IsPlaying"},
  {0x004391f0, (void *)SndCb_Count, "SndCb_Count"},
  {0x00439210, (void *)Sound_CountPlaying, "Sound_CountPlaying"},
  {0x00439240, (void *)Sound_CountAllPlaying, "Sound_CountAllPlaying"},
  {0x00439270, (void *)Sound_LimitInstances, "Sound_LimitInstances"},
  {0x004392a0, (void *)SndCb_Limit, "SndCb_Limit"},
  {0x004392d0, (void *)Sound_SetChannelVolume, "Sound_SetChannelVolume"},
  {0x00439340, (void *)SndCb_Volume, "SndCb_Volume"},
  {0x00439370, (void *)Music_SetVolume, "Music_SetVolume"},
  {0x004393f0, (void *)WaveStream_StopAll, "WaveStream_StopAll"},
  {0x00439440, (void *)Music_Request, "FUN_00439440"},
  {0x00439520, (void *)Music_UpdateFlightTune, "Music_UpdateFlightTune"},
  {0x004397a0, (void *)Music_StopAndWait, "Music_StopAndWait"},
  {0x004397e0, (void *)Music_ResumePrevious, "Music_ResumePrevious"},
  {0x00439810, (void *)Music_IsPlaying, "Music_IsPlaying"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: the globals and a music record (in an arena) per case; the
   channel calls and mission queries stubbed */
static u8 g_sc_ar[0x100] __attribute__((aligned(16)));
static u32 g_sc_seed, g_sc_n;
static u32 sch(u32 k) { u32 h = g_sc_seed ^ (k * 0x9e3779b9u); h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; return h ^ (h >> 16); }
static s32 scr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 sc_enemies(u32 ecx, const u32 *a) { u32 v = sch(g_sc_n++); return (v & 3) ? (s32)(v >> 4 & 1) : (s32)(v >> 4 & 3); }
static s32 sc_bool(u32 ecx, const u32 *a) { return (s32)(sch(0x100 + g_sc_n++) & 1); }
static s32 sc_hull(u32 ecx, const u32 *a) { u32 v = sch(0x200); return (v & 1) ? (s32)(v >> 8 & 0x7f) : (s32)(0xf + (v >> 8 & 3) - 1 + (v & 2 ? 0x23 : 0)); }
static int t_sndctl(void) {
  int bad = 0;
  static const TraceDef defs[] = {
    {0x0041e350, 2, 0, 1}, {0x0041e3d0, 2, 0, 1}, {0x0041e480, 1, 0, 1},
    {0x00450c20, 0, 0, 1, 0, 0, sc_enemies}, {0x00452e80, 0, 1, 0, 0, 0, sc_bool}, {0x00452ee0, 0, 1, 0, 0, 0, sc_hull},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static const u32 rg[][2] = {{0x4a3a48, 1}, {0x4a3a74, 4}, {0x4b0970, 4}, {0x4b096c, 4}, {0x4a3a8c, 4}, {0x4a41ac, 4}, {0x4a3a94, 1},
    {0x4a2da0, 1}, {0x4a2d90, 1}, {0x4a3aa8, 1}, {0x4a41b0, 1}, {0x4b0964, 1}, {0x4a2d74, 1}, {0x4a2d78, 1}, {0x4ab880, 4}, {0x4a3a9c, 1},
    {0x4a2d7c, 1}, {0x4a3aa0, 1}, {0x4a3aa4, 1}, {0x4a3a70, 1}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 38 };
  static u8 gsave[NG], gin[NG], gout[2][NG], save[sizeof g_sc_ar], mout[2][sizeof g_sc_ar];
  #define SG(body) { u32 o = 0; for (u32 r = 0; r < NR; r++) for (u32 i = 0; i < rg[r][1]; i++, o++) { u8 *gp = (u8 *)rg[r][0] + i; body; } }
  #define SGS(a, v) SG(if ((u32)gp == (a)) *(u32 *)(gin + o) = (u32)(v))
  #define SGS8(a, v) SG(if ((u32)gp == (a)) gin[o] = (u8)(v))
  SG(gsave[o] = *gp);
  enum { NH = sizeof sndctl_hooks / sizeof sndctl_hooks[0] - 1 };
  for (int it = 0; it < 30000; it++) {
    const Hook *hk = &sndctl_hooks[it % NH];
    u32 x = hk->addr;
    rng_fill(g_sc_ar, sizeof g_sc_ar);
    u8 *m = g_sc_ar, *rec = g_sc_ar + 0x40, *ch = g_sc_ar + 0x80, *obj = g_sc_ar + 0xc0;
    for (int k = 1; k < 4; k++) I32(m, 4 * k) = scr(0, 2) ? scr(-1, 0x22) : (s32)rng_next();
    s32 id = scr(0, 2) ? scr(0, 3) : (s32)rng_next();
    I32(rec, 0) = scr(0, 1) ? id : scr(0, 3);
    I32(ch, 0) = scr(0, 1) ? id : scr(0, 3);
    u8 *charg = scr(0, 3) == 0 ? (u8 *)-1 : scr(0, 3) == 0 ? 0 : ch;
    s32 vol = scr(0, 3) ? scr(-2, 12) : (s32)(rng_next() >> scr(0, 31));
    u32 kind = (u32)(scr(0, 4) ? scr(0, 13) : (s32)rng_next());
    SG((void)gp; gin[o] = (u8)(rng_next() & (scr(0, 2) ? 1 : 0xff)));
    SGS(0x4a3a74, scr(0, 7) || x == 0x00439190 || x == 0x00439520 ? (u32)m : 0);   /* (those two read it unchecked) */
    SGS(0x4ab880, scr(0, 3));
    SGS(0x4b0970, scr(0, 4));
    SGS8(0x4a41b0, scr(0, 0x22));
    /* the waits end at once: the thread "plays" what is asked */
    if (x == 0x004393f0 || x == 0x004397a0) I32(m, 4) = scr(-3, -1);
    if (x == 0x00439440) {
      if (scr(0, 1)) I32(m, 0xc) = -1;
      s32 t = kind <= 6 ? (s32[]){0x19, 0x1b, 0x18, 0x1a, 0x1a, 0x1c, 0x1d}[kind]
            : (kind == 8 || kind == 11 || kind == 12) && I32(m, 0xc) == -1 ? I32(m, 8) : -1;
      I32(m, 4) = t;
    }
    u32 seed = rng_next();
    for (u32 i = 0; i < sizeof g_sc_ar; i++) save[i] = g_sc_ar[i];
    u32 ret[2] = {0, 0}, h[2];
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_sc_ar; i++) g_sc_ar[i] = save[i];
      SG(*gp = gin[o]);
      g_sc_seed = seed; g_sc_n = 0;
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(defs, ND);
      switch (x) {
        case 0x004390c0: ((void(__stdcall *)(s32, u8 *))fn)(id, charg); break;
        case 0x00439100: case 0x00439160: case 0x004391f0: case 0x004392a0: case 0x00439340: ret[s] = ((u8(__cdecl *)(u8 *, u8 *, s32))fn)(ch, rec, id); break;
        case 0x00439140: ((void(__stdcall *)(s32))fn)(id); break;
        case 0x004391b0: ret[s] = ((u8(__stdcall *)(s32))fn)(id); break;
        case 0x00439210: ret[s] = (u32)((s32(__cdecl *)(s32))fn)(id); break;
        case 0x00439270: ((void(__cdecl *)(s32))fn)(id); break;
        case 0x004392d0: ((void(__stdcall *)(s32, s32))fn)(id, vol); break;
        case 0x00439370: ((void(__stdcall *)(s32))fn)(vol); break;
        case 0x004393f0: ((void(__fastcall *)(u8 *))fn)(obj); break;
        case 0x00439440: ((void(__stdcall *)(u32))fn)(kind); break;
        case 0x00439190: case 0x00439810: ret[s] = ((u8(__cdecl *)(void))fn)(); break;
        case 0x00439240: ret[s] = (u32)((s32(__cdecl *)(void))fn)(); break;
        default: ((void(__cdecl *)(void))fn)(); break;
      }
      trace_end();
      h[s] = trace_hash();
      SG(gout[s][o] = *gp);
      for (u32 i = 0; i < sizeof g_sc_ar; i++) mout[s][i] = g_sc_ar[i];
    }
    if (x == 0x00439190 || x == 0x00439810 || x == 0x004391b0 || x == 0x00439100 || x == 0x00439160 || x == 0x004391f0 || x == 0x004392a0 || x == 0x00439340) ret[0] &= 0xff, ret[1] &= 0xff;
    int dd = h[0] != h[1] || ret[0] != ret[1], gd = 0, md = 0;
    SG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)gp);
    for (u32 i = 0; i < sizeof g_sc_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    dd |= gd || md;
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x global %x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], gd, md ? md - 1 : 0);
    bad += dd;
  }
  SG(*gp = gsave[o]);
  return bad;
}
const Test sndctl_tests[] = {{"sound control", t_sndctl}, {0}};
#else
const Test sndctl_tests[] = {{0}};
#endif
