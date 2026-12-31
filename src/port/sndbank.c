/* The sound-effect bank: a SOND/DIGI form of up to 60 samples (each an
   8-byte header: id word 0xdeafNNNN or 0xeaeaNNNN (3D), size; then the
   PCM with a 0x22-byte tail record), played through DirectSound with a
   volume, a pan and an optional loop. Ported from the assembly.

   SoundBank: +8 last channel handle, +0x10 the 60 entries (operator new,
   count word before them). Entry (0x18 bytes): +0 size, +4 header word,
   +8 MemBlock, +0x14 its data. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define DSound_PlaySample ORIG(0x0041e4b0, s32(__cdecl *)(u8 *, u8 *))
#define SoundEntry_ctor ORIG(0x00432540, void(__fastcall *)(u8 *))
#define SoundEntry_dtor ORIG(0x00432550, void(__fastcall *)(u8 *))
#define Sound_CountPlaying ORIG(0x00439210, s32(__cdecl *)(s32))
#define Sound_LimitInstances ORIG(0x00439270, void(__cdecl *)(s32))
#define Sound_Nop ORIG(0x004393d0, void(__stdcall *)(s32))
#define WaveStreamBank_Shutdown ORIG(0x00444b30, void(__fastcall *)(u8 *))
#define Vec3_Heading ORIG(0x0046d8a0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Vec3_MulMatrix ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const s32 *))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define IffFile_ctor ORIG(0x004834e0, void(__fastcall *)(u8 *))
#define IffFile_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define MemBlock_Alloc ORIG(0x004847c0, void(__thiscall *)(u8 *, s32))
#define MemBlock_GetPtr ORIG(0x004847e0, u8 *(__fastcall *)(u8 *))
#define MemBlock_Lock ORIG(0x00484830, void(__thiscall *)(u8 *, s32))
#define File_ReadMemBlock ORIG(0x004860a0, void(__thiscall *)(u8 *, u8 *, s32))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_strncmp ORIG(0x00490e80, s32(__cdecl *)(const char *, const char *, u32))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
/* same-file callees by address, so the test can stub them */
#define X_ParseTail ORIG(0x00438bd0, u8(__cdecl *)(u8 *, u8 *, u8 *, s32, const s32 *))
#define X_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, u32, s32, s32, s32))

#define g_SoundOn GLOBAL(0x004a3a48, u8)
#define g_Sound3D GLOBAL(0x004a3a90, u8)
#define g_Music GLOBAL(0x004a3a74, u8 *P32)
#define g_SwapStereo GLOBAL(0x004a975a, u8)
#define g_Rate22k GLOBAL(0x004b0968, u8)
#define g_EffectsVolume GLOBAL(0x004a3a84, s32)
#define g_ViewPos ((const s32 *)0x004b355c)
#define g_ViewOrient ((const s32 *)0x004b3568)

/* 00438980: SOND / DIGI / SOND chunk: the samples into their entries by
   id (the bank's +0x10 table; a second argument kept at 0x4a3a64) */
void __thiscall SoundBank_Load(u8 *b, const char *name, s32 arg) {
  u8 f[0xa4];
  char path[0x48];
  u32 hdr[2];
  GLOBAL(0x004a3a64, s32) = arg;
  Sound_Nop(0x8000);
  Path_Build(path, (const char *)0x004a9f40, name, (const char *)0x0049fb18);
  IffFile_ctor(f);
  File_Open(f, path, 1, 1, 0);
  PTR(b, 0x10) = 0;
  if (IffFile_FindForm(f, 0x444e4f53, 0) && IffFile_FindForm(f, 0x49474944, 0) && IffFile_FindChunk(f, 0x444e4f53, 0)) {
    u8 *a = op_new(0x5a4);
    if (a) {
      I32(a, 0) = 0x3c;
      for (int k = 0; k < 0x3c; k++) SoundEntry_ctor(a + 4 + 0x18 * k);
      PTR(b, 0x10) = a + 4;
    } else PTR(b, 0x10) = 0;
    for (int k = 0; k < 0x3c; k++) I32(PTR(b, 0x10), 0x18 * k) = 0;   /* (through null when the allocation failed) */
    s32 n = 0;
    while (I32(f, 0x90) + I32(f, 0x94) + 8 > I32(f, 0x60)) {
      if (n++ >= 0x3c) FatalError((const char *)0x004a3ac4);
      File_Read(f, hdr, 8);
      u32 tag = hdr[0] & 0xffff0000u;
      if (tag != 0xdeaf0000u && tag != 0xeaea0000u) FatalError((const char *)0x004a3aac);
      u8 *e = PTR(b, 0x10) + (hdr[0] & 0xffff) * 0x18;
      U32(e, 0) = hdr[1];
      U32(e, 4) = hdr[0];
      MemBlock_Alloc(e + 8, I32(e, 0));
      File_ReadMemBlock(f, e + 8, (s32)hdr[1]);
      MemBlock_Lock(e + 8, 1);
    }
  }
  File_dtor(f);
}

