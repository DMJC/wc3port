/* XANLIB.DLL, the part the game still used: the buffered stream base class
   (__STREAMHANDLER), the WAV stream (__WAVESTREAMHANDLER), the DirectSound
   WAV player (WAVEPLAYER) and the decoder for the compressed 0x594a WAV
   format every music file uses. The game reaches them through its import
   table (0x4b54b0-0x4b5504); the port points those slots here.
   Addresses in comments are XANLIB's (image base 0x90000000). */
#include "../movie.h"
#include "../crt.h"

#define TreeFile_ctor_orig ORIG(0x00484910, TreeFile *(__fastcall *)(TreeFile *))
#define MemBlock_dtor_orig ORIG(0x00484780, void(__fastcall *)(MemBlock *))
#define g_TreeFiles ((TreeFile *P32 *)0x004b2518)

/* ---- 0x594a decoder (90006100-900067c0)
   A block is one 16-bit start sample per channel, then one byte per
   sample: delta = (b & 0xfc) << 8, arithmetic-shifted right by a per-
   channel shift (start 4) that b & 3 adjusts: 1 -> -2, 2 -> -4 (floor 0),
   3 -> +1. Shift counts of 16 or more give the sign. Eight output
   variants: mono or stereo source to 8/16-bit mono/stereo PCM. The
   stereo-to-mono ones keep 32-bit sums; the rest wrap at 16 bits. The
   loop always runs at least once. */
typedef s32(__cdecl *PcmFn)(u8 *dst, const u8 *src, s32 n);
typedef struct PcmDecoder { s32 size; s32 unk; PcmFn P32 fn; } PcmDecoder;   /* size = 0xc */
static s32 g_PcmError;                                                    /* 90009030 */

static inline s32 pcm_delta(u8 b, u8 *sh) {
  u8 lo = b & 3;
  s16 d = (s16)((b & 0xfc) << 8);
  if (lo) {
    *sh = (u8)(*sh - 2 * lo);
    if (lo == 3) *sh = (u8)(*sh + 7);
    else if ((s8)*sh < 0) *sh = 0;
  }
  u8 c = *sh & 31;
  return (s16)(d >> (c > 15 ? 15 : c));
}
static inline u8 hi8(u32 v) { return (u8)((v >> 8) + 0x80); }

static s32 __cdecl pcm_m16_m16(u8 *dst, const u8 *src, s32 n) {    /* 90006100 */
  const u8 *end = src + n; u8 *o = dst; u8 sh = 4;
  u16 a = *(const u16 *)src; src += 2;
  *(u16 *)o = a; o += 2;
  do { a = (u16)(a + pcm_delta(*src++, &sh)); *(u16 *)o = a; o += 2; } while (src < end);
  return o - dst;
}
static s32 __cdecl pcm_s16_s16(u8 *dst, const u8 *src, s32 n) {    /* 90006162 */
  const u8 *end = src + n; u8 *o = dst; u8 sl = 4, sr = 4;
  u16 l = ((const u16 *)src)[0], r = ((const u16 *)src)[1]; src += 4;
  ((u16 *)o)[0] = l; ((u16 *)o)[1] = r; o += 4;
  do {
    l = (u16)(l + pcm_delta(src[0], &sl)); ((u16 *)o)[0] = l;
    r = (u16)(r + pcm_delta(src[1], &sr)); ((u16 *)o)[1] = r;
    src += 2; o += 4;
  } while (src < end);
  return o - dst;
}
static s32 __cdecl pcm_s16_s8(u8 *dst, const u8 *src, s32 n) {     /* 90006202 */
  const u8 *end = src + n; u8 *o = dst; u8 sl = 4, sr = 4;
  u16 l = ((const u16 *)src)[0], r = ((const u16 *)src)[1]; src += 4;
  o[1] = hi8(r); o[0] = hi8(l); o += 2;
  do {
    l = (u16)(l + pcm_delta(src[0], &sl)); o[0] = hi8(l);
    r = (u16)(r + pcm_delta(src[1], &sr)); o[1] = hi8(r);
    src += 2; o += 2;
  } while (src < end);
  return o - dst;
}
static s32 __cdecl pcm_m16_m8(u8 *dst, const u8 *src, s32 n) {     /* 900062b2 */
  const u8 *end = src + n; u8 *o = dst; u8 sh = 4;
  u16 a = *(const u16 *)src; src += 2;
  *o++ = hi8(a);
  do { a = (u16)(a + pcm_delta(*src++, &sh)); *o++ = hi8(a); } while (src < end);
  return o - dst;
}
static s32 __cdecl pcm_s16_m16(u8 *dst, const u8 *src, s32 n) {    /* 90006317 */
  const u8 *end = src + n; u8 *o = dst; u8 sl = 4, sr = 4;
  s32 l = ((const s16 *)src)[0], r = ((const s16 *)src)[1]; src += 4;
  *(u16 *)o = (u16)((l + r) >> 1); o += 2;
  do {
    l += pcm_delta(src[0], &sl);
    r += pcm_delta(src[1], &sr);
    *(u16 *)o = (u16)((l + r) >> 1);
    src += 2; o += 2;
  } while (src < end);
  return o - dst;
}
static s32 __cdecl pcm_s16_m8(u8 *dst, const u8 *src, s32 n) {     /* 900063bd */
  const u8 *end = src + n; u8 *o = dst; u8 sl = 4, sr = 4;
  s32 l = ((const s16 *)src)[0], r = ((const s16 *)src)[1]; src += 4;
  *o++ = hi8((u32)((l + r) >> 1));
  do {
    l += pcm_delta(src[0], &sl);
    r += pcm_delta(src[1], &sr);
    *o++ = hi8((u32)((l + r) >> 1));
    src += 2;
  } while (src < end);
  return o - dst;
}
static s32 __cdecl pcm_m16_s16(u8 *dst, const u8 *src, s32 n) {    /* 90006469 */
  const u8 *end = src + n; u8 *o = dst; u8 sh = 4;
  u16 a = *(const u16 *)src; src += 2;
  ((u16 *)o)[0] = a; ((u16 *)o)[1] = a; o += 4;
  do { a = (u16)(a + pcm_delta(*src++, &sh)); ((u16 *)o)[0] = a; ((u16 *)o)[1] = a; o += 4; } while (src < end);
  return o - dst;
}
static s32 __cdecl pcm_m16_s8(u8 *dst, const u8 *src, s32 n) {     /* 900064d1 */
  const u8 *end = src + n; u8 *o = dst; u8 sh = 4;
  u16 a = *(const u16 *)src; src += 2;
  o[0] = o[1] = hi8(a); o += 2;
  do { a = (u16)(a + pcm_delta(*src++, &sh)); o[0] = o[1] = hi8(a); o += 2; } while (src < end);
  return o - dst;
}

typedef struct WaveFmt { u16 tag, channels; u32 rate, avg; u16 align, bits; } WaveFmt;

static int pcm_src_ok(const WaveFmt *f) {                          /* 900065c0 */
  if (!f || f->tag != 0x594a || !f->channels || f->channels > 2 || f->bits != 16) return 0;
  if ((f->rate / 15 + 1) * f->channels != f->align) return 0;
  return f->avg == (u32)f->align * 15;
}
static int pcm_dst_ok(const WaveFmt *f) {                          /* 90006540 */
  if (!f || f->tag != 1 || !f->channels || f->channels > 2) return 0;
  if (f->bits != 16 && f->bits != 8) return 0;
  if ((u32)(f->bits >> 3) << (f->channels >> 1) != f->align) return 0;
  return f->rate * f->align == f->avg;
}

