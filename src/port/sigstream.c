/* SigStreamer (WC3W.EXE 0x41e760-0x41efc7): the .MVE reader, a subclass of
   XANLIB.DLL's __STREAMHANDLER, which does the buffered file access. An MVE
   file is FORM MOVE _PC_, a 12-byte block {1, 0, count}, header chunks
   (SOND, SIZE, BRCH, PALT, INDX) and a stream of SHOT / VGA / AUDI / TEXT
   chunks. Chunk lengths are big-endian; chunks are padded to even sizes.
   INDX holds the start of each branch (a scene the gameflow can jump to). */
#include "../movie.h"
#include "../crt.h"

#define TAG(a, b, c, d) ((u32)(a) | (u32)(b) << 8 | (u32)(c) << 16 | (u32)(d) << 24)
#define T_SOND TAG('S', 'O', 'N', 'D')
#define T_SIZE TAG('S', 'I', 'Z', 'E')
#define T_BRCH TAG('B', 'R', 'C', 'H')
#define T_PALT TAG('P', 'A', 'L', 'T')
#define T_INDX TAG('I', 'N', 'D', 'X')
#define T_VGA TAG('V', 'G', 'A', ' ')
#define T_SHOT TAG('S', 'H', 'O', 'T')
#define T_AUDI TAG('A', 'U', 'D', 'I')
#define T_TEXT TAG('T', 'E', 'X', 'T')
#define SIG_VTABLE ((const StreamHandlerVtbl *)0x0049bcf0)

static u32 bswap(u32 v) { return v >> 24 | (v >> 8 & 0xff00) | (v << 8 & 0xff0000) | v << 24; }
static void vreset(SigStreamer *s) { NAT(s->base.vtable->reset)(&s->base); }

/* 0041e760 (vtable reset) */
void __fastcall SigStreamer_Reset(SigStreamer *s) {
  if (s->header) VirtualFree(s->header, 0, 0x8000);
  s->header = 0;
  s->header_size = 0;
  s->branches = 0;
  XL_reset(&s->base);
}

/* 0041e7a0 */
SigStreamer *__fastcall SigStreamer_ctor(SigStreamer *s) {
  XL_ctor(&s->base);
  s->base.vtable = SIG_VTABLE;
  s->header = 0;
  SigStreamer_Reset(s);
  return s;
}

/* 0041e7f0 */
void __fastcall SigStreamer_dtor(SigStreamer *s) {
  u8 *h = s->header;
  s->base.vtable = SIG_VTABLE;
  if (h) VirtualFree(h, 0, 0x8000);
  XL_dtor(&s->base);
}

/* 0041e7d0 */
SigStreamer *__thiscall SigStreamer_DeletingDtor(SigStreamer *s, u32 flags) {
  SigStreamer_dtor(s);
  if (flags & 1) XL_delete(s);
  return s;
}

/* 0041e930: parse the header; on failure the stream is reset. Flag 1
   selects a small read-ahead (2 chunks instead of 11). */