/* 00438b60: the entries; the music player shut down and freed */
void __fastcall SoundBank_Free(u8 *b) {
  u8 *a = PTR(b, 0x10);
  if (a) {
    s32 n = I32(a, -4);
    for (s32 k = n - 1; k >= 0; k--) SoundEntry_dtor(a + 0x18 * k);
    op_delete(a - 4);
  }
  PTR(b, 0x10) = 0;
  if (g_Music) {
    u8 *m = g_Music;
    WaveStreamBank_Shutdown(m);
    op_delete(m);
  }
  g_Music = 0;
}

/* 00438bd0: the sample's tail record (0x22 bytes, checked against its
   tag): the play buffer (+4 data, +0x14 length; a loop section when the
   tail gives one, flag 2), the format (or 11 / 22 kHz 8 / 16-bit mono
   without a tail) and the volume (*vol scaled by the tail's level,
   default 30000) */
u8 __cdecl SoundSample_ParseTail(u8 *e, u8 *st, u8 *wf, s32 loop, const s32 *vol) {
  s32 level = 0x7530;
  s32 len = I32(e, 0) - 0x22;
  u8 *t = PTR(e, 0x14) + len;
  if (crt_strncmp((const char *)0x004a3b0c, (const char *)t, 4)) { t = 0; FatalError((const char *)0x004a3ae4, I32(e, 4)); }
  I32(st, 0xc) = 0;
  I32(st, 0x18) = 0;
  I32(st, 0x14) = len;
  PTR(st, 4) = PTR(e, 0x14);
  I32(st, 0x1c) = 0;
  if (t) {
    level = I32(t, 0xe);
    if (U32(t, 0x1a)) {
      PTR(st, 4) = PTR(e, 0x14) + I32(t, 0x16);
      I32(st, 0x14) = I32(t, 0x1a);
      I32(st, 0x18) = 2;
    }
    U32(wf, 4) = U16(t, 8);
    U16(wf, 2) = (u16)(U16(t, 0xc) + 1);
    U16(wf, 0xe) = U16(t, 0xa);
  } else {
    U16(wf, 2) = 1;
    U32(wf, 4) = 0x2b11;
    U16(wf, 0xe) = 8;
    if (g_Rate22k) { U32(wf, 4) = 0x5622; U16(wf, 0xe) = 0x10; }
  }
  u16 blk = (u16)(U16(wf, 2) << ((U16(wf, 0xe) >> 4) & 31));
  U16(wf, 0x10) = 0;
  u32 avg = U32(wf, 4) << ((blk >> 1) & 31);
  U16(wf, 0xc) = blk;
  U16(wf, 0) = 1;
  U32(wf, 8) = avg;
  s32 v = (*vol * level) >> 8;
  if ((u32)v >= 0x8000) v = 0x8000;
  I32(st, 0x10) = v ? (v - 0x8000) / 16 : -10000;
  if (loop) I32(st, 0x18) |= 2;
  return 1;
}

/* the body of Play / PlayIfFree: nothing when more channels play than
   the volume (0..10) or the sample is not loaded / is a 3D one without 3D
   sound; the pan (0..0x10000, swapped for reversed stereo) as
   -0x1000..0x1000; older instances beyond two stopped; the handle kept at
   +8. The channel's id: the argument (Play) or the entry's header word. */
