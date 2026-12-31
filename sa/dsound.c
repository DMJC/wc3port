/* DirectSound for the game, over an SDL audio device: DirectSoundCreate
   (from GetProcAddress) gives an IDirectSound whose buffers are mixed in
   software. The COM objects are C structs with the vtable first; methods
   are stdcall with the object as the first argument, as COM's are.

   What the game uses: CreateSoundBuffer (primary and secondary),
   DuplicateSoundBuffer, SetCooperativeLevel, Release; on buffers
   GetCurrentPosition, GetFormat, GetStatus, Lock/Unlock, Play, Stop,
   SetCurrentPosition, SetFormat (primary), SetVolume, SetPan. The rest
   answer plausibly. A buffer's play cursor moves as the mixer reads it, so
   the streaming code (music, movie sound) sees the time pass as it would.

   Output: 48000 Hz (the HD movies' sound), 16-bit stereo (WC3SA_RATE).
   An HD cutscene's sound is mixed in by hdmovie.c (sa_hd_mix), the game's
   own movie buffer then muted (its cursor still runs: the movie's clock). WC3SA_NOSOUND=1 makes
   DirectSoundCreate fail as before (the game then runs silent). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sa.h"
#include "sdl.h"

typedef struct { s32 refs; u8 *bytes; u32 size; } DsData;   /* (shared by duplicates) */
typedef struct Dsb {
  u32 vt;                         /* the vtable (the game reads 4-byte slots) */
  s32 refs;
  int primary;
  DsData *d;
  u32 rate, bits, chans, align;   /* the format */
  u32 freq;                       /* playback rate (SetFrequency; 0: the format's) */
  s32 vol, pan;                   /* hundredths of a dB */
  s32 gl, gr;                     /* their gains, 16.16 */
  u32 frame, frac;                /* the play cursor: frame and 16-bit fraction */
  int playing, looping;
  int muted;                      /* sa_dsound_mute: plays silently */
  struct Dsb *next;
} Dsb;
typedef struct { u32 vt; s32 refs; } Ds;

static u32 g_dev;
static int g_rate = 48000;
static Dsb *g_bufs;               /* the secondary buffers (the mixer's list) */
static int g_inited;
static FILE *g_wav;               /* WC3SA_WAVOUT: the mixed sound also written to a WAV file */
static u32 g_wav_bytes;

static void lock(void) { if (g_dev) SDL_LockAudioDevice(g_dev); }
static void unlock(void) { if (g_dev) SDL_UnlockAudioDevice(g_dev); }

static s32 gain(s32 cb) {   /* hundredths of a dB to 16.16 */
  if (cb <= -10000) return 0;
  if (cb >= 0) return 0x10000;
  return (s32)(pow(10.0, cb / 2000.0) * 65536.0);
}
static void set_gains(Dsb *b) {
  s32 g = gain(b->vol);
  s32 l = b->pan > 0 ? gain(-b->pan) : 0x10000, r = b->pan < 0 ? gain(b->pan) : 0x10000;
  b->gl = (s32)(((s64)g * l) >> 16);
  b->gr = (s32)(((s64)g * r) >> 16);
}

void sa_hd_mix(s32 *acc, int frames, int rate);   /* hdmovie.c */

/* ---- the mixer (SDL's audio thread, the device locked) */
static void mix(void *ud, u8 *out, int len) {
  int n = len / 4;
  static s32 acc[2 * 8192];
  if (n > 8192) n = 8192;
  memset(acc, 0, sizeof(s32) * 2 * (size_t)n);
  for (Dsb *b = g_bufs; b; b = b->next) {
    if (!b->playing || !b->d || !b->d->size || !b->align) continue;
    u32 frames = b->d->size / b->align;
    if (!frames) continue;
    u32 rate = b->freq ? b->freq : b->rate;
    u32 step = (u32)(((u64)rate << 16) / (u32)g_rate);
    const u8 *p = b->d->bytes;
    for (int i = 0; i < n; i++) {
      s32 l, r;
      const u8 *s = p + b->frame * b->align;
      if (b->bits == 8) { l = (s32)(s[0] - 128) << 8; r = b->chans > 1 ? (s32)(s[1] - 128) << 8 : l; }
      else { l = (s16)(s[0] | s[1] << 8); r = b->chans > 1 ? (s16)(s[2] | s[3] << 8) : l; }
      if (!b->muted) {
        acc[2 * i] += (s32)(((s64)l * b->gl) >> 16);
        acc[2 * i + 1] += (s32)(((s64)r * b->gr) >> 16);
      }
      u32 f = b->frac + step;
      b->frame += f >> 16;
      b->frac = f & 0xffff;
      if (b->frame >= frames) {
        if (b->looping) b->frame %= frames;
        else { b->playing = 0; b->frame = 0; b->frac = 0; break; }
      }
    }
  }
  sa_hd_mix(acc, n, g_rate);
  s16 *o = (s16 *)out;
  for (int i = 0; i < 2 * n; i++) o[i] = (s16)(acc[i] > 32767 ? 32767 : acc[i] < -32768 ? -32768 : acc[i]);
  if (len > 4 * n) memset(out + 4 * n, 0, (size_t)(len - 4 * n));
  if (g_wav) { fwrite(out, 1, (size_t)len, g_wav); g_wav_bytes += (u32)len; }
  (void)ud;
}