s32 __thiscall SigStreamer_ReadHeader(SigStreamer *s, u32 flags) {
  StreamHandler *b = &s->base;
  s32 ok = 0;
  XL_read_long(b);
  XL_read_long(b);
  if (XL_read_long(b) != (s32)TAG('M', 'O', 'V', 'E')) goto done;
  if (XL_read_long(b) != (s32)TAG('_', 'P', 'C', '_')) goto done;
  if (bswap(XL_read_long(b)) != 12) goto done;
  if ((b->version = XL_read_long(b)) != 1) goto done;
  if (XL_read_long(b) != 0) goto done;
  b->count = XL_read_long(b);
  for (;;) {
    u32 tag = XL_read_long(b);
    if (tag != T_SIZE && tag != T_SOND && tag != T_BRCH && tag != T_PALT && tag != T_INDX) break;
    u32 n = bswap(XL_read_long(b));
    XL_seek(b, b->pos + ((n + 1) & ~1u));
  }
  /* the header chunks run from 0x20 to the tag just read */
  s->header_size = b->pos - 0x24;
  s->header = VirtualAlloc(0, s->header_size, 0x1000, 4);
  if (!s->header) goto done;
  XL_seek(b, 0x20);
  XL_read(b, s->header, s->header_size);
  b->unk_0c = 0;
  b->unk_10 = 0;
  b->flags |= 2;
  b->frame_us = 66666;
  b->unk_08 = 180000;
  b->frame_limit = 0x7fffffff;
  b->streams = 1;
  b->chunk_size = 0xc800;
  b->unk_18 = 0;
  s->branches = 0;
  b->width = 320;
  b->height = 165;
  b->branch_count = 1;
  for (s32 o = 0; o < s->header_size;) {
    u32 *c = (u32 *)(s->header + o), tag = c[0];
    u32 n = bswap(c[1]);
    c[1] = n;
    u32 len = (n + 1) & ~1u;
    if (tag == T_SOND) {
      u32 f = c[2];
      b->flags |= 4;
      b->snd_format = 1;
      b->streams = 2;
      s16 ch = (f & 4) ? 2 : 1, bits = (f & 1) ? 16 : 8;
      s32 rate = (f & 2) ? 22050 : 11025;
      b->snd_channels = ch;
      b->snd_rate = rate;
      b->snd_bits = bits;
      s16 align = (s16)(ch << (bits >> 4));
      b->snd_block_align = align;
      b->snd_bytes_per_sec = rate << ((align >> 1) & 31);
    } else if (tag == T_SIZE) {
      b->width = c[2];
      b->height = c[3];
      b->chunk_size = (b->width * b->height + 0x7ff) & ~0x7ff;
    } else if (tag == T_INDX && len > 4) {
      b->branch_count = len >> 2;
      s->branches = c + 2;
    }
    o += len + 8;
  }
  if (flags & 1) { b->flags |= 0x10; b->read_ahead = b->chunk_size * 2; }
  else b->read_ahead = b->chunk_size * 11;
  b->buffer = VirtualAlloc(0, b->chunk_size + b->read_ahead, 0x1000, 4);
  if (!b->buffer) goto done;
  if (b->chunk_size > 0x3000) b->chunk_size = 0x3000;
  ok = 1;
  XL_flush_buffer(b);
  b->frame = 0;
done:
  if (!ok) vreset(s);
  return ok;
}

/* 0041e820: flag 2 reopens the file unbuffered for streaming. */
s32 __thiscall SigStreamer_InitFile(SigStreamer *s, const char *name, s32 flags) {
  if (!XL_initFile(&s->base, name, flags)) return 0;
  if (!SigStreamer_ReadHeader(s, flags)) return 0;
  if (!(flags & 2)) return 1;
  File_CloseWin32(s->base.file);
  if (File_OpenWin32(name, 1, &s->base.file, 0x20000000) == 0) {
    XL_seek(&s->base, s->base.pos);
    return 1;
  }
  vreset(s);
  return 0;
}

/* 0041e8b0 */
s32 __thiscall SigStreamer_InitStreamer(SigStreamer *s, u32 handle, s32 a, s32 flags) {
  if (!XL_initHandle(&s->base, handle, a, flags)) return 0;
  return SigStreamer_ReadHeader(s, flags);
}

/* 0041e8f0 */
s32 __thiscall SigStreamer_InitCallbacks(SigStreamer *s, XlReadFn rd, u32 rctx, XlSeekFn sk, u32 sctx, s32 flags) {
  if (!XL_initCallbacks(&s->base, rd, rctx, sk, sctx, flags)) return 0;
  return SigStreamer_ReadHeader(s, flags);
}

/* 0041ec30: the idx-th PALT chunk's data. */
s32 __thiscall SigStreamer_GetPalette(SigStreamer *s, s32 idx, u8 *P32 *out) {
  u8 *found = 0;
  for (s32 o = 0; o < s->header_size;) {
    u32 *c = (u32 *)(s->header + o);
    if (c[0] == T_PALT && idx-- == 0) { found = s->header + o + 8; break; }
    o += ((c[1] + 1) & ~1u) + 8;
  }
  if (found && out) *out = found;
  return found != 0;
}

