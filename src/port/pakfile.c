/* PAK files (a table of entry offsets, each with a 3-bit type in its top
   bits: 0/6 stored, 1 LZW, 2 RefPack; the older form keeps a type byte in
   the top byte and has no "PAKT" tag), the TreeFile constructor with its
   close-time cleanup, the free disk space, and the IFF writer (chunk and
   form start/end, lengths patched big-endian on the way out). The PAK
   object is an IffFile (0xa4) used as: +88 entry count, +8c current entry,
   +90 entry length, +94 entry offset, +98 entry type, +9c unpacked size,
   +a0 the offset table (read mode). Ported from the assembly (WC3W.EXE
   4839d0, 484180-484a73, 485320, 4860c0-486247). The input refills at
   486248/48643c and the LZW table allocation at 48652f are inlined in the
   ported decoders (mem.c) and are not used any more. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*((u8 *)(p) + (o)))
#define B(a) GLOBAL(a, u8)

#define POS(f) I32(f, 0x60)
#define SIZE(f) I32(f, 0x64)
#define MODE(f) I32(f, 0x68)
#define COUNT(f) I32(f, 0x88)
#define CUR(f) I32(f, 0x8c)
#define ELEN(f) I32(f, 0x90)
#define EOFF(f) I32(f, 0x94)
#define ETYPE(f) I32(f, 0x98)
#define TABLE(f) P(f, 0xa0)
#define TREES ((u8 *P32 *)0x004b2518)
#define g_TreeFilesInit B(0x004a7e70)
#define g_PakReadBuffer GLOBAL(0x004a7e68, u8 *P32)
#define TAG_PAKT 0x544b4150u
#define TAG_FORM 0x4d524f46u

#define File_ReportError ORIG(0x004840a0, void(__cdecl *)(u32, ...))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_WriteLong ORIG(0x00484010, s32(__thiscall *)(u8 *, u32))
#define File_WriteByte ORIG(0x00484000, s32(__thiscall *)(u8 *, u32))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define Pak_FillReadBuffer ORIG(0x00484120, s32(__thiscall *)(u8 *, s32))
#define Lzw_Decode ORIG(0x00486549, s32(__cdecl *)(u8 *, u8 *, s32, s32, u8 *))
#define RefPack_Decode ORIG(0x004862f0, s32(__cdecl *)(u8 *, u8 *, s32, s32, u8 *))
#define MemBlock_ctor ORIG(0x00484760, void(__fastcall *)(u8 *))
#define MemBlock_Free ORIG(0x004847a0, void(__fastcall *)(u8 *))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define crt_atexit ORIG(0x00490a00, s32(__cdecl *)(void *))
typedef s32(__stdcall *GetDiskFreeSpaceA_t)(const char *, u32 *, u32 *, u32 *, u32 *);
#define GetDiskFreeSpaceA NAT(GLOBAL(0x004b53a8, GetDiskFreeSpaceA_t P32))
/* same-file callees, through their addresses (the tests stub them) */
#define X_LegacyType ORIG(0x00484180, u8(__thiscall *)(u8 *, u32))
#define X_TypeCode ORIG(0x004841d0, u8(__thiscall *)(u8 *, u32))
#define X_Reset ORIG(0x00484280, void(__fastcall *)(u8 *))
#define X_ReadHeader ORIG(0x004843d0, void(__fastcall *)(u8 *))
#define X_GetEntryOffset ORIG(0x00484640, s32(__thiscall *)(u8 *, s32, s32 *))
#define X_SelectEntry ORIG(0x004846c0, s32(__thiscall *)(u8 *, s32))

/* 004839d0: a long read big-endian */
u32 __cdecl Bswap32(u32 v) {
  u8 *b = (u8 *)&v;
  return ((u32)b[0] << 24) + ((u32)b[1] << 16) + ((u32)b[2] << 8) + b[3];
}
/* 00484180: the older table's type byte as a type (0x00-0x3f stored, 0xff
   the end, 0xc0-0xfe stored too; 0x40-0xbf reported) */
