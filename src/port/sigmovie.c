/* SigMovie (WC3W.EXE 0x4563d0-0x457030): the movie engine. It keeps up to
   8 decoded-chunk frames queued from a SigStreamer, feeds the audio chunks
   through a ring into a looping DirectSound buffer, and presents a frame
   (virtual slot 0, MoviePlayer_PresentFrame in the game) when it is due:
   by the sound play cursor when sound is playing, else by the
   performance counter. */
#include "../movie.h"
#include "../crt.h"

#define g_SigMovieError GLOBAL(0x004a4b04, s32)
#define SIGMOVIE_VTABLE ((const SigMovieVtbl *)0x0049d088)
#define Lib_Free ORIG(0x004563d0, void(__cdecl *)(void *))
/* the CRT's 64-bit helpers (no CRT here) */
#define ll_mul ORIG(0x00490940, s64(__stdcall *)(s64, s64))
#define ll_div ORIG(0x00490890, s64(__stdcall *)(s64, s64))

/* COM calls by vtable offset */
#define COM(obj, off, type) ((type)((*(void *P32 *P32 *)(obj))[(off) / 4]))
typedef s32(__stdcall *DsbPosFn)(void *, u32 *, u32 *);
typedef s32(__stdcall *DsbLockFn)(void *, u32, u32, u8 *P32 *, u32 *, u8 *P32 *, u32 *, u32);
typedef s32(__stdcall *DsbUnlockFn)(void *, u8 *, u32, u8 *, u32);
typedef s32(__stdcall *DsbPlayFn)(void *, u32, u32, u32);
typedef s32(__stdcall *ComFn)(void *);
typedef s32(__stdcall *DsbSetPosFn)(void *, u32);
typedef s32(__stdcall *DsbFormatFn)(void *, void *, u32, u32 *);
typedef s32(__stdcall *DsCreateFn)(void *, void *, void *P32 *P32 *, void *);
#define DSB_Release(b) COM(b, 0x08, ComFn)(b)
#define DSB_GetPos(b, p, w) COM(b, 0x10, DsbPosFn)(b, p, w)
#define DSB_GetFormat(b, f, n, w) COM(b, 0x14, DsbFormatFn)(b, f, n, w)
#define DSB_Lock(b, o, n, p1, n1, p2, n2, f) COM(b, 0x2c, DsbLockFn)(b, o, n, p1, n1, p2, n2, f)
#define DSB_Play(b, r1, r2, f) COM(b, 0x30, DsbPlayFn)(b, r1, r2, f)
#define DSB_SetPos(b, p) COM(b, 0x34, DsbSetPosFn)(b, p)
#define DSB_Stop(b) COM(b, 0x48, ComFn)(b)
#define DSB_Unlock(b, p1, n1, p2, n2) COM(b, 0x4c, DsbUnlockFn)(b, p1, n1, p2, n2)
#define DS_CreateBuffer(d, desc, out) COM(d, 0x0c, DsCreateFn)(d, desc, out, 0)

typedef struct { u16 tag, channels; u32 rate, bytes_per_sec; u16 block_align, bits, extra; } WaveFormat;
typedef struct { u32 size, flags, bytes, reserved; WaveFormat *P32 format; } DsBufferDesc;

static void zero_state(SigMovie *m) { u32 *p = (u32 *)m + 1; for (int i = 0; i < 0x3a; i++) p[i] = 0; }

/* 00456410 / 004563e0 / 004563f0 */
SigMovie *__fastcall SigMovie_ctor(SigMovie *m) {
  m->vtable = SIGMOVIE_VTABLE;
  g_SigMovieError = 0;
  zero_state(m);
  return m;
}

void __fastcall SigMovie_Release(SigMovie *m);
void __fastcall SigMovie_dtor(SigMovie *m) { m->vtable = SIGMOVIE_VTABLE; SigMovie_Release(m); }

SigMovie *__thiscall SigMovie_DeletingDtor(SigMovie *m, u32 flags) {
  SigMovie_dtor(m);
  if (flags & 1) Lib_Free(m);
  return m;
}

