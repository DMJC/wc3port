/* Cockpit text items (CockpitText, 0x50 bytes, vtable 0x49bc50): reading
   one from the cockpit IFF, the per-frame text update (speed, set speed,
   missile, fuel, shields / armour, target range / name, position, guns,
   autopilot and missile-lock warnings, comm channels, the damage report,
   the current order and the comm menu) and the draw. Ported from the
   assembly.

   CockpitText: +0 vtable, +4 cockpit, +8 shown, +0xc / +0x10 VDU origin,
   +0x14 kind, +0x15 VDU (0xff none), +0x18 parameter / line height, +0x1c
   format (20 bytes), +0x30 / +0x34 position, +0x38 text (20 bytes), +0x4c
   colour for one frame (0: the default). */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))

#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define crt_atexit ORIG(0x00490a00, s32(__cdecl *)(void *))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_ReadByte ORIG(0x00483e30, u8(__fastcall *)(u8 *))
#define Font_DrawString ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u8 *, const char *, void *))
#define DamageId_Pack ORIG(0x004199f0, void(__cdecl *)(s32, s32, u8 *))

#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
#define g_CommVideoOn GLOBAL(0x004a3358, s32)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_ColNormal ((void *)0x004aa950)
#define g_ColWarn ((void *)0x004a9c20)
#define g_ColDim ((void *)0x004a9d20)
#define g_ColSel ((void *)0x004aa850)
#define g_AutoWarnInit GLOBAL(0x004aab10, u8)
#define g_LockTimer GLOBAL(0x004aab08, s32)
#define g_AutoTimer GLOBAL(0x004aab0c, s32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_CommNames ((char *)0x004b15c0)       /* 0x1e each */
#define g_CommCount GLOBAL(0x004b16f0, s32)
#define g_CommTitle GLOBAL(0x004b16f8, const char *P32)
#define g_CommTarget GLOBAL(0x004b1714, s32)
#define g_DamagePage GLOBAL(0x004b1718, s32)
#define g_ChanUsed ((s32 *)0x004b1748)
#define g_MissileSel GLOBAL(0x004b1758, s32)

/* 00410a60 */
void __thiscall CockpitText_Read(u8 *t, u8 *f, u8 *c) {
  PTR(t, 4) = c;
  U8(t, 8) = 1;
  I32(t, 0x4c) = 0;
  U8(t, 0x15) = File_ReadByte(f);
  I32(t, 0x18) = File_ReadLong(f);
  File_Read(f, t + 0x1c, 0x14);
  I32(t, 0x30) = File_ReadLong(f);
  I32(t, 0x34) = File_ReadLong(f);
  U8(t, 0x38) = 0;
  if (U8(t, 0x15) < 0xff) {
    u8 *pg = PTR(PTR(t, 4), 0x14) + U8(t, 0x15) * 0x19;
    I32(t, 0xc) = I32(pg, 0x11);
    I32(t, 0x10) = I32(PTR(PTR(t, 4), 0x14) + U8(t, 0x15) * 0x19, 0x15);
  } else {
    I32(t, 0xc) = 0; I32(t, 0x10) = 0;
  }
}

/* 004112c0: the text of the mission's current order */
const char *__fastcall Mission_GetOrderText(u8 *t) {
  static const u8 idx[11] = {1, 2, 0, 0, 3, 4, 5, 6, 7, 8, 9};
  (void)t;
  u8 *m = g_Mission;
  u32 k = U32(m, 0xa1) - 0xfeed00a1u;
  u32 i = k <= 10 ? idx[k] : 0;
  return (const char *)(PTR(m + 0x1ce, 0x111) + i * 0x20);
}