u8 __thiscall Pak_LegacyType(u8 *f, u32 t) {
  u32 c = (u8)t & 0xc0;
  if (!c) return 1;
  if (c == 0xc0) return ((u8)t & 0x3f) == 0x3f ? 7 : 0;
  File_ReportError(0x1211, f);
  return 0;
}
/* 004841d0: a type as the older table's type byte */
u8 __thiscall Pak_TypeCode(u8 *f, u32 t) {
  switch ((u8)t) {
    case 0: case 6: return 0xe0;
    case 1: return 0x20;
    case 7: return 0xff;
  }
  File_ReportError(0x1212, f);
  return 0xe0;
}
/* 00484280: no entry selected, the table dropped */
void __fastcall IffWriteFile_Reset(u8 *f) {
  COUNT(f) = 0;
  EOFF(f) = 0;
  ELEN(f) = 0;
  CUR(f) = -1;
  op_delete(TABLE(f));
  TABLE(f) = 0;
}
/* 004842c0 (the close-time cleanup): written files get their size in the
   first word and each table word rewritten in the older form when the
   table was the older size; the last entries (type 7) take the next
   entry's offset with an end marker */
void __fastcall Pak_FixupOnClose(u8 *f) {
  if (MODE(f) != 1) {
    POS(f) = 4;
    u32 off = (u32)SIZE(f);
    u32 first = (u32)File_ReadLong(f) & 0x1fffffffu;
    POS(f) = 0;
    int legacy = first == (u32)COUNT(f) * 4 + 4;
    File_WriteLong(f, (u32)SIZE(f));
    CUR(f) = COUNT(f);
    while (--CUR(f) >= 0) {
      POS(f) = CUR(f) * 4 + 4;
      u32 e = (u32)File_ReadLong(f);
      if ((e & 0xe0000000u) == 0xe0000000u) {
        POS(f) = CUR(f) * 4 + 4;
        File_WriteLong(f, legacy ? off - 0x1000000u : off - 0x20000000u);
        continue;
      }
      off = e & 0x1fffffffu;
      if (legacy) {
        POS(f) = CUR(f) * 4 + 4;
        u8 code = X_TypeCode(f, e >> 29);
        File_WriteLong(f, ((u32)code << 24) + off);
      }
    }
  }
  X_Reset(f);
}
/* 00484230 */
u8 *__fastcall IffWriteFile_ctor(u8 *f) {
  U32(f, 0x7c) = 0;
  I32(f, 0x6c) = 0;
  U8(f, 0x4f) = 0;
  U8(f, 0) = 0;
  U8(f, 0x74) = 0;
  TABLE(f) = 0;
  U32(f, 0x78) = 0;
  X_Reset(f);
  u32 next = U32(f, 0x78), cb = U32(f, 0x7c);
  P(f, 0x78) = f + 0x80;
  U32(f, 0x80) = next;
  U32(f, 0x84) = cb;
  U32(f, 0x7c) = 0x004842c0;
  return f;
}
/* 004843d0: the entry count from the first offset (less the tag and
   version words of a "PAKT" table), and in read mode the table itself,
   an older table's types converted */
void __fastcall Pak_ReadHeader(u8 *f) {
  if (COUNT(f) || SIZE(f) < 8) return;
  POS(f) = 4;
  u32 first = (u32)File_ReadLong(f) & 0xffffffu;
  POS(f) = (s32)(first - 8);
  int legacy = (u32)File_ReadLong(f) != TAG_PAKT;
  s32 n;
  if (legacy) n = (s32)(first >> 2) - 1;
  else {
    if ((u32)File_ReadLong(f) > 1) File_ReportError(0x1213, f);
    n = (s32)(first >> 2) - 3;
  }
  COUNT(f) = n;
  CUR(f) = -1;
  if (MODE(f) != 1 || !COUNT(f) || TABLE(f)) return;
  u32 *t = (u32 *)op_new((u32)COUNT(f) << 2);
  TABLE(f) = (u8 *)t;
  if (!t) return;
  POS(f) = 4;
  File_Read(f, t, COUNT(f) << 2);
  if (!legacy) return;
  for (s32 i = 0; i < COUNT(f); i++, t++) {
    u8 type = X_LegacyType(f, *t >> 24);
    *t = ((u32)type << 29) + (*t & 0xffffffu);
  }
}
/* 00484640: an entry's offset (its type out when asked) */
s32 __thiscall Pak_GetEntryOffset(u8 *f, s32 i, s32 *type) {
  if (!COUNT(f)) X_ReadHeader(f);
  if (COUNT(f) <= i) {
    File_ReportError(0x1214, f);
    return 0;
  }
  u32 e;
  if (TABLE(f)) e = ((u32 *)TABLE(f))[i];
  else {
    POS(f) = i * 4 + 4;
    e = (u32)File_ReadLong(f);
  }
  if (type) *type = (s32)(e >> 29);
  return (s32)(e & 0x1fffffffu);
}
/* 004846c0: an entry selected (offset, length to the next or the end,
   type; packed ones start with their unpacked size); whether it has data */