/* 00456440 (vtable 3) */
void __fastcall SigMovie_Release(SigMovie *m) {
  if (m->dsbuffer) DSB_Release(m->dsbuffer);
  if (m->silence) VirtualFree(m->silence, 0, 0x8000);
  if (m->ring) VirtualFree(m->ring, 0, 0x8000);
  zero_state(m);
}

/* 004564a0 */
u32 __fastcall SigMovie_QueueCount(SigMovie *m) {
  s32 h = m->head, t = m->tail;
  if (t < h) return t - h + 8;
  if (h == t) return m->frames[t] ? 8 : 0;
  return t - h;
}

/* 00456f00 / 00456f20 / 00456fb0 */
s32 __fastcall AudioRing_Used(SigMovie *m) {
  if (m->ring_in < m->ring_out) return m->ring_in - m->ring_out + m->ring_size;
  return m->ring_in - m->ring_out;
}

s32 __thiscall AudioRing_Write(SigMovie *m, const u8 *src, s32 n) {
  s32 take = m->ring_size - AudioRing_Used(m) - 1;
  if (n <= take) take = n;
  if (take > 0) {
    s32 first = m->ring + m->ring_size - m->ring_in;
    if (take <= first) first = take;
    mem_cpy(m->ring_in, src, first);
    s32 rest = take - first;
    if (rest) { mem_cpy(m->ring, src + first, rest); m->ring_in = m->ring + rest; }
    else m->ring_in += first;
  }
  return take;
}

s32 __thiscall AudioRing_Read(SigMovie *m, u8 *P32 *out, s32 n) {
  if (AudioRing_Used(m) <= n) n = AudioRing_Used(m);
  if (n <= 0) return 0;
  s32 got = m->ring + m->ring_size - m->ring_out;
  if (n <= got) got = n;
  if (got == 0) { got = n; m->ring_out = m->ring; }
  *out = m->ring_out;
  m->ring_out += got;
  return got;
}

/* 004564d0 (vtable 2): ds / primary may both be null (no sound). */
s32 __thiscall SigMovie_Init(SigMovie *m, void *ds, void *primary, SigStreamer *stream, u32 buffer_flags) {
  void(__thiscall *release)(SigMovie *) = m->vtable->release;
  release(m);
  g_SigMovieError = 0;
  m->stream = stream;
  if (!stream || (ds && !primary)) { g_SigMovieError = 2; goto fail; }
  s64 freq;
  if (!QueryPerformanceFrequency(&freq)) { g_SigMovieError = 3; goto fail; }
  m->ticks_per_frame = ll_div(ll_mul((s64)m->stream->base.frame_us, freq), 1000000);
  if (!ds || !(m->stream->base.flags & 4)) return 1;
  WaveFormat wf;
  if (DSB_GetFormat(primary, &wf, 0x12, 0) != 0) return 1;
  StreamHandler *b = &m->stream->base;
  wf.rate = b->snd_rate;
  wf.bytes_per_sec = wf.block_align * wf.rate;
  if (b->snd_format == 1) {
    wf.channels = b->snd_channels;
    wf.block_align = b->snd_block_align;
    wf.bytes_per_sec = wf.block_align * wf.rate;
    wf.bits = b->snd_bits;
  }
  m->audio_block = 0x800;
  if (wf.channels > 1) m->audio_block = 0x1000;
  if (wf.rate >= 22050) m->audio_block <<= 1;
  if (wf.rate >= 44100) m->audio_block <<= 1;
  if (wf.bits > 8) m->audio_block <<= 1;
  DsBufferDesc d = {0x14, buffer_flags, m->audio_block, 0, &wf};
  if (DS_CreateBuffer(ds, &d, &m->dsbuffer) != 0) { g_SigMovieError = 5; goto fail; }
  u32 fps = b->frame_us ? 1000000 / b->frame_us : 15;
  m->audio_len = wf.bytes_per_sec / fps;
  m->silence = VirtualAlloc(0, m->audio_len, 0x1000, 4);
  if (!m->silence) { g_SigMovieError = 4; goto fail; }
  m->ring_size = m->audio_len * fps;
  m->ring = VirtualAlloc(0, m->ring_size, 0x1000, 4);
  if (!m->ring) { g_SigMovieError = 4; goto fail; }
  mem_set(m->silence, wf.bits == 8 ? 0x80 : 0, m->audio_len);
  if (m->stream->base.snd_format == 1) return 1;
  g_SigMovieError = 7;
fail:
  release(m);
  return 0;
}