/* ---- IDirectSoundBuffer */
static void set_format(Dsb *b, const u8 *wf) {
  if (!wf) return;
  b->chans = *(const u16 *)(wf + 2);
  b->rate = *(const u32 *)(wf + 4);
  b->align = *(const u16 *)(wf + 12);
  b->bits = *(const u16 *)(wf + 14);
  if (!b->align) b->align = b->chans * b->bits / 8;
}
static SA_WINAPI s32 dsb_QueryInterface(Dsb *b, void *iid, u32 *out) { if (out) *out = 0; return (s32)0x80004002; }
static SA_WINAPI u32 dsb_AddRef(Dsb *b) { return (u32)++b->refs; }
static SA_WINAPI u32 dsb_Release(Dsb *b) {
  if (--b->refs > 0) return (u32)b->refs;
  lock();
  for (Dsb **pp = &g_bufs; *pp; pp = &(*pp)->next) if (*pp == b) { *pp = b->next; break; }
  unlock();
  if (b->d && --b->d->refs <= 0) { free(b->d->bytes); free(b->d); }
  free(b);
  return 0;
}
static SA_WINAPI s32 dsb_GetCaps(Dsb *b, u32 *caps) {
  if (!caps) return (s32)0x80070057;
  u32 sz = caps[0] ? caps[0] : 20;
  memset(caps, 0, sz);
  caps[0] = sz; caps[1] = b->primary ? 1 : 0xc0; caps[2] = b->d ? b->d->size : 0;
  return 0;
}
void sa_hd_tick(void);
static SA_WINAPI s32 dsb_GetCurrentPosition(Dsb *b, u32 *play, u32 *write) {
  sa_hd_tick();   /* (the movie loop polls this while it waits: the HD picture keeps its own rate) */
  lock();
  u32 p = b->frame * b->align, size = b->d ? b->d->size : 0;
  unlock();
  u32 lead = (b->rate / 100) * b->align;   /* (the write cursor: about 10 ms ahead) */
  if (play) *play = p;
  if (write) *write = size ? (p + lead) % size : 0;
  return 0;
}
static SA_WINAPI s32 dsb_GetFormat(Dsb *b, u8 *wf, u32 size, u32 *written) {
  u8 f[18] = {0};
  *(u16 *)f = 1;
  *(u16 *)(f + 2) = (u16)b->chans;
  *(u32 *)(f + 4) = b->rate;
  *(u32 *)(f + 8) = b->rate * b->align;
  *(u16 *)(f + 12) = (u16)b->align;
  *(u16 *)(f + 14) = (u16)b->bits;
  if (wf) memcpy(wf, f, size < 18 ? size : 18);
  if (written) *written = 18;
  return 0;
}
static SA_WINAPI s32 dsb_GetVolume(Dsb *b, s32 *v) { if (v) *v = b->vol; return 0; }
static SA_WINAPI s32 dsb_GetPan(Dsb *b, s32 *v) { if (v) *v = b->pan; return 0; }
static SA_WINAPI s32 dsb_GetFrequency(Dsb *b, u32 *v) { if (v) *v = b->freq ? b->freq : b->rate; return 0; }
static SA_WINAPI s32 dsb_GetStatus(Dsb *b, u32 *st) {
  lock();
  if (st) *st = (b->playing ? 1u : 0u) | (b->playing && b->looping ? 4u : 0u);
  unlock();
  return 0;
}
static SA_WINAPI s32 dsb_Initialize(Dsb *b, void *ds, void *desc) { return (s32)0x88780082; }   /* DSERR_ALREADYINITIALIZED */
static SA_WINAPI s32 dsb_Lock(Dsb *b, u32 off, u32 bytes, u32 *p1, u32 *n1, u32 *p2, u32 *n2, u32 flags) {   /* (pointers out in 4 bytes) */
  u32 size = b->d ? b->d->size : 0;
  if (!size) return (s32)0x80070057;
  if (flags & 1) { u32 w; dsb_GetCurrentPosition(b, 0, &w); off = w; }   /* DSBLOCK_FROMWRITECURSOR */
  if (flags & 2) bytes = size;                                           /* DSBLOCK_ENTIREBUFFER */
  if (off >= size || bytes > size) return (s32)0x80070057;
  u32 a = size - off < bytes ? size - off : bytes;
  if (p1) *p1 = (u32)(unsigned long)(b->d->bytes + off);
  if (n1) *n1 = a;
  if (p2) *p2 = bytes > a ? (u32)(unsigned long)b->d->bytes : 0;
  if (n2) *n2 = bytes - a;
  return 0;
}
static SA_WINAPI s32 dsb_Play(Dsb *b, u32 r1, u32 r2, u32 flags) {
  if (b->primary) return 0;
  lock();
  b->playing = 1;
  b->looping = flags & 1;   /* DSBPLAY_LOOPING */
  unlock();
  return 0;
}
static SA_WINAPI s32 dsb_SetCurrentPosition(Dsb *b, u32 pos) {
  lock();
  if (b->align) b->frame = pos / b->align;
  b->frac = 0;
  unlock();
  return 0;
}
static SA_WINAPI s32 dsb_SetFormat(Dsb *b, const u8 *wf) { if (b->primary) set_format(b, wf); return 0; }
static SA_WINAPI s32 dsb_SetVolume(Dsb *b, s32 v) { lock(); b->vol = v; set_gains(b); unlock(); return 0; }
static SA_WINAPI s32 dsb_SetPan(Dsb *b, s32 v) { lock(); b->pan = v; set_gains(b); unlock(); return 0; }
static SA_WINAPI s32 dsb_SetFrequency(Dsb *b, u32 f) { lock(); b->freq = f; unlock(); return 0; }
static SA_WINAPI s32 dsb_Stop(Dsb *b) { lock(); b->playing = 0; unlock(); return 0; }
static SA_WINAPI s32 dsb_Unlock(Dsb *b, void *p1, u32 n1, void *p2, u32 n2) { return 0; }
static SA_WINAPI s32 dsb_Restore(Dsb *b) { return 0; }
static void *const g_dsb_fns[] = {
  (void *)dsb_QueryInterface, (void *)dsb_AddRef, (void *)dsb_Release, (void *)dsb_GetCaps, (void *)dsb_GetCurrentPosition,
  (void *)dsb_GetFormat, (void *)dsb_GetVolume, (void *)dsb_GetPan, (void *)dsb_GetFrequency, (void *)dsb_GetStatus,
  (void *)dsb_Initialize, (void *)dsb_Lock, (void *)dsb_Play, (void *)dsb_SetCurrentPosition, (void *)dsb_SetFormat,
  (void *)dsb_SetVolume, (void *)dsb_SetPan, (void *)dsb_SetFrequency, (void *)dsb_Stop, (void *)dsb_Unlock, (void *)dsb_Restore,
};

