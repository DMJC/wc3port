/* The image gump (GGump, vtable 49b168: +54 the shape, +58 its size, +5c
   the purge cache, +68 cached, +6c / +70 its position, +74 the frame):
   the shape from the resource file by _ID_ (language variants + 200 /
   + 400) or from the form's SHAP chunk, purged to the cache and restored,
   and the two screen gumps made from a SCRN form. Ported from the
   assembly (WC3W.EXE 401ee0-4025fb). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))

#define SRC_GG ((const char *)0x0049f31c)
#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define LANGUAGE GLOBAL(0x004a9720, s32)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Mem_Largest ORIG(0x00480d7e, s32(__cdecl *)(void))
#define GameGump_ctor ORIG(0x00401000, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define GameGump_dtor ORIG(0x00401120, void(__fastcall *)(u8 *))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, void(__thiscall *)(u8 *, u8 *, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Res_Find ORIG(0x004846c0, s32(__thiscall *)(u8 *, s32))
#define Res_Read ORIG(0x004844f0, void(__thiscall *)(u8 *, s32, u8 *))
#define Cache_ctor ORIG(0x00484760, void(__fastcall *)(u8 *))
#define Cache_dtor ORIG(0x00484780, void(__fastcall *)(u8 *))
#define Cache_Free ORIG(0x004847a0, void(__fastcall *)(u8 *))
#define Cache_Alloc ORIG(0x004847c0, void(__thiscall *)(u8 *, s32))
#define Cache_Data ORIG(0x004847e0, u8 *(__fastcall *)(u8 *))
#define Shape_Size ORIG(0x00475c7e, s32(__cdecl *)(u8 *, s32))
#define Shape_Frames ORIG(0x00475dfe, s32(__cdecl *)(u8 *))
#define Shape_Draw ORIG(0x00471714, void(__cdecl *)(u8 *, u8 *, s32, s32, s32))
#define DrawLine ORIG(0x00470bd9, void(__cdecl *)(u8 *, s32, s32, s32, s32, s32, u32))
#define FillRect ORIG(0x00421080, void(__cdecl *)(s32, s32, s32, s32, u32))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define DrawText ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u32, const char *, u8 *))
/* the hooks, through their original addresses */
#define X_GGumpCtor ORIG(0x00401ee0, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))
#define X_GGumpDtor ORIG(0x004022a0, void(__fastcall *)(u8 *))
#define X_T000Dtor ORIG(0x00402590, void(__fastcall *)(u8 *))
#define X_T001Dtor ORIG(0x004025f0, void(__fastcall *)(u8 *))

static void iff_skip(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }
static void gg_fail(u8 *f, u8 *f2, const char *msg, s32 line) {
  File_Close(f);
  File_Close(f2);
  FatalError(msg, SRC_GG, line);
}
static void copy_bytes(u8 *d, const u8 *s, u32 n) { while (n--) *d++ = *s++; }