PcmDecoder *__cdecl CreatePCMDecoder(const WaveFmt *src, const WaveFmt *dst) {   /* 90006690 */
  g_PcmError = 0;
  if (!src) return 0;
  if (!pcm_src_ok(src) || !pcm_dst_ok(dst)) { g_PcmError = 1; return 0; }
  PcmFn fn = 0;
  if (src->channels == 1)
    fn = dst->bits == 8 ? (dst->channels == 1 ? pcm_m16_m8 : pcm_m16_s8) : (dst->channels == 1 ? pcm_m16_m16 : pcm_m16_s16);
  else if (src->channels == 2)
    fn = dst->bits == 8 ? (dst->channels == 1 ? pcm_s16_m8 : pcm_s16_s8) : (dst->channels == 1 ? pcm_s16_m16 : pcm_s16_s16);
  PcmDecoder *d = VirtualAlloc(0, 0xc, 0x1000, 4);
  if (!d) { g_PcmError = 2; return 0; }
  d->size = 0xc; d->unk = 0; d->fn = fn;
  return d;
}
static int pcm_valid(PcmDecoder *d) {                              /* 90006660 */
  if (d && d->size == 0xc) return 1;
  g_PcmError = 3;
  return 0;
}
BOOL __cdecl DestroyPCMDecoder(PcmDecoder *d) {                    /* 90006790 */
  return pcm_valid(d) ? VirtualFree(d, 0, 0x8000) : 0;
}
s32 __cdecl DecompressPCMData(PcmDecoder *d, const u8 *src, s32 n, u8 *dst) {   /* 900067c0 */
  return pcm_valid(d) ? NAT(d->fn)(dst, src, n) : 0;
}


/* ---- __STREAMHANDLER (90003eb0-90004360): a stream read from a file
   handle, by name, or through read/seek callbacks, with a ring buffer
   (buffer .. end, rd/wr heads; read_ahead never overwrites data from
   `released` on). buffered_read returns n contiguous bytes: a read that
   would cross the wrap copies the wrapped part past `end` (the buffer has
   one chunk of slack for this). */
typedef struct WaveStream {                 /* __WAVESTREAMHANDLER, 0xb0 */
  StreamHandler base;
  s32 data_len;                             /* 0xa4 'data' chunk size */
  s32 data_start;                           /* 0xa8 its offset */
  s32 frame_bytes;                          /* 0xac bytes per 1/15 s */
} WaveStream;
SIZE_CHECK(WaveStream, 0xb0);

typedef void(__thiscall *ShVoidFn)(StreamHandler *);
typedef s32(__thiscall *ShIntFn)(StreamHandler *, s32);
typedef s32(__thiscall *ShFrameFn)(StreamHandler *, void *P32 *);
#define VCALL(o, slot, type) ((type)((void *P32 *)(o)->vtable)[slot])

static s32 xl_open(const char *name, s32 mode, HANDLE P32 *out, DWORD attrs) {        /* 90005300 */
  DWORD acc, share, disp = 3;
  if (mode == 0) { acc = 0xc0000000; share = 0; disp = 2; }
  else if (mode == 2) { acc = 0x40000000; share = 0; }
  else if (mode == 3) { acc = 0xc0000000; share = 0; }
  else { acc = 0x80000000; share = 1; }
  HANDLE h = CreateFileA(name, acc, share, 0, disp, attrs, 0);
  if (h == (HANDLE)-1) return -1;
  if (out) *out = h;
  return 0;
}

void *__cdecl SH_new(u32 n) { return LocalAlloc(0x40, n); }                       /* 90003e90 */
void __cdecl SH_delete(void *p) { LocalFree(p); }                                  /* 90003ea0 */

void __thiscall SH_reset(StreamHandler *s) {                                       /* 90003eb0 */
  if (s->owns_file) CloseHandle(s->file);
  if (s->buffer) VirtualFree(s->buffer, 0, 0x8000);
  s->buffer = 0; s->owns_file = 0; s->seek_ctx = 0; s->read_ctx = 0; s->file = 0;
  s->flags = 0; s->pos = 0; s->file_base = 0; s->read_ahead = 0; s->language = 0;
  s->shot = 0; s->unk_5c = 0; s->count = 0; s->branch_count = 0; s->version = 0;
  s->frame = 0xffffffff;
  mem_set((u8 *)s + 4, 0, 0x38);
  mem_set(&s->snd_format, 0, 16);
  s->read_cb = 0; s->seek_cb = 0;
}

VTBL32_EXTERN(g_ShVtbl, 14); VTBL32_EXTERN(g_WsVtbl, 14);

StreamHandler *__thiscall SH_ctor(StreamHandler *s) {                              /* 90003f50 */
  s->vtable = (const StreamHandlerVtbl *)g_ShVtbl;
  s->owns_file = 0; s->buffer = 0;
  SH_reset(s);
  return s;
}
void __thiscall SH_dtor(StreamHandler *s) {                                        /* 90003f70 */
  s->vtable = (const StreamHandlerVtbl *)g_ShVtbl;
  if (s->owns_file) CloseHandle(s->file);
  if (s->buffer) VirtualFree(s->buffer, 0, 0x8000);
}
static StreamHandler *__thiscall SH_deleting_dtor(StreamHandler *s, u32 f) {       /* 90004360 */
  SH_dtor(s);
  if (f & 1) SH_delete(s);
  return s;
}
s32 __thiscall SH_initFile(StreamHandler *s, const char *name, s32 flags) {        /* 90003fb0 */
  if (!(s->flags & 1) && xl_open(name, 1, &s->file, 0) == 0) {
    s->owns_file = 1; s->flags |= 1;
    return 1;
  }
  return 0;
}
s32 __thiscall SH_seek(StreamHandler *s, s32 pos);
s32 __thiscall SH_initHandle(StreamHandler *s, u32 h, s32 base, s32 flags) {       /* 90004000 */
  if (s->flags & 1) return 0;
  s->file = (HANDLE)h; s->file_base = base; s->flags |= 1;
  SH_seek(s, 0);
  return 1;
}
s32 __thiscall SH_initCallbacks(StreamHandler *s, XlReadFn rd, u32 rctx, XlSeekFn sk, u32 sctx, s32 flags) {   /* 90004040 */
  if ((s->flags & 1) || !rd || !sk) return 0;
  s->read_cb = rd; s->seek_cb = sk; s->read_ctx = rctx; s->seek_ctx = sctx;
  s->flags |= 1;
  return 1;
}
s32 __thiscall SH_setLanguage(StreamHandler *s, s32 l) { s->language = l; return 1; }   /* 90004090 */
s32 __thiscall SH_seek(StreamHandler *s, s32 pos) {                                /* 900040b0 */
  if (!s->file) s->pos = NAT(s->seek_cb)(s->seek_ctx, s->file_base + pos);
  else {
    DWORD r = SetFilePointer(s->file, s->file_base + pos, 0, 0);
    if (r != 0xffffffff) s->pos = r - s->file_base;
  }
  return s->pos;
}
s32 __thiscall SH_read(StreamHandler *s, void *buf, u32 n) {                       /* 90004120 */
  DWORD got = 0;
  if (!s->file) got = NAT(s->read_cb)(s->read_ctx, buf, n);
  else { DWORD g; if (ReadFile(s->file, buf, n, &g, 0)) got = g; }
  s->pos += got;
  return got;
}
s32 __thiscall SH_read_long(StreamHandler *s) { s32 v; SH_read(s, &v, 4); return v; }  /* 90004190 */
void __thiscall SH_flush_buffer(StreamHandler *s) {                                /* 900041b0 */
  s->released = s->wr = s->rd = s->buffer;
  s->end = s->buffer + s->read_ahead;
}
s32 __thiscall SH_read_ahead(StreamHandler *s) {                                   /* 90004290 */
  u8 *wr = s->wr, *rd = s->rd;
  s32 used = rd > wr ? (s32)(wr - s->buffer) - (s32)(rd - s->end) + s->chunk_size
                     : s->chunk_size - (s32)(u32)rd + (s32)(u32)wr;
  s32 got = 0;
  if (!(s->flags & 0x10)) {
    u8 *rel = s->released;
    used += rel > rd ? (s32)(rd - s->buffer) - (s32)(u32)rel + (s32)(u32)s->end + s->chunk_size
                     : s->chunk_size - (s32)(u32)rel + (s32)(u32)rd;
  }
  if (used <= s->read_ahead) {
    if ((s32)(s->buffer - wr) + s->read_ahead < s->chunk_size) { s->end = wr; s->wr = s->buffer; }
    got = SH_read(s, s->wr, s->chunk_size);
    s->wr += got;
    if (s->end < s->wr) s->end = s->wr;
  }
  return got;
}
void *__thiscall SH_buffered_read(StreamHandler *s, s32 n) {                       /* 900041e0 */
  u8 *rd = s->rd, *wr = s->wr;
  s32 have = rd > wr ? (s32)(wr - s->buffer) + (s32)(s->end - rd) : (s32)(wr - rd);
  if (have < n) {
    s32 r;
    while ((r = SH_read_ahead(s)) != 0) { have += r; if (have >= n) break; }
    if (have < n) return 0;
  }
  u8 *p = s->rd;
  s32 over = n - (s32)(u32)s->end + (s32)(u32)p;
  if (over > 0) {
    mem_cpy(s->end, s->buffer, over);
    s->rd = s->buffer + over;
  } else s->rd = p + n;
  if (s->flags & 0x10) s->released = s->buffer;
  return p;
}