/* 004569e0: empty the queue, handing the frames back to the stream. */
void __fastcall SigMovie_ResetQueue(SigMovie *m) {
  mem_set(m->shots, 0, 8);
  mem_set(m->frame_no, 0, sizeof m->frame_no);
  while (m->frames[m->head]) {
    if (m->stream) m->stream->base.released = m->frames[m->head];
    m->frames[m->head] = 0;
    m->texts[m->head] = 0;
    m->head = (m->head + 1) & 7;
  }
  m->tail = m->head = 0;
  m->playing = 0;
  m->audio_ahead = 0;
  m->last_queued = 0;
  m->audio_queued = 0;
  m->underrun = 0;
  m->start_time = 0;
  m->frames_shown = 0;
  m->prefilled = 0;
  m->ring_in = m->ring_out = m->ring;
}

/* 00456cb0 */
s64 __fastcall SigMovie_QueryTime(SigMovie *m) { (void)m; s64 t; QueryPerformanceCounter(&t); return t; }

/* 00456cd0: write n bytes of sound at block_pos. Waits for room (starting
   playback if needed) unless flags bit 1; bit 0 starts playback after the
   write. The lock is taken from offset 0 and the data placed at block_pos
   with its own wrap-around, as in the original. */
s32 __thiscall SigMovie_QueueAudio(SigMovie *m, const u8 *src, u32 n, u32 flags) {
  m->audio_ahead = 0;
  if (!m->dsbuffer) return 1;
  u32 room;
  for (;;) {
    u32 play, write;
    DSB_GetPos(m->dsbuffer, &play, &write);
    room = play > m->block_pos ? play - m->block_pos : m->audio_block - m->block_pos + play;
    if (room > n) break;
    if (!m->playing) {
      if (flags & 2) return 0;
      DSB_Play(m->dsbuffer, 0, 0, 1);
      m->playing = 1;
    }
    if (flags & 2) return 0;
  }
  u8 *P32 p1, *P32 p2;
  u32 n1, n2;
  if (DSB_Lock(m->dsbuffer, 0, n, &p1, &n1, &p2, &n2, 0) != 0) return 0;
  if (m->playing && (s32)(m->audio_block - n) < (s32)room) m->underrun = 1;
  u32 first = m->audio_block - m->block_pos;
  if (first >= n) first = n;
  u32 rest = n - first;
  mem_cpy(p1 + m->block_pos, src, first);
  if (rest) { mem_cpy(p1, src + first, rest); m->block_pos = rest; }
  else m->block_pos += first;
  DSB_Unlock(m->dsbuffer, p1, n1, p2, n2);
  if (!m->playing && (flags & 1)) { DSB_Play(m->dsbuffer, 0, 0, 1); m->playing = 1; }
  m->last_queued = n;
  m->audio_queued += n;
  m->audio_ahead = m->audio_block - room + n;
  return 1;
}

/* 00456e90: a frame's worth of silence into the ring. */
s32 __fastcall SigMovie_FlushAudio(SigMovie *m) {
  if (!m->silence) return 0;
  return AudioRing_Write(m, m->silence, m->audio_len);
}

/* 00456eb0 (vtable 5) */
void __fastcall SigMovie_StopAudio(SigMovie *m) {
  g_SigMovieError = 0;
  m->start_time = 0;
  if (m->dsbuffer) { DSB_Stop(m->dsbuffer); m->playing = 0; }
}

/* 00456ef0 (vtable 0 of the base class) */
s32 __thiscall SigMovie_Present(SigMovie *m, s32 late) { (void)m; (void)late; return 1; }

/* 00456ab0: present the head frame if it is due; returns the present
   result (0 stops the movie) or 1. */