s32 __thiscall Pak_SelectEntry(u8 *f, s32 i) {
  s32 off = X_GetEntryOffset(f, i, &ETYPE(f));
  CUR(f) = i;
  s32 end = COUNT(f) == i + 1 ? SIZE(f) : X_GetEntryOffset(f, i + 1, 0);
  s32 v = end - off;
  ELEN(f) = v;
  EOFF(f) = off;
  POS(f) = off;
  if (ETYPE(f) >= 1 && ETYPE(f) <= 2) {
    POS(f) = off;
    v = File_ReadLong(f);
  }
  I32(f, 0x9c) = v;
  return off > 0;
}
/* 004844f0: an entry into buf (-1: the selected one), unpacked */
s32 __thiscall Pak_ReadEntry(u8 *f, s32 i, u8 *buf) {
  if (!COUNT(f)) X_ReadHeader(f);
  if (!buf) {
    File_ReportError(0x120a);
    return 0;
  }
  if (i != -1 && CUR(f) != i && !X_SelectEntry(f, i)) return 0;
  s32 t = ETYPE(f);
  if (!t || t == 6) {
    POS(f) = EOFF(f);
    return File_Read(f, buf, ELEN(f));
  }
  s32 n = ELEN(f);
  if (n >= 0xffff) n = 0xffff;
  POS(f) = EOFF(f) + 4;
  s32 got = Pak_FillReadBuffer(f, n);
  if (!got) {
    File_ReportError(0x1202);
    return 0;
  }
  if (ETYPE(f) == 1) return Lzw_Decode(buf, g_PakReadBuffer, ELEN(f) - 4, got, f);
  if (ETYPE(f) == 2) return RefPack_Decode(buf, g_PakReadBuffer, ELEN(f) - 4, got, f);
  File_ReportError(0x1211);
  return 0;
}
/* 00484a50 (at exit): every open tree closed */
void __cdecl TreeFile_CloseAll(void) {
  for (u8 *P32 *t = TREES; t < TREES + 8; t++)
    if (*t) { File_Close(*t); *t = 0; }
}
/* 004849f0 (the tree's close-time cleanup): its unpacked members and its
   index freed, unless kept */