/* ---- __WAVESTREAMHANDLER (900045a0-90004a40): a RIFF WAVE file as frames
   of 1/15 s, read through the ring buffer in 2 KB-aligned chunks. */
void __thiscall WS_reset(WaveStream *w) {                                          /* 900045a0 */
  w->frame_bytes = 0; w->data_start = 0; w->data_len = 0;
  SH_reset(&w->base);
}
WaveStream *__thiscall WS_ctor(WaveStream *w) {                                    /* 900045c0 */
  SH_ctor(&w->base);
  w->base.vtable = (const StreamHandlerVtbl *)g_WsVtbl;
  WS_reset(w);
  return w;
}
void __thiscall WS_dtor(WaveStream *w) {                                           /* 900045e0 */
  w->base.vtable = (const StreamHandlerVtbl *)g_WsVtbl;
  SH_dtor(&w->base);
}
static WaveStream *__thiscall WS_deleting_dtor(WaveStream *w, u32 f) {             /* 90004a40 */
  WS_dtor(w);
  if (f & 1) SH_delete(w);
  return w;
}
static s32 ws_parse(WaveStream *w, u32 flags) {                                    /* 900046f0 */
  StreamHandler *s = &w->base;
  s32 ok = 0;
  if (SH_read_long(s) == 0x46464952) {                                 /* RIFF */
    s32 riff = SH_read_long(s);
    if (SH_read_long(s) == 0x45564157) {                               /* WAVE */
      s32 t;
      while ((t = SH_read_long(s)) != 0x20746d66) {                    /* fmt */
        s32 next = ((SH_read_long(s) + 1) & ~1) + s->pos;
        if (riff <= next) goto done;
        SH_seek(s, next);
      }
      s32 n = SH_read_long(s);
      SH_read(s, &s->snd_format, 16);
      s32 at = s->pos + ((n + 1) & ~1) - 16;
      do {
        SH_seek(s, at);
        if (SH_read_long(s) == 0x61746164) {                           /* data */
          w->data_len = SH_read_long(s);
          u32 f0 = s->flags;
          w->data_start = s->pos;
          s->flags = f0 | 4;
          s->frame_us = 66666;
          s->streams = 1;
          s->branch_count = 1;
          if (s->snd_format == 0x594a && s->snd_block_align < 5) {
            s16 a = (s16)(((s16)(s->snd_rate / 15) + 1) * s->snd_channels);
            s->snd_block_align = a;
            s->flags = f0 | 0x24;
            s->snd_bytes_per_sec = a * 15;
          }
          s32 fb = s->snd_bytes_per_sec / 15;
          w->frame_bytes = fb;
          u32 chunk = (fb + 0x7ff) & 0xfffff800;
          s->chunk_size = chunk;
          s->read_ahead = chunk;
          if (fb) s->frame_limit = w->data_len / fb;
          if (!(flags & 1)) s->read_ahead = chunk * 10;
          else { s->read_ahead = chunk * 2; s->flags |= 0x10; }
          s->read_ahead += 0x800;
          s->buffer = VirtualAlloc(0, s->read_ahead + fb, 0x1000, 4);
          if (s->buffer) {
            SH_flush_buffer(s);
            if (VCALL(s, 8, ShIntFn)(s, 0)) ok = 1;
          }
          break;
        }
        at = ((SH_read_long(s) + 1) & ~1) + s->pos;
      } while (at < riff);
    }
  }
done:
  if (!ok) VCALL(s, 1, ShVoidFn)(s);
  return ok;
}
static s32 __thiscall WS_initFile(WaveStream *w, const char *name, s32 flags) {    /* 900045f0 */
  if (!SH_initFile(&w->base, name, flags) || !ws_parse(w, flags)) return 0;
  if (!(flags & 2)) return 1;
  CloseHandle(w->base.file);
  if (xl_open(name, 1, &w->base.file, 0x20000000) == 0) { SH_seek(&w->base, w->base.pos); return 1; }
  VCALL(&w->base, 1, ShVoidFn)(&w->base);
  return 0;
}
static s32 __thiscall WS_initHandle(WaveStream *w, u32 h, s32 base, s32 flags) {   /* 90004680 */
  return SH_initHandle(&w->base, h, base, flags) ? ws_parse(w, flags) : 0;
}
static s32 __thiscall WS_initCallbacks(WaveStream *w, XlReadFn rd, u32 rc, XlSeekFn sk, u32 sc, s32 flags) {   /* 900046b0 */
  return SH_initCallbacks(&w->base, rd, rc, sk, sc, flags) ? ws_parse(w, flags) : 0;
}
static s32 __thiscall WS_zero2(WaveStream *w, u32 a, void *P32 *b) { return 0; }      /* 900048d0 / 900048e0 */
static s32 __thiscall WS_seekFrame(WaveStream *w, s32 f) {                         /* 900048f0 */
  StreamHandler *s = &w->base;
  if ((u32)f >= s->frame_limit) return 0;
  s->wr = s->rd;
  u32 at = w->frame_bytes * f + w->data_start + s->file_base;
  SH_seek(s, (s32)(at & 0xfffff800) - s->file_base);
  if (at & 0x7ff) SH_buffered_read(s, at & 0x7ff);
  s->frame = f;
  return 1;
}
static s32 __thiscall WS_zero1(WaveStream *w, void *P32 *out) { return 0; }           /* 90004970 / 900049d0 */
static s32 __thiscall WS_readNextAudioFrame(WaveStream *w, void *P32 *out) {          /* 90004980 */
  StreamHandler *s = &w->base;
  if (!(s->flags & 4) || s->frame >= s->frame_limit) return 0;
  void *p = SH_buffered_read(s, w->frame_bytes);
  if (!p) return 0;
  s->frame++;
  if (out) *out = p;
  return w->frame_bytes;
}
static s32 __thiscall WS_getStartFrame(WaveStream *w, s32 b, s32 *out) {          /* 900049e0 */
  if (b) return 0;
  if (out) *out = 0;
  return 1;
}

/* abstract slots of the base vtable: a bare ret, as in XANLIB (90002fb8) */
__attribute__((naked)) static void sh_pure(void) { __asm__("ret"); }

VTBL32(g_ShVtbl, 14) = {                                                 /* 90008038 */
  SH_deleting_dtor, SH_reset, SH_initCallbacks, SH_initHandle, SH_initFile, SH_setLanguage,
  sh_pure, sh_pure, sh_pure, sh_pure, sh_pure, sh_pure, sh_pure, 0};
VTBL32(g_WsVtbl, 14) = {                                                 /* 90008070 */
  WS_deleting_dtor, WS_reset, WS_initCallbacks, WS_initHandle, WS_initFile, SH_setLanguage,
  WS_zero2, WS_zero2, WS_seekFrame, WS_zero1, WS_readNextAudioFrame, WS_zero1, WS_getStartFrame, 0};