/* the vtables as the game reads them: 4-byte entries */
static u32 g_dsb_vt[sizeof g_dsb_fns / sizeof g_dsb_fns[0]];
static Dsb *new_buf(int primary) {
  Dsb *b = calloc(1, sizeof *b);
  b->vt = (u32)(unsigned long)g_dsb_vt; b->refs = 1; b->primary = primary;
  b->rate = 22050; b->bits = 16; b->chans = 2; b->align = 4;
  set_gains(b);
  return b;
}

/* ---- IDirectSound */
static SA_WINAPI s32 ds_QueryInterface(Ds *d, void *iid, u32 *out) { if (out) *out = 0; return (s32)0x80004002; }
static SA_WINAPI u32 ds_AddRef(Ds *d) { return (u32)++d->refs; }
static SA_WINAPI u32 ds_Release(Ds *d) {
  if (--d->refs > 0) return (u32)d->refs;
  free(d);
  return 0;
}
static SA_WINAPI s32 ds_CreateSoundBuffer(Ds *d, const u32 *desc, u32 *out, void *outer) {
  if (!desc || !out) return (s32)0x80070057;
  int primary = (desc[1] & 1) != 0;   /* DSBCAPS_PRIMARYBUFFER */
  Dsb *b = new_buf(primary);
  if (!primary) {
    set_format(b, (const u8 *)(unsigned long)desc[4]);
    b->d = calloc(1, sizeof *b->d);
    b->d->refs = 1;
    b->d->size = desc[2];
    b->d->bytes = calloc(1, desc[2] ? desc[2] : 1);
    if (b->bits == 8) memset(b->d->bytes, 0x80, desc[2]);
    lock(); b->next = g_bufs; g_bufs = b; unlock();
  }
  *out = (u32)(unsigned long)b;
  return 0;
}
static SA_WINAPI s32 ds_GetCaps(Ds *d, u32 *caps) {
  if (!caps) return (s32)0x80070057;
  u32 sz = caps[0] ? caps[0] : 0x60;
  memset(caps, 0, sz);
  caps[0] = sz;
  return 0;
}
static SA_WINAPI s32 ds_DuplicateSoundBuffer(Ds *d, Dsb *src, u32 *out) {
  if (!src || !out || src->primary) return (s32)0x80070057;
  Dsb *b = new_buf(0);
  b->rate = src->rate; b->bits = src->bits; b->chans = src->chans; b->align = src->align;
  b->freq = src->freq; b->vol = src->vol; b->pan = src->pan;
  set_gains(b);
  b->d = src->d; b->d->refs++;
  lock(); b->next = g_bufs; g_bufs = b; unlock();
  *out = (u32)(unsigned long)b;
  return 0;
}
static SA_WINAPI s32 ds_SetCooperativeLevel(Ds *d, u32 hwnd, u32 level) { return 0; }
static SA_WINAPI s32 ds_Compact(Ds *d) { return 0; }
static SA_WINAPI s32 ds_GetSpeakerConfig(Ds *d, u32 *c) { if (c) *c = 4; return 0; }   /* DSSPEAKER_STEREO */
static SA_WINAPI s32 ds_SetSpeakerConfig(Ds *d, u32 c) { return 0; }
static SA_WINAPI s32 ds_Initialize(Ds *d, void *guid) { return (s32)0x88780082; }
static void *const g_ds_fns[] = {
  (void *)ds_QueryInterface, (void *)ds_AddRef, (void *)ds_Release, (void *)ds_CreateSoundBuffer, (void *)ds_GetCaps,
  (void *)ds_DuplicateSoundBuffer, (void *)ds_SetCooperativeLevel, (void *)ds_Compact, (void *)ds_GetSpeakerConfig,
  (void *)ds_SetSpeakerConfig, (void *)ds_Initialize,
};