void __fastcall TreeFile_Cleanup(u8 *t) {
  if (U8(t, 0x11c)) return;
  for (int k = 0; k < 8; k++)
    if (U32(t, 0xe0 + 4 * k)) {
      U32(t, 0xe0 + 4 * k) = 0;
      MemBlock_Free(t + 0x80 + 0xc * k);
    }
  Mem_Free(P(t, 0x118));
  P(t, 0x118) = 0;
}
/* 00484910: a tree file, put in the first free slot of the eight */
u8 *__fastcall TreeFile_ctor(u8 *t) {
  U32(t, 0x7c) = 0;
  I32(t, 0x6c) = 0;
  U8(t, 0x4f) = 0;
  U32(t, 0x78) = 0;
  U8(t, 0) = 0;
  U8(t, 0x74) = 0;
  for (int k = 0; k < 8; k++) MemBlock_ctor(t + 0x80 + 0xc * k);
  if (!g_TreeFilesInit) {
    g_TreeFilesInit = 1;
    for (int k = 0; k < 8; k++) TREES[k] = 0;
    crt_atexit((void *)0x00484a50);
  }
  for (int k = 0; k < 8; k++) U32(t, 0xe0 + 4 * k) = 0;
  P(t, 0x118) = 0;
  U8(t, 0x11c) = 0;
  int i = 0;
  while (i < 8 && TREES[i]) i++;
  if (i < 8) TREES[i] = t;
  else File_ReportError(0x1219, 8);
  u32 next = U32(t, 0x78), cb = U32(t, 0x7c);
  U32(t, 0x7c) = 0x004849f0;
  U8(t, 0x74) |= 1;
  U32(t, 0x120) = next;
  P(t, 0x78) = t + 0x120;
  U32(t, 0x124) = cb;
  return t;
}
/* 00485320: the free bytes on a drive (1 = A:, 0 = the current one) */
u32 __cdecl Disk_GetFreeSpace(u32 drive) {
  char root[4];
  u32 spc, bps, nfree, total;
  root[0] = (char)((u8)drive + 0x40);
  root[1] = ':';
  root[2] = '\\';
  root[3] = 0;
  if (!GetDiskFreeSpaceA((u8)drive ? root : 0, &spc, &bps, &nfree, &total)) return 0;
  return nfree * bps * spc;
}
/* 004860c0: a chunk begun (its length word left to fill) */
s32 __thiscall IffFile_WriteChunkStart(u8 *f, u32 id) {
  U32(f, 0x8c) = id;
  I32(f, 0x90) = 0;
  I32(f, 0x94) = POS(f);
  s32 r = File_WriteLong(f, id);
  POS(f) += 4;
  return r;
}
/* 00486100: a form begun (kept on the form stack) */
s32 __thiscall IffFile_WriteFormStart(u8 *f, u32 type) {
  u32 *st = (u32 *)op_new(0x14);
  if (!st) return 0;
  u32 prev = U32(f, 0x88);
  I32(f, 0x94) = POS(f);
  U32(f, 0x8c) = TAG_FORM;
  I32(f, 0x90) = 4;
  U32(f, 0x98) = type;
  st[0] = prev;
  st[1] = U32(f, 0x94);
  st[2] = U32(f, 0x90);
  st[3] = U32(f, 0x98);
  P(f, 0x88) = (u8 *)st;
  s32 r = File_WriteLong(f, TAG_FORM);
  r += File_WriteLong(f, 4);
  r += File_WriteLong(f, type);
  return r;
}
/* 00486190: the chunk's length written, padded to even */
s32 __fastcall IffFile_WriteChunkEnd(u8 *f) {
  s32 end = POS(f), start = I32(f, 0x94);
  s32 len = end - start - 8;
  POS(f) = start + 4;
  I32(f, 0x90) = len;
  s32 r = File_WriteLong(f, Bswap32((u32)len));
  POS(f) = end;
  if (end & 1) r = File_WriteByte(f, 0);
  return r;
}
/* 004861e0: the form's length written, padded, the form popped */
void __fastcall IffFile_WriteFormEnd(u8 *f) {
  u32 *st = (u32 *)P(f, 0x88);
  if (!st) return;
  s32 end = POS(f);
  s32 len = end - (s32)st[1] - 8;
  I32(f, 0x90) = len;
  POS(f) = (s32)st[1] + 4;
  File_WriteLong(f, Bswap32((u32)len));
  POS(f) = end;
  if (end & 1) File_WriteByte(f, 0);
  P(f, 0x88) = *(u8 *P32 *)P(f, 0x88);
  op_delete(st);
}