/* 0041ec90 / 0041eca0 / 0041eee0 */
s32 __thiscall SigStreamer_GetLookup(SigStreamer *s, s32 a, s32 b) { (void)s; (void)a; (void)b; return 0; }
s32 __thiscall SigStreamer_SeekFrame(SigStreamer *s, s32 a) { (void)s; (void)a; return 0; }
s32 __thiscall SigStreamer_GetStartFrame(SigStreamer *s, s32 a, s32 b) { (void)s; (void)a; (void)b; return 0; }

/* 0041ecb0: next VGA chunk, taking SHOT chunks on the way. Any other chunk's
   header is consumed and nothing is returned (BRCH also ends the branch);
   a chunk that is not fully buffered yet is left pending. */
s32 __thiscall SigStreamer_NextVideo(SigStreamer *s, void *P32 *out) {
  StreamHandler *b = &s->base;
  if (b->frame_limit <= b->frame) return 0;
  for (;;) {
    u32 *h = XL_buffered_read(b, 8);
    if (!h) return 0;
    u32 n = bswap(h[1]);
    if (h[0] == T_VGA) {
      b->frame++;
      void *d = XL_buffered_read(b, (n + 1) & ~1u);
      if (!d) { b->rd = (u8 *)h; return 0; }
      if (out) *out = d;
      return n;
    }
    if (h[0] != T_SHOT) {
      if (h[0] == T_BRCH) b->frame = 0x7fffffff;
      return 0;
    }
    s32 *d = XL_buffered_read(b, (n + 1) & ~1u);
    if (!d) { b->rd = (u8 *)h; return 0; }
    b->shot = *d;
  }
}

/* 0041ed70 / 0041ee10: the next chunk if it is AUDI / TEXT, else it stays
   pending. TEXT holds one length-prefixed string per language; strings of
   length 0-1 give a null pointer. */
s32 __thiscall SigStreamer_NextAudio(SigStreamer *s, void *P32 *out) {
  StreamHandler *b = &s->base;
  if (!(b->flags & 4) || b->frame_limit < b->frame) return 0;
  u32 *h = XL_buffered_read(b, 8);
  if (!h) return 0;
  if (h[0] != T_AUDI) { b->rd = (u8 *)h; return 0; }
  void *d = XL_buffered_read(b, (bswap(h[1]) + 1) & ~1u);
  if (!d) return 0;
  if (out) *out = d;
  return bswap(h[1]);
}

s32 __thiscall SigStreamer_NextText(SigStreamer *s, void *P32 *out) {
  StreamHandler *b = &s->base;
  u32 *h = XL_buffered_read(b, 8);
  if (!h) return 0;
  if (h[0] != T_TEXT) { b->rd = (u8 *)h; return 0; }
  u8 *p = XL_buffered_read(b, (bswap(h[1]) + 1) & ~1u);
  if (!p) return 0;
  s32 n = bswap(h[1]);
  s32 lang = b->language;
  if (lang < 0 || lang >= 3) return n;
  u32 len = *p;
  while (lang-- > 0) { p += len + 1; len = *p; }
  if (len > 1) { if (out) *out = p; }
  else if (out) *out = 0;
  return n;
}

/* 0041eef0: position the stream at a branch's first chunk. Seeks are made
   to 2 KB sectors of the underlying file and the rest is skipped by a
   buffered read. Without an INDX only branch 0 (just after the header)
   exists. */
s32 __thiscall SigStreamer_SeekBranch(SigStreamer *s, u32 branch) {
  StreamHandler *b = &s->base;
  u32 at;
  if (s->branches && branch < b->branch_count) at = s->branches[branch] + 8;
  else if (branch == 0) at = s->header_size + 0x20;
  else return 0;
  b->wr = b->rd;
  at += b->file_base;
  XL_seek(b, (at & ~0x7ffu) - b->file_base);
  if (at & 0x7ff) XL_buffered_read(b, at & 0x7ff);
  b->frame = 0;
  return 1;
}