static int open_device(void) {
  if (g_inited) return g_dev != 0;
  g_inited = 1;
  const char *r = getenv("WC3SA_RATE");
  if (r && atoi(r) >= 8000) g_rate = atoi(r);
  if (SDL_Init(SDL_INIT_AUDIO) != 0) { sa_log("SDL audio: %s\n", SDL_GetError()); return 0; }
  SDL_AudioSpec want, have;
  memset(&want, 0, sizeof want);
  want.freq = g_rate; want.format = AUDIO_S16LSB; want.channels = 2; want.samples = 512; want.callback = mix;
  g_dev = SDL_OpenAudioDevice(0, 0, &want, &have, 0);
  if (!g_dev) { sa_log("SDL audio device: %s\n", SDL_GetError()); return 0; }
  sa_log("sound: %d Hz, 16-bit stereo\n", g_rate);
  const char *w = getenv("WC3SA_WAVOUT");
  if (w && (g_wav = fopen(w, "wb"))) {
    u8 h[44] = "RIFF\0\0\0\0WAVEfmt \x10\0\0\0\x01\0\x02\0\0\0\0\0\0\0\0\0\x04\0\x10\0data";
    *(u32 *)(h + 24) = (u32)g_rate;
    *(u32 *)(h + 28) = (u32)g_rate * 4;
    fwrite(h, 1, 44, g_wav);
  }
  SDL_PauseAudioDevice(g_dev, 0);
  return 1;
}
static u32 g_ds_vt[sizeof g_ds_fns / sizeof g_ds_fns[0]];
SA_WINAPI s32 ds_DirectSoundCreate(void *guid, u32 *out, void *outer) {
  if (out) *out = 0;
  if (sa_env("WC3SA_NOSOUND") || !open_device()) return (s32)0x80004005;
  for (u32 i = 0; i < sizeof g_ds_vt / 4; i++) g_ds_vt[i] = (u32)(unsigned long)g_ds_fns[i];
  for (u32 i = 0; i < sizeof g_dsb_vt / 4; i++) g_dsb_vt[i] = (u32)(unsigned long)g_dsb_fns[i];
  Ds *d = calloc(1, sizeof *d);
  d->vt = (u32)(unsigned long)g_ds_vt; d->refs = 1;
  *out = (u32)(unsigned long)d;
  return 0;
}
void *sa_dsound_create_fn(void) { return (void *)ds_DirectSoundCreate; }
int sa_dsound_rate(void) { return g_rate; }
/* a buffer the game made (an IDirectSoundBuffer pointer) played silently or not */
void sa_dsound_mute(void *dsb, int on) {
  lock();
  for (Dsb *b = g_bufs; b; b = b->next)
    if (b == dsb) b->muted = on;
  unlock();
}
void sa_dsound_shutdown(void) {
  if (g_dev) { SDL_CloseAudioDevice(g_dev); g_dev = 0; }
  if (g_wav) {   /* (the sizes in the header) */
    u32 v = g_wav_bytes + 36;
    fseek(g_wav, 4, SEEK_SET); fwrite(&v, 4, 1, g_wav);
    fseek(g_wav, 40, SEEK_SET); fwrite(&g_wav_bytes, 4, 1, g_wav);
    fclose(g_wav); g_wav = 0;
  }
}