static s32 play(u8 *o, u8 *e, u32 id, int own, s32 pan, s32 vol, s32 loop) {
  if (Sound_CountPlaying(0) > vol) return -1;
  if (!g_SoundOn) return -1;
  int ok = g_Sound3D || (U32(e, 4) & 0xffff0000u) == 0xeaea0000u;   /* (with 3D sound off only the 0xeaea entries) */
  if (!I32(e, 0) || !ok) return -1;
  s32 v = ((vol < 0 ? 0 : vol) << 8) / 10;
  if (pan < 0) pan = 0;
  if (pan > 0x10000) pan = 0x10000;
  if (g_SwapStereo) pan = 0xffff - pan;
  u32 st[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  u8 wf[0x14];
  PTR(e, 0x14) = MemBlock_GetPtr(e + 8);
  if (!PTR(e, 0x14)) return -1;
  if (!X_ParseTail(e, (u8 *)st, wf, loop, &v)) return -1;
  st[6] |= 4;
  st[3] = (u32)((pan - 0x8000) / 8);
  if (own) id = U32(e, 4);
  st[0] = id;
  Sound_LimitInstances((s32)id);
  s32 h = DSound_PlaySample((u8 *)st, wf);
  I32(o, 8) = h;
  return h ? h : -1;
}

/* 00438d20: at a world position: the volume falls off to 0 at 50000
   (scaled by the effects volume), the pan from the heading in the view
   (behind folded to the front) */
s32 __thiscall SoundBank_Play3D(u8 *b, u32 id, s32 x, s32 y, s32 z) {
  if (!g_SoundOn || !g_Sound3D) return 0;   /* (eax left as it was) */
  s32 v[3] = {x - g_ViewPos[0], y - g_ViewPos[1], z - g_ViewPos[2]};
  s32 d = Vec3_ApproxLength(v[0], v[1], v[2]) >> 8;
  s32 hd;
  Vec3_MulMatrix(v, g_ViewOrient);
  s32 h = *Vec3_Heading(v, &hd) >> 8;
  s32 near = d > 0xc350 ? 0 : 0xc350 - d;
  s32 vol = g_EffectsVolume * near / 0xc350;
  if (h < -0x5a) h = -0xb4 - h;
  else if (h > 0x5a) h = 0xb4 - h;
  s32 pan = ((h + 0x5a) * 0xffff) / 0xb4;
  return X_Play(b, id, pan, vol, 0);
}

/* 00438e10: an entry given directly */
s32 __thiscall SoundBank_PlayIfFree(u8 *o, u8 *e, s32 pan, s32 vol, s32 loop) { return play(o, e, 0, 1, pan, vol, loop); }

/* 00438f60: by id (its low 16 bits pick the entry) */
s32 __thiscall SoundBank_Play(u8 *b, u32 id, s32 pan, s32 vol, s32 loop) { return play(b, PTR(b, 0x10) + (id & 0xffff) * 0x18, id, 0, pan, vol, loop); }

const Hook sndbank_hooks[] = {
  {0x00438980, (void *)SoundBank_Load, "SoundBank_Load"},
  {0x00438b60, (void *)SoundBank_Free, "SoundBank_Free"},
  {0x00438bd0, (void *)SoundSample_ParseTail, "SoundSample_ParseTail"},
  {0x00438d20, (void *)SoundBank_Play3D, "SoundBank_Play3D"},
  {0x00438e10, (void *)SoundBank_PlayIfFree, "SoundBank_PlayIfFree"},
  {0x00438f60, (void *)SoundBank_Play, "SoundBank_Play"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a bank, its entries and sample data in an arena; the IFF,
   memory-block and DirectSound calls stubbed (the file stubs move the
   read position so the chunk loop ends) */
static u8 g_sb_ar[0x3000] __attribute__((aligned(16)));
enum { B_BANK = 0x100, B_TAB = 0x200 /* to 0x7a0 */, B_ST = 0x800, B_WF = 0x840, B_DATA = 0x1000, B_HEAP = 0x2000 };
static u32 g_sb_seed, g_sb_n, g_sb_heap, g_sb_sp;
static u32 sbh(u32 k) { u32 h = g_sb_seed ^ (k * 0x9e3779b9u); h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ (h >> 15); }
static s32 sbs(s32 lo, s32 hi) { return lo + (s32)(sbh(g_sb_n++) % (u32)(hi - lo + 1)); }
static s32 sbr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static u32 sb_fold(u32 v) { return v - (g_sb_sp - 0x10000) < 0x20000 ? 0x57ac0000 : v; }
static s32 sb_ctor(u32 ecx, const u32 *a) { for (int i = 0; i < 0xa4; i++) ((u8 *)ecx)[i] = 0; return 0; }
static s32 sb_form(u32 ecx, const u32 *a) { return sbs(0, 7) != 0; }
static s32 sb_chunk(u32 ecx, const u32 *a) {
  if (!sbs(0, 7)) return 0;
  I32(ecx, 0x94) = sbs(0, 0x40); I32(ecx, 0x90) = sbs(0, 4) * 0x30 + sbs(-1, 1); I32(ecx, 0x60) = I32(ecx, 0x94) + 8;
  return 1;
}
static s32 sb_read(u32 ecx, const u32 *a) {   /* (buf, 8): a header */
  u32 *h = (u32 *)a[0];
  u32 id = (u32)sbs(0, 59), tag = sbs(0, 7) ? (sbs(0, 1) ? 0xdeaf0000u : 0xeaea0000u) : sbh(0x900 + g_sb_n++) & 0xffff0000u;
  h[0] = tag | id; h[1] = (u32)sbs(0x10, 0x28);
  I32(ecx, 0x60) += (s32)a[1];
  return (s32)a[1];
}
static s32 sb_readmb(u32 ecx, const u32 *a) { I32(ecx, 0x60) += (s32)a[1]; return 0; }
static s32 sb_new(u32 ecx, const u32 *a) { u8 *p = g_sb_ar + g_sb_heap; g_sb_heap += (a[0] + 15) & ~15u; return (s32)p; }
static s32 sb_count(u32 ecx, const u32 *a) { return sbs(0, 3) ? sbs(0, 4) : sbs(0, 12); }
static s32 sb_getptr(u32 ecx, const u32 *a) { return sbs(0, 7) ? (s32)(g_sb_ar + B_DATA + 0x200 * sbs(0, 3)) : 0; }
static s32 sb_tail(u32 ecx, const u32 *a) {   /* (e, st, wf, loop, &vol) */
  u32 *st = (u32 *)a[1];
  u8 *wf = (u8 *)a[2];
  st[1] = sbh(1); st[2] = sbh(2); st[4] = (u32)*(const s32 *)a[4] ^ a[3]; st[5] = sbh(5); st[6] = sbh(6) & 3; st[7] = sbh(7);
  for (int i = 0; i < 0x14; i++) wf[i] = (u8)sbh(0x10 + i);
  return sbs(0, 4) != 0;
}
static s32 sb_play(u32 ecx, const u32 *a) {   /* (st, wf): their contents and a handle */
  const u32 *st = (const u32 *)a[0];
  const u8 *wf = (const u8 *)a[1];
  u32 r = 0;
  for (int i = 0; i < 8; i++) r = r * 31 + sb_fold(st[i]);
  for (int i = 0; i < 0x14; i++) r = r * 31 + wf[i];
  return sbs(0, 3) ? (s32)(r | 1) : 0;
}
static s32 sb_len(u32 ecx, const u32 *a) { return sbs(0, 1) ? sbs(0, 0xd000 << 8) : sbs(0xc34e << 8, 0xc352 << 8); }
static s32 sb_mul(u32 ecx, const u32 *a) { s32 *v = (s32 *)a[0]; v[0] = sbs(-0x10000, 0x10000); v[1] = sbs(-0x10000, 0x10000); v[2] = sbs(-0x10000, 0x10000); return (s32)v; }
static s32 sb_head(u32 ecx, const u32 *a) {   /* thiscall (v, out): one word */
  static const s32 hv[] = {-0xb4, -0x5b, -0x5a, -0x59, 0, 0x59, 0x5a, 0x5b, 0xb4};
  s32 *o = (s32 *)a[0];
  *o = (sbs(0, 1) ? hv[sbs(0, 8)] : sbs(-0xb4, 0xb4)) * 256 + sbs(0, 255);
  return (s32)o;
}
static s32 sb_r(u32 ecx, const u32 *a) { return (s32)sbh(0x800 + g_sb_n++); }
static int t_sndbank(void) {
  int bad = 0;
  static const TraceDef defs[] = {
    {0x0041e4b0, 2, 0, 1, 0, 0, sb_play}, {0x00432540, 0, 1, 0}, {0x00432550, 0, 1, 0}, {0x00439210, 1, 0, 1, 0, 0, sb_count},
    {0x00439270, 1, 0, 1}, {0x004393d0, 1, 0, 0}, {0x00444b30, 0, 1, 0}, {0x0046d8a0, 1, 1, 0, 0, 0, sb_head},
    {0x0046f320, 3, 0, 1, 0, 0, sb_len}, {0x0046f683, 2, 0, 1, 0, 0, sb_mul}, {0x004702b0, 1, 0, 1},
    {0x004834e0, 0, 1, 0, 0, 0, sb_ctor}, {0x004835b0, 2, 1, 0, 0, 0, sb_form}, {0x00483830, 2, 1, 0, 0, 0, sb_chunk},
    {0x00483a00, 4, 1, 0}, {0x00483c50, 2, 1, 0, 0, 0, sb_read}, {0x00484090, 0, 1, 0}, {0x004847c0, 1, 1, 0},
    {0x004847e0, 0, 1, 0, 0, 0, sb_getptr}, {0x00484830, 1, 1, 0}, {0x004860a0, 2, 1, 0, 0, 0, sb_readmb}, {0x00489980, 3, 1, 0},
    {0x00490810, 1, 0, 1}, {0x00491080, 1, 0, 1, 0, 0, sb_new}, {0x00438bd0, 5, 0, 1, 0, 0, sb_tail}, {0x00438f60, 4, 1, 0, 0, 0, sb_r},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static TraceDef wd[ND];
  static const u32 rg[][2] = {{0x4a3a48, 1}, {0x4a3a90, 1}, {0x4a3a74, 4}, {0x4a975a, 1}, {0x4b0968, 1}, {0x4a3a84, 4}, {0x4b355c, 12}, {0x4b3568, 36}, {0x4a3a64, 4}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 67 };
  static u8 gsave[NG], gin[NG], gout[2][NG], save[sizeof g_sb_ar], mout[2][sizeof g_sb_ar];
  #define BG(body) { u32 o = 0; for (u32 r = 0; r < NR; r++) for (u32 i = 0; i < rg[r][1]; i++, o++) { u8 *gp = (u8 *)rg[r][0] + i; body; } }
  #define BGS(a, T, v) BG(if ((u32)gp == (a)) *(T *)(gin + o) = (T)(v))
  BG(gsave[o] = *gp);
  enum { NH = sizeof sndbank_hooks / sizeof sndbank_hooks[0] - 1 };
  for (int it = 0; it < 24000; it++) {
    const Hook *hk = &sndbank_hooks[it % NH];
    u32 x = hk->addr;
    rng_fill(g_sb_ar, sizeof g_sb_ar);
    #define BB(o) (g_sb_ar + (o))
    u8 *b = BB(B_BANK);
    PTR(b, 0x10) = BB(B_TAB);
    I32(BB(B_TAB), -4) = sbr(0, 3) ? sbr(0, 60) : 0;
    for (int k = 0; k < 60; k++) {
      u8 *e = BB(B_TAB + 0x18 * k);
      I32(e, 0) = sbr(0, 5) ? sbr(0x22, 0x200) : 0;
      U32(e, 4) = (sbr(0, 1) ? 0xdeaf0000u : sbr(0, 1) ? 0xeaea0000u : rng_next() & 0xffff0000u) | (u32)k;
      PTR(e, 0x14) = BB(B_DATA + 0x200 * sbr(0, 3));
    }
    /* a sample's tail: the tag usually right; plausible format fields */
    u8 *te = BB(B_TAB + 0x18 * sbr(0, 59));
    if (!I32(te, 0)) I32(te, 0) = sbr(0x22, 0x200);
    u8 *t = PTR(te, 0x14) + I32(te, 0) - 0x22;
    if (sbr(0, 3)) for (int i = 0; i < 4; i++) t[i] = ((const u8 *)0x004a3b0c)[i];
    if (sbr(0, 2)) { U16(t, 8) = (u16)(sbr(0, 1) ? 0x2b11 : 0x5622); U16(t, 0xa) = (u16)(sbr(0, 1) ? 8 : 16); U16(t, 0xc) = (u16)sbr(0, 1); }
    I32(t, 0xe) = sbr(0, 1) ? sbr(0, 0x10000) : (s32)rng_next();
    U32(t, 0x1a) = sbr(0, 1) ? 0 : (u32)sbr(1, 0x100);
    I32(t, 0x16) = sbr(0, 0x100);
    s32 tvol = sbr(0, 2) ? sbr(-1, 0x200) : (s32)rng_next();
    BG((void)gp; gin[o] = (u8)rng_next());
    BGS(0x4a3a48, u8, sbr(0, 4) != 0); BGS(0x4a3a90, u8, sbr(0, 1)); BGS(0x4a975a, u8, sbr(0, 1)); BGS(0x4b0968, u8, sbr(0, 1));
    BGS(0x4a3a74, u32, sbr(0, 1) ? (u32)BB(B_HEAP + 0x800) : 0); BGS(0x4a3a84, s32, sbr(0, 3) ? sbr(0, 10) : sbr(-100, 1000));
    u32 id = sbr(0, 3) ? (u32)sbr(0, 59) : ((u32)sbr(0, 59) | (rng_next() << 16));
    s32 pan = sbr(0, 2) ? sbr(-0x100, 0x10100) : (s32)rng_next(), vol = sbr(0, 3) ? sbr(-2, 12) : (s32)rng_next() >> sbr(4, 31), loop = sbr(0, 1) ? sbr(0, 1) : (s32)rng_next();
    s32 wx = sbr(-0x1000000, 0x1000000), wy = sbr(-0x1000000, 0x1000000), wz = sbr(-0x1000000, 0x1000000), arg = (s32)rng_next();
    u8 *pe = BB(B_TAB + 0x18 * sbr(0, 59));
    u32 seed = rng_next();
    for (u32 i = 0; i < sizeof g_sb_ar; i++) save[i] = g_sb_ar[i];
    u32 ret[2] = {0, 0}, h[2];
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_sb_ar; i++) g_sb_ar[i] = save[i];
      BG(*gp = gin[o]);
      u32 here; g_sb_sp = (u32)&here;
      g_sb_seed = seed; g_sb_n = 0; g_sb_heap = B_HEAP;
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      void *fn = s ? hk->fn : (void *)x;
      s32 tv = tvol;
      trace_begin(wd, ND);
      switch (x) {
        case 0x00438980: ((void(__thiscall *)(u8 *, const char *, s32))fn)(b, (const char *)0x00ab1000, arg); break;
        case 0x00438b60: ((void(__fastcall *)(u8 *))fn)(b); break;
        case 0x00438bd0: ret[s] = ((u8(__cdecl *)(u8 *, u8 *, u8 *, s32, const s32 *))fn)(te, BB(B_ST), BB(B_WF), loop, &tv); break;
        case 0x00438d20: ret[s] = (u32)((s32(__thiscall *)(u8 *, u32, s32, s32, s32))fn)(b, id, wx, wy, wz); break;
        case 0x00438e10: ret[s] = (u32)((s32(__thiscall *)(u8 *, u8 *, s32, s32, s32))fn)(b, pe, pan, vol, loop); break;
        default: ret[s] = (u32)((s32(__thiscall *)(u8 *, u32, s32, s32, s32))fn)(b, id, pan, vol, loop); break;
      }
      trace_end();
      h[s] = trace_hash();
      BG(gout[s][o] = *gp);
      for (u32 i = 0; i < sizeof g_sb_ar; i++) mout[s][i] = g_sb_ar[i];
    }
    if (x == 0x00438bd0) ret[0] &= 0xff, ret[1] &= 0xff;
    if (x == 0x00438d20 && !(GLOBAL(0x004a3a48, u8) && GLOBAL(0x004a3a90, u8))) ret[0] = ret[1] = 0;   /* (eax left over) */
    int dd = h[0] != h[1] || ret[0] != ret[1], gd = 0, md = 0;
    BG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)gp);
    for (u32 i = 0; i < sizeof g_sb_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    dd |= gd || md;
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x global %x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], gd, md ? md - 1 : 0);
    bad += dd;
  }
  BG(*gp = gsave[o]);
  return bad;
}
const Test sndbank_tests[] = {{"sound bank", t_sndbank}, {0}};
#else
const Test sndbank_tests[] = {{0}};
#endif