/* ---- WAVEPLAYER (90006790-90006f70): plays a stream into a looping
   DirectSound buffer of two halves (`half` bytes each, 1/4 s). Decoded
   audio goes through a ring of 4 x avg bytes; play() fills the half the
   play cursor just left until the stream ends. The subclass hook in slot 0
   runs before each fill (0 stops playback). */
typedef struct WavePlayer {
  void *P32 *P32 vtable;
  s32 frames_left;           /* 0x04 samples still to play */
  StreamHandler *P32 stream;     /* 0x08 */
  WaveFmt fmt;               /* 0x0c output format (from the primary buffer) */
  u16 cb_size, pad1e;        /* 0x1c */
  PcmDecoder *P32 decoder;       /* 0x20 */
  void *P32 dsbuffer;            /* 0x24 IDirectSoundBuffer */
  u32 half;                  /* 0x28 bytes per half buffer */
  u8 *P32 ring;                  /* 0x2c */
  u8 *P32 ring_rd, *P32 ring_wr;     /* 0x30 */
  u32 ring_size;             /* 0x38 */
  void *P32 lock;                /* 0x3c CRITICAL_SECTION *, may be 0 */
  s32 block;                 /* 0x40 bytes per decoded frame (0 = not known yet) */
  s32 busy;                  /* 0x44 */
  u8 pad48[0x14];
  s32 error;                 /* 0x5c 1 bad args, 2 no memory, 3 no buffer, 4 no decoder, 5 lock failed */
} WavePlayer;
SIZE_CHECK(WavePlayer, 0x60);
OFFSET_CHECK(WavePlayer, lock, 0x3c);

static u32 *g_wtr;
typedef s32(__thiscall *WpUpdateFn)(WavePlayer *, u32);
typedef void(__thiscall *WpResetFn)(WavePlayer *);
typedef s32(__stdcall *DsbGetFormatFn)(void *, WaveFmt *, u32, u32 *);
typedef s32(__stdcall *DsCreateFn)(void *, void *, void *P32 *, void *);
typedef s32(__stdcall *DsbReleaseFn)(void *);
typedef s32(__stdcall *DsbPosFn)(void *, u32 *, u32 *);
typedef s32(__stdcall *DsbLockFn)(void *, u32, u32, u8 *P32 *, u32 *, u8 *P32 *, u32 *, u32);
typedef s32(__stdcall *DsbUnlockFn)(void *, u8 *, u32, u8 *, u32);
typedef s32(__stdcall *DsbPlayFn)(void *, u32, u32, u32);
typedef s32(__stdcall *DsbSetPosFn)(void *, u32);
#define DSB(o, off, type) ((type)((*(void *P32 *P32 *)(o))[(off) / 4]))

void *__cdecl WP_new(u32 n) { return LocalAlloc(0, n); }                         /* 900067f0 */
void __cdecl WP_delete(void *p) { LocalFree(p); }                                /* 90006800 */
static s32 __thiscall WP_update(WavePlayer *w, u32 t) { return 1; }              /* 90006e70 */
VTBL32_EXTERN(g_WpVtbl, 6);

WavePlayer *__thiscall WP_ctor(WavePlayer *w) {                                  /* 90006820 */
  w->vtable = (void *P32 *)g_WpVtbl;
  mem_set((u8 *)w + 4, 0, 0x5c);
  return w;
}
void __thiscall WP_reset(WavePlayer *w) {                                        /* 90006840 */
  if (w->dsbuffer) DSB(w->dsbuffer, 0x08, DsbReleaseFn)(w->dsbuffer);
  if (w->decoder) DestroyPCMDecoder(w->decoder);
  if (w->ring) VirtualFree(w->ring, 0, 0x8000);
  mem_set((u8 *)w + 4, 0, 0x5c);
}
void __thiscall WP_dtor(WavePlayer *w) {                                         /* 90006810 */
  w->vtable = (void *P32 *)g_WpVtbl;
  WP_reset(w);
}
static WavePlayer *__thiscall WP_deleting_dtor(WavePlayer *w, u32 f) {           /* 90006f70 */
  WP_dtor(w);
  if (f & 1) WP_delete(w);
  return w;
}
static void ring_clear(WavePlayer *w) { w->ring_wr = w->ring_rd = w->ring; }   /* 90006f60 */
static u32 ring_used(WavePlayer *w) {                                            /* 90006e80 */
  return w->ring_rd > w->ring_wr ? (u32)(w->ring_wr - w->ring_rd) + w->ring_size : (u32)(w->ring_wr - w->ring_rd);
}
static s32 ring_reserve(WavePlayer *w, u8 **out, s32 n) {                        /* 90006ea0 */
  if (n > (s32)(w->ring_size - ring_used(w)) - 1) return 0;
  s32 tail = (s32)w->ring_size - (s32)(u32)w->ring_wr + (s32)(u32)w->ring;
  if (tail == 0) { tail = w->ring_size; w->ring_wr = w->ring; }
  if (n > tail) return 0;
  *out = w->ring_wr;
  w->ring_wr += n;
  return n;
}
static s32 ring_take(WavePlayer *w, u8 **out, s32 n) {                           /* 90006f00 */
  if ((s32)ring_used(w) <= n) n = ring_used(w);
  if (n <= 0) return 0;
  s32 t = (s32)w->ring_size - (s32)(u32)w->ring_rd + (s32)(u32)w->ring;
  if (t >= n) t = n;
  if (t == 0) { t = n; w->ring_rd = w->ring; }
  *out = w->ring_rd;
  w->ring_rd += t;
  return t;
}
static u32 play_half(WavePlayer *w) {                                            /* 90006ab0 */
  u32 play, write;
  DSB(w->dsbuffer, 0x10, DsbPosFn)(w->dsbuffer, &play, &write);
  return play >= w->half;
}
static void silence(WavePlayer *w, u8 *p, u32 n) { mem_set(p, w->fmt.bits < 16 ? 0x80 : 0, n); }

s32 __thiscall WP_init(WavePlayer *w, void *ds, void *primary, StreamHandler *st, u32 flags) {   /* 90006890 */
  WpResetFn reset = (WpResetFn)w->vtable[3];
  reset(w);
  w->stream = st;
  if (!st || !ds || !primary || !(st->flags & 4)) { reset(w); w->error = 1; return 0; }
  struct { u32 size, flags, bytes, reserved; WaveFmt *P32 fmt; } desc = {0, 0, 0, 0, 0};
  DSB(primary, 0x14, DsbGetFormatFn)(primary, &w->fmt, 0x12, 0);
  w->fmt.rate = st->snd_rate;
  if (st->snd_format == 1) {
    w->fmt.channels = st->snd_channels;
    w->fmt.bits = st->snd_bits;
    w->fmt.align = st->snd_block_align;
  }
  desc.size = 0x14;
  desc.fmt = &w->fmt;
  w->fmt.avg = (u32)w->fmt.align * w->fmt.rate;
  w->half = w->fmt.avg >> 2;
  desc.flags = flags;
  desc.bytes = w->half * 2;
  if (DSB(ds, 0x0c, DsCreateFn)(ds, &desc, &w->dsbuffer, 0)) { reset(w); w->error = 3; return 0; }
  w->ring_size = w->fmt.avg << 2;
  w->ring = VirtualAlloc(0, w->ring_size, 0x1000, 4);
  if (!w->ring) { reset(w); w->error = 2; return 0; }
  ring_clear(w);
  w->decoder = CreatePCMDecoder((const WaveFmt *)&w->stream->snd_format, &w->fmt);
  if (!w->decoder && w->stream->snd_format != 1) { reset(w); w->error = 4; return 0; }
  return 1;
}

