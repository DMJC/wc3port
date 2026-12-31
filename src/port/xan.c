/* Xan WC3 video decoder (the frames of .MVE movies). Ported from WC3W.EXE:
   XanDecoder_* 0x444620-0x4448f0, Xan_HuffmanDecode 0x406510 and the two
   hand-written assembly opcode loops 0x43e210 (8-bit) and 0x405de0
   (pixel-doubled: every pixel written twice, for 320-wide movies shown
   640 wide).

   A VGA chunk starts with four u16 offsets to its streams:
     [0] Huffman-coded opcodes (tree of n nodes: n, left[n], right[n], then
         bits LSB first; leaves 0-0x15, 0x16 ends, >= 0x17 inner nodes)
     [1] run lengths (1-3 bytes, big-endian)  [2] motion bytes
     [3] pixels: a byte 2 = RefPack-packed, else raw.
   Opcodes: 0 flips the skip/literal toggle; 1-8, 9-11 (count from [1]) are
   runs that alternate between skipping (keep the previous output) and
   copying literal pixels; 12-18, 19-21 copy a run from the previous frame
   at an offset from the motion byte (high nibble dx, low nibble dy, both
   signed). The decoder keeps the stream pointers and the row offset table
   in the original's globals, as the original does. */
#include "../api.h"
#include "../crt.h"

struct XanDecoder {
  u32 header_size;           /* 0x2c: validity mark */
  u32 out_offset;
  u32 version;
  s32 width, height;
  s32 frame_bytes;           /* width*height, doubled in pixel-doubled mode */
  u32 flags;                 /* 1 pixel-doubled */
  u8 *P32 plane_a;               /* decoded opcodes */
  u8 *P32 plane_b;               /* unpacked pixels */
  u8 *P32 frame_buf;             /* previous frame */
  u8 *P32 out_buf;
};
SIZE_CHECK(XanDecoder, 0x2c);

#define XAN_OPS GLOBAL(0x004a3f40, const u8 *P32)
#define XAN_RUNS GLOBAL(0x004a3f44, const u8 *P32)
#define XAN_MOTION GLOBAL(0x004a3f48, const u8 *P32)
#define XAN_PIXELS GLOBAL(0x004a3f4c, const u8 *P32)
#define XAN_ROWS ((s32 *)0x004a3c38)        /* (i-8)*width, i = 0..15 */
#define g_XanError GLOBAL(0x004a3f58, u32)

/* 00406510: returns the number of opcodes written. */
s32 __cdecl Xan_HuffmanDecode(u8 *dst, const u8 *src) {
  u32 n = src[0];
  const u8 *left = src + 1, *right = src + 1 + n, *bits = src + 1 + 2 * n;
  u32 root = n + 0x16, node = root;
  u32 mask = 1, cur = *bits++;
  u8 *o = dst;
  for (;;) {
    u8 c = (cur & mask) ? right[node - 0x17] : left[node - 0x17];
    if (c == 0x16) break;
    if (c < 0x16) { *o++ = c; node = root; }
    else node = (node & ~0xffu) | c;      /* bit 8 of the root carries over */
    if (mask == 0x80) { mask = 1; cur = *bits++; } else mask <<= 1;
  }
  return o - dst;
}

static u32 run_count(u32 c) {
  const u8 *p = XAN_RUNS; u32 n;
  if (c == 9 || c == 19) { n = p[0]; p += 1; }
  else if (c == 10 || c == 20) { n = p[0] << 8 | p[1]; p += 2; }
  else { n = p[0] << 16 | p[1] << 8 | p[2]; p += 3; }
  XAN_RUNS = p;
  return n;
}

/* 0043e210: build `out` (n bytes) from the opcodes; prev is the previous
   frame. Opcodes 0x16/0x17 jump through a null table entry in the
   original (a crash); the port stops instead. */