const Hook sig_hooks[] = {
  {0x0041e760, (void *)SigStreamer_Reset, "SigStreamer_Reset"},
  {0x0041e7a0, (void *)SigStreamer_ctor, "SigStreamer_ctor"},
  {0x0041e7d0, (void *)SigStreamer_DeletingDtor, "SigStreamer_DeletingDtor"},
  {0x0041e7f0, (void *)SigStreamer_dtor, "SigStreamer_dtor"},
  {0x0041e820, (void *)SigStreamer_InitFile, "SigStreamer_InitFile"},
  {0x0041e8b0, (void *)SigStreamer_InitStreamer, "SigStreamer_InitStreamer"},
  {0x0041e8f0, (void *)SigStreamer_InitCallbacks, "SigStreamer_InitCallbacks"},
  {0x0041e930, (void *)SigStreamer_ReadHeader, "SigStreamer_ReadHeader"},
  {0x0041ec30, (void *)SigStreamer_GetPalette, "SigStreamer_GetPalette"},
  {0x0041ecb0, (void *)SigStreamer_NextVideo, "SigStreamer_NextVideo"},
  {0x0041ed70, (void *)SigStreamer_NextAudio, "SigStreamer_NextAudio"},
  {0x0041ee10, (void *)SigStreamer_NextText, "SigStreamer_NextText"},
  {0x0041eef0, (void *)SigStreamer_SeekBranch, "SigStreamer_SeekBranch"},
  {0}};
/* GetLookup / SeekFrame / GetStartFrame (3-byte bodies) are too short to
   hook and stay original. */

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: an original and a ported streamer read the same movie
   through Movie_Play's callbacks (File_Read / set pos, 0x41c1c0/0x41c1e0),
   each from its own FileBase. Every call's result, payload bytes and the
   stream state are compared, for every branch and every language. */
typedef struct {
  SigStreamer *(__fastcall *P32 ctor)(SigStreamer *);
  s32(__thiscall *P32 init)(SigStreamer *, XlReadFn, u32, XlSeekFn, u32, s32);
  s32(__thiscall *P32 pal)(SigStreamer *, s32, u8 *P32 *);
  s32(__thiscall *P32 video)(SigStreamer *, void *P32 *);
  s32(__thiscall *P32 audio)(SigStreamer *, void *P32 *);
  s32(__thiscall *P32 text)(SigStreamer *, void *P32 *);
  s32(__thiscall *P32 seek)(SigStreamer *, u32);
  SigStreamer *(__thiscall *P32 ddtor)(SigStreamer *, u32);
} SigImpl;
static const SigImpl S_ORIG = {(void *)0x41e7a0, (void *)0x41e8f0, (void *)0x41ec30, (void *)0x41ecb0,
                               (void *)0x41ed70, (void *)0x41ee10, (void *)0x41eef0, (void *)0x41e7d0};
static const SigImpl S_PORT = {SigStreamer_ctor, SigStreamer_InitCallbacks, SigStreamer_GetPalette,
                               SigStreamer_NextVideo, SigStreamer_NextAudio, SigStreamer_NextText,
                               SigStreamer_SeekBranch, SigStreamer_DeletingDtor};
#define CB_READ ((XlReadFn)0x0041c1c0)
#define CB_SEEK ((XlSeekFn)0x0041c1e0)
#define TreeFile_ctor_orig ORIG(0x00484910, TreeFile *(__fastcall *)(TreeFile *))
#define MemBlock_dtor_orig ORIG(0x00484780, void(__fastcall *)(MemBlock *))
#define g_TreeFiles ((TreeFile *P32 *)0x004b2518)

static TreeFile g_tre;
static FileBase g_f[2];
static int g_bad;
static const char *g_name;