/* 00411010: the damaged components, one per line, with percentages */
void __fastcall CockpitText_DrawDamageReport(u8 *t) {
  u8 *c = PTR(t, 4), *font = PTR(c, 0xb4);
  u8 none = 1, sel, cur;
  s32 dy = 0;
  char buf[12];
  for (s32 l = 1; l < 4; l++) {
    const char *nm = (const char *)PTR(PTR(t, 4), l * 4 + 0x68);
    for (s32 k = 0; k < I32(PTR(t, 4), l * 4 + 0x78); k++, nm += 0x10) {
      void *col = g_ColDim;
      u8 v = PTR(PTR(PTR(t, 4), 0x64), l * 4 + 0x18)[k];
      if (!*nm || !v) continue;
      none = 0;
      if (v == 0x64) col = g_ColWarn;
      DamageId_Pack(l, k, &sel);
      u8 *dm = PTR(PTR(t, 4), 0x64);
      DamageId_Pack(I32(dm, 0x48), I32(dm, 0x4c), &cur);
      if (sel == cur) col = g_ColSel;
      Font_DrawString(g_Screen, I32(t, 0xc) + I32(t, 0x30), I32(t, 0x10) + I32(t, 0x34) + dy, font, nm, col);
      crt_sprintf(buf, (const char *)0x004a1144, (u32)v);   /* "%d%%" */
      Font_DrawString(g_Screen, I32(t, 0xc) + I32(t, 0x30) + 0x5a, I32(t, 0x10) + I32(t, 0x34) + dy, font, buf, col);
      dy += I32(t, 0x18);
    }
  }
  if (none) Font_DrawString(g_Screen, I32(t, 0xc) + I32(t, 0x30), I32(t, 0x10) + I32(t, 0x34), font, (const char *)t + 0x1c, g_ColNormal);
}

/* 004111c0: the comm menu: the title, then the channels (or the format
   line when there are none) */
void __fastcall CockpitText_DrawCommList(u8 *t) {
  if (g_CommVideoOn) return;
  u8 *font = PTR(PTR(t, 4), 0xb4);
  Font_DrawString(g_Screen, I32(t, 0xc) + I32(t, 0x30), I32(t, 0x10) + I32(t, 0x34), font, g_CommTitle, g_ColNormal);
  s32 dy = I32(t, 0x18);
  if (g_CommCount <= 0) {
    Font_DrawString(g_Screen, I32(t, 0xc) + I32(t, 0x30), I32(t, 0x10) + I32(t, 0x34) + dy * 2, font, (const char *)t + 0x1c, g_ColNormal);
    return;
  }
  char buf[40];
  const char *nm = g_CommNames;
  for (s32 k = 0; k < g_CommCount; nm += 0x1e) {
    k++;
    crt_sprintf(buf, (const char *)0x004a114c, k, nm);   /* "%d %s" */
    Font_DrawString(g_Screen, I32(t, 0xc) + I32(t, 0x30), I32(t, 0x10) + I32(t, 0x34) + dy, font, buf, g_ColNormal);
    dy += I32(t, 0x18);
  }
}