void __cdecl Xan_ApplyOpcodes(u8 *prev, u8 *out, s32 n) {
  const u8 *op = XAN_OPS;
  s32 delta = prev - out;
  u8 *d = out, *end = out + n;
  u32 skip = 0;
  for (;;) {
    u32 c = *op++, cnt;
    if (c == 0) { skip ^= 1; continue; }
    if (c <= 11) {
      cnt = c <= 8 ? c : run_count(c);
      skip ^= 1;
      if (skip) d += cnt;
      else {
        const u8 *s = XAN_PIXELS;
        for (u32 k = cnt; k; k--) *d++ = *s++;
        XAN_PIXELS = s;
      }
    } else if (c <= 21) {
      cnt = c <= 18 ? c - 10 : run_count(c);
      u8 m = *XAN_MOTION; XAN_MOTION++;
      s32 dx = (s8)m >> 4, dy = (s32)((u32)m << 28) >> 28;
      const u8 *s = d + delta + dx + XAN_ROWS[8 + dy];
      for (u32 k = cnt; k; k--) *d++ = *s++;
      skip = 0;
    } else return;
    if (d >= end) return;
  }
}

/* 00405de0: as above with every pixel doubled horizontally (rows 640
   bytes, fixed). A literal run of length 0 still writes one pixel pair. */
void __cdecl Xan_ApplyOpcodes16(u8 *prev, u8 *out, s32 n) {
  const u8 *op = XAN_OPS;
  s32 delta = prev - out;
  u8 *d = out, *end = out + n;
  u32 skip = 0;
  for (;;) {
    u32 c = *op++, cnt;
    if (c == 0) { skip ^= 1; continue; }
    if (c <= 11) {
      cnt = (c <= 8 ? c : run_count(c)) * 2;
      skip ^= 1;
      if (skip) d += cnt;
      else {
        const u8 *s = XAN_PIXELS;
        s32 k = cnt >> 1;
        do { u8 v = *s++; d[0] = v; d[1] = v; d += 2; } while (--k > 0);
        XAN_PIXELS = s;
      }
    } else if (c <= 21) {
      cnt = c <= 18 ? c - 10 : run_count(c);
      u8 m = *XAN_MOTION; XAN_MOTION++;
      s32 dx = ((s8)m >> 4) * 2, dy = (s32)((u32)m << 28) >> 28;
      const u8 *s = d + delta + dx + dy * 640;
      for (u32 k = cnt * 2; k; k--) *d++ = *s++;   /* rep movsw: forward */
      skip = 0;
    } else return;
    if (d >= end) return;
  }
}

/* 0043e46a */
void __cdecl Xan_SetWidth(s32 w) { for (int i = 0; i < 16; i++) XAN_ROWS[i] = (i - 8) * w; }

/* 00444620 */
s32 __cdecl XanDecoder_IsValid(XanDecoder *x) {
  if (x && x->header_size == 0x2c) return 1;
  g_XanError = 2;
  return 0;
}

/* 00444640: version must be 0 or 1. */
XanDecoder *__cdecl XanDecoder_Create(s32 w, s32 h, u32 flags, u32 version) {
  g_XanError = 0;
  s32 px = h * w;
  if (version > 1) { g_XanError = 4; return 0; }
  s32 fb = (flags & 1) ? px * 2 : px;
  XanDecoder *x = VirtualAlloc(0, fb * 2 + px * 2 + 0x2c, 0x1000, 4);
  if (!x) g_XanError = 1;
  else {
    x->header_size = 0x2c;
    x->out_offset = px * 2 + fb + 0x2c;
    x->version = version;
    x->width = w; x->height = h;
    x->frame_bytes = fb;
    x->flags = flags;
    x->plane_a = (u8 *)(x + 1);
    x->plane_b = x->plane_a + px;
    x->frame_buf = x->plane_b + px;
    x->out_buf = x->frame_buf + fb;
  }
  Xan_SetWidth(w);
  return x;
}

/* 00444730 */
BOOL __cdecl XanDecoder_Destroy(XanDecoder *x) {
  if (!XanDecoder_IsValid(x)) return 0;
  return VirtualFree(x, 0, 0x8000);
}