static void cmp_state(SigStreamer *a, SigStreamer *b, const char *what, int step) {
  const StreamHandler *x = &a->base, *y = &b->base;
  int d = x->frame != y->frame || x->shot != y->shot || x->flags != y->flags || x->pos != y->pos ||
          x->frame_limit != y->frame_limit || x->width != y->width || x->height != y->height ||
          x->chunk_size != y->chunk_size || x->read_ahead != y->read_ahead || x->branch_count != y->branch_count ||
          x->streams != y->streams || x->snd_rate != y->snd_rate || x->snd_bits != y->snd_bits ||
          x->snd_channels != y->snd_channels || x->snd_block_align != y->snd_block_align ||
          x->snd_bytes_per_sec != y->snd_bytes_per_sec || x->version != y->version || x->count != y->count ||
          x->frame_us != y->frame_us || a->header_size != b->header_size ||
          (x->rd == 0) != (y->rd == 0) || (a->branches == 0) != (b->branches == 0);
  if (d && g_bad++ < 8)
    log_fmt("  %s: %s step %d: state differs (frame %u/%u pos %d/%d flags %x/%x)\n", g_name, what, step,
            x->frame, y->frame, x->pos, y->pos, x->flags, y->flags);
}

static void cmp_out(const char *what, int step, s32 ra, s32 rb, const u8 *pa, const u8 *pb, s32 n) {
  int d = ra != rb || (pa == 0) != (pb == 0);
  for (s32 k = 0; !d && pa && k < n; k++) d = pa[k] != pb[k];
  if (d && g_bad++ < 8) log_fmt("  %s: %s step %d: result differs (%d vs %d)\n", g_name, what, step, ra, rb);
}

/* g_impl picks the two streamers; g_side, if set, runs before every call on
   a side (the XANLIB test uses it to switch the base class under the
   original streamer). */
static const SigImpl *g_impl[2] = {&S_ORIG, &S_PORT};
static void (*g_side)(int);
#define SIDE(i) (g_side ? g_side(i) : (void)0)