/* 00410b00 */
void __fastcall CockpitText_Update(u8 *t) {
  u8 *c = PTR(t, 4), *ws = PTR(c, 0x5c), *raw = PTR(ws, 0x68), *tgt = 0;
  char buf[0x40];   /* uninitialised in the original too: kinds that format nothing copy stale stack */
  const char *fmt = (const char *)t + 0x1c;
  if (raw && (U8(raw, 0x1c) & 0x7f) == 0x5e) tgt = raw;
  switch (U8(t, 0x14)) {
    case 0: crt_sprintf(buf, fmt); break;
    case 1: crt_sprintf(buf, fmt, (I32(PTR(c, 0x58), 0x3c) >> 8) - (I32(PTR(c, 0x58), 0x40) >> 8)); break;
    case 2: crt_sprintf(buf, fmt, I32(PTR(c, 0x58), 0x44) >> 8); break;
    case 3: {
      u8 *ms = PTR(ws, 0x18), *m;
      s32 nm = I32(PTR(ws, 8), 8);
      if (g_MissileSel && I32(m = ms + g_MissileSel * 0x30, 0x10)) {
        crt_sprintf(buf, (const char *)0x004a113c, PTR(PTR(m, 0x2c), 0x24) + 0x38, I32(m, 0x10));   /* "%s %d" */
        break;
      }
      for (s32 k = 0; k < nm; k++) {
        if (!I32(ms + k * 0x30, 0x10)) continue;
        g_MissileSel = k;
        m = ms + k * 0x30;
        crt_sprintf(buf, (const char *)0x004a113c, PTR(PTR(m, 0x2c), 0x24) + 0x38, I32(m, 0x10));
        goto copy;
      }
      PTR(t, 0x4c) = (u8 *)g_ColWarn;
      crt_sprintf(buf, fmt);
      break;
    }
    case 4: crt_sprintf(buf, fmt, I32(ws, 0x4c)); break;
    case 5: crt_sprintf(buf, fmt, I32(PTR(c, 0x60), I32(t, 0x18) * 4 + 0x20)); break;
    case 6: crt_sprintf(buf, fmt, I32(PTR(c, 0x60), I32(t, 0x18) * 4 + 0x40)); break;
    case 7:
      U8(t, 8) = 0;
      if (raw) { U8(t, 8) = 1; crt_sprintf(buf, fmt, I32(PTR(c, 0x88), 0x14)); break; }
      if (!I32(PTR(c, 0x88), 0x18)) break;
      U8(t, 8) = 1;
      crt_sprintf(buf, fmt, I32(PTR(c, 0x88), 0x1c));
      break;
    case 8:
      U8(t, 8) = 0;
      if (tgt && PTR(tgt, 0x94)) { U8(t, 8) = 1; crt_sprintf(buf, fmt, PTR(tgt, 0x94) + 0x5c7); break; }
      if (!raw) break;
      U8(t, 8) = 1;
      crt_sprintf(buf, fmt, raw + 4);
      break;
    case 9: {
      u8 *p = g_Player;
      crt_sprintf(buf, fmt, I32(p, 0x28) >> 8, I32(p, 0x2c) >> 8, I32(p, 0x30) >> 8);
      break;
    }
    case 0xa: {
      u8 *w = PTR(ws, 8);
      s32 sel = I32(ws, 0x58);
      if (I32(w, 0x24) == sel && sel > 1) { crt_sprintf(buf, fmt); break; }
      u8 *g = PTR(ws, 0x14);
      for (s32 k = 0; k < I32(w, 4); k++, g += 0x40)
        if (U8(g, 0x20)) { crt_sprintf(buf, (const char *)0x004a05a4, PTR(g, 0x1c) + 0x38); break; }   /* "%s" */
      break;
    }
    case 0xb:
      if (!(g_AutoWarnInit & 1)) {
        g_AutoWarnInit |= 1;
        g_AutoTimer = I32(t, 0x18) << 8;
        crt_atexit((void *)0x00410fb0);
      }
      U8(t, 8) = 0;
      if (I32(PTR(PTR(t, 4), 0x5c), 0x84)) {
        if (g_AutoTimer <= 0) break;
        U8(t, 8) = 1;
        crt_sprintf(buf, fmt);
        g_AutoTimer -= g_FrameTime;
      } else g_AutoTimer = I32(t, 0x18) << 8;
      break;
    case 0xc:
      if (!(g_AutoWarnInit & 2)) {
        g_AutoWarnInit |= 2;
        g_LockTimer = I32(t, 0x18) << 8;
        crt_atexit((void *)0x00410fa0);
      }
      if (raw && U8(PTR(PTR(t, 4), 0x5c), 0x72)) {
        U8(t, 8) = 0;
        if (g_LockTimer <= 0) break;
        U8(t, 8) = 1;
        crt_sprintf(buf, fmt);
        g_LockTimer -= g_FrameTime;
      } else {
        U8(t, 8) = 0;
        g_LockTimer = I32(t, 0x18) << 8;
      }
      break;
    case 0xd:
      if (g_ChanUsed[I32(t, 0x18)]) crt_sprintf(buf, (const char *)0x004a1138, fmt);   /* "%s*" */
      else crt_sprintf(buf, fmt);
      if (I32(t, 0x18) != g_CommTarget) PTR(t, 0x4c) = (u8 *)g_ColWarn;
      break;
    case 0xe:
      U8(t, 8) = 0;
      if (g_DamagePage) CockpitText_DrawDamageReport(t);
      return;
    case 0xf:
      U8(t, 8) = 0;
      if (raw || !I32(PTR(c, 0x88), 0x18)) break;
      U8(t, 8) = 1;
      crt_sprintf(buf, fmt, Mission_GetOrderText(t));
      break;
    case 0x10:
      U8(t, 8) = 0;
      CockpitText_DrawCommList(t);
      break;
    case 0x11: crt_sprintf(buf, fmt, I32(ws, 0x5c)); break;
  }
copy:
  buf[0x13] = 0;
  for (int i = 0; i < 0x14; i++) ((char *)t)[0x38 + i] = buf[i];
}