/* 00444760: decode one VGA chunk into `out` (or the decoder's buffer). */
s32 __cdecl XanDecoder_DecodeFrame(XanDecoder *x, const u16 *chunk, u8 *out) {
  if (!XanDecoder_IsValid(x)) return 0;
  const u8 *base = (const u8 *)chunk;
  XAN_OPS = x->plane_a;
  XAN_PIXELS = x->plane_b;
  if (!out) out = x->out_buf;
  Xan_HuffmanDecode(x->plane_a, base + chunk[0]);
  XAN_RUNS = base + chunk[1];
  XAN_MOTION = base + chunk[2];
  const u8 *px = base + chunk[3];
  if (*px == 2) RefPack_Decode(x->plane_b, (u8 *)px + 1, 0x7fffffff, 0x7fffffff, 0);
  else XAN_PIXELS = px + 1;
  if (!(x->flags & 1)) Xan_ApplyOpcodes(x->frame_buf, out, x->frame_bytes);
  else Xan_ApplyOpcodes16(x->frame_buf, out, x->frame_bytes);
  mem_cpy(x->frame_buf, out, x->frame_bytes);
  return 1;
}

/* 00444850: copy the output to dst. Unless `opts` bit 0 is set the pitch
   is the frame width; in pixel-doubled mode row size and pitch double
   (so a default pitch doubles twice, as in the original). */
s32 __cdecl XanDecoder_CopyFrame(XanDecoder *x, u8 *dst, s32 pitch, u8 opts) {
  if (!XanDecoder_IsValid(x) || !dst) return 0;
  if (!(opts & 1)) { pitch = x->width; if (x->flags & 1) pitch *= 2; }
  u32 row = x->width;
  const u8 *s = x->out_buf;
  if (x->flags & 1) { row *= 2; pitch *= 2; }
  for (s32 y = x->height; y; y--) {
    mem_cpy(dst, s, row);
    s += row; dst += pitch;
  }
  return 1;
}