s32 __fastcall SigMovie_NextFrame(SigMovie *m) {
  s32 r = 1;
  if (m->playing) {
    u32 play, write;
    DSB_GetPos(m->dsbuffer, &play, &write);
    m->audio_ahead = play > m->block_pos ? m->audio_block - play + m->block_pos : m->block_pos - play;
    m->start_time = 0;
    if ((s32)(m->audio_len * m->frames_shown) > m->audio_queued - m->audio_ahead) return 1;
  } else {
    s64 now = SigMovie_QueryTime(m);
    if (m->start_time == 0) m->start_time = now;
    s64 t = m->start_time, tpf = m->ticks_per_frame;
    if (now - t < tpf) return 1;
    if (!m->frames[m->head]) return 1;
    m->start_time = t + tpf;
    if (t + tpf + tpf < now) m->start_time = now;   /* too far behind: resync */
  }
  if (m->frames[m->head]) {
    r = NAT(m->vtable->present)(m, m->frames_left > 0 && m->underrun ? 1 : 0);
    if (m->frames[m->head]) m->stream->base.released = m->frames[m->head];
    m->frames[m->head] = 0;
    m->texts[m->head] = 0;
    m->frames_pending--;
    m->frames_shown++;
    m->underrun = 0;
    m->head = (m->head + 1) & 7;
    if (!m->seeking && m->frames_left <= 0 && m->dsbuffer) SigMovie_FlushAudio(m);
  }
  return r;
}

/* 004567a0 (vtable 4): play up to n frames. Returns 0 if a present
   returned 0, else 1. */
s32 __thiscall SigMovie_RunFrames(SigMovie *m, s32 n) {
  g_SigMovieError = 0;
  s32 r = 1;
  if (n < 1) return 1;
  m->frames_pending = n;
  m->frames_left = n;
  SigMovie_ResetQueue(m);
  for (;;) {
    if (m->prefilled) {
      int clock = 1;
      if (m->dsbuffer) {
        u8 *P32 p;
        u32 got = AudioRing_Read(m, &p, m->audio_len);
        if (got) {
          if (got < m->audio_len || !SigMovie_QueueAudio(m, p, got, m->playing ? 2 : 0))
            m->ring_out = p;                 /* not taken: read it again */
        }
        if (m->dsbuffer && !m->playing) clock = 0;
      }
      if (clock) {
        r = SigMovie_NextFrame(m);
        if (!r) break;
      }
    }
    u32 q = SigMovie_QueueCount(m);
    if (q == 8) {
      if (!m->seeking) XL_read_ahead(&m->stream->base);
    } else if (m->frames_left <= 0) {
      if (SigMovie_QueueCount(m) == 0) break;
    } else {
      StreamHandler *b = &m->stream->base;
      u32 t = m->tail;
      m->shots[t] = (u8)b->shot;
      m->frame_no[t] = b->frame;
      m->texts[t] = 0;
      if (!NAT(b->vtable->readNextVideoFrame)(b, &m->frames[t])) {
        m->frames_left = 0;
        m->frames_pending = SigMovie_QueueCount(m);
      } else {
        m->shots[m->tail] = (u8)b->shot;
        m->frames_left--;
        s32 chunks = 0;
        do {
          void *P32 a;
          s32 got;
          while ((got = NAT(b->vtable->readNextAudioFrame)(b, &a)) != 0) {
            AudioRing_Write(m, a, got);
            if (chunks++ != 0) m->audio_queued -= got;
          }
        } while (NAT(b->vtable->readNextTextFrame)(b, &m->texts[m->tail]));
        if (m->dsbuffer && chunks == 0) SigMovie_FlushAudio(m);
        m->tail = (m->tail + 1) & 7;
      }
    }
    if (!m->prefilled && (m->frames_left <= 0 || (s32)SigMovie_QueueCount(m) >= 8)) {
      m->prefilled = 1;
      m->start_time = 0;
    }
  }
  if (m->dsbuffer) {
    DSB_Stop(m->dsbuffer);
    DSB_SetPos(m->dsbuffer, 0);
    m->block_pos = 0;
  }
  return r;
}