static s32 wp_fill(WavePlayer *w, u32 h);
static s32 wp_decode(WavePlayer *w, u32 h) {                                     /* 90006cd0 */
  for (;;) {
    if (!(h & 0x80) && (s32)ring_used(w) >= (s32)w->half && play_half(w) == h) {
      h = (h + 1) & 1;
      if (!wp_fill(w, h)) return 0;
    }
    u8 *dst, *P32 src;   /* (src: the stream writes 4 bytes) */
    s32 n = w->block ? w->block : (s32)(w->ring_size >> 1);
    if (!ring_reserve(w, &dst, n)) return 1;
    StreamHandler *st = w->stream;
    if (st->flags & 2) VCALL(st, 9, ShFrameFn)(st, (void *P32 *)&src);
    s32 r = VCALL(w->stream, 10, ShFrameFn)(w->stream, (void *P32 *)&src);
    if (!r) {
      if (w->block) silence(w, dst, w->block);
      else w->ring_wr = dst;
      if (w->stream->frame_limit > w->stream->frame) return 0;
      w->frames_left = 0;
      return 1;
    }
    w->stream->released = src + r;
    if (w->decoder && w->stream->snd_format != 1) r = DecompressPCMData(w->decoder, src, r, dst);
    else mem_cpy(dst, src, r);
    if (!w->block) { w->block = r; w->ring_wr = dst + r; }
  }
}

static s32 wp_fill(WavePlayer *w, u32 h) {                                       /* 90006ae0 */
  s32 result = 1;
  StreamHandler *st = w->stream;
  u32 frame0 = st->frame;
  u32 *pframe = &st->frame;
  if (!((WpUpdateFn)w->vtable[0])(w, 0)) return 0;
  u8 *P32 p1, *P32 p2; u32 n1, n2;
  if (DSB(w->dsbuffer, 0x2c, DsbLockFn)(w->dsbuffer, 0, w->half * 2, &p1, &n1, &p2, &n2, 0)) { w->error = 5; return 0; }
  if (w->half < n1) n1 = w->half;
  u32 odd = h & 1;
  if (odd) p1 += w->half;
  u32 done = 0;
  if (n1) {
    do {
      u8 *src;
      s32 r = ring_take(w, &src, n1 - done);
      if (!r) break;
      mem_cpy(p1 + done, src, r);
      done += r;
    } while (done < n1);
  }
  if (n1 - done) {
    silence(w, p1 + done, n1 - done);
    if (w->frames_left <= 0) result = 0;
  }
  w->frames_left -= (s32)w->half / (s32)w->fmt.align;
  if (w->frames_left < 0) w->frames_left = 0;
  if (odd) p1 -= w->half;
  DSB(w->dsbuffer, 0x4c, DsbUnlockFn)(w->dsbuffer, p1, n1 * 2, p2, 0);
  if (st->frame_limit > frame0 && (*pframe != frame0 || w->stream != st)) ring_clear(w);
  if (!w->busy && w->frames_left > 0 && ring_used(w) < w->ring_size >> 1) {
    w->busy = 1;
    if (w->lock) EnterCriticalSection(w->lock);
    result = wp_decode(w, h);
    if (w->lock) LeaveCriticalSection(w->lock);
    w->busy = 0;
  }
  return result;
}

s32 __thiscall WP_play(WavePlayer *w, s32 n) {                                   /* 90006a00 */
  w->error = 0;
  if (n <= 0) return 1;
  w->frames_left = n;
  w->block = 0;
  ring_clear(w);
  s32 h = 0, fills = 2;
  if (wp_fill(w, 0x80) && wp_fill(w, 0x81)) {
    DSB(w->dsbuffer, 0x30, DsbPlayFn)(w->dsbuffer, 0, 0, 1);
    for (;;) {
      do Sleep(10); while ((s32)play_half(w) == h);
      h = wp_fill(w, h);
      fills++;
      if (!h) break;
      h = play_half(w);
    }
  }
  if (w->dsbuffer) {
    DSB(w->dsbuffer, 0x48, DsbReleaseFn)(w->dsbuffer);          /* Stop */
    DSB(w->dsbuffer, 0x34, DsbSetPosFn)(w->dsbuffer, 0);
  }
  if (!g_wtr)                            /* not in the self-test */
    log_fmt("waveplayer: %u of %u frames, %d fills, error %d, left %d\n", w->stream->frame,
            w->stream->frame_limit, fills, w->error, w->frames_left);
  return h;
}

VTBL32(g_WpVtbl, 6) = {WP_update, WP_deleting_dtor, WP_init, WP_reset, WP_play, 0};   /* 90008148 */

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- tests: the same blocks through XANLIB's exports and the port */
static TreeFile g_tre;
static FileBase g_wf;
typedef PcmDecoder *(__cdecl *CreateFn)(const WaveFmt *, const WaveFmt *);
typedef s32(__cdecl *DecompFn)(PcmDecoder *, const u8 *, s32, u8 *);
typedef BOOL(__cdecl *DestroyFn)(PcmDecoder *);

static int wav_test(const char *arc, const char *name, int *blocks) {
  int bad = 0;
  HMODULE xl = LoadLibraryA("XanLib.dll");
  CreateFn o_create = (CreateFn)GetProcAddress(xl, "CreatePCMDecoder");
  DecompFn o_dec = (DecompFn)GetProcAddress(xl, "DecompressPCMData");
  DestroyFn o_destroy = (DestroyFn)GetProcAddress(xl, "DestroyPCMDecoder");
  if (!o_create || !o_dec || !o_destroy) { log_str("  XanLib exports missing\n"); return 1; }
  TreeFile_ctor_orig(&g_tre);
  if (TreeFile_Open(&g_tre, arc) != 1) { log_fmt("  %s: open failed\n", arc); bad = 1; goto out; }
  mem_set(&g_wf, 0, sizeof g_wf);
  str_ncpy(g_wf.name, name, 80);
  g_wf.mode = 1;
  if (TreeFile_OpenChild(&g_tre, &g_wf) != 1) { log_fmt("  %s: not in %s\n", name, arc); bad = 1; goto close_tree; }
  WaveFmt src = {0};
  u32 data = 0, len = 0, hdr[3];
  File_Read(&g_wf, hdr, 12);
  while (g_wf.pos + 8 <= g_wf.size) {
    u32 ck[2]; File_Read(&g_wf, ck, 8);
    if (ck[0] == 0x20746d66) File_Read(&g_wf, &src, 16);
    if (ck[0] == 0x61746164) { data = g_wf.pos; len = ck[1]; break; }
    File_Seek(&g_wf, g_wf.pos - (ck[0] == 0x20746d66 ? 16 : 0) + ((ck[1] + 1) & ~1u));
  }
  if (src.tag == 0x594a && src.align < 5) {                 /* as the WAV streamer fixes it */
    src.align = (u16)((src.rate / 15 + 1) * src.channels);
    src.avg = src.align * 15;
  }
  u32 blk = src.align;   /* the larger (stereo) block */
  u8 *in = VirtualAlloc(0, blk + 16, 0x1000, 4), *oa = VirtualAlloc(0, blk * 4 + 64, 0x1000, 4),
     *ob = VirtualAlloc(0, blk * 4 + 64, 0x1000, 4);
  WaveFmt stereo = src;
  for (int v = 0; v < 16; v++) {
    src = stereo;
    if (v & 8) {                                            /* the same bytes read as mono */
      src.channels = 1; src.align = (u16)(src.rate / 15 + 1); src.avg = src.align * 15;
    }
    blk = src.align;
    WaveFmt dst = {1, (u16)(1 + (v & 1)), src.rate, 0, 0, (u16)(v & 2 ? 16 : 8)};
    dst.align = (u16)((dst.bits >> 3) << (dst.channels >> 1));
    dst.avg = dst.rate * dst.align;
    if (v & 4) { dst.avg++; }                               /* invalid: both must refuse */
    PcmDecoder *da = o_create(&src, &dst), *db = CreatePCMDecoder(&src, &dst);
    if (!da != !db) { if (bad++ < 5) log_fmt("  %s variant %d: create %x/%x\n", name, v, (u32)da, (u32)db); }
    if (!da || !db) { if (da) o_destroy(da); if (db) DestroyPCMDecoder(db); continue; }
    File_Seek(&g_wf, data);
    for (u32 off = 0; off + stereo.align <= len; off += stereo.align) {
      File_Read(&g_wf, in, stereo.align);
      s32 n = blk - (off / blk) % 3 * ((off / blk) % 7 == 0);   /* a few short blocks too */
      mem_set(oa, 0xcc, blk * 4 + 64); mem_set(ob, 0xcc, blk * 4 + 64);
      s32 ra = o_dec(da, in, n, oa), rb = DecompressPCMData(db, in, n, ob);
      int m = ra != rb;
      for (s32 k = 0; !m && k < ra; k++) m = oa[k] != ob[k];
      if (m && bad++ < 5) log_fmt("  %s variant %d block %u: %d/%d bytes differ\n", name, v, off / blk, ra, rb);
      (*blocks)++;
    }
    o_destroy(da); DestroyPCMDecoder(db);
  }
  log_fmt("  %s: fmt %x ch %d rate %d align %d, %d data bytes\n", name, stereo.tag, stereo.channels, stereo.rate, stereo.align, len);
  VirtualFree(in, 0, 0x8000); VirtualFree(oa, 0, 0x8000); VirtualFree(ob, 0, 0x8000);
  File_Close(&g_wf);
close_tree:
  File_Close(&g_tre.file);
out:
  for (int k = 0; k < 8; k++) MemBlock_dtor_orig(&g_tre.children[k]);
  for (int k = 0; k < 8; k++) if (g_TreeFiles[k] == &g_tre) g_TreeFiles[k] = 0;
  return bad;
}