const Hook xan_hooks[] = {
  {0x00406510, (void *)Xan_HuffmanDecode, "Xan_HuffmanDecode"},
  {0x0043e210, (void *)Xan_ApplyOpcodes, "Xan_ApplyOpcodes"},
  {0x00405de0, (void *)Xan_ApplyOpcodes16, "Xan_ApplyOpcodes16"},
  {0x0043e46a, (void *)Xan_SetWidth, "Xan_SetWidth"},
  {0x00444620, (void *)XanDecoder_IsValid, "XanDecoder_IsValid"},
  {0x00444640, (void *)XanDecoder_Create, "XanDecoder_Create"},
  {0x00444730, (void *)XanDecoder_Destroy, "XanDecoder_Destroy"},
  {0x00444760, (void *)XanDecoder_DecodeFrame, "XanDecoder_DecodeFrame"},
  {0x00444850, (void *)XanDecoder_CopyFrame, "XanDecoder_CopyFrame"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: decode every frame of several movies with the original
   and the ported decoder (separate instances), in both modes, comparing
   the output and previous-frame buffers after each frame and a CopyFrame
   of the last one. */
typedef struct {
  XanDecoder *(__cdecl *P32 create)(s32, s32, u32, u32);
  BOOL(__cdecl *P32 destroy)(XanDecoder *);
  s32(__cdecl *P32 decode)(XanDecoder *, const u16 *, u8 *);
  s32(__cdecl *P32 copy)(XanDecoder *, u8 *, s32, u8);
} XanImpl;
static const XanImpl X_ORIG = {(void *)0x444640, (void *)0x444730, (void *)0x444760, (void *)0x444850};
static const XanImpl X_PORT = {XanDecoder_Create, XanDecoder_Destroy, XanDecoder_DecodeFrame, XanDecoder_CopyFrame};
#define TreeFile_ctor_orig ORIG(0x00484910, TreeFile *(__fastcall *)(TreeFile *))
#define MemBlock_dtor_orig ORIG(0x00484780, void(__fastcall *)(MemBlock *))
#define g_TreeFiles ((TreeFile *P32 *)0x004b2518)

static TreeFile g_tre;
static FileBase g_mv;
static u8 *g_chunk, *g_cpy[2];
#define CHUNK_MAX 0x80000
static u32 rd32(FileBase *f) { u32 v = 0; File_Read(f, &v, 4); return v; }
static u32 be32(u32 v) { return v >> 24 | (v >> 8 & 0xff00) | (v << 8 & 0xff0000) | v << 24; }

static int movie_test(const char *arc, const char *name, u32 flags, int *frames) {
  int bad = 0;
  TreeFile_ctor_orig(&g_tre);
  if (TreeFile_Open(&g_tre, arc) != 1) { log_fmt("  %s: open failed\n", arc); bad = 1; goto out; }
  mem_set(&g_mv, 0, sizeof g_mv);
  str_ncpy(g_mv.name, name, 80);
  g_mv.mode = 1;
  if (TreeFile_OpenChild(&g_tre, &g_mv) != 1) { log_fmt("  %s: not in %s\n", name, arc); bad = 1; goto close_tree; }
  File_Seek(&g_mv, 32);
  s32 w = 320, h = 165;
  XanDecoder *a = 0, *b = 0;
  while (g_mv.pos + 8 <= g_mv.size) {
    u32 tag = rd32(&g_mv), n = be32(rd32(&g_mv)), next = g_mv.pos + ((n + 1) & ~1u);
    if (tag == 0x455a4953 && n >= 8) { w = rd32(&g_mv); h = rd32(&g_mv); }   /* SIZE */
    else if (tag == 0x20414756 && n <= CHUNK_MAX) {                            /* VGA */
      if (!a) {
        a = NAT(X_ORIG.create)(w, h, flags, 1); b = NAT(X_PORT.create)(w, h, flags, 1);
        if (!a || !b) { log_str("  create failed\n"); bad++; break; }
        /* same starting picture (the allocation is zeroed anyway) */
      }
      File_Read(&g_mv, g_chunk, n);
      s32 ra = NAT(X_ORIG.decode)(a, (u16 *)g_chunk, 0);
      s32 rb = NAT(X_PORT.decode)(b, (u16 *)g_chunk, 0);
      (*frames)++;
      int diff = ra != rb;
      s32 k = 0;
      for (; !diff && k < a->frame_bytes; k++) if (a->out_buf[k] != b->out_buf[k] || a->frame_buf[k] != b->frame_buf[k]) diff = 1;
      if (diff && bad++ < 5) log_fmt("  %s frame %d (mode %u): first difference at byte %d\n", name, *frames, flags, k - 1);
    }
    File_Seek(&g_mv, next);
  }
  if (a && b) {
    for (int o = 0; o < 2; o++) {
      u32 sz = (u32)(w * 4) * h;
      mem_set(g_cpy[0], 0x55, sz); mem_set(g_cpy[1], 0x55, sz);
      s32 ca = NAT(X_ORIG.copy)(a, g_cpy[0], w * 2, o), cb = NAT(X_PORT.copy)(b, g_cpy[1], w * 2, o);
      int diff = ca != cb;
      for (u32 k = 0; !diff && k < sz; k++) if (g_cpy[0][k] != g_cpy[1][k]) diff = 1;
      if (diff && bad++ < 5) log_fmt("  %s CopyFrame opts %d differs\n", name, o);
    }
  }
  if (a) NAT(X_ORIG.destroy)(a);
  if (b) NAT(X_PORT.destroy)(b);
  File_Close(&g_mv);
close_tree:
  File_Close(&g_tre.file);
out:
  for (int k = 0; k < 8; k++) MemBlock_dtor_orig(&g_tre.children[k]);
  for (int k = 0; k < 8; k++) if (g_TreeFiles[k] == &g_tre) g_TreeFiles[k] = 0;
  return bad;
}

static int t_xan(void) {
  static const char *const list[][2] = {
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\ORIGIN_S.MVE"},
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\SC_10.MVE"},
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\SC_12.MVE"},
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\OPENING.MVE"},
    {"MOVIES.TRE", "..\\..\\DATA\\MOVIES\\LIFT.MVE"},
    {"MOVIES.TRE", "..\\..\\DATA\\MOVIES\\JUMP.MVE"},
    {0, 0}};
  if (!g_chunk) g_chunk = VirtualAlloc(0, CHUNK_MAX + 0x1000, 0x1000, 4);
  for (int k = 0; k < 2; k++) if (!g_cpy[k]) g_cpy[k] = VirtualAlloc(0, 640 * 2 * 480, 0x1000, 4);
  int bad = 0;
  for (int i = 0; list[i][0]; i++)
    for (u32 mode = 0; mode < 2; mode++) {
      int frames = 0;
      bad += movie_test(list[i][0], list[i][1], mode, &frames);
      if (mode == 0) log_fmt("  %s: %d frames\n", list[i][1] + 18, frames);
    }
  return bad;
}
const Test xan_tests[] = {{"Xan decoder (movies, both modes)", t_xan}, {0}};
#else
const Test xan_tests[] = {{0}};
#endif