/* 00410fc0 */
void __thiscall CockpitText_Draw(u8 *t, u8 *font) {
  if (!U8(t, 8)) return;
  void *col = g_ColNormal;
  if (PTR(t, 0x4c)) { col = PTR(t, 0x4c); PTR(t, 0x4c) = 0; }
  Font_DrawString(g_Screen, I32(t, 0xc) + I32(t, 0x30), I32(t, 0x10) + I32(t, 0x34), font, (const char *)t + 0x38, col);
}

const Hook cptext_hooks[] = {
  {0x00410a60, (void *)CockpitText_Read, "CockpitText_Read"}, {0x00410b00, (void *)CockpitText_Update, "CockpitText_Update"},
  {0x00410fc0, (void *)CockpitText_Draw, "CockpitText_Draw"}, {0x00411010, (void *)CockpitText_DrawDamageReport, "CockpitText_DrawDamageReport"},
  {0x004111c0, (void *)CockpitText_DrawCommList, "CockpitText_DrawCommList"}, {0x004112c0, (void *)Mission_GetOrderText, "Mission_GetOrderText"},
  {0, 0, 0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a text item on a fake cockpit; every buffer lives in one
   arena so the fake sprintf / font can follow string arguments. */
#include "trace.h"
static u8 g_tx_ar[0x1800];
enum { TX_T = 0, TX_C = 0x60, TX_PG = 0x120, TX_DYN = 0x220, TX_WS = 0x260, TX_W = 0x2e0, TX_GUN = 0x320, TX_MIS = 0x460, TX_TYP = 0x560,
  TX_SH = 0x5e0, TX_DMG = 0x660, TX_DL = 0x6a0, TX_NM = 0x6e0, TX_INFO = 0xae0, TX_TGT = 0xb00, TX_TN = 0xb40, TX_PL = 0xb60, TX_MS = 0xba0,
  TX_ORD = 0xce0, TX_TTL = 0xe00, TX_NAMEBLK = 0xe20, TX_IFF = 0x1460 };   /* TX_NAMEBLK + 0x5c7: the target's name */
static u32 g_tx_seen, g_tx_k, g_tx_ri, g_tx_np;
static u32 txh(u32 k) { u32 x = g_tx_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 txr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void tx_fold(u32 v) { g_tx_seen = g_tx_seen * 31 + v; }
static int tx_ok(u32 p) { return (p >= (u32)g_tx_ar && p < (u32)g_tx_ar + sizeof g_tx_ar) || (p >= 0x4b15c0 && p < 0x4b1760); }
static void tx_fmt(char *d, const char *f, const u32 *a) {
  int n = 0;
  for (int i = 0; f[i] && i < 0x20 && n < 0x30; i++) {
    if (f[i] != '%') { d[n++] = f[i]; continue; }
    char s = f[++i];
    if (s == 'd') { s32 v = (s32)*a++; u32 u = v < 0 ? 0u - (u32)v : (u32)v; char tmp[12]; int m = 0;
      do { tmp[m++] = (char)('0' + u % 10); u /= 10; } while (u);
      if (v < 0 && n < 0x30) d[n++] = '-';
      while (m && n < 0x30) d[n++] = tmp[--m]; }
    else if (s == 's') { u32 p = *a++; if (!tx_ok(p)) { if (n < 0x30) d[n++] = '?'; continue; }
      for (int j = 0; j < 15 && ((char *)p)[j] && n < 0x30; j++) d[n++] = ((char *)p)[j]; }
    else if (s == '%') d[n++] = '%';
    else { if (!s) break; d[n++] = s; }
  }
  d[n] = 0;
}
static s32 tx_sprintf(u32 ecx, const u32 *a) {   /* slots past the format's arguments are stale stack */
  const char *f = (const char *)a[1];
  int used = 2;
  for (int i = 0; f[i] && i < 0x20; i++) if (f[i] == '%') { char s = f[++i]; if (s == 'd' || s == 's') used++; else if (!s) break; }
  tx_fmt((char *)a[0], f, a + 2);
  if (g_trace_n - 1 < TRACE_LOG) for (int k = used; k < 6; k++) g_trace_log[g_trace_n - 1].a[k] = 0;
  g_tx_np++;
  return 0;
}
static s32 tx_draw(u32 ecx, const u32 *a) {   /* the string's text (stack buffers differ in address) */
  const char *s = (const char *)a[4];
  for (int i = 0; i < 24 && s[i]; i++) tx_fold((u8)s[i]);
  return 0;
}
static s32 tx_pack(u32 ecx, const u32 *a) { *(u8 *)a[2] = (u8)(a[0] << 4 | (a[1] & 0xf)); return 0; }
static s32 tx_byte(u32 ecx, const u32 *a) { return txh(1) & 3 ? (s32)(txh(2) % 10) : 0xff; }
static s32 tx_long(u32 ecx, const u32 *a) { return (s32)(txh(10 + g_tx_ri++) % 600) - 100; }
static s32 tx_read(u32 ecx, const u32 *a) { u8 *d = (u8 *)a[0]; for (u32 i = 0; i < a[1]; i++) d[i] = (u8)('A' + txh(30 + i) % 26); return (s32)a[1]; }
static void tx_str(u8 *p, int n) { for (int i = 0; i < n - 1; i++) p[i] = (u8)(txr(0, 9) ? 'a' + txr(0, 25) : txr(0, 4) ? ' ' : 0); p[n - 1] = 0; }
static int t_cptext(void) {
  static TraceDef defs[] = {
    {0x490820, 6, 0, 1, 0, 0, tx_sprintf}, {0x490a00, 1, 0, 1}, {0x483c50, 2, 1, 0, 0, 0, tx_read}, {0x483e70, 0, 1, 0, 0, 0, tx_long},
    {0x483e30, 0, 1, 0, 0, 0, tx_byte}, {0x4753e1, 6, 0, 1, 0, 0, tx_draw}, {0x4199f0, 3, 0, 1, 0, 0, tx_pack},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static const u32 rg[][2] = {{0x49f97c, 4}, {0x4a3358, 4}, {0x4a41ac, 4}, {0x4aab08, 0xc}, {0x4ab280, 4}, {0x4ab3c0, 4}, {0x4b15c0, 0x1a0}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 0x1d0 };
  static u8 save[sizeof g_tx_ar], mout[2][sizeof g_tx_ar], gsave[NG], gin[NG], gout[2][NG];
  #define TXG(body) { u32 o = 0; for (u32 r = 0; r < NR; r++) for (u32 i = 0; i < rg[r][1]; i++, o++) { u8 *g = (u8 *)rg[r][0] + i; body; } }
  #define A(o) (g_tx_ar + (o))
  TXG(gsave[o] = *g);
  int bad = 0;
  enum { NH = sizeof cptext_hooks / sizeof cptext_hooks[0] - 1 };
  for (int it = 0; it < 12000; it++) {
    const Hook *hk = &cptext_hooks[it % NH];
    u32 x = hk->addr, h[2];
    rng_fill(g_tx_ar, sizeof g_tx_ar);
    u8 *t = A(TX_T), *c = A(TX_C);
    u32 kind = (u32)txr(0, 0x12);
    PTR(t, 4) = c; U8(t, 8) = (u8)txr(0, 1); I32(t, 0xc) = txr(0, 300); I32(t, 0x10) = txr(0, 300); U8(t, 0x14) = (u8)kind;
    I32(t, 0x18) = txr(0, 3); I32(t, 0x30) = txr(0, 300); I32(t, 0x34) = txr(0, 300); PTR(t, 0x4c) = txr(0, 1) ? (u8 *)0x004a9d20 : 0;
    {   /* the format: plain text plus the conversions this kind passes */
      static const char *const spec[0x13] = {"", "%d", "%d", "", "%d", "%d", "%d", "%d", "%s", "%d %d %d", "", "", "", "", "", "%s", "", "%d", ""};
      u8 *f = t + 0x1c; int n = 0;
      for (int i = txr(0, 4); i > 0 && n < 6; i--) f[n++] = (u8)('A' + txr(0, 25));
      for (const char *s = spec[kind]; *s && n < 18; s++) f[n++] = (u8)*s;
      while (n < 19 && txr(0, 2)) f[n++] = (u8)('a' + txr(0, 25));
      for (; n < 20; n++) f[n] = 0;
    }
    PTR(c, 0x14) = A(TX_PG); PTR(c, 0x58) = A(TX_DYN); PTR(c, 0x5c) = A(TX_WS); PTR(c, 0x60) = A(TX_SH); PTR(c, 0x64) = A(TX_DMG);
    PTR(c, 0x88) = A(TX_INFO); PTR(c, 0xb4) = (u8 *)0x00ab0000;
    for (int l = 0; l < 4; l++) {
      PTR(c, 0x68 + 4 * l) = A(TX_NM + l * 0x100); I32(c, 0x78 + 4 * l) = txr(0, 5);
      PTR(A(TX_DMG), 0x18 + 4 * l) = A(TX_DL + l * 16);
      for (int k = 0; k < 16; k++) { tx_str(A(TX_NM + l * 0x100 + k * 16), 16); if (!txr(0, 3)) *A(TX_NM + l * 0x100 + k * 16) = 0;
        *A(TX_DL + l * 16 + k) = (u8)(txr(0, 2) ? 0 : txr(0, 1) ? 0x64 : txr(1, 0xff)); }
    }
    I32(A(TX_DMG), 0x48) = txr(0, 3); I32(A(TX_DMG), 0x4c) = txr(0, 5);
    I32(A(TX_INFO), 0x14) = txr(-5, 999); I32(A(TX_INFO), 0x18) = txr(0, 1); I32(A(TX_INFO), 0x1c) = txr(-5, 999);
    u8 *ws = A(TX_WS), *w = A(TX_W);
    PTR(ws, 8) = w; PTR(ws, 0x14) = A(TX_GUN); PTR(ws, 0x18) = A(TX_MIS); I32(ws, 0x4c) = txr(-5, 999); I32(ws, 0x58) = txr(0, 4);
    I32(ws, 0x5c) = txr(-5, 999); U8(ws, 0x72) = (u8)txr(0, 1); I32(ws, 0x84) = txr(0, 1);
    s32 tk = txr(0, 2);
    PTR(ws, 0x68) = tk ? A(TX_TGT) : 0; U8(A(TX_TGT), 0x1c) = (u8)(tk == 1 ? 0x5e : 0x13); PTR(A(TX_TGT), 0x94) = txr(0, 2) ? A(TX_NAMEBLK) : 0;
    tx_str(A(TX_TGT + 4), 16); tx_str(A(TX_NAMEBLK + 0x5c7), 16);
    I32(w, 4) = txr(0, 4); I32(w, 8) = txr(0, 4); I32(w, 0x24) = txr(0, 4);
    for (int k = 0; k < 5; k++) { PTR(A(TX_GUN + k * 0x40), 0x1c) = A(TX_TYP); U8(A(TX_GUN + k * 0x40), 0x20) = (u8)(txr(0, 2) == 0);
      I32(A(TX_MIS + k * 0x30), 0x10) = txr(0, 1) ? 0 : txr(1, 8); PTR(A(TX_MIS + k * 0x30), 0x2c) = A(TX_TYP + 0x40); }
    PTR(A(TX_TYP + 0x40), 0x24) = A(TX_TYP); tx_str(A(TX_TYP + 0x38), 16);
    I32(A(TX_DYN), 0x3c) = txr(-0x10000, 0x10000); I32(A(TX_DYN), 0x40) = txr(-0x10000, 0x10000); I32(A(TX_DYN), 0x44) = txr(-0x10000, 0x10000);
    for (int k = 0; k < 4; k++) { I32(A(TX_SH), 0x20 + 4 * k) = txr(0, 400); I32(A(TX_SH), 0x40 + 4 * k) = txr(0, 400); }
    u8 *ms = A(TX_MS);
    I32(ms, 0xa1) = (s32)(0xfeed00a1u + (u32)txr(-1, 11)); PTR(ms + 0x1ce, 0x111) = A(TX_ORD);
    for (int k = 0; k < 10; k++) tx_str(A(TX_ORD + k * 0x20), 0x20);
    tx_str(A(TX_TTL), 0x20);
    /* globals */
    TXG((void)g; gin[o] = (u8)rng_next());
    #define TGS(a, v) TXG(if ((u32)g == (a)) { *(u32 *)(gin + o) = (u32)(v); })
    TGS(0x49f97c, 0x00ab1000); TGS(0x4a3358, txr(0, 2) == 0); TGS(0x4a41ac, ms); TGS(0x4aab10, txr(0, 3));
    TGS(0x4aab08, txr(-0x100, 0x400)); TGS(0x4aab0c, txr(-0x100, 0x400)); TGS(0x4ab280, txr(1, 0x40)); TGS(0x4ab3c0, A(TX_PL));
    TGS(0x4b16f0, txr(-1, 6)); TGS(0x4b16f8, A(TX_TTL)); TGS(0x4b1714, txr(0, 3)); TGS(0x4b1718, txr(0, 1)); TGS(0x4b1758, txr(0, 4));
    for (int k = 0; k < 4; k++) TGS(0x4b1748 + 4 * k, txr(0, 1));
    for (int k = 0; k < 8; k++) { for (int j = 0; j < 0x1e; j++) { u32 a2 = 0x4b15c0 + k * 0x1e + j;
      TXG(if ((u32)g == a2) gin[o] = (u8)(j == 0x1d ? 0 : txr(0, 9) ? 'a' + txr(0, 25) : 0)); } }
    I32(A(TX_PL), 0x28) = txr(-0x100000, 0x100000); I32(A(TX_PL), 0x2c) = txr(-0x100000, 0x100000); I32(A(TX_PL), 0x30) = txr(-0x100000, 0x100000);
    u32 seed = rng_next();
    for (u32 i = 0; i < sizeof g_tx_ar; i++) save[i] = g_tx_ar[i];
    u32 np[2];
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_tx_ar; i++) g_tx_ar[i] = save[i];
      TXG(*g = gin[o]);
      g_tx_seen = 0; g_tx_k = seed; g_tx_ri = 0; g_tx_np = 0;
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(defs, ND);
      switch (x) {
        case 0x00410a60: ((void(__thiscall *)(u8 *, u8 *, u8 *))fn)(t, A(TX_IFF), c); break;
        case 0x00410fc0: ((void(__thiscall *)(u8 *, u8 *))fn)(t, (u8 *)0x00ab2000); break;
        case 0x004112c0: tx_fold((u32)((const char *(__fastcall *)(u8 *))fn)(t)); break;
        default: ((void(__fastcall *)(u8 *))fn)(t); break;
      }
      trace_end();
      np[s] = g_tx_np;
      h[s] = trace_hash() ^ g_tx_seen;
      TXG(gout[s][o] = *g);
      for (u32 i = 0; i < sizeof g_tx_ar; i++) mout[s][i] = g_tx_ar[i];
    }
    if (x == 0x00410b00 && (!np[0] || kind == 0x10 || kind == 0xe))   /* nothing formatted: stale stack copied (0xe never copies) */
      for (int s = 0; s < 2; s++) for (int i = 0; i < 0x14; i++) mout[s][TX_T + 0x38 + i] = 0;
    int d = h[0] != h[1] || np[0] != np[1], gd = 0, md = 0;
    TXG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)g);
    for (u32 i = 0; i < sizeof g_tx_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    d |= gd || md;
    if (d && bad < 10) log_fmt("  %s step %d kind %x: hash %x/%x global %x mem %x\n", hk->name, it, kind, h[0], h[1], gd, md ? md - 1 : 0);
    bad += d;
  }
  TXG(*g = gsave[o]);
  return bad;
}
const Test cptext_tests[] = {{"cockpit text", t_cptext}, {0}};
#else
const Test cptext_tests[] = {{0}};
#endif