/* 00401ee0: (f the form's file, f2 the resource file or none) */
u8 *__thiscall GGump_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask, u32 form) {
  GameGump_ctor(g, parent, id, mask);
  Cache_ctor(g + 0x5c);
  *(u32 *)g = 0x0049b168;
  I32(g, 0x54) = 0;
  I32(g, 0x68) = 0;
  I32(g, 0x50) = 1;
  if (!FindForm(f, form, 0)) gg_fail(f, f2, (const char *)0x0049f4e4, 0x3b6);
  if (f2) {
    s32 rid = 0;   /* (left unset by the original when _ID_ is missing) */
    if (FindChunk(f, 0x5f44495f, 0)) { rid = File_ReadLong(f); iff_skip(f); }
    else gg_fail(f, f2, (const char *)0x0049f4bc, 0x3c8);
    if (LANGUAGE == 2) {
      if (Res_Find(f2, rid + 0xc8) && I32(f2, 0x98) != 7) rid += 0xc8;
    } else if (LANGUAGE == 1) {
      if (Res_Find(f2, rid + 0x190) && I32(f2, 0x98) != 7) rid += 0x190;
    }
    if (!Res_Find(f2, rid)) {
      File_Close(f);
      File_Close(f2);
      FatalError((const char *)0x0049f494, rid, SRC_GG, 0x3e9);
    } else I32(g, 0x58) = I32(f2, 0x9c);
    if (Mem_Largest() < I32(g, 0x58) || I32(g, 0x58) < 0) FatalError((const char *)0x0049f42c, id, SRC_GG, 0x3ef);
    P(g, 0x54) = Mem_Alloc((u32)I32(g, 0x58));
    Res_Read(f2, rid, P(g, 0x54));
  } else if (FindChunk(f, 0x50414853, 0)) {
    I32(g, 0x58) = I32(f, 0x90);
    P(g, 0x54) = Mem_Alloc((u32)I32(f, 0x90));
    I32(f, 0x60) = I32(f, 0x94) + 8;
    File_Read(f, P(g, 0x54), I32(f, 0x90));
    iff_skip(f);
  } else gg_fail(f, f2, (const char *)0x0049f400, 0x40a);
  if (FindChunk(f, 0x44524f43, 0)) {
    I32(g, 0x6c) = File_ReadLong(f);
    I32(g, 0x70) = File_ReadLong(f);
    iff_skip(f);
  } else gg_fail(f, f2, (const char *)0x0049f33c, 0x417);
  IffFile_ExitForm(f);
  s32 sz = Shape_Size(P(g, 0x54), 0);
  s32 h = (sz & 0xffff) + 1, w = (sz >> 16) + 1;
  u8 *scr = *(u8 *P32 *)SCREEN;
  if (I32(scr, 4) + 1 < w || I32(scr, 8) + 1 < h) FatalError((const char *)0x0049f3a8, id, SRC_GG, 0x42f);
  I32(g, 0x24) = I32(g, 0x6c);
  I32(g, 0x28) = I32(g, 0x70);
  I32(g, 0x74) = 0;
  I32(g, 0x40) = 1;
  I32(g, 0x48) = 2;
  I32(g, 0x2c) = I32(g, 0x6c) + w - 1;
  I32(g, 0x30) = I32(g, 0x70) + h - 1;
  return g;
}
/* 00402240: an empty one */
u8 *__thiscall GGump_ctor2(u8 *g, u8 *parent, s32 id, u32 mask) {
  GameGump_ctor(g, parent, id, mask);
  Cache_ctor(g + 0x5c);
  *(u32 *)g = 0x0049b168;
  I32(g, 0x54) = 0; I32(g, 0x68) = 0; I32(g, 0x50) = 0; I32(g, 0x6c) = 0; I32(g, 0x70) = 0;
  I32(g, 0x24) = 0; I32(g, 0x28) = 0; I32(g, 0x2c) = 0; I32(g, 0x30) = 0; I32(g, 0x74) = 0;
  I32(g, 0x40) = 1;
  I32(g, 0x48) = 2;
  return g;
}
/* 004022a0 */
void __fastcall GGump_dtor(u8 *g) {
  *(u32 *)g = 0x0049b168;
  if (P(g, 0x54)) { Mem_Free(P(g, 0x54)); P(g, 0x54) = 0; }
  if (Cache_Data(g + 0x5c)) Cache_Free(g + 0x5c);
  Cache_dtor(g + 0x5c);
  GameGump_dtor(g);
}
/* 00402220 */
u8 *__thiscall GGump_Destroy(u8 *g, u32 flags) {
  X_GGumpDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 004022f0: the shape to the cache (once) and freed */
void __fastcall GGump_PurgeImage(u8 *g) {
  if (!P(g, 0x54)) return;
  if (!I32(g, 0x68)) {
    Cache_Alloc(g + 0x5c, I32(g, 0x58));
    s32 n = I32(g, 0x58);
    u8 *src = P(g, 0x54);
    copy_bytes(Cache_Data(g + 0x5c), src, (u32)n);
    I32(g, 0x68) = 1;
  }
  Mem_Free(P(g, 0x54));
  P(g, 0x54) = 0;
}
/* 00402350 */
void __fastcall GGump_RestoreImage(u8 *g) {
  if (P(g, 0x54) || !Cache_Data(g + 0x5c)) return;
  P(g, 0x54) = Mem_Alloc((u32)I32(g, 0x58));
  s32 n = I32(g, 0x58);
  copy_bytes(P(g, 0x54), Cache_Data(g + 0x5c), (u32)n);
}
/* 004023a0: the frame, and (with the debug flag) its outline and position */
void __thiscall GGump_Draw(u8 *g, s32 x, s32 y) {
  char buf[0x50];
  Shape_Draw(SCREEN, P(g, 0x54), I32(g, 0x74), x, y);
  if (GLOBAL(0x0049f270, s32)) {
    s32 r = I32(g, 0x2c) - I32(g, 0x24) + x, b = I32(g, 0x30) - I32(g, 0x28) + y;
    DrawLine(SCREEN, x, y, r, y, 0, GLOBAL(0x004aa650, u8));
    DrawLine(SCREEN, r, y, r, b, 0, GLOBAL(0x004aa650, u8));
    DrawLine(SCREEN, r, b, x, b, 0, GLOBAL(0x004aa650, u8));
    DrawLine(SCREEN, x, b, x, y, 0, GLOBAL(0x004aa650, u8));
    FillRect(x + 2, y + 2, x + 0x6b, y + 0x12, GLOBAL(0x004a9f88, u8));
    crt_sprintf(buf, (const char *)0x0049f368, x, y);
    DrawText(SCREEN, x + 4, y + 6, GLOBAL(0x004a1158, u32), buf, (u8 *)0x004aa650);
  }
  I32(g, 0x40) = 0;
}
/* 004024e0 */
void __thiscall GGump_SetFrame(u8 *g, s32 n) {
  if (n < 0 || Shape_Frames(P(g, 0x54)) - 1 < n) FatalError((const char *)0x0049f508, SRC_GG, 0x4c0);
  I32(g, 0x40) = 1;
  I32(g, 0x74) = n;
}

/* ---- the screen images (SCRN forms) */
/* 00402540 */
u8 *__thiscall GumpT000_ctor(u8 *g, u8 *f, u8 *f2, s32 id) {
  X_GGumpCtor(g, f, f2, 0, id, 0, 0x4e524353);
  *(u32 *)g = 0x0049b1b8;
  return g;
}
/* 00402590 */
void __fastcall GumpT000_dtor(u8 *g) { *(u32 *)g = 0x0049b1b8; X_GGumpDtor(g); }
/* 00402570 */
u8 *__thiscall GumpT000_Destroy(u8 *g, u32 flags) {
  X_T000Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 004025a0 */
u8 *__thiscall GumpT001_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id) {
  X_GGumpCtor(g, f, f2, parent, id, 0, 0x4e524353);
  *(u32 *)g = 0x0049b208;
  return g;
}
/* 004025f0 */
void __fastcall GumpT001_dtor(u8 *g) { *(u32 *)g = 0x0049b208; X_GGumpDtor(g); }
/* 004025d0 */
u8 *__thiscall GumpT001_Destroy(u8 *g, u32 flags) {
  X_T001Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}


/* ---- the animation gump (vtable 49b258): the frames of a delta shape
   drawn in turn into its own bitmap (+80, a view of it +84), shown with
   colour ff transparent; +78 animating, +88 frames, +8c the last */
#define Bitmap_New ORIG(0x00475f70, u8 *(__cdecl *)(s32, s32))
#define Bitmap_Free ORIG(0x00475fe0, void(__cdecl *)(u8 *))
#define View_New ORIG(0x00476000, u8 *(__cdecl *)(u8 *, s32, s32, s32, s32))
#define View_Free ORIG(0x00476070, void(__cdecl *)(u8 *))
#define Bitmap_Clear ORIG(0x004735a8, void(__cdecl *)(u8 *, u32))
#define GGump_ctor2_ ORIG(0x00402240, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define X_AnimDtor ORIG(0x00402720, void(__fastcall *)(u8 *))
#define X_AnimSetFrame ORIG(0x00402970, void(__thiscall *)(u8 *, s32))
#define X_Blit ORIG(0x00402790, void(__thiscall *)(u8 *, u8 *, u8 *, s32, s32))

/* 00402600 */
u8 *__thiscall GumpB_00402600_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask) {
  X_GGumpCtor(g, f, f2, parent, id, mask, 0x4e524353);
  *(u32 *)g = 0x0049b258;
  u8 *bm = Bitmap_New(I32(g, 0x2c) - I32(g, 0x24) + 1, I32(g, 0x30) - I32(g, 0x28) + 1);
  P(g, 0x80) = bm;
  u8 *v = View_New(bm, 0, 0, I32(bm, 4), I32(bm, 8));
  I32(g, 0x7c) = 0;
  P(g, 0x84) = v;
  s32 n = Shape_Frames(P(g, 0x54));
  I32(g, 0x78) = 0;
  I32(g, 0x88) = n;
  I32(g, 0x8c) = n - 1;
  X_AnimSetFrame(g, 0);
  I32(g, 0x48) = 3;
  return g;
}
/* 004026d0 */
u8 *__thiscall GumpB_00402600_ctor2(u8 *g, u8 *parent, s32 id, u32 mask) {
  GGump_ctor2_(g, parent, id, mask);
  *(u32 *)g = 0x0049b258;
  I32(g, 0x80) = 0; I32(g, 0x84) = 0; I32(g, 0x7c) = 0; I32(g, 0x78) = 0; I32(g, 0x88) = 0; I32(g, 0x8c) = 0;
  I32(g, 0x48) = 3;
  return g;
}
/* 00402720 */
void __fastcall GumpB_00402600_dtor(u8 *g) {
  *(u32 *)g = 0x0049b258;
  if (P(g, 0x84)) { View_Free(P(g, 0x84)); P(g, 0x84) = 0; }
  if (P(g, 0x80)) { Bitmap_Free(P(g, 0x80)); P(g, 0x80) = 0; }
  if (P(g, 0x7c)) { View_Free(P(g, 0x7c)); P(g, 0x7c) = 0; }
  X_GGumpDtor(g);
}
/* 004026b0 */
u8 *__thiscall GumpB_00402600_Destroy(u8 *g, u32 flags) {
  X_AnimDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00402790: src onto dst at (x, y), clipped on the right and bottom only
   (bitmaps: +0 pixels, +4 / +8 the last column / row); this unused */
void __thiscall Bitmap_BlitTransparent(u8 *self, u8 *src, u8 *dst, s32 x, s32 y) {
  s32 sw = I32(src, 4) + 1, dw = I32(dst, 4) + 1;
  s32 cols = dw - x + 1;
  if (cols >= sw) cols = sw;
  s32 rows = I32(dst, 8) - y + 2;
  if (rows >= I32(src, 8) + 1) rows = I32(src, 8) + 1;
  u8 *sp = P(src, 0), *dp = P(dst, 0) + dw * y + x;
  for (; rows > 0; rows--, sp += sw, dp += dw) {
    u8 *s = sp, *d = dp;
    for (s32 i = cols; i > 0; i--, s++, d++) if (*s != 0xff) *d = *s;
  }
}
/* 00402830 */
void __thiscall GumpB_00402600_Draw(u8 *g, s32 x, s32 y) {
  char buf[0x50];
  X_Blit(g, P(g, 0x80), *(u8 *P32 *)SCREEN, x, y);
  if (GLOBAL(0x0049f270, s32)) {
    s32 r = I32(g, 0x2c) - I32(g, 0x24) + x, b = I32(g, 0x30) - I32(g, 0x28) + y;
    DrawLine(SCREEN, x, y, r, y, 0, GLOBAL(0x004aa650, u8));
    DrawLine(SCREEN, r, y, r, b, 0, GLOBAL(0x004aa650, u8));
    DrawLine(SCREEN, r, b, x, b, 0, GLOBAL(0x004aa650, u8));
    DrawLine(SCREEN, x, b, x, y, 0, GLOBAL(0x004aa650, u8));
    FillRect(x + 2, y + 2, x + 0x6b, y + 0x12, GLOBAL(0x004a9f88, u8));
    crt_sprintf(buf, (const char *)0x0049f368, x, y);
    DrawText(SCREEN, x + 4, y + 6, GLOBAL(0x004a1158, u32), buf, (u8 *)0x004aa650);
  }
  if (!I32(g, 0x78)) I32(g, 0x40) = 0;
}
/* 00402970: the deltas drawn up to frame n (from a cleared bitmap when
   going back) */
void __thiscall GumpB_00402600_SetFrame(u8 *g, s32 n) {
  if (n < 0 || I32(g, 0x8c) < n) FatalError((const char *)0x0049f540, n, I32(g, 0xc), SRC_GG, 0x5b5);
  if (n == 0 || I32(g, 0x74) > n) {
    I32(g, 0x74) = 0;
    Bitmap_Clear(P(g, 0x84), 0xff);
    Shape_Draw(P(g, 0x84), P(g, 0x54), I32(g, 0x74), 0, 0);
  }
  while (I32(g, 0x74) != n) {
    s32 k = I32(g, 0x74) + 1;
    I32(g, 0x74) = k;
    Shape_Draw(P(g, 0x84), P(g, 0x54), k, 0, 0);
  }
  I32(g, 0x40) = 1;
}
/* 00402a20 */
void __fastcall GumpB_00402600_BlockEvents(u8 *g) { I32(g, 0x38) = 1; I32(g, 0x40) = 1; }
/* 00402a30 */
void __fastcall GumpB_00402600_UnblockEvents(u8 *g) { I32(g, 0x38) = 0; I32(g, 0x40) = 1; }


/* ---- the animated button (vtable 49b2a8; the animation's last frame
   while pressed): +90 pressed, +94 pointer frame, +98 hint, +9c sound */
#define GumpEvent_IsButton1Down ORIG(0x004826a0, s32(__fastcall *)(u32 *))
#define Gump_ContainsPoint ORIG(0x004813c0, s32(__thiscall *)(u8 *, u32 *))
#define Dispatcher_SetCapture ORIG(0x00482350, void(__thiscall *)(u8 *, u8 *))
#define Dispatcher_ReleaseCapture ORIG(0x00482360, void(__fastcall *)(u8 *))
#define GumpEvent_Set ORIG(0x00482650, u8 *(__thiscall *)(u8 *, u32, u32, u32, u32, u32, u32, u32))
#define GumpEvent_dtor ORIG(0x00482690, void(__fastcall *)(u8 *))
typedef struct { u32 w[8]; } GEv;
#define GumpEvent_Send ORIG(0x00481ad0, void(__thiscall *)(u8 *, GEv))
#define Mission_Command45df30 ORIG(0x0045df30, void(__cdecl *)(s32, s32))
#define Pointer_SetFrame ORIG(0x00458d00, void(__thiscall *)(u8 *, s32))
#define Gump_SetHoverHint ORIG(0x00415690, void(__cdecl *)(s32))
#define Gump_AddKeyFilter ORIG(0x00481540, u8 *(__cdecl *)(u8 *, ...))
#define Snd_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, s32, u32, s32, s32))
#define crt_alldiv ORIG(0x00490890, s64(__stdcall *)(s64, s64))
#define SND ((u8 *)0x004a9580)
#define SND_MUTED GLOBAL(0x0049f280, s32)
#define SND_VOLUME GLOBAL(0x0049f278, s32)
#define EVQ GLOBAL(0x004a7b48, u8 *P32)
#define POINTER GLOBAL(0x004b19a4, u8 *P32)
#define VT(g, o) (*(void *P32 *P32 *)(g))[(o) / 4]
#define X_AnimCtor ORIG(0x00402600, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32))
#define X_T002Dtor ORIG(0x00402c30, void(__fastcall *)(u8 *))
#define X_T004Dtor ORIG(0x00402fd0, void(__fastcall *)(u8 *))
#define X_ResetTimers ORIG(0x00402fe0, void(__cdecl *)(u8 *))
static void anim_frame(u8 *g, s32 n) { ((void(__thiscall *)(u8 *, s32))VT(g, 0x48))(g, n); }
static void anim_click(u8 *g) { if (!SND_MUTED && I32(g, 0x9c)) Snd_Play(SND, I32(g, 0x9c), 0x8000, SND_VOLUME, 0); }
static s32 t002_form(u8 *f, u8 *f2, u32 form, s32 *dst, const char *msg, s32 line) {
  if (!FindForm(f, form, 0)) return 0;
  if (FindChunk(f, 0x5f44495f, 0)) { *dst = File_ReadLong(f); iff_skip(f); }
  else gg_fail(f, f2, msg, line);
  return 1;
}
/* 00402a40 */
u8 *__thiscall GumpT002_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask) {
  X_AnimCtor(g, f, f2, parent, id, mask);
  I32(g, 0x4c) = 1;
  I32(g, 0x90) = 0;
  *(u32 *)g = 0x0049b2a8;
  I32(g, 0x94) = 0;
  I32(g, 0x98) = -1;
  I32(g, 0x9c) = 0;
  if (t002_form(f, f2, 0x52544e50, (s32 *)(g + 0x94), (const char *)0x0049f37c, 0x60e)) { I32(g, 0x20) |= 0x800; IffFile_ExitForm(f); }
  if (t002_form(f, f2, 0x4c544954, (s32 *)(g + 0x98), (const char *)0x0049f37c, 0x624)) { I32(g, 0x20) |= 0x800; IffFile_ExitForm(f); }
  if (t002_form(f, f2, 0x444e4f53, (s32 *)(g + 0x9c), (const char *)0x0049f2c0, 0x639)) IffFile_ExitForm(f);
  return g;
}
/* 00402c30 */
void __fastcall GumpT002_dtor(u8 *g) { *(u32 *)g = 0x0049b2a8; X_AnimDtor(g); }
/* 00402c10 */
u8 *__thiscall GumpT002_Destroy(u8 *g, u32 flags) {
  X_T002Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00402c40 */
void __thiscall GumpT002_OnButton1Down(u8 *g, u32 *ev) {
  if (!GumpEvent_IsButton1Down(ev) || !Gump_ContainsPoint(g, ev) || I32(g, 0x90)) return;
  anim_click(g);
  I32(g, 0x90) = 1;
  Dispatcher_SetCapture(EVQ, g);
  GLOBAL(0x004a7b60, s32) = 1;
  I32(g, 0x20) |= 0x60;
  anim_frame(g, I32(g, 0x8c));
}
/* 00402cd0 */
void __thiscall GumpT002_OnPointerMove(u8 *g, u32 *ev) {
  if (Gump_ContainsPoint(g, ev) && !I32(g, 0x90)) {
    I32(g, 0x90) = 1;
    anim_frame(g, I32(g, 0x8c));
    anim_click(g);
    return;
  }
  if (!Gump_ContainsPoint(g, ev) && I32(g, 0x90)) { I32(g, 0x90) = 0; anim_frame(g, 0); }
}
/* 00402d70 */
void __thiscall GumpT002_OnButtonUp(u8 *g, u32 *ev) {
  u8 e[0x20];
  if ((ev[3] & 0xffff) != 1) return;
  if (I32(g, 0x90) && Gump_ContainsPoint(g, ev)) {
    GumpEvent_Send(EVQ, *(GEv *)GumpEvent_Set(e, 0x100, 0, 0, 0, (u32)g, (u32)P(g, 0x10), 0));
    GumpEvent_dtor(e);
    GLOBAL(0x004ab858, s32) = I32(g, 0xc);
    if (I32(g, 0x44) != -1) Mission_Command45df30(I32(g, 0x44), -1);
  }
  I32(g, 0x90) = 0;
  GLOBAL(0x004a7b60, s32) = 0;
  Dispatcher_ReleaseCapture(EVQ);
  I32(g, 0x20) &= ~0x60;
  anim_frame(g, 0);
}
/* 00402e30 */
void __thiscall GumpT002_OnHover(u8 *g, u32 *ev) {
  if (!Gump_ContainsPoint(g, ev)) return;
  if (I32(POINTER, 0x18) != I32(g, 0xc)) {
    Pointer_SetFrame(POINTER, I32(g, 0x94));
    I32(POINTER, 0x18) = I32(g, 0xc);
    I32(POINTER, 0x1c) = I32(g, 0xc);
    Gump_SetHoverHint(I32(g, 0x98));
  } else I32(POINTER, 0x1c) = I32(g, 0xc);
}

/* ---- the timed animation (vtable 49b2f8): all keys, +90 frames a second
   (FPS_, 17 by default), +94 the clock ticks a frame (64-bit), +9c the
   time so far (64-bit), +a4 the rate */
/* 00402ea0 */
u8 *__thiscall GumpT004_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask, u32 form) {
  X_AnimCtor(g, f, f2, parent, id, mask);
  *(u32 *)g = 0x0049b2f8;
  Gump_AddKeyFilter(g, -1, 0);
  I32(g, 0x20) &= ~0x80;
  I32(g, 0x90) = 0x11;
  if (FindForm(f, form, 0)) {
    if (FindChunk(f, 0x5f535046, 0)) { I32(g, 0x90) = File_ReadLong(f); iff_skip(f); }
    else gg_fail(f, f2, (const char *)0x0049f57c, 0x6c1);
    IffFile_ExitForm(f);
  }
  s32 fps = I32(g, 0x90);
  s64 t = crt_alldiv(*(s64 *)0x004a9768, (s64)fps);
  I32(g, 0xa4) = fps;
  *(s64 *)(g + 0x94) = t;
  I32(g, 0x48) = 5;
  *(s64 *)(g + 0x9c) = 0;
  return g;
}
/* 00402fd0 */
void __fastcall GumpT004_dtor(u8 *g) { *(u32 *)g = 0x0049b2f8; X_AnimDtor(g); }
/* 00402fb0 */
u8 *__thiscall GumpT004_Destroy(u8 *g, u32 flags) {
  X_T004Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00402fe0: the timed animations' clocks back to 0 over a tree */
void __cdecl Gump_ResetAnimTimersTree(u8 *g) {
  if (I32(g, 0x48) == 5) *(s64 *)(g + 0x9c) = 0;
  for (u8 *c = P(g, 0x18); c; c = P(c, 4)) X_ResetTimers(c);
}


/* 00403020 (vtable +0x50): n frames on, past the end wrapping once */
void __thiscall GumpT004_Step(u8 *g, s32 n) {
  s32 e = n + I32(g, 0x74), last = I32(g, 0x8c);
  if (e > last) { e -= last; if (e > last) e = last; }
  anim_frame(g, e);
}
/* 00403050: the animation, with its rate shown in debug mode */
void __thiscall GumpT004_Draw(u8 *g, s32 x, s32 y) {
  char buf[0x50];
  X_Blit(g, P(g, 0x80), *(u8 *P32 *)SCREEN, x, y);
  if (GLOBAL(0x0049f270, s32)) {
    s32 r = I32(g, 0x2c) - I32(g, 0x24) + x, b = I32(g, 0x30) - I32(g, 0x28) + y;
    DrawLine(SCREEN, x, y, r, y, 0, GLOBAL(0x004aa650, u8));
    DrawLine(SCREEN, r, y, r, b, 0, GLOBAL(0x004aa650, u8));
    DrawLine(SCREEN, r, b, x, b, 0, GLOBAL(0x004aa650, u8));
    DrawLine(SCREEN, x, b, x, y, 0, GLOBAL(0x004aa650, u8));
    FillRect(x + 2, y + 2, x + 0x6b, y + 0x1a, GLOBAL(0x004a9f88, u8));
    if (!GLOBAL(0x0049f28c, s32)) crt_sprintf(buf, (const char *)(GLOBAL(0x0049f288, s32) ? 0x0049f5bc : 0x0049f5b0), I32(g, 0xa4));
    else crt_sprintf(buf, (const char *)0x0049f5a8, I32(g, 0x74));
    DrawText(SCREEN, x + 4, y + 5, GLOBAL(0x004a1158, u32), buf, (u8 *)0x004aa650);
    crt_sprintf(buf, (const char *)0x0049f368, x, y);
    DrawText(SCREEN, x + 4, y + 0xf, GLOBAL(0x004a1158, u32), buf, (u8 *)0x004aa650);
  }
  if (!I32(g, 0x78)) I32(g, 0x40) = 0;
}
#define Timer_Now64 ORIG(0x0041f520, s64(__cdecl *)(void))
#define crt_allmul ORIG(0x00490940, s64(__stdcall *)(s64, s64))
#define ANIM_PAUSED GLOBAL(0x0049f28c, s32)
#define ANIM_SKIP GLOBAL(0x0049f288, s32)
static void anim_step(u8 *g, s32 n) { ((void(__thiscall *)(u8 *, s32))VT(g, 0x50))(g, n); }
/* 004031f0: the frames due since the clock started (all at once, or one
   at a time) */
void __thiscall GumpT004_OnTick(u8 *g, u32 *ev) {
  if (ANIM_PAUSED) { I32(g, 0x20) = (I32(g, 0x20) & ~0x400) | 0x80; return; }
  s64 now = Timer_Now64();
  s64 *start = (s64 *)(g + 0x9c);
  if (!*start) *start = now;
  s64 el = now - *start, per = *(s64 *)(g + 0x94);
  if (per > el) return;
  s32 n = (s32)crt_alldiv(el, per);
  anim_step(g, ANIM_SKIP ? n : 1);
  I32(g, 0xa4) = (s32)crt_alldiv(*(s64 *)0x004a9768, el);
  *start += crt_allmul((s64)n, *(s64 *)(g + 0x94));
}
/* 00403300: a key press steps a paused animation (or pauses one) */
void __thiscall GumpT004_OnKey(u8 *g, u32 *ev) {
  if (ev[1] != 1) return;
  if (!ANIM_PAUSED) { I32(g, 0x20) = (I32(g, 0x20) & ~0x80) | 0x400; return; }
  anim_step(g, 1);
}

/* ---- the back-and-forth animation (vtable 49b350): +88 the frames of
   the way there and back (+8c half), +a8 the direction */
#define X_T004Ctor ORIG(0x00402ea0, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))
#define X_T005Dtor ORIG(0x004033b0, void(__fastcall *)(u8 *))
/* 00403340 */
u8 *__thiscall GumpT005_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask, u32 form) {
  X_T004Ctor(g, f, f2, parent, id, mask, form);
  *(u32 *)g = 0x0049b350;
  I32(g, 0xa8) = 1;
  I32(g, 0x8c) = I32(g, 0x88) / 2;
  return g;
}
/* 004033b0 */
void __fastcall GumpT005_dtor(u8 *g) { *(u32 *)g = 0x0049b350; X_T004Dtor(g); }
/* 00403390 */
u8 *__thiscall GumpT005_Destroy(u8 *g, u32 flags) {
  X_T005Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 004033c0: frames drawn one by one towards n (the way back from the
   second half of the deltas) */
void __thiscall GumpT005_SetFrame(u8 *g, s32 n) {
  if (n < 0 || I32(g, 0x8c) < n) FatalError((const char *)0x0049f540, n, I32(g, 0xc), SRC_GG, 0x7c0);
  if (n == 0) {
    I32(g, 0x74) = 0;
    Bitmap_Clear(P(g, 0x84), 0xff);
    Shape_Draw(P(g, 0x84), P(g, 0x54), I32(g, 0x74), 0, 0);
  } else if (n != I32(g, 0x74)) {
    I32(g, 0xa8) = n > I32(g, 0x74) ? 1 : -1;
    do {
      s32 c = I32(g, 0x74) + I32(g, 0xa8);
      I32(g, 0x74) = c;
      if (I32(g, 0xa8) == 1) Shape_Draw(P(g, 0x84), P(g, 0x54), c, 0, 0);
      else Shape_Draw(P(g, 0x84), P(g, 0x54), I32(g, 0x88) - c, 0, 0);
    } while (I32(g, 0x74) != n);
  }
  I32(g, 0x40) = 1;
}
/* 004034a0 (vtable +0x50): turning round at either end */
void __thiscall GumpT005_Step(u8 *g, s32 n) {
  s32 v = I32(g, 0x74);
  if (v == 0) v += n;
  else if (I32(g, 0x8c) == v) v -= n;
  else v += I32(g, 0xa8) * n;
  if (v < 0) { anim_frame(g, 0); return; }
  if (v > I32(g, 0x8c)) v = I32(g, 0x8c);
  anim_frame(g, v);
}

const Hook gumpimg_hooks[] = {
  {0x00401ee0, (void *)GGump_ctor, "GGump_ctor"},
  {0x00402220, (void *)GGump_Destroy, "GGump_Destroy"},
  {0x00402240, (void *)GGump_ctor2, "GGump_ctor2"},
  {0x004022a0, (void *)GGump_dtor, "GGump_dtor"},
  {0x004022f0, (void *)GGump_PurgeImage, "GGump_PurgeImage"},
  {0x00402350, (void *)GGump_RestoreImage, "GGump_RestoreImage"},
  {0x004023a0, (void *)GGump_Draw, "GGump_Draw"},
  {0x004024e0, (void *)GGump_SetFrame, "GGump_SetFrame"},
  {0x00402540, (void *)GumpT000_ctor, "GumpT000_ctor"},
  {0x00402570, (void *)GumpT000_Destroy, "GumpT000_Destroy"},
  {0x00402590, (void *)GumpT000_dtor, "GumpT000_dtor"},
  {0x004025a0, (void *)GumpT001_ctor, "GumpT001_ctor"},
  {0x004025d0, (void *)GumpT001_Destroy, "GumpT001_Destroy"},
  {0x004025f0, (void *)GumpT001_dtor, "GumpT001_dtor"},
  {0x00402600, (void *)GumpB_00402600_ctor, "GumpB_00402600_ctor"},
  {0x004026b0, (void *)GumpB_00402600_Destroy, "GumpB_00402600_Destroy"},
  {0x004026d0, (void *)GumpB_00402600_ctor2, "GumpB_00402600_ctor2"},
  {0x00402720, (void *)GumpB_00402600_dtor, "GumpB_00402600_dtor"},
  {0x00402790, (void *)Bitmap_BlitTransparent, "Bitmap_BlitTransparent"},
  {0x00402830, (void *)GumpB_00402600_Draw, "GumpB_00402600_Draw"},
  {0x00402970, (void *)GumpB_00402600_SetFrame, "GumpB_00402600_SetFrame"},
  {0x00402a20, (void *)GumpB_00402600_BlockEvents, "GumpB_00402600_BlockEvents"},
  {0x00402a30, (void *)GumpB_00402600_UnblockEvents, "GumpB_00402600_UnblockEvents"},
  {0x00402a40, (void *)GumpT002_ctor, "GumpT002_ctor"},
  {0x00402c10, (void *)GumpT002_Destroy, "GumpT002_Destroy"},
  {0x00402c30, (void *)GumpT002_dtor, "GumpT002_dtor"},
  {0x00402c40, (void *)GumpT002_OnButton1Down, "GumpT002_OnButton1Down"},
  {0x00402cd0, (void *)GumpT002_OnPointerMove, "GumpT002_OnPointerMove"},
  {0x00402d70, (void *)GumpT002_OnButtonUp, "GumpT002_OnButtonUp"},
  {0x00402e30, (void *)GumpT002_OnHover, "GumpT002_OnHover"},
  {0x00402ea0, (void *)GumpT004_ctor, "GumpT004_ctor"},
  {0x00402fb0, (void *)GumpT004_Destroy, "GumpT004_Destroy"},
  {0x00402fd0, (void *)GumpT004_dtor, "GumpT004_dtor"},
  {0x00402fe0, (void *)Gump_ResetAnimTimersTree, "Gump_ResetAnimTimersTree"},
  {0x00403020, (void *)GumpT004_Step, "GumpT004_Step"},
  {0x00403050, (void *)GumpT004_Draw, "GumpT004_Draw"},
  {0x004031f0, (void *)GumpT004_OnTick, "GumpT004_OnTick"},
  {0x00403300, (void *)GumpT004_OnKey, "GumpT004_OnKey"},
  {0x00403340, (void *)GumpT005_ctor, "GumpT005_ctor"},
  {0x00403390, (void *)GumpT005_Destroy, "GumpT005_Destroy"},
  {0x004033b0, (void *)GumpT005_dtor, "GumpT005_dtor"},
  {0x004033c0, (void *)GumpT005_SetFrame, "GumpT005_SetFrame"},
  {0x004034a0, (void *)GumpT005_Step, "GumpT005_Step"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_gi_seed, g_gi_fold, g_gi_np, g_gi_keep[3];
static u8 g_gi_g[0xb0], g_gi_f[0xa0], g_gi_f2[0xa0], g_gi_pool[4][0x40], g_gi_scr[0x10], *g_gi_scrp, g_gi_parent[4];
static u32 gi_rand(void) { g_gi_seed = g_gi_seed * 1103515245u + 12345u; return g_gi_seed >> 8; }
static s32 gi_r(s32 lo, s32 hi) { return lo + (s32)(gi_rand() % (u32)(hi - lo + 1)); }
static u32 gi_word(void) { return ((gi_rand() << 8) ^ gi_rand()) | 0x10000000u; }
static u32 gi_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gi_mix(u32 v) { g_gi_fold = g_gi_fold * 31 + v; }
static s32 gi_fatal(u32 ecx, const u32 *a) {
  gi_mix(a[0] + 3 * a[1] + 5 * a[2]);
  if (a[0] == 0x0049f494 || a[0] == 0x0049f42c || a[0] == 0x0049f3a8 || a[0] == 0x0049f540) gi_mix(a[3]);
  if (a[0] == 0x0049f540) gi_mix(a[4]);
  return 0;
}
static u8 g_gi_pix[0x12000], g_gi_spix[0x100], g_gi_bm[0x10], g_gi_vw[0x10];
static s32 gi_bmnew(u32 ecx, const u32 *a) { gi_mix(a[0] + 3 * a[1]); return (s32)g_gi_bm; }
static s32 gi_view(u32 ecx, const u32 *a) { gi_mix(gi_canon(a[0]) + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * a[4]); return gi_rand() & 7 ? (s32)g_gi_vw : 0; }
static s32 gi_fold2c(u32 ecx, const u32 *a) { gi_mix(gi_canon(a[0]) + 3 * a[1]); return 0; }
static s32 gi_blit(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * a[0] + 5 * a[1] + 7 * a[2] + 11 * a[3]); return 0; }
static s32 gi_fold0t(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx)); return (s32)gi_word(); }
static s32 gi_fold2t(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * a[0] + 5 * gi_canon(a[1])); return (s32)gi_word(); }
static s32 gi_this3(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * a[0] + 5 * a[1] + 7 * a[2]); return (s32)ecx; }
static s32 gi_this6(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * a[0] + 5 * a[1] + 7 * a[2] + 11 * a[3] + 13 * a[4] + 17 * a[5]); return (s32)ecx; }
static s32 gi_fold1(u32 ecx, const u32 *a) { gi_mix(gi_canon(a[0])); return 0; }
static s32 gi_alloc(u32 ecx, const u32 *a) { gi_mix(a[0]); return (s32)g_gi_pool[g_gi_np++ & 3]; }
static s32 gi_largest(u32 ecx, const u32 *a) { return gi_r(-1, 0x50); }
static s32 gi_find(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * a[0] + 5 * a[1]); return a[0] == 0x5f44495f || gi_rand() % 6 ? 1 : 0; }
static s32 gi_long(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx)); I32(ecx, 0x90) = gi_r(0, 0x30); I32(ecx, 0x94) = gi_r(0, 999); s32 v = gi_r(-2, 400); return v ? v : 1; }
static s32 gi_resfind(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * a[0]); I32(ecx, 0x98) = gi_r(6, 8); I32(ecx, 0x9c) = gi_r(-1, 0x40); return gi_rand() % 4 ? 1 : 0; }
static u8 *g_gi_cache;
static s32 gi_fold1t(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * gi_canon(a[0])); return (s32)gi_word(); }
static s32 gi_read(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * a[0] + 5 * a[1] + 7 * (u32)I32(ecx, 0x60)); return 0; }
static s32 gi_calloc(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * a[0]); g_gi_cache = g_gi_pool[3]; return 0; }
static s32 gi_data(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx)); return (s32)g_gi_cache; }
static s32 gi_size(u32 ecx, const u32 *a) {
  gi_mix(gi_canon(a[0]) + 3 * a[1]);
  s32 w = gi_rand() & 1 ? I32(g_gi_scr, 4) + gi_r(-1, 1) : gi_r(-1, 330), h = gi_rand() & 1 ? I32(g_gi_scr, 8) + gi_r(-1, 1) : gi_r(0, 210);
  return (s32)((u32)w << 16 | (u32)(h & 0xffff));
}
static s32 gi_frames(u32 ecx, const u32 *a) { gi_mix(gi_canon(a[0])); return gi_r(0, 9); }
static s32 gi_fold5(u32 ecx, const u32 *a) { gi_mix(a[0] + 3 * gi_canon(a[1]) + 5 * a[2] + 7 * a[3] + 11 * a[4]); return 0; }
static s32 gi_fold7(u32 ecx, const u32 *a) { gi_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * a[4] + 13 * a[5] + 17 * a[6]); return 0; }
static s32 gi_sprintf(u32 ecx, const u32 *a) { gi_mix(gi_canon(a[0]) + 3 * a[1] + 5 * a[2] + 7 * (a[1] == 0x0049f368 ? a[3] : 0));   /* (only that format has two arguments) */ char *b = (char *)a[0]; int n = gi_r(0, 9); for (int i = 0; i < n; i++) b[i] = (char)('a' + i); b[n] = 0; return n; }
static s32 gi_text(u32 ecx, const u32 *a) { gi_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 13 * a[5]); for (const char *t = (const char *)a[4]; *t; t++) gi_mix((u8)*t); return 0; }
static u8 g_gi_child[0xa8], g_gi_ptr[0x20];
static u32 g_gi_ev[8], g_gi_vt[24], g_gi_keep2[5];
static s32 gi_bool(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx)); return gi_rand() % 3 ? (s32)gi_word() : 0; }
static s32 gi_set(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx)); for (int i = 0; i < 7; i++) { gi_mix(gi_canon(a[i])); ((u32 *)ecx)[i] = a[i]; } return (s32)ecx; }
static s32 gi_send(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * a[6]); return 0; }
static s32 gi_fold2(u32 ecx, const u32 *a) { gi_mix(a[0] + 3 * a[1]); return 0; }
static s32 gi_fold3c(u32 ecx, const u32 *a) { gi_mix(gi_canon(a[0]) + 3 * a[1] + 5 * a[2]); return 0; }
static s32 gi_fold4t(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * a[0] + 5 * a[1] + 7 * a[2] + 11 * a[3]); return gi_r(0, 9); }
static s32 gi_this5(u32 ecx, const u32 *a) { gi_mix(gi_canon(ecx) + 3 * a[0] + 5 * a[1] + 7 * a[2] + 11 * a[3] + 13 * a[4]); return (s32)ecx; }
extern u32 g_trace_edx;
static s32 gi_now(u32 ecx, const u32 *a) { gi_mix(1); s64 v = *(s64 *)(g_gi_g + 0x9c) + (s64)gi_r(-50, 3000); if (gi_rand() % 5 == 0) v = (s64)gi_word() << 8; g_trace_edx = (u32)((u64)v >> 32); return (s32)v; }
static u32 gi_state(void) {
  u32 h = g_gi_np;
  for (int i = 0; i < 0xb0; i += 4) h = h * 31 + *(u32 *)(g_gi_g + i);
  for (int i = 0; i < 0xa0; i += 4) h = h * 31 + *(u32 *)(g_gi_f + i) + 3 * *(u32 *)(g_gi_f2 + i);
  for (int k = 0; k < 4; k++) for (int i = 0; i < 0x40; i += 4) h = h * 31 + *(u32 *)(g_gi_pool[k] + i);
  for (u32 i = 0; i < sizeof g_gi_pix; i += 4) h = h * 31 + *(u32 *)(g_gi_pix + i);
  for (u32 i = 0; i < sizeof g_gi_child; i += 4) h = h * 31 + *(u32 *)(g_gi_child + i);
  for (u32 i = 0; i < sizeof g_gi_ptr; i += 4) h = h * 31 + *(u32 *)(g_gi_ptr + i);
  return ((h * 31 + GLOBAL(0x004a7b60, u32)) * 31 + GLOBAL(0x004ab858, u32)) * 31 + GLOBAL(0x0049f28c, u32);
}
static int t_gumpimg(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gi_fatal}, {0x00490810, 1, 0, 1, 0, 0, gi_fold1}, {0x00480b0b, 1, 0, 1, 0, 0, gi_alloc},
    {0x00480c92, 1, 0, 1, 0, 0, gi_fold1}, {0x00480d7e, 0, 0, 1, 0, 0, gi_largest}, {0x00401000, 3, 1, 0, 0, 0, gi_this3},
    {0x00401120, 0, 1, 0, 0, 0, gi_fold0t}, {0x004835b0, 2, 1, 0, 0, 0, gi_find}, {0x00483830, 2, 1, 0, 0, 0, gi_find},
    {0x00483e70, 0, 1, 0, 0, 0, gi_long}, {0x00483c50, 2, 1, 0, 0, 0, gi_read}, {0x00483b10, 0, 1, 0, 0, 0, gi_fold0t},
    {0x00483950, 0, 1, 0, 0, 0, gi_fold0t}, {0x004846c0, 1, 1, 0, 0, 0, gi_resfind}, {0x004844f0, 2, 1, 0, 0, 0, gi_fold2t},
    {0x00484760, 0, 1, 0, 0, 0, gi_fold0t}, {0x00484780, 0, 1, 0, 0, 0, gi_fold0t}, {0x004847a0, 0, 1, 0, 0, 0, gi_fold0t},
    {0x004847c0, 1, 1, 0, 0, 0, gi_calloc}, {0x004847e0, 0, 1, 0, 0, 0, gi_data}, {0x00475c7e, 2, 0, 1, 0, 0, gi_size},
    {0x00475dfe, 1, 0, 1, 0, 0, gi_frames}, {0x00471714, 5, 0, 1, 0, 0, gi_fold5}, {0x00470bd9, 7, 0, 1, 0, 0, gi_fold7},
    {0x00421080, 5, 0, 1, 0, 0, gi_fold5}, {0x00490820, 3, 0, 1, 0, 0, gi_sprintf}, {0x004753e1, 6, 0, 1, 0, 0, gi_text},
    {0x00401ee0, 6, 1, 0, 0, 0, gi_this6}, {0x004022a0, 0, 1, 0, 0, 0, gi_fold0t}, {0x00402590, 0, 1, 0, 0, 0, gi_fold0t},
    {0x004025f0, 0, 1, 0, 0, 0, gi_fold0t},
    {0x00475f70, 2, 0, 1, 0, 0, gi_bmnew}, {0x00475fe0, 1, 0, 1, 0, 0, gi_fold1}, {0x00476000, 5, 0, 1, 0, 0, gi_view},
    {0x00476070, 1, 0, 1, 0, 0, gi_fold1}, {0x004735a8, 2, 0, 1, 0, 0, gi_fold2c}, {0x00402240, 3, 1, 0, 0, 0, gi_this3},
    {0x00402720, 0, 1, 0, 0, 0, gi_fold0t}, {0x00402970, 1, 1, 0, 0, 0, gi_fold1t}, {0x00402790, 4, 1, 0, 0, 0, gi_blit},
    {0x004826a0, 0, 1, 0, 0, 0, gi_bool}, {0x004813c0, 1, 1, 0, 0, 0, gi_bool}, {0x00482350, 1, 1, 0, 0, 0, gi_fold1t},
    {0x00482360, 0, 1, 0, 0, 0, gi_fold0t}, {0x00482650, 7, 1, 0, 0, 0, gi_set}, {0x00481ad0, 8, 1, 0, 0, 0, gi_send},
    {0x0045df30, 2, 0, 1, 0, 0, gi_fold2}, {0x00458d00, 1, 1, 0, 0, 0, gi_fold1t}, {0x00415690, 1, 0, 1, 0, 0, gi_fold1},
    {0x00481540, 3, 0, 1, 0, 0, gi_fold3c}, {0x00438f60, 4, 1, 0, 0, 0, gi_fold4t}, {0x00402600, 5, 1, 0, 0, 0, gi_this5},
    {0x00402c30, 0, 1, 0, 0, 0, gi_fold0t}, {0x00402fd0, 0, 1, 0, 0, 0, gi_fold0t}, {0x00402fe0, 1, 0, 1, 0, 0, gi_fold1},
    {0x0041f520, 0, 0, 1, 0, 0, gi_now}, {0x00402ea0, 6, 1, 0, 0, 0, gi_this6}, {0x004033b0, 0, 1, 0, 0, 0, gi_fold0t},
    {0, 1, 1, 0, 0, 0, gi_fold1t}, {0, 1, 1, 0, 0, 0, gi_fold1t},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumpimg_hooks / sizeof gumpimg_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_gi_vt[0x48 / 4] = (u32)g_trace_thunks[ND - 1];
  g_gi_vt[0x50 / 4] = (u32)g_trace_thunks[ND - 2];
  u32 keep_anim[2] = {GLOBAL(0x0049f28c, u32), GLOBAL(0x0049f288, u32)};
  g_gi_keep2[0] = (u32)SND_MUTED; g_gi_keep2[1] = (u32)POINTER; g_gi_keep2[2] = GLOBAL(0x004a7b60, u32); g_gi_keep2[3] = GLOBAL(0x004ab858, u32);
  g_gi_keep[0] = GLOBAL(0x0049f270, u32); g_gi_keep[1] = (u32)LANGUAGE; g_gi_keep[2] = (u32)SCREEN;
  int bad = 0;
  for (int it = 0; it < 12800; it++) {
    const Hook *hk = &gumpimg_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gi_seed = seed; g_gi_fold = 0; g_gi_np = 0;
      for (int i = 0; i < 0xb0; i += 4) *(u32 *)(g_gi_g + i) = gi_rand() & 1 ? (u32)gi_r(-1, 9) : gi_word();
      P(g_gi_g, 0x54) = gi_rand() & 3 ? g_gi_pool[2] : 0;
      *(u32 *P32 *)g_gi_g = g_gi_vt; P(g_gi_g, 0x18) = gi_rand() & 1 ? g_gi_child : 0;
      for (u32 i = 0; i < sizeof g_gi_child; i += 4) *(u32 *)(g_gi_child + i) = gi_word();
      P(g_gi_child, 4) = 0; P(g_gi_child, 0x18) = 0; I32(g_gi_child, 0x48) = gi_r(4, 6);
      I32(g_gi_g, 0x48) = gi_r(4, 6); I32(g_gi_g, 0x90) = gi_rand() & 1;
      for (int i = 0; i < 8; i++) g_gi_ev[i] = gi_rand() & 1 ? (u32)gi_r(0, 3) : gi_word();
      for (u32 i = 0; i < sizeof g_gi_ptr; i += 4) *(u32 *)(g_gi_ptr + i) = gi_rand() & 1 ? (u32)gi_r(-1, 9) : gi_word();
      POINTER = g_gi_ptr; SND_MUTED = gi_rand() % 3 ? 0 : 1; GLOBAL(0x004a7b60, u32) = gi_word(); GLOBAL(0x004ab858, u32) = gi_word();
      I32(g_gi_g, 0x58) = gi_r(0, 0x40);
      GLOBAL(0x0049f28c, s32) = gi_rand() & 1 ? (s32)gi_word() : 0; GLOBAL(0x0049f288, s32) = gi_rand() & 1 ? (s32)gi_word() : 0;
      I32(g_gi_g, 0x94) = gi_r(1, 700); I32(g_gi_g, 0x98) = gi_rand() % 6 ? 0 : gi_r(0, 2);
      I32(g_gi_g, 0x9c) = gi_rand() % 5 ? gi_r(0, 1000) : 0; I32(g_gi_g, 0xa0) = gi_rand() % 4 ? 0 : (s32)gi_word();
      if (x == 0x004031f0 && !(gi_rand() & 3)) { I32(g_gi_g, 0x9c) = 0; I32(g_gi_g, 0xa0) = 0; }
      I32(g_gi_g, 0x88) = gi_r(0, 20); I32(g_gi_g, 0xa8) = gi_rand() & 1 ? 1 : -1;
      if (x == 0x004034a0 && (gi_rand() & 1)) I32(g_gi_g, 0x74) = gi_rand() & 1 ? 0 : I32(g_gi_g, 0x8c);
      for (int i = 0; i < 0xa0; i += 4) { *(u32 *)(g_gi_f + i) = gi_word(); *(u32 *)(g_gi_f2 + i) = gi_word(); }
      for (int k = 0; k < 4; k++) for (int i = 0; i < 0x40; i += 4) *(u32 *)(g_gi_pool[k] + i) = gi_word();
      I32(g_gi_scr, 4) = gi_r(300, 330); I32(g_gi_scr, 8) = gi_r(190, 210); P(g_gi_scr, 0) = g_gi_pix;
      { u32 v = gi_word(); for (u32 i = 0; i < sizeof g_gi_pix; i += 4) *(u32 *)(g_gi_pix + i) = v; }   /* (the same start for both runs) */
      for (int i = 0; i < 0x100; i++) g_gi_spix[i] = gi_rand() & 3 ? (u8)gi_rand() : 0xff;
      P(g_gi_bm, 0) = g_gi_spix; I32(g_gi_bm, 4) = gi_r(0, 15); I32(g_gi_bm, 8) = gi_r(0, 15);
      P(g_gi_g, 0x80) = g_gi_bm; I32(g_gi_g, 0x8c) = gi_r(-1, 9); I32(g_gi_g, 0x74) = gi_r(0, 9);
      if (x == 0x00402970 || x == 0x00402720) { P(g_gi_g, 0x84) = gi_rand() & 1 ? g_gi_vw : 0; P(g_gi_g, 0x7c) = gi_rand() & 1 ? g_gi_vw : 0; if (!(gi_rand() & 3)) P(g_gi_g, 0x80) = 0; }
      g_gi_scrp = g_gi_scr; SCREEN = (u8 *)&g_gi_scrp;
      LANGUAGE = gi_r(0, 3);
      g_gi_cache = gi_rand() & 3 ? g_gi_pool[3] : 0;
      GLOBAL(0x0049f270, s32) = gi_rand() & 1 ? (s32)gi_word() : 0;
      s32 a0 = gi_r(-1, 9);
      u8 *f2 = gi_rand() & 3 ? g_gi_f2 : 0;
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00401ee0: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))fn)(g_gi_g, g_gi_f, f2, g_gi_parent, a0, gi_word(), gi_word()); break;
        case 0x00402240: r = ((u32(__thiscall *)(u8 *, u8 *, s32, u32))fn)(g_gi_g, g_gi_parent, a0, gi_word()); break;
        case 0x00402220: case 0x00402570: case 0x004025d0: case 0x004024e0: r = ((u32(__thiscall *)(u8 *, s32))fn)(g_gi_g, x == 0x004024e0 ? a0 : gi_r(0, 3)); break;
        case 0x004023a0: r = ((u32(__thiscall *)(u8 *, s32, s32))fn)(g_gi_g, gi_r(-5, 300), gi_r(-5, 200)); break;
        case 0x00402540: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, s32))fn)(g_gi_g, g_gi_f, f2, a0); break;
        case 0x004025a0: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32))fn)(g_gi_g, g_gi_f, f2, g_gi_parent, a0); break;
        case 0x00402600: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32))fn)(g_gi_g, g_gi_f, f2, g_gi_parent, a0, gi_word()); break;
        case 0x004026d0: r = ((u32(__thiscall *)(u8 *, u8 *, s32, u32))fn)(g_gi_g, g_gi_parent, a0, gi_word()); break;
        case 0x004026b0: r = ((u32(__thiscall *)(u8 *, s32))fn)(g_gi_g, gi_r(0, 3)); break;
        case 0x00402970: r = ((u32(__thiscall *)(u8 *, s32))fn)(g_gi_g, gi_r(0, 9)); break;   /* (below 0 it counts up forever, as the original) */
        case 0x00402790: ((void(__thiscall *)(u8 *, u8 *, u8 *, s32, s32))fn)(g_gi_g, g_gi_bm, g_gi_scr, gi_r(0, 330), gi_r(0, 210)); break;
        case 0x00402830: r = ((u32(__thiscall *)(u8 *, s32, s32))fn)(g_gi_g, gi_r(0, 300), gi_r(0, 200)); break;
        case 0x00402a40: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32))fn)(g_gi_g, g_gi_f, f2, g_gi_parent, a0, gi_word()); break;
        case 0x00402ea0: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))fn)(g_gi_g, g_gi_f, f2, g_gi_parent, a0, gi_word(), gi_word()); break;
        case 0x00402c10: case 0x00402fb0: r = ((u32(__thiscall *)(u8 *, s32))fn)(g_gi_g, gi_r(0, 3)); break;
        case 0x00402c40: case 0x00402cd0: case 0x00402d70: case 0x00402e30: ((void(__thiscall *)(u8 *, u32 *))fn)(g_gi_g, g_gi_ev); break;
        case 0x00402fe0: ((void(__cdecl *)(u8 *))fn)(g_gi_g); break;
        case 0x00403020: case 0x004034a0: ((void(__thiscall *)(u8 *, s32))fn)(g_gi_g, gi_r(-3, 12)); break;
        case 0x004033c0: ((void(__thiscall *)(u8 *, s32))fn)(g_gi_g, gi_r(-1, 10)); break;
        case 0x00403050: ((void(__thiscall *)(u8 *, s32, s32))fn)(g_gi_g, gi_r(0, 200), gi_r(0, 150)); break;
        case 0x004031f0: case 0x00403300: ((void(__thiscall *)(u8 *, u32 *))fn)(g_gi_g, g_gi_ev); break;
        case 0x00403340: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))fn)(g_gi_g, g_gi_f, f2, g_gi_parent, a0, gi_word(), gi_word()); break;
        case 0x00403390: r = ((u32(__thiscall *)(u8 *, s32))fn)(g_gi_g, gi_r(0, 3)); break;
        default: r = ((u32(__fastcall *)(u8 *))fn)(g_gi_g); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gi_state(); rv[s] = r; fo[s] = g_gi_fold;
    }
    if (x == 0x004022a0 || x == 0x004022f0 || x == 0x00402350 || x == 0x004023a0 || x == 0x004024e0 || x == 0x00402590 || x == 0x004025f0 || x == 0x00402720 || x == 0x00402790 || x == 0x00402830 || x == 0x00402970 || x == 0x00402a20 || x == 0x00402a30 || x == 0x00402c30 || x == 0x00402fd0 || x == 0x004033b0) rv[0] = rv[1] = 0;
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  GLOBAL(0x0049f28c, u32) = keep_anim[0]; GLOBAL(0x0049f288, u32) = keep_anim[1];
  SND_MUTED = (s32)g_gi_keep2[0]; POINTER = (u8 *)g_gi_keep2[1]; GLOBAL(0x004a7b60, u32) = g_gi_keep2[2]; GLOBAL(0x004ab858, u32) = g_gi_keep2[3];
  GLOBAL(0x0049f270, u32) = g_gi_keep[0]; LANGUAGE = (s32)g_gi_keep[1]; SCREEN = (u8 *)g_gi_keep[2];
  return bad;
}
const Test gumpimg_tests[] = {{"gump images", t_gumpimg}, {0}};
#else
const Test gumpimg_tests[] = {{0}};
#endif