static int movie_test(const char *arc, const char *name, s32 flags, int *chunks, int *texts) {
  SigStreamer *s[2] = {0, 0};
  const SigImpl *const *im = g_impl;
  g_name = name + 18;
  g_bad = 0;
  TreeFile_ctor_orig(&g_tre);
  if (TreeFile_Open(&g_tre, arc) != 1) { log_fmt("  %s: open failed\n", arc); g_bad++; goto out; }
  for (int i = 0; i < 2; i++) {
    mem_set(&g_f[i], 0, sizeof g_f[i]);
    str_ncpy(g_f[i].name, name, 80);
    g_f[i].mode = 1;
    if (TreeFile_OpenChild(&g_tre, &g_f[i]) != 1) { log_fmt("  %s: not found\n", name); g_bad++; goto close; }
    s[i] = (SIDE(i), im[i])->ctor((SIDE(i), XL_new)(sizeof(SigStreamer)));
  }
  s32 ia = (SIDE(0), im[0])->init(s[0], CB_READ, (u32)&g_f[0], CB_SEEK, (u32)&g_f[0], flags);
  s32 ib = (SIDE(1), im[1])->init(s[1], CB_READ, (u32)&g_f[1], CB_SEEK, (u32)&g_f[1], flags);
  cmp_out("init", 0, ia, ib, 0, 0, 0);
  cmp_state(s[0], s[1], "init", 0);
  if (!ia || !ib) goto close;
  cmp_out("header", 0, 0, 0, s[0]->header, s[1]->header, s[0]->header_size);
  for (s32 p = 0; p < 3; p++) {
    u8 *pa = 0, *pb = 0;
    s32 ra = (SIDE(0), im[0])->pal(s[0], p, &pa), rb = (SIDE(1), im[1])->pal(s[1], p, &pb);
    cmp_out("palette", p, ra, rb, pa, pb, 768);
  }
  u32 nb = s[0]->base.branch_count;
  for (u32 br = 0; br <= nb; br++) {       /* one past the end: must fail */
    s32 ra = (SIDE(0), im[0])->seek(s[0], br), rb = (SIDE(1), im[1])->seek(s[1], br);
    cmp_out("seek", br, ra, rb, 0, 0, 0);
    cmp_state(s[0], s[1], "seek", br);
    if (!ra) continue;
    s[0]->base.language = s[1]->base.language = br % 3;
    /* the player's pattern: a video frame, then audio and text until none */
    int zeros = 0;
    for (int step = 0; step < 100000 && g_bad < 8; step++) {
      void *va = 0, *vb = 0;
      ra = (SIDE(0), im[0])->video(s[0], &va); rb = (SIDE(1), im[1])->video(s[1], &vb);
      cmp_out("video", step, ra, rb, va, vb, ra);
      (*chunks)++;
      if (!ra) {
        cmp_state(s[0], s[1], "video", step);
        if (s[0]->base.frame == 0x7fffffff || ++zeros > 4) break;   /* BRCH or end */
        s32 xa = (SIDE(0), XL_read_ahead)(&s[0]->base), xb = (SIDE(1), XL_read_ahead)(&s[1]->base);
        cmp_out("read_ahead", step, xa, xb, 0, 0, 0);
        continue;
      }
      zeros = 0;
      for (;;) {                           /* RunFrames: audio runs between texts */
        for (;;) {
          void *aa = 0, *ab = 0;
          s32 xa = (SIDE(0), im[0])->audio(s[0], &aa), xb = (SIDE(1), im[1])->audio(s[1], &ab);
          cmp_out("audio", step, xa, xb, aa, ab, xa);
          if (!xa) break;
        }
        void *ta = 0, *tb = 0;
        s32 xa = (SIDE(0), im[0])->text(s[0], &ta), xb = (SIDE(1), im[1])->text(s[1], &tb);
        cmp_out("text", step, xa, xb, ta, tb, ta ? *(u8 *)ta + 1 : 0);
        if (!xa) break;
        (*texts)++;
      }
      cmp_state(s[0], s[1], "frame", step);
      s[0]->base.released = va; s[1]->base.released = vb;   /* as the player does */
    }
  }
close:
  for (int i = 0; i < 2; i++) {
    if (s[i]) (SIDE(i), im[i])->ddtor(s[i], 1);
    if (g_f[i].is_open) File_Close(&g_f[i]);
  }
  File_Close(&g_tre.file);
out:
  for (int k = 0; k < 8; k++) MemBlock_dtor_orig(&g_tre.children[k]);
  for (int k = 0; k < 8; k++) if (g_TreeFiles[k] == &g_tre) g_TreeFiles[k] = 0;
  return g_bad;
}

static int t_sig(void) {
  static const char *const list[][2] = {
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\ORIGIN_S.MVE"},
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\SC_10.MVE"},
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\SC_11.MVE"},
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\OPENING.MVE"},
    {"MOVIES.TRE", "..\\..\\DATA\\MOVIES\\SC_201.MVE"},
    {"MOVIES.TRE", "..\\..\\DATA\\MOVIES\\JUMP.MVE"},
    {0, 0}};
  int bad = 0;
  for (int i = 0; list[i][0]; i++)
    for (s32 fl = 0; fl < 2; fl++) {
      int chunks = 0, texts = 0;
      bad += movie_test(list[i][0], list[i][1], fl, &chunks, &texts);
      if (fl == 0) log_fmt("  %s: %d video reads, %d texts\n", list[i][1] + 18, chunks, texts);
    }
  return bad;
}
/* both sides the original streamer; side(i) switches what is under it */
int sig_base_test(void (*side)(int)) {
  g_impl[1] = &S_ORIG; g_side = side;
  int bad = t_sig();
  g_impl[1] = &S_PORT; g_side = 0;
  return bad;
}
const Test sig_tests[] = {{"SigStreamer (movies, all branches)", t_sig}, {0}};
#else
const Test sig_tests[] = {{0}};
#endif