static int t_pcm(void) {
  static const char *const list[] = {"..\\..\\DATA\\MOVIES\\CREDITS.WAV", "..\\..\\DATA\\SOUND\\BRIDGE.WAV",
                                     "..\\..\\DATA\\SOUND\\LIFT.WAV"};
  int bad = 0, blocks = 0;
  for (int i = 0; i < 3; i++) bad += wav_test("CD1MUSIC.TRE", list[i], &blocks);
  log_fmt("  %d blocks decoded\n", blocks);
  return bad;
}


/* WAV stream side by side: XANLIB's __WAVESTREAMHANDLER and the port's on
   the same file, through callbacks (flags 0 and 1) and through a file
   handle on the archive. Frames are read with random seeks and releases;
   every call's result, the frame data and the whole object (ring pointers
   as offsets) must match. */
typedef void *(__cdecl *XNewFn)(u32);
typedef StreamHandler *(__thiscall *XCtorFn)(StreamHandler *);
typedef s32(__thiscall *ShInitCbFn)(StreamHandler *, XlReadFn, u32, XlSeekFn, u32, s32);
typedef s32(__thiscall *ShInitHFn)(StreamHandler *, u32, s32, s32);
typedef void *(__thiscall *ShDelFn)(StreamHandler *, u32);
static FileBase g_wf2;

static int ws_same(WaveStream *a, WaveStream *b, int use_handle) {
  u32 *x = (u32 *)a, *y = (u32 *)b;
  for (int i = 1; i < 0xb0 / 4; i++) {
    u32 o = i * 4, va = x[i], vb = y[i];
    if (o == 0x68 && use_handle) continue;                 /* separate handles */
    if (o == 0x70 || o == 0x78) continue;                  /* separate FileBases */
    if (o == 0x8c) { if (!va != !vb) return o; continue; }
    if (o >= 0x90 && o <= 0x9c) { va -= x[0x8c / 4]; vb -= y[0x8c / 4]; }
    if (va != vb) return o;
  }
  return 0;
}

static int ws_run(const char *name, int mode, int *frames) {
  HMODULE xl = LoadLibraryA("XanLib.dll");
  XNewFn x_new = (XNewFn)GetProcAddress(xl, "??2__STREAMHANDLER@@SAPAXI@Z");
  XCtorFn x_ctor = (XCtorFn)GetProcAddress(xl, "??0__WAVESTREAMHANDLER@@QAE@XZ");
  if (!x_new || !x_ctor) { log_str("  XanLib exports missing\n"); return 1; }
  int bad = 0;
  mem_set(&g_wf, 0, sizeof g_wf); str_ncpy(g_wf.name, name, 80); g_wf.mode = 1;
  mem_set(&g_wf2, 0, sizeof g_wf2); str_ncpy(g_wf2.name, name, 80); g_wf2.mode = 1;
  if (TreeFile_OpenChild(&g_tre, &g_wf) != 1 || TreeFile_OpenChild(&g_tre, &g_wf2) != 1) { log_fmt("  %s missing\n", name); return 1; }
  WaveStream *a = (WaveStream *)x_ctor(x_new(0xb0)), *b = WS_ctor(SH_new(0xb0));
  HANDLE ha = 0, hb = 0;
  s32 ra, rb, flags = mode & 1;
  if (mode & 2) {
    ha = CreateFileA("CD1MUSIC.TRE", 0x80000000, 1, 0, 3, 0, 0);
    hb = CreateFileA("CD1MUSIC.TRE", 0x80000000, 1, 0, 3, 0, 0);
    ra = VCALL(&a->base, 3, ShInitHFn)(&a->base, (u32)ha, g_wf.base_offset, flags);
    rb = VCALL(&b->base, 3, ShInitHFn)(&b->base, (u32)hb, g_wf.base_offset, flags);
  } else {
    ra = VCALL(&a->base, 2, ShInitCbFn)(&a->base, (XlReadFn)0x0041c1c0, (u32)&g_wf, (XlSeekFn)0x0041c1e0, (u32)&g_wf, flags);
    rb = VCALL(&b->base, 2, ShInitCbFn)(&b->base, (XlReadFn)0x0041c1c0, (u32)&g_wf2, (XlSeekFn)0x0041c1e0, (u32)&g_wf2, flags);
  }
  int d = ws_same(a, b, mode & 2);
  if (ra != rb || d) { log_fmt("  %s mode %d: init %d/%d, field %x\n", name, mode, ra, rb, d); bad++; goto done; }
  u32 r = 0x1234 + mode;
  for (int step = 0; step < 4000 && !bad; step++) {
    r = r * 1103515245 + 12345;
    if ((r >> 16) % 61 == 0) {                              /* seek, sometimes past the end */
      s32 f = (s32)((r >> 8) % (a->base.frame_limit + 3));
      ra = VCALL(&a->base, 8, ShIntFn)(&a->base, f); rb = VCALL(&b->base, 8, ShIntFn)(&b->base, f);
    } else {
      void *pa = 0, *pb = 0;
      ra = VCALL(&a->base, 10, ShFrameFn)(&a->base, &pa); rb = VCALL(&b->base, 10, ShFrameFn)(&b->base, &pb);
      if (ra == rb && ra > 0) {
        if ((u8 *)pa - a->base.buffer != (u8 *)pb - b->base.buffer) d = 1;
        for (s32 k = 0; !d && k < ra; k++) d = ((u8 *)pa)[k] != ((u8 *)pb)[k];
        if ((r >> 20) & 1) { a->base.released = (u8 *)pa + ra; b->base.released = (u8 *)pb + rb; }
        (*frames)++;
      }
    }
    if (ra != rb || d || (d = ws_same(a, b, mode & 2)))
      if (bad++ < 3) log_fmt("  %s mode %d step %d: %d/%d, field %x\n", name, mode, step, ra, rb, d);
  }
done:
  VCALL(&a->base, 0, ShDelFn)(&a->base, 1);
  VCALL(&b->base, 0, ShDelFn)(&b->base, 1);
  if (ha) CloseHandle(ha);
  if (hb) CloseHandle(hb);
  File_Close(&g_wf); File_Close(&g_wf2);
  return bad;
}