const Hook pakfile_hooks[] = {
  {0x004839d0, (void *)Bswap32, "Bswap32"},
  {0x00484180, (void *)Pak_LegacyType, "Pak_LegacyType"},
  {0x004841d0, (void *)Pak_TypeCode, "Pak_TypeCode"},
  {0x00484230, (void *)IffWriteFile_ctor, "IffWriteFile_ctor"},
  {0x00484280, (void *)IffWriteFile_Reset, "IffWriteFile_Reset"},
  {0x004842c0, (void *)Pak_FixupOnClose, "Pak_FixupOnClose"},
  {0x004843d0, (void *)Pak_ReadHeader, "Pak_ReadHeader"},
  {0x004844f0, (void *)Pak_ReadEntry, "Pak_ReadEntry"},
  {0x00484640, (void *)Pak_GetEntryOffset, "Pak_GetEntryOffset"},
  {0x004846c0, (void *)Pak_SelectEntry, "Pak_SelectEntry"},
  {0x00484910, (void *)TreeFile_ctor, "TreeFile_ctor"},
  {0x004849f0, (void *)TreeFile_Cleanup, "TreeFile_Cleanup"},
  {0x00484a50, (void *)TreeFile_CloseAll, "TreeFile_CloseAll"},
  {0x00485320, (void *)Disk_GetFreeSpace, "Disk_GetFreeSpace"},
  {0x004860c0, (void *)IffFile_WriteChunkStart, "IffFile_WriteChunkStart"},
  {0x00486100, (void *)IffFile_WriteFormStart, "IffFile_WriteFormStart"},
  {0x00486190, (void *)IffFile_WriteChunkEnd, "IffFile_WriteChunkEnd"},
  {0x004861e0, (void *)IffFile_WriteFormEnd, "IffFile_WriteFormEnd"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: each hook against the original on the same random file (an
   in-memory image read and written through stubs) */
static u32 g_pk_seed, g_pk_fold;
static u8 g_pk_obj[0x130], g_pk_img[0x200], g_pk_pool[4][0x80], g_pk_buf[0x100];
static u8 g_pk_trees[4][0x10];
static int g_pk_np;
static u32 pk_rand(void) { g_pk_seed = g_pk_seed * 1103515245u + 12345u; return g_pk_seed >> 8; }
static s32 pk_r(s32 lo, s32 hi) { return lo + (s32)(pk_rand() % (u32)(hi - lo + 1)); }
static u32 pk_word(void) { return ((pk_rand() << 8) ^ pk_rand()) | 0x10000000u; }
static u32 pk_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void pk_mix(u32 v) { g_pk_fold = g_pk_fold * 31 + v; }
static s32 pk_fold_n(u32 ecx, const u32 *a, int n) { u32 v = pk_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + pk_canon(a[i]); pk_mix(v); return (s32)pk_word(); }
static s32 pk_f0(u32 ecx, const u32 *a) { return pk_fold_n(ecx, a, 0); }
static s32 pk_f1(u32 ecx, const u32 *a) { pk_fold_n(ecx, a, 1); return 0; }
static s32 pk_report(u32 ecx, const u32 *a) {   /* the error number, and the file or count where one is passed */
  pk_mix(a[0]);
  if (a[0] == 0x1212 || a[0] == 0x1213 || a[0] == 0x1214 || a[0] == 0x1219) pk_mix(pk_canon(a[1]));
  return 0;
}
static int pk_img(u32 pos, u32 n) { return pos <= sizeof g_pk_img - n; }
static s32 pk_rlong(u32 ecx, const u32 *a) {
  s32 pos = I32(ecx, 0x60);
  pk_mix(pk_canon(ecx) + (u32)pos);
  I32(ecx, 0x60) = pos + 4;
  return pk_img((u32)pos, 4) ? *(s32 *)(g_pk_img + pos) : (s32)pk_word();
}
static s32 pk_wlong(u32 ecx, const u32 *a) {
  s32 pos = I32(ecx, 0x60);
  pk_mix(pk_canon(ecx) * 3 + (u32)pos * 5 + a[0]);
  if (pk_img((u32)pos, 4)) *(u32 *)(g_pk_img + pos) = a[0];
  I32(ecx, 0x60) = pos + 4;
  return pk_rand() % 8 ? 4 : pk_r(0, 3);
}
static s32 pk_wbyte(u32 ecx, const u32 *a) {
  s32 pos = I32(ecx, 0x60);
  pk_mix(pk_canon(ecx) * 3 + (u32)pos * 7 + a[0]);
  if (pk_img((u32)pos, 1)) g_pk_img[pos] = (u8)a[0];
  I32(ecx, 0x60) = pos + 1;
  return pk_r(0, 1);
}
static s32 pk_read(u32 ecx, const u32 *a) {
  s32 pos = I32(ecx, 0x60);
  pk_mix(pk_canon(ecx) * 3 + (u32)pos * 5 + pk_canon(a[0]) * 7 + a[1]);
  u8 *d = (u8 *)a[0];
  s32 n = (s32)a[1];
  if (n > 0x100) n = 0x100;
  int ok = d >= g_pk_buf && d + n <= g_pk_buf + sizeof g_pk_buf;
  for (int k = 0; k < 4 && !ok; k++) ok = d >= g_pk_pool[k] && d + n <= g_pk_pool[k] + 0x80;
  if (ok) for (s32 i = 0; i < n; i++) d[i] = pk_img((u32)(pos + i), 1) ? g_pk_img[pos + i] : (u8)pk_rand();
  I32(ecx, 0x60) = pos + (s32)a[1];
  return pk_rand() % 6 ? (s32)a[1] : pk_r(0, 9);
}
static s32 pk_fill(u32 ecx, const u32 *a) { pk_mix(pk_canon(ecx) + a[0] * 3 + (u32)I32(ecx, 0x60) * 5); return pk_rand() % 5 ? (s32)a[0] : 0; }
static s32 pk_decode(u32 ecx, const u32 *a) { for (int i = 0; i < 5; i++) pk_mix(pk_canon(a[i])); return pk_r(-1, 300); }
static s32 pk_new(u32 ecx, const u32 *a) { pk_mix(a[0]); return pk_rand() % 6 ? (s32)g_pk_pool[g_pk_np++ & 3] : 0; }
static s32 pk_legacy(u32 ecx, const u32 *a) { pk_mix(pk_canon(ecx) + (u8)a[0]); return (s32)(pk_word() & 0xffffff00u) | pk_r(0, 7); }
static s32 pk_code(u32 ecx, const u32 *a) { pk_mix(pk_canon(ecx) + (u8)a[0] * 3); return (s32)(pk_word() & 0xffffff00u) | (s32)(pk_rand() & 0xff); }
static s32 pk_offset(u32 ecx, const u32 *a) {   /* entries at rising offsets, now and then 0 */
  pk_mix(pk_canon(ecx) + a[0] * 3 + pk_canon(a[1]));
  if (a[1] && a[1] - (u32)g_pk_obj < sizeof g_pk_obj) *(s32 *)a[1] = pk_r(0, 7);
  return pk_rand() % 6 ? (s32)a[0] * 0x20 + pk_r(0, 0x1f) : pk_r(-1, 0);
}
static s32 pk_select(u32 ecx, const u32 *a) { pk_mix(pk_canon(ecx) + a[0]); I32(ecx, 0x98) = pk_r(0, 7); I32(ecx, 0x90) = pk_r(0, 0x20000); I32(ecx, 0x94) = pk_r(0, 0x100); return pk_r(0, 1); }
static s32 pk_header(u32 ecx, const u32 *a) { pk_mix(pk_canon(ecx) + 77); if (pk_rand() & 1) I32(ecx, 0x88) = pk_r(0, 6); return 0; }
static s32 pk_disk(u32 ecx, const u32 *a) {
  if (a[0]) for (const char *q = (const char *)a[0]; *q; q++) pk_mix((u8)*q); else pk_mix(5);
  for (int i = 1; i < 5; i++) { pk_mix(pk_canon(a[i])); *(u32 *)a[i] = pk_rand() % 4 ? (u32)pk_r(0, 0x10000) : pk_word(); }
  return pk_rand() % 5 ? (s32)pk_word() : 0;
}
static u32 pk_state(void) {
  u32 h = (u32)g_pk_np * 7 + B(0x004a7e70);
  for (int i = 0; i < 8; i++) h = h * 31 + (u32)TREES[i];
  for (u32 i = 0; i < sizeof g_pk_obj; i++) h = h * 31 + g_pk_obj[i];
  for (u32 i = 0; i < sizeof g_pk_img; i++) h = h * 31 + g_pk_img[i];
  for (int k = 0; k < 4; k++) for (int i = 0; i < 0x80; i++) h = h * 31 + g_pk_pool[k][i];
  for (u32 i = 0; i < sizeof g_pk_buf; i++) h = h * 31 + g_pk_buf[i];
  return h;
}
/* a table: older (type byte on top) or PAKT (3 type bits, tag and version before the data) */
static void pk_table(u8 *f) {
  int pakt = pk_rand() & 1, n = pk_r(1, 8);
  u32 first = (u32)(n + 1) * 4 + (pakt ? 8u : 0u);
  if (pk_rand() % 8 == 0) first += (u32)pk_r(1, 3);
  for (int i = 0; i < n; i++) {
    u32 off = first + (u32)i * 0x10 + (u32)pk_r(0, 7);
    u32 type = pakt ? (u32)pk_r(0, 7) << 29 : (pk_rand() & 1 ? (u32)pk_r(0, 0xff) << 24 : (pk_rand() & 1 ? 0xffu << 24 : 0));
    *(u32 *)(g_pk_img + 4 + 4 * i) = (i ? off : first) | type;
  }
  if (pakt && first >= 8 && first < sizeof g_pk_img) {
    *(u32 *)(g_pk_img + first - 8) = pk_rand() % 6 ? TAG_PAKT : pk_word();
    *(u32 *)(g_pk_img + first - 4) = (u32)pk_r(0, 3);
  }
  SIZE(f) = pk_rand() % 8 ? (s32)first + n * 0x10 + pk_r(0, 0x20) : pk_r(0, 9);
}
static int t_pakfile(void) {
  static const TraceDef defs[] = {
    {0x004840a0, 1, 0, 1, 0, 0, pk_report}, {0x00483e70, 0, 1, 0, 0, 0, pk_rlong}, {0x00484010, 1, 1, 0, 0, 0, pk_wlong},
    {0x00484000, 1, 1, 0, 0, 0, pk_wbyte}, {0x00483c50, 2, 1, 0, 0, 0, pk_read}, {0x00483b10, 0, 1, 0, 0, 0, pk_f0},
    {0x00484120, 1, 1, 0, 0, 0, pk_fill}, {0x00486549, 5, 0, 1, 0, 0, pk_decode}, {0x004862f0, 5, 0, 1, 0, 0, pk_decode},
    {0x00484760, 0, 1, 0, 0, 0, pk_f0}, {0x004847a0, 0, 1, 0, 0, 0, pk_f0}, {0x00491080, 1, 0, 1, 0, 0, pk_new},
    {0x00490810, 1, 0, 1, 0, 0, pk_f1}, {0x00480c92, 1, 0, 1, 0, 0, pk_f1}, {0x00490a00, 1, 0, 1, 0, 0, pk_f1},
    {0x00484180, 1, 1, 0, 0, 0, pk_legacy}, {0x004841d0, 1, 1, 0, 0, 0, pk_code}, {0x00484280, 0, 1, 0, 0, 0, pk_f0},
    {0x004843d0, 0, 1, 0, 0, 0, pk_header}, {0x00484640, 2, 1, 0, 0, 0, pk_offset}, {0x004846c0, 1, 1, 0, 0, 0, pk_select},
    {0, 5, 0, 0, 0, 0, pk_disk},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof pakfile_hooks / sizeof pakfile_hooks[0] - 1 };
  static TraceDef wd[ND];
  u8 *keeptrees[8];
  for (int i = 0; i < 8; i++) keeptrees[i] = TREES[i];
  u8 keepinit = g_TreeFilesInit;
  u32 keepbuf = GLOBAL(0x004a7e68, u32), keepdisk = GLOBAL(0x004b53a8, u32);
  int bad = 0;
  for (int it = 0; it < 9000; it++) {
    const Hook *hk = &pakfile_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], fo[2], rv[2];
    for (int s = 0; s < 2; s++) {
      g_pk_seed = seed; g_pk_fold = 0; g_pk_np = 0;
      for (u32 i = 0; i < sizeof g_pk_obj; i += 4) *(u32 *)(g_pk_obj + i) = pk_word();
      for (u32 i = 0; i < sizeof g_pk_img; i += 4) *(u32 *)(g_pk_img + i) = pk_rand() & 1 ? pk_word() : (u32)pk_r(0, 0x40);
      for (int k = 0; k < 4; k++) for (int i = 0; i < 0x80; i += 4) *(u32 *)(g_pk_pool[k] + i) = pk_word();
      for (u32 i = 0; i < sizeof g_pk_buf; i++) g_pk_buf[i] = (u8)pk_rand();
      u8 *f = g_pk_obj;
      pk_table(f);
      POS(f) = pk_r(0, 0x1c0);
      MODE(f) = pk_rand() & 1 ? 1 : pk_r(0, 3);
      COUNT(f) = pk_rand() & 1 ? 0 : pk_r(-1, 8);
      CUR(f) = pk_r(-2, 8);
      ELEN(f) = pk_rand() & 1 ? pk_r(0, 0x40) : pk_r(0xfff0, 0x10010);
      EOFF(f) = pk_r(0, 0x100);
      ETYPE(f) = pk_r(0, 7);
      TABLE(f) = pk_rand() % 3 ? 0 : g_pk_pool[3];
      if (TABLE(f)) for (int i = 0; i < 0x20; i++) ((u32 *)TABLE(f))[i] = pk_word() ^ ((u32)pk_r(0, 7) << 29);
      U8(f, 0x11c) = pk_rand() % 3 ? 0 : 1;
      for (int k = 0; k < 8; k++) U32(f, 0xe0 + 4 * k) = pk_rand() & 1 ? 0 : pk_word();
      if (x >= 0x004860c0) P(f, 0x88) = pk_rand() % 3 ? 0 : g_pk_pool[2];   /* the writer: a form open (+88 is the PAK count otherwise) */
      if (x >= 0x004860c0 && P(f, 0x88)) { U32(g_pk_pool[2], 0) = pk_rand() & 1 ? 0 : (u32)g_pk_pool[1]; U32(g_pk_pool[2], 4) = (u32)pk_r(0, 0x100); }
      if (x >= 0x004860c0) I32(f, 0x94) = pk_r(0, 0x100);
      g_TreeFilesInit = (u8)(pk_rand() & 1);
      for (int i = 0; i < 8; i++) TREES[i] = pk_rand() % 3 ? g_pk_trees[i & 3] : 0;
      if (pk_rand() % 4 == 0) for (int i = 0; i < 8; i++) TREES[i] = g_pk_trees[i & 3];
      g_PakReadBuffer = g_pk_buf;
      u32 drive = pk_rand() & 1 ? 0 : pk_r(0, 0x1a) | (pk_rand() & 1 ? 0x100 : 0);
      s32 idx = pk_rand() % 4 ? pk_r(-1, 9) : (s32)(pk_word() & 0x7fffffffu);   /* (a large negative one reads anywhere) */
      u8 *buf = pk_rand() % 6 ? g_pk_buf : 0;
      s32 *tp = pk_rand() & 1 ? &I32(g_pk_pool[0], 0) : 0;
      u32 arg = pk_rand() & 1 ? (u32)pk_r(0, 9) : pk_word();
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      GLOBAL(0x004b53a8, u32) = (u32)g_trace_thunks[ND - 1];
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x004839d0: r = ((u32(__cdecl *)(u32))fn)(arg); break;
        case 0x00484180: case 0x004841d0: r = ((u8(__thiscall *)(u8 *, u32))fn)(f, arg); break;
        case 0x00484230: case 0x00484910: r = (u32)((u8 *(__fastcall *)(u8 *))fn)(f); break;
        case 0x00484280: case 0x004842c0: case 0x004843d0: case 0x004849f0: case 0x004861e0: ((void(__fastcall *)(u8 *))fn)(f); break;
        case 0x004844f0: r = (u32)((s32(__thiscall *)(u8 *, s32, u8 *))fn)(f, idx, buf); break;
        case 0x00484640: r = (u32)((s32(__thiscall *)(u8 *, s32, s32 *))fn)(f, idx, tp); break;
        case 0x004846c0: r = (u32)((s32(__thiscall *)(u8 *, s32))fn)(f, idx); break;
        case 0x00484a50: ((void(__cdecl *)(void))fn)(); break;
        case 0x00485320: r = ((u32(__cdecl *)(u32))fn)(drive); break;
        case 0x004860c0: case 0x00486100: r = (u32)((s32(__thiscall *)(u8 *, u32))fn)(f, arg); break;
        case 0x00486190: r = (u32)((s32(__fastcall *)(u8 *))fn)(f); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = pk_state(); fo[s] = g_pk_fold; rv[s] = r;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || fo[0] != fo[1] || rv[0] != rv[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x fold %x/%x ret %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], fo[0], fo[1], rv[0], rv[1]);
    bad += dd;
  }
  for (int i = 0; i < 8; i++) TREES[i] = keeptrees[i];
  g_TreeFilesInit = keepinit;
  GLOBAL(0x004a7e68, u32) = keepbuf; GLOBAL(0x004b53a8, u32) = keepdisk;
  return bad;
}
const Test pakfile_tests[] = {{"pak files and iff writer", t_pakfile}, {0}};
#else
const Test pakfile_tests[] = {{0}};
#endif