const Hook sigmovie_hooks[] = {
  {0x004563e0, (void *)SigMovie_dtor, "SigMovie_dtor"},
  {0x004563f0, (void *)SigMovie_DeletingDtor, "SigMovie_DeletingDtor"},
  {0x00456410, (void *)SigMovie_ctor, "SigMovie_ctor"},
  {0x00456440, (void *)SigMovie_Release, "SigMovie_Release"},
  {0x004564a0, (void *)SigMovie_QueueCount, "SigMovie_QueueCount"},
  {0x004564d0, (void *)SigMovie_Init, "SigMovie_Init"},
  {0x004567a0, (void *)SigMovie_RunFrames, "SigMovie_RunFrames"},
  {0x004569e0, (void *)SigMovie_ResetQueue, "SigMovie_ResetQueue"},
  {0x00456ab0, (void *)SigMovie_NextFrame, "SigMovie_NextFrame"},
  {0x00456cb0, (void *)SigMovie_QueryTime, "SigMovie_QueryTime"},
  {0x00456cd0, (void *)SigMovie_QueueAudio, "SigMovie_QueueAudio"},
  {0x00456e90, (void *)SigMovie_FlushAudio, "SigMovie_FlushAudio"},
  {0x00456eb0, (void *)SigMovie_StopAudio, "SigMovie_StopAudio"},
  {0x00456ef0, (void *)SigMovie_Present, "SigMovie_Present"},
  {0x00456f00, (void *)AudioRing_Used, "AudioRing_Used"},
  {0x00456f20, (void *)AudioRing_Write, "AudioRing_Write"},
  {0x00456fb0, (void *)AudioRing_Read, "AudioRing_Read"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: an original and a ported SigMovie each play the same
   movie branch from their own (ported, already verified) streamer into a
   fake DirectSound whose play cursor advances by a fixed step per query.
   Every COM call and every present is traced and the traces compared. The
   frame clock is made instant (ticks_per_frame 0) so the test runs at full
   speed; the sound-cursor clock is exercised as is. */
typedef struct {
  SigMovie *(__fastcall *P32 ctor)(SigMovie *);
  s32(__thiscall *P32 init)(SigMovie *, void *, void *, SigStreamer *, u32);
  s32(__thiscall *P32 run)(SigMovie *, s32);
  SigMovie *(__thiscall *P32 ddtor)(SigMovie *, u32);
} MovImpl;
static const MovImpl V_ORIG = {(void *)0x456410, (void *)0x4564d0, (void *)0x4567a0, (void *)0x4563f0};
static const MovImpl V_PORT = {SigMovie_ctor, SigMovie_Init, SigMovie_RunFrames, SigMovie_DeletingDtor};
#define CB_READ ((XlReadFn)0x0041c1c0)
#define CB_SEEK ((XlSeekFn)0x0041c1e0)
#define TreeFile_ctor_orig ORIG(0x00484910, TreeFile *(__fastcall *)(TreeFile *))
#define MemBlock_dtor_orig ORIG(0x00484780, void(__fastcall *)(MemBlock *))
#define g_TreeFiles ((TreeFile *P32 *)0x004b2518)

#define TR_MAX 0x40000
static u32 *g_tr;          /* current trace */
static u32 g_trn, g_tr_over;
static u32 *g_trace[2];
static u32 g_trace_n[2];
static void tr(u32 a, u32 b, u32 c) {
  if (g_trn + 3 > TR_MAX) { g_tr_over = 1; return; }
  g_tr[g_trn++] = a; g_tr[g_trn++] = b; g_tr[g_trn++] = c;
}
static u32 hash(const u8 *p, u32 n) { u32 h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }

/* fake IDirectSoundBuffer / primary / IDirectSound */
typedef struct { void *P32 *P32 vt; u32 size, play, step, locks; u8 *P32 mem; } FakeDsb;
static FakeDsb g_dsb, g_prim;
static void *g_ds_vt[4], *g_dsb_vt[20];
static struct { void *P32 *P32 vt; } g_ds = {g_ds_vt};
static u8 g_dsmem[0x10000];
static s32 __stdcall f_release(FakeDsb *b) { tr(0xd5000008, b == &g_dsb, 0); return 0; }
static s32 __stdcall f_getpos(FakeDsb *b, u32 *p, u32 *w) {
  b->play = (b->play + b->step) % b->size;
  tr(0xd5000010, b->play, 0);
  if (p) *p = b->play;
  if (w) *w = (b->play + 0x100) % b->size;
  return 0;
}
static s32 __stdcall f_getformat(FakeDsb *b, WaveFormat *f, u32 n, u32 *w) {
  (void)b; (void)w;
  tr(0xd5000014, n, 0);
  WaveFormat x = {1, 2, 22050, 88200, 4, 16, 0};
  mem_cpy(f, &x, n < sizeof x ? n : sizeof x);
  return 0;
}
static s32 __stdcall f_lock(FakeDsb *b, u32 o, u32 n, u8 **p1, u32 *n1, u8 **p2, u32 *n2, u32 fl) {
  tr(0xd500002c, o, n | fl << 24);
  *p1 = b->mem; *n1 = n; *p2 = 0; *n2 = 0;
  return 0;
}
static s32 __stdcall f_unlock(FakeDsb *b, u8 *p1, u32 n1, u8 *p2, u32 n2) {
  (void)p2;
  tr(0xd500004c, n1 | n2 << 24, hash(b->mem, b->size));
  (void)p1;
  return 0;
}
static s32 __stdcall f_play(FakeDsb *b, u32 r1, u32 r2, u32 f) { (void)b; tr(0xd5000030, r1 | r2, f); return 0; }
static s32 __stdcall f_setpos(FakeDsb *b, u32 p) { b->play = p; tr(0xd5000034, p, 0); return 0; }
static s32 __stdcall f_stop(FakeDsb *b) { (void)b; tr(0xd5000048, 0, 0); return 0; }
static s32 __stdcall f_create(void *ds, DsBufferDesc *d, void ***out, void *u) {
  (void)ds; (void)u;
  WaveFormat *w = d->format;
  tr(0xd500000c, d->size | d->flags << 8, d->bytes);
  tr(w->tag | w->channels << 16, w->rate, w->bytes_per_sec);
  tr(w->block_align | w->bits << 16, w->extra, 0);
  g_dsb.size = d->bytes; g_dsb.play = 0; g_dsb.mem = g_dsmem;
  mem_set(g_dsmem, 0, sizeof g_dsmem);
  *out = (void *P32 *)&g_dsb;
  return 0;
}

static s32 __thiscall rec_present(SigMovie *m, s32 late) {
  u32 h = m->head;
  const u8 *t = m->texts[h];
  tr(0x9e000000 | late, m->frame_no[h] | (u32)m->shots[h] << 24, hash(m->frames[h], 64) ^ (t ? hash(t, *t + 1) : 0));
  return 1;
}
static SigMovieVtbl g_rec_vt;

static TreeFile g_tre;
static FileBase g_f;
static u8 g_movie[2][sizeof(SigMovie) + 16];

static int run_one(const char *arc, const char *name, int which, u32 max_segs, int sound) {
  const MovImpl *im = which ? &V_PORT : &V_ORIG;
  int bad = 0;
  g_tr = g_trace[which]; g_trn = 0; g_tr_over = 0;
  TreeFile_ctor_orig(&g_tre);
  if (TreeFile_Open(&g_tre, arc) != 1) { bad = 1; goto out; }
  mem_set(&g_f, 0, sizeof g_f);
  str_ncpy(g_f.name, name, 80);
  g_f.mode = 1;
  if (TreeFile_OpenChild(&g_tre, &g_f) != 1) { bad = 1; goto close; }
  SigStreamer *s = SigStreamer_ctor(XL_new(sizeof(SigStreamer)));
  if (!SigStreamer_InitCallbacks(s, CB_READ, (u32)&g_f, CB_SEEK, (u32)&g_f, 0)) { bad = 1; goto del_stream; }
  SigMovie *m = (SigMovie *)g_movie[which];
  NAT(im->ctor)(m);
  g_rec_vt = *SIGMOVIE_VTABLE;
  g_rec_vt.present = rec_present;
  m->vtable = &g_rec_vt;
  g_dsb.vt = g_dsb_vt; g_prim.vt = g_dsb_vt;
  g_dsb.step = 0x2e0; g_prim.size = 0x10000;
  s32 ok = NAT(im->init)(m, sound ? (void *)&g_ds : 0, sound ? (void *)&g_prim : 0, s, 0x10000);
  tr(0x11117000, ok, m->audio_len);
  tr(m->audio_block, m->ring_size, g_SigMovieError);
  if (ok) {
    m->ticks_per_frame = 0;
    if (!max_segs) {                             /* every INDX branch, one run each */
      for (u32 br = 0; br < s->base.branch_count; br++) {
        s32 ok2 = SigStreamer_SeekBranch(s, br);
        tr(0x33337000 | br, ok2, s->base.pos);
        if (!ok2) continue;
        while (XL_read_ahead(&s->base)) {}
        s32 r = NAT(im->run)(m, 0x7fffffff);
        tr(0x22227000 | br, r, m->frames_shown);
        tr(m->audio_queued, m->block_pos, m->frames_pending);
      }
    } else if (SigStreamer_SeekBranch(s, 0)) {
      while (XL_read_ahead(&s->base)) {}         /* as Movie_Play does */
      for (u32 seg = 0; seg < max_segs; seg++) {   /* each BRCH-ended segment */
        s32 r = NAT(im->run)(m, 0x7fffffff);
        tr(0x22227000 | seg, r, m->frames_shown);
        tr(m->audio_queued, m->block_pos, m->frames_pending);
        if (!m->frames_shown) break;
        s->base.frame = 0;
        while (XL_read_ahead(&s->base)) {}
      }
    }
  }
  NAT(im->ddtor)(m, 0);
del_stream:
  NAT(s->base.vtable->deleting_dtor)(&s->base, 1);
  File_Close(&g_f);
close:
  File_Close(&g_tre.file);
out:
  for (int k = 0; k < 8; k++) MemBlock_dtor_orig(&g_tre.children[k]);
  for (int k = 0; k < 8; k++) if (g_TreeFiles[k] == &g_tre) g_TreeFiles[k] = 0;
  g_trace_n[which] = g_trn;
  return bad || g_tr_over;
}

static int t_sigmovie(void) {
  static const struct { const char *P32 arc, *P32 name; u32 segs; } list[] = {
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\ORIGIN_S.MVE", 4},
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\SC_10.MVE", 8},
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\SC_11.MVE", 20},
    {"CD1MOVIE.TRE", "..\\..\\DATA\\MOVIES\\OPENING.MVE", 12},
    {"MOVIES.TRE", "..\\..\\DATA\\MOVIES\\JUMP.MVE", 4},
    {"MOVIES.TRE", "..\\..\\DATA\\MOVIES\\SC_205.MVE", 0},   /* 0: each INDX branch */
    {"MOVIES.TRE", "..\\..\\DATA\\MOVIES\\SC_201.MVE", 0},
    {0, 0, 0}};
  void **v = g_dsb_vt;
  v[2] = f_release; v[4] = f_getpos; v[5] = f_getformat; v[11] = f_lock; v[12] = f_play;
  v[13] = f_setpos; v[18] = f_stop; v[19] = f_unlock;
  g_ds_vt[3] = f_create;
  for (int k = 0; k < 2; k++) if (!g_trace[k]) g_trace[k] = VirtualAlloc(0, TR_MAX * 4, 0x1000, 4);
  int bad = 0;
  for (int i = 0; list[i].arc; i++)
    for (int sound = 0; sound < 2; sound++) {
      int e = run_one(list[i].arc, list[i].name, 0, list[i].segs, sound);
      e |= run_one(list[i].arc, list[i].name, 1, list[i].segs, sound);
      u32 n = g_trace_n[0] < g_trace_n[1] ? g_trace_n[0] : g_trace_n[1], k = 0;
      while (k < n && g_trace[0][k] == g_trace[1][k]) k++;
      if (e || k < n || g_trace_n[0] != g_trace_n[1]) {
        bad++;
        log_fmt("  %s (%u segments) sound %d: traces differ at %u (lengths %u / %u)%s\n", list[i].name + 18,
                list[i].segs, sound, k, g_trace_n[0], g_trace_n[1], e ? ", setup failed or overflow" : "");
        if (k < n) log_fmt("    orig %x port %x\n", g_trace[0][k], g_trace[1][k]);
      } else if (sound) {
        log_fmt("  %s: %u trace words\n", list[i].name + 18, g_trace_n[0]);
      }
    }
  return bad;
}
const Test sigmovie_tests[] = {{"SigMovie (fake DirectSound)", t_sigmovie}, {0}};
#else
const Test sigmovie_tests[] = {{0}};
#endif