static int t_wavestream(void) {
  static const char *const list[] = {"..\\..\\DATA\\MOVIES\\CREDITS.WAV", "..\\..\\DATA\\SOUND\\BRIDGE.WAV",
                                     "..\\..\\DATA\\SOUND\\LIFT.WAV"};
  int bad = 0, frames = 0;
  TreeFile_ctor_orig(&g_tre);
  if (TreeFile_Open(&g_tre, "CD1MUSIC.TRE") != 1) { log_str("  CD1MUSIC.TRE: open failed\n"); return 1; }
  for (int i = 0; i < 3; i++)
    for (int mode = 0; mode < 4; mode++) bad += ws_run(list[i], mode, &frames);
  log_fmt("  %d frames read\n", frames);
  File_Close(&g_tre.file);
  for (int k = 0; k < 8; k++) MemBlock_dtor_orig(&g_tre.children[k]);
  for (int k = 0; k < 8; k++) if (g_TreeFiles[k] == &g_tre) g_TreeFiles[k] = 0;
  return bad;
}


/* WAVEPLAYER side by side: XANLIB's and the port's player each play the
   same file (from their own port WAV stream) into a fake DirectSound whose
   play cursor moves a fixed step per query. Every COM call, the buffer
   contents at each Unlock, the slot-0 hook calls and the results are
   traced and compared. */
#define WTR_MAX 0x20000
static u32 g_wtrn, g_wover;
static void wtr(u32 a, u32 b) { if (g_wtrn + 2 > WTR_MAX) { g_wover = 1; return; } g_wtr[g_wtrn++] = a; g_wtr[g_wtrn++] = b; }
static u32 fnv(const u8 *p, u32 n) { u32 h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }
typedef struct { void *P32 *P32 vt; u32 size, play, step; u8 *P32 mem; WaveFmt out; } FDsb;
static FDsb g_fdsb, g_fprim;
static void *g_fds_vt[4], *g_fdsb_vt[20];
static struct { void *P32 *P32 vt; } g_fds = {g_fds_vt};
static s32 __stdcall w_release(FDsb *b) { wtr(0xd5000008, b == &g_fdsb); return 0; }
static s32 __stdcall w_getpos(FDsb *b, u32 *p, u32 *w) {
  b->play = (b->play + b->step) % b->size;
  wtr(0xd5000010, b->play);
  if (p) *p = b->play;
  if (w) *w = (b->play + 0x100) % b->size;
  return 0;
}
static s32 __stdcall w_getformat(FDsb *b, WaveFmt *f, u32 n, u32 *w) {
  wtr(0xd5000014, n);
  u8 x[18] = {0}; mem_cpy(x, &b->out, 16); x[16] = 0x5a;   /* cbSize garbage, kept by both */
  mem_cpy(f, x, n < 18 ? n : 18);
  return 0;
}
static s32 __stdcall w_lock(FDsb *b, u32 o, u32 n, u8 **p1, u32 *n1, u8 **p2, u32 *n2, u32 fl) {
  wtr(0xd500002c, o); wtr(n, fl);
  *p1 = b->mem; *n1 = n; *p2 = 0; *n2 = 0;
  return 0;
}
static s32 __stdcall w_unlock(FDsb *b, u8 *p1, u32 n1, u8 *p2, u32 n2) {
  wtr(0xd500004c, n1 | n2 << 24); wtr((u32)(p1 - b->mem), fnv(b->mem, b->size));
  return 0;
}
static s32 __stdcall w_play(FDsb *b, u32 r1, u32 r2, u32 f) { wtr(0xd5000030, r1 | r2 | f << 16); return 0; }
static s32 __stdcall w_setpos(FDsb *b, u32 p) { b->play = p; wtr(0xd5000034, p); return 0; }
static s32 __stdcall w_stop(FDsb *b) { wtr(0xd5000048, 0); return 0; }
static s32 __stdcall w_setvol(FDsb *b, s32 v) { wtr(0xd500003c, v); return 0; }
static s32 __stdcall w_create(void *ds, u32 *d, void ***out, void *u) {
  WaveFmt *f = (WaveFmt *)d[4];
  wtr(0xd500000c, d[0] | d[1] << 8); wtr(d[2], d[3]);
  wtr(f->tag | f->channels << 16, f->rate); wtr(f->avg, f->align | f->bits << 16);
  wtr(((u16 *)f)[8], 0);
  g_fdsb.size = d[2]; g_fdsb.play = 0;
  mem_set(g_fdsb.mem, 0x33, 0x20000);
  *out = (void *P32 *)&g_fdsb;
  return 0;
}
static s32 g_stop_after, g_updates;
static s32 __thiscall w_update(WavePlayer *w, u32 t) {
  g_updates++;
  wtr(0xd0000000 | t, w->frames_left);
  return !(g_stop_after && g_updates >= g_stop_after);
}

typedef WavePlayer *(__thiscall *WpCtorFn)(WavePlayer *);
typedef s32(__thiscall *WpInitFn)(WavePlayer *, void *, void *, StreamHandler *, u32);
typedef s32(__thiscall *WpPlayFn)(WavePlayer *, s32);
typedef void(__thiscall *WpDtorFn)(WavePlayer *);

static void wp_play_once(int side, const char *name, int bits, int ch, s32 n, s32 stop) {
  static WpCtorFn x_ctor; static WpInitFn x_init; static WpPlayFn x_play; static WpDtorFn x_dtor;
  if (!x_ctor) {
    HMODULE xl = LoadLibraryA("XanLib.dll");
    x_ctor = (WpCtorFn)GetProcAddress(xl, "??0WAVEPLAYER@@QAE@XZ");
    x_init = (WpInitFn)GetProcAddress(xl, "?init@WAVEPLAYER@@UAEHPAX0PAV__STREAMHANDLER@@K@Z");
    x_play = (WpPlayFn)GetProcAddress(xl, "?play@WAVEPLAYER@@UAEHJ@Z");
    x_dtor = (WpDtorFn)GetProcAddress(xl, "??1WAVEPLAYER@@UAE@XZ");
  }
  static u8 obj[0x60];
  static void *vt[6];
  mem_set(&g_wf, 0, sizeof g_wf); str_ncpy(g_wf.name, name, 80); g_wf.mode = 1;
  if (TreeFile_OpenChild(&g_tre, &g_wf) != 1) { wtr(0xbad, 0); return; }
  WaveStream *st = WS_ctor(SH_new(0xb0));
  VCALL(&st->base, 2, ShInitCbFn)(&st->base, (XlReadFn)0x0041c1c0, (u32)&g_wf, (XlSeekFn)0x0041c1e0, (u32)&g_wf, 0);
  g_fprim.out = (WaveFmt){1, (u16)ch, 22050, 0, 0, (u16)bits};
  g_fprim.out.align = (u16)(bits / 8 * ch); g_fprim.out.avg = 22050 * g_fprim.out.align;
  WavePlayer *w = (WavePlayer *)obj;
  if (side == 0) x_ctor(w); else WP_ctor(w);
  for (int i = 0; i < 5; i++) vt[i] = w->vtable[i];
  vt[0] = (void *)w_update;
  w->vtable = vt;
  g_updates = 0; g_stop_after = stop;
  g_fdsb.step = 0;
  s32 r = side == 0 ? x_init(w, &g_fds, &g_fprim, &st->base, 0x80) : WP_init(w, &g_fds, &g_fprim, &st->base, 0x80);
  wtr(0xe1000000 | r, w->error);
  g_fdsb.step = w->half / 2 + 7;
  if (r) {
    r = side == 0 ? x_play(w, n) : WP_play(w, n);
    wtr(0xe2000000 | r, w->error); wtr(w->frames_left, w->block);
    wtr(st->base.frame, w->half);
  }
  if (side == 0) x_dtor(w); else WP_dtor(w);
  VCALL(&st->base, 0, ShDelFn)(&st->base, 1);
  File_Close(&g_wf);
}

static int t_waveplayer(void) {
  static const struct { const char *P32 name; int bits, ch; s32 n, stop; } runs[] = {
    {"..\\..\\DATA\\SOUND\\BRIDGE.WAV", 16, 2, 0x7fffffff, 0},
    {"..\\..\\DATA\\SOUND\\LIFT.WAV", 8, 1, 0x7fffffff, 0},
    {"..\\..\\DATA\\MOVIES\\CREDITS.WAV", 16, 2, 150000, 0},
    {"..\\..\\DATA\\MOVIES\\CREDITS.WAV", 8, 2, 0x7fffffff, 25},
    {0}};
  u32 *tr[2];
  tr[0] = VirtualAlloc(0, WTR_MAX * 4, 0x1000, 4); tr[1] = VirtualAlloc(0, WTR_MAX * 4, 0x1000, 4);
  g_fdsb.mem = VirtualAlloc(0, 0x20000, 0x1000, 4);
  g_fds_vt[3] = (void *)w_create;
  g_fdsb_vt[2] = (void *)w_release; g_fdsb_vt[4] = (void *)w_getpos; g_fdsb_vt[5] = (void *)w_getformat;
  g_fdsb_vt[11] = (void *)w_lock; g_fdsb_vt[12] = (void *)w_play; g_fdsb_vt[13] = (void *)w_setpos;
  g_fdsb_vt[15] = (void *)w_setvol; g_fdsb_vt[18] = (void *)w_stop; g_fdsb_vt[19] = (void *)w_unlock;
  g_fdsb.vt = g_fdsb_vt; g_fprim.vt = g_fdsb_vt;
  TreeFile_ctor_orig(&g_tre);
  int bad = 0;
  if (TreeFile_Open(&g_tre, "CD1MUSIC.TRE") != 1) { log_str("  CD1MUSIC.TRE: open failed\n"); return 1; }
  for (int i = 0; runs[i].name; i++) {
    u32 n[2];
    for (int side = 0; side < 2; side++) {
      g_wtr = tr[side]; g_wtrn = 0; g_wover = 0;
      wp_play_once(side, runs[i].name, runs[i].bits, runs[i].ch, runs[i].n, runs[i].stop);
      n[side] = g_wtrn;
    }
    u32 k = 0;
    while (k < n[0] && k < n[1] && tr[0][k] == tr[1][k]) k++;
    int m = n[0] != n[1] || k != n[0] || g_wover;
    log_fmt("  %s %d-bit %d ch: %d trace words%s\n", runs[i].name + 12, runs[i].bits, runs[i].ch, n[0], m ? " DIFFER" : "");
    if (m) { bad++; log_fmt("    first difference at word %d: %x/%x (%d/%d words)\n", k, tr[0][k], tr[1][k], n[0], n[1]); }
  }
  File_Close(&g_tre.file);
  for (int k = 0; k < 8; k++) MemBlock_dtor_orig(&g_tre.children[k]);
  for (int k = 0; k < 8; k++) if (g_TreeFiles[k] == &g_tre) g_TreeFiles[k] = 0;
  VirtualFree(tr[0], 0, 0x8000); VirtualFree(tr[1], 0, 0x8000); VirtualFree(g_fdsb.mem, 0, 0x8000);
  g_wtr = 0;
  return bad;
}

/* ---- the game's XANLIB import slots */
typedef struct { u32 slot; void *P32 port; const char *P32 export; } XlSlot;
static const XlSlot k_slots[] = {
  {0x004b54b0, SH_setLanguage, "?setLanguage@__STREAMHANDLER@@UAEHJ@Z"},
  {0x004b54b4, SH_dtor, "??1__STREAMHANDLER@@UAE@XZ"},
  {0x004b54c0, SH_seek, "?seek@__STREAMHANDLER@@IAEJJ@Z"},
  {0x004b54c4, SH_initFile, "?initStreamer@__STREAMHANDLER@@UAEHPBDJ@Z"},
  {0x004b54c8, SH_initHandle, "?initStreamer@__STREAMHANDLER@@UAEHIJJ@Z"},
  {0x004b54cc, SH_initCallbacks, "?initStreamer@__STREAMHANDLER@@UAEHP6AJIPAXI@ZIP6AJII@ZIJ@Z"},
  {0x004b54d0, SH_flush_buffer, "?flush_buffer@__STREAMHANDLER@@IAEXXZ"},
  {0x004b54d4, SH_read, "?read@__STREAMHANDLER@@IAEJPAXI@Z"},
  {0x004b54d8, SH_read_long, "?read_long@__STREAMHANDLER@@IAEJXZ"},
  {0x004b54dc, SH_buffered_read, "?buffered_read@__STREAMHANDLER@@IAEPAXJ@Z"},
  {0x004b54e0, SH_delete, "??3__STREAMHANDLER@@SAXPAX@Z"},
  {0x004b54e4, SH_ctor, "??0__STREAMHANDLER@@QAE@XZ"},
  {0x004b54f4, SH_read_ahead, "?read_ahead@__STREAMHANDLER@@IAEJXZ"},
  {0x004b54f8, SH_new, "??2__STREAMHANDLER@@SAPAXI@Z"},
  {0x004b5500, SH_reset, "?reset@__STREAMHANDLER@@UAEXXZ"},
  {0x004b5504, WS_ctor, "??0__WAVESTREAMHANDLER@@QAE@XZ"},
  {0, 0, 0}};

/* point the slots at XANLIB (0) or the port (1) */
static void xl_side(int port) {
  static void *orig[32];
  static int ready;
  DWORD old;
  if (!ready) {
    HMODULE xl = LoadLibraryA("XanLib.dll");
    for (int i = 0; k_slots[i].slot; i++) orig[i] = (void *)GetProcAddress(xl, k_slots[i].export);
    ready = 1;
  }
  VirtualProtect((void *)0x004b54b0, 0x58, PAGE_READWRITE, &old);
  for (int i = 0; k_slots[i].slot; i++) *(void *P32 *)k_slots[i].slot = port ? k_slots[i].port : orig[i];
  VirtualProtect((void *)0x004b54b0, 0x58, old, &old);
}

int sig_base_test(void (*side)(int));
static int t_sigbase(void) {
  int bad = sig_base_test(xl_side);
  xl_side(0);
  return bad;
}

const Test xanlib_tests[] = {{"0x594a WAV decoder (music, all 8 variants)", t_pcm},
  {"WAV stream (XANLIB vs port, callbacks and handle)", t_wavestream},
  {"stream base under the movie streamer (XANLIB vs port)", t_sigbase},
  {"WAVEPLAYER (XANLIB vs port, fake DirectSound)", t_waveplayer}, {0}};
#else
const Test xanlib_tests[] = {{0}};
#endif

const Hook xanlib_hooks[] = {      /* import slots: the installer writes the pointer */
  {0x004b54b0, SH_setLanguage, "XL_setLanguage"}, {0x004b54b4, SH_dtor, "XL_dtor"},
  {0x004b54c0, SH_seek, "XL_seek"}, {0x004b54c4, SH_initFile, "XL_initFile"},
  {0x004b54c8, SH_initHandle, "XL_initHandle"}, {0x004b54cc, SH_initCallbacks, "XL_initCallbacks"},
  {0x004b54d0, SH_flush_buffer, "XL_flush_buffer"}, {0x004b54d4, SH_read, "XL_read"},
  {0x004b54d8, SH_read_long, "XL_read_long"}, {0x004b54dc, SH_buffered_read, "XL_buffered_read"},
  {0x004b54e0, SH_delete, "XL_delete"}, {0x004b54e4, SH_ctor, "XL_ctor"},
  {0x004b54f4, SH_read_ahead, "XL_read_ahead"}, {0x004b54f8, SH_new, "XL_new"},
  {0x004b5500, SH_reset, "XL_reset"}, {0x004b5504, WS_ctor, "XL_WaveStream_ctor"},
  {0x004b54b8, WP_init, "XL_WavePlayer_init"}, {0x004b54bc, WP_dtor, "XL_WavePlayer_dtor"},
  {0x004b54e8, WP_ctor, "XL_WavePlayer_ctor"}, {0x004b54ec, WP_reset, "XL_WavePlayer_reset"},
  {0x004b54f0, WP_play, "XL_WavePlayer_play"}, {0x004b54fc, WP_delete, "XL_WavePlayer_delete"},
  {0}};
