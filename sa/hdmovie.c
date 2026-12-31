/* HD cutscenes: while the game plays one of its .MVE movies, the window
   shows the matching frame of the high-resolution mp4 from the GOG
   release's Master_FMVs_Upscaled folder instead of the 640x480 picture.

   The game still plays its own movie as before (its timing, sound,
   subtitles and branch choices), and the port's movie player tells this
   file what it shows (port_movie_hook, movie.h): the movie's name, each
   segment's branch list, and for every frame drawn its number within its
   branch. The mp4 for a branch is found through the folder's movies.ini
   (section = the movie's name; name= the mp4's stem; a letter key maps a
   branch letter, -1 = none), as <stem><letter>.mp4 with the branches
   lettered a, b, c... in the MVE's order. The frame shown is the one at
   (frame - 1) x the MVE's frame time.

   Whatever the game draws over the movie (subtitles, choice prompts) is
   laid over the HD picture: pixels that differ from the decoded movie
   frame inside its rectangle, or from colour 0 outside it.

   Anything missing falls back to the game's own picture: no folder, no
   FFmpeg libraries, no movies.ini entry or mp4 for a branch, or an mp4
   that has no frame decoded yet.

   In-flight comm clips likewise come from the folder's inflight/ (see the
   comm section below), each falling back to the game's own clip.

   The cutscenes' sound is the mp4's too (the game's own movie sound is
   muted while a branch has an HD file); WC3SA_HDAUDIO=0 keeps the game's.

   Environment: WC3SA_HDMOVIES=0 turns it off; WC3SA_HDMOVIES=<dir> uses
   another folder (default Master_FMVs_Upscaled beside WC3W.EXE).
   Tests: WC3SA_HDLOG=1 logs the files chosen; WC3SA_HDLINE=<stem> plays
   that inflight clip for every radio line. */
#define _GNU_SOURCE
#include <dirent.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/frame.h>
#include "sdl.h"

static double now_s(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec / 1e9; }

enum { MOVIE_OPEN, MOVIE_SEGMENT, MOVIE_FRAME, MOVIE_CLOSE, COMM_LINE, COMM_OPEN, COMM_FRAME, COMM_STOP };   /* as port.h */
extern void (*port_movie_hook)(s32, const void *, s32, s32, s32, s32);

/* ---- FFmpeg, loaded at run time (only functions that return no structs:
   the platform code is built with -freg-struct-return) */
#define AV_FUNCS(X) \
  X(avformat_open_input) X(avformat_find_stream_info) X(av_find_best_stream) X(av_read_frame) \
  X(avformat_close_input) X(avcodec_find_decoder) X(avcodec_alloc_context3) X(avcodec_parameters_to_context) \
  X(avcodec_open2) X(avcodec_send_packet) X(avcodec_receive_frame) X(avcodec_free_context) \
  X(av_packet_alloc) X(av_packet_free) X(av_packet_unref) X(av_frame_alloc) X(av_frame_free) X(av_log_set_level) X(av_seek_frame)
#define AV_DEF(n) static __typeof__(n) *p_##n;
AV_FUNCS(AV_DEF)
#undef AV_DEF

static int av_load(void) {
  /* (the libraries of the FFmpeg whose headers this was built with: the
     structures read here change between major versions) */
  static const char *libs[3] = {"libavutil.so." AV_STRINGIFY(LIBAVUTIL_VERSION_MAJOR),
                                "libavcodec.so." AV_STRINGIFY(LIBAVCODEC_VERSION_MAJOR),
                                "libavformat.so." AV_STRINGIFY(LIBAVFORMAT_VERSION_MAJOR)};
  void *h[3];
  for (int i = 0; i < 3; i++)
    if (!(h[i] = dlopen(libs[i], RTLD_NOW | RTLD_GLOBAL))) { sa_log("hd movies: no %s (%s)\n", libs[i], dlerror()); return 0; }
#define AV_LOAD(n) \
  for (int i = 0; i < 3 && !p_##n; i++) p_##n = (__typeof__(n) *)dlsym(h[i], #n); \
  if (!p_##n) { sa_log("hd movies: no %s\n", #n); return 0; }
  AV_FUNCS(AV_LOAD)
#undef AV_LOAD
  p_av_log_set_level(AV_LOG_ERROR);   /* (the mp4s' harmless metadata warnings) */
  return 1;
}

/* ---- movies.ini */
typedef struct { char sec[24], stem[24], map[26][4]; } IniMovie;
static IniMovie *g_ini;
static int g_nini;

static void ini_load(const char *path) {
  FILE *f = fopen(path, "r");
  if (!f) return;
  char line[256];
  IniMovie *cur = 0;
  while (fgets(line, sizeof line, f)) {
    char *c = strchr(line, ';');
    if (c) *c = 0;
    char *s = line;
    while (*s == ' ' || *s == '\t') s++;
    for (char *e = s + strlen(s); e > s && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t');) *--e = 0;
    if (*s == '[') {
      char *e = strchr(s, ']');
      if (!e) continue;
      *e = 0;
      g_ini = realloc(g_ini, (g_nini + 1) * sizeof *g_ini);
      cur = &g_ini[g_nini++];
      memset(cur, 0, sizeof *cur);
      snprintf(cur->sec, sizeof cur->sec, "%s", s + 1);
      snprintf(cur->stem, sizeof cur->stem, "%s", s + 1);
    } else if (cur && strchr(s, '=')) {
      char *v = strchr(s, '=');
      *v++ = 0;
      for (char *e = s + strlen(s); e > s && (e[-1] == ' ' || e[-1] == '\t');) *--e = 0;
      while (*v == ' ' || *v == '\t') v++;
      if (!strcasecmp(s, "name")) snprintf(cur->stem, sizeof cur->stem, "%s", v);
      else if (s[0] >= 'a' && s[0] <= 'z' && !s[1]) snprintf(cur->map[s[0] - 'a'], 4, "%s", v);
    }
  }
  fclose(f);
}

/* ---- decoders: one thread per open mp4, keeping a few video frames and
   (for cutscenes) up to 2 s of sound ahead. Times are from the file's
   start. The sound is resampled (linearly) to the mixer's rate as 16-bit
   stereo into a ring the mixer reads (sa_hd_mix). */
#define QN 4
#define AR_FRAMES (48000 * 2)
int sa_dsound_rate(void);
typedef struct Dec {
  pthread_t th;
  pthread_mutex_t mu;
  pthread_cond_t cv;
  u32 branch;
  double start;             /* the first time wanted (seeks there; 0: from the start) */
  int want_audio;
  char path[600];
  int stop, done, failed;
  double opened;            /* when it was opened (now_s) */
  AVFrame *q[QN];
  double qt[QN];
  int qh, qn;
  /* sound */
  int has_audio;            /* -1 not known yet, 0 none, 1 some */
  int rate;                 /* the ring's rate (the mixer's) */
  s16 *ar;                  /* AR_FRAMES stereo frames */
  int ah, an;               /* ring head, frames held */
  double at;                /* the time of the frame at the head */
  double apos;              /* resampler: next output position in input frames (from the block's start) */
  float prev[2];            /* the previous block's last input frame */
  int astarted;
  int aligned;              /* the mixer has lined the sound up with the movie */
} Dec;

/* one decoded sound frame into the ring (waits for room) */
static void put_audio(Dec *d, AVFrame *f, double t) {
  int ch = f->ch_layout.nb_channels, m = f->nb_samples, fmt = f->format;
  if (ch < 1 || m < 1) return;
  double step = (double)f->sample_rate / d->rate;
  if (!d->astarted) { d->astarted = 1; d->at = t; d->apos = 0; d->prev[0] = d->prev[1] = 0; }
  float *in = malloc(sizeof(float) * 2 * (size_t)m);
  for (int i = 0; i < m; i++)
    for (int c = 0; c < 2; c++) {
      int k = c < ch ? c : 0;
      float v = 0;
      if (fmt == AV_SAMPLE_FMT_FLTP) v = ((float *)f->extended_data[k])[i];
      else if (fmt == AV_SAMPLE_FMT_FLT) v = ((float *)f->extended_data[0])[i * ch + k];
      else if (fmt == AV_SAMPLE_FMT_S16P) v = ((s16 *)f->extended_data[k])[i] / 32768.0f;
      else if (fmt == AV_SAMPLE_FMT_S16) v = ((s16 *)f->extended_data[0])[i * ch + k] / 32768.0f;
      in[2 * i + c] = v;
    }
  pthread_mutex_lock(&d->mu);
  while (d->apos < m - 1 + 1e-9 && !d->stop) {
    while (d->an == AR_FRAMES && !d->stop) pthread_cond_wait(&d->cv, &d->mu);
    if (d->stop) break;
    int i0 = (int)(d->apos < 0 ? -1 : d->apos);
    if (d->apos < 0) i0 = -1;
    double fr = d->apos - i0;
    s16 *o = d->ar + 2 * ((d->ah + d->an) % AR_FRAMES);
    for (int c = 0; c < 2; c++) {
      float a0 = i0 < 0 ? d->prev[c] : in[2 * i0 + c], a1 = in[2 * (i0 + 1) + c];
      float v = (float)(a0 + (a1 - a0) * fr) * 32767.0f;
      o[c] = (s16)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    d->an++;
    d->apos += step;
  }
  d->apos -= m;
  d->prev[0] = in[2 * (m - 1)]; d->prev[1] = in[2 * (m - 1) + 1];
  pthread_mutex_unlock(&d->mu);
  free(in);
}

static void *dec_thread(void *arg) {
  Dec *d = arg;
  AVFormatContext *fc = 0;
  AVCodecContext *cc = 0, *ac = 0;
  AVPacket *pk = p_av_packet_alloc();
  AVFrame *fr = p_av_frame_alloc(), *af = p_av_frame_alloc();
  int vs = -1, as = -1;
  double tb = 0, atb = 0, t0 = 0;
  if (p_avformat_open_input(&fc, d->path, 0, 0) < 0 || p_avformat_find_stream_info(fc, 0) < 0) goto fail;
  vs = p_av_find_best_stream(fc, AVMEDIA_TYPE_VIDEO, -1, -1, 0, 0);
  if (vs < 0) goto fail;
  AVStream *st = fc->streams[vs];
  const AVCodec *codec = p_avcodec_find_decoder(st->codecpar->codec_id);
  if (!codec || !(cc = p_avcodec_alloc_context3(codec))) goto fail;
  p_avcodec_parameters_to_context(cc, st->codecpar);
  cc->thread_count = 0;
  if (p_avcodec_open2(cc, codec, 0) < 0) goto fail;
  tb = (double)st->time_base.num / st->time_base.den;
  if (d->want_audio && (as = p_av_find_best_stream(fc, AVMEDIA_TYPE_AUDIO, -1, -1, 0, 0)) >= 0) {
    AVStream *sa = fc->streams[as];
    const AVCodec *acodec = p_avcodec_find_decoder(sa->codecpar->codec_id);
    if (acodec && (ac = p_avcodec_alloc_context3(acodec))) {
      p_avcodec_parameters_to_context(ac, sa->codecpar);
      if (p_avcodec_open2(ac, acodec, 0) < 0) p_avcodec_free_context(&ac);
    }
    atb = (double)sa->time_base.num / sa->time_base.den;
    if (!ac) as = -1;
  }
  d->has_audio = as >= 0;
  t0 = fc->start_time != AV_NOPTS_VALUE ? fc->start_time / 1e6 : 0;
  if (d->start > 0) p_av_seek_frame(fc, vs, (s64)((d->start + t0) / tb), AVSEEK_FLAG_BACKWARD);
  for (int eof = 0; !d->stop;) {
    int got = 0;
    for (;;) {   /* video frames ready */
      int r = p_avcodec_receive_frame(cc, fr);
      if (r == AVERROR(EAGAIN) || r == AVERROR_EOF) break;
      if (r < 0) goto fail;
      if (fr->format != AV_PIX_FMT_YUV420P && fr->format != AV_PIX_FMT_YUVJ420P) goto fail;
      s64 pts = fr->best_effort_timestamp != AV_NOPTS_VALUE ? fr->best_effort_timestamp : fr->pts;
      double t = (pts == AV_NOPTS_VALUE ? 0 : pts * tb) - t0;
      if (t < d->start - 0.07) continue;   /* before the wanted start */
      pthread_mutex_lock(&d->mu);
      while (d->qn == QN && !d->stop) pthread_cond_wait(&d->cv, &d->mu);
      if (!d->stop) {
        int k = (d->qh + d->qn) % QN;
        d->q[k] = fr;
        d->qt[k] = t;
        d->qn++;
        fr = p_av_frame_alloc();
      }
      pthread_mutex_unlock(&d->mu);
      got = 1;
    }
    while (ac) {   /* sound frames ready */
      int r = p_avcodec_receive_frame(ac, af);
      if (r < 0) break;
      s64 pts = af->best_effort_timestamp != AV_NOPTS_VALUE ? af->best_effort_timestamp : af->pts;
      put_audio(d, af, (pts == AV_NOPTS_VALUE ? 0 : pts * atb) - t0);
      got = 1;
    }
    if (eof) { if (!got) break; continue; }
    if (p_av_read_frame(fc, pk) < 0) {
      eof = 1;
      p_avcodec_send_packet(cc, 0);
      if (ac) p_avcodec_send_packet(ac, 0);
      continue;
    }
    if (pk->stream_index == vs) p_avcodec_send_packet(cc, pk);
    else if (pk->stream_index == as) p_avcodec_send_packet(ac, pk);
    p_av_packet_unref(pk);
  }
  goto out;
fail:
  sa_log("hd movies: cannot decode %s\n", d->path);
  d->failed = 1;
  if (d->has_audio < 0) d->has_audio = 0;
out:
  p_av_frame_free(&fr);
  p_av_frame_free(&af);
  p_av_packet_free(&pk);
  if (cc) p_avcodec_free_context(&cc);
  if (ac) p_avcodec_free_context(&ac);
  if (fc) p_avformat_close_input(&fc);
  d->done = 1;
  return 0;
}

static Dec *dec_open(const char *path, u32 branch, double start, int want_audio) {
  Dec *d = calloc(1, sizeof *d);
  d->start = start;
  d->want_audio = want_audio;
  d->has_audio = -1;
  d->rate = sa_dsound_rate();
  if (want_audio) d->ar = malloc(sizeof(s16) * 2 * AR_FRAMES);
  snprintf(d->path, sizeof d->path, "%s", path);
  d->branch = branch;
  d->opened = now_s();
  pthread_mutex_init(&d->mu, 0);
  pthread_cond_init(&d->cv, 0);
  if (pthread_create(&d->th, 0, dec_thread, d)) { free(d->ar); free(d); return 0; }
  return d;
}

/* ---- the sound of the decoder the mixer plays (cutscenes) */
static pthread_mutex_t g_amu = PTHREAD_MUTEX_INITIALIZER;
static Dec *g_adec;           /* (g_amu) */
static double g_awant;        /* the movie time at g_astamp */
static u64 g_astamp;
static int g_adrops, g_awaits, g_amixes;   /* (WC3SA_HDLOG: corrections per movie) */
static double g_aworst;

static void audio_set(Dec *d, double want) {
  pthread_mutex_lock(&g_amu);
  g_adec = d;
  g_awant = want;
  g_astamp = SDL_GetPerformanceCounter();
  pthread_mutex_unlock(&g_amu);
}

static void dec_close(Dec *d) {
  if (!d) return;
  pthread_mutex_lock(&g_amu);   /* not the mixer's any more */
  if (g_adec == d) g_adec = 0;
  pthread_mutex_unlock(&g_amu);
  pthread_mutex_lock(&d->mu);
  d->stop = 1;
  pthread_cond_broadcast(&d->cv);
  pthread_mutex_unlock(&d->mu);
  pthread_join(d->th, 0);
  for (int i = 0; i < d->qn; i++) p_av_frame_free(&d->q[(d->qh + i) % QN]);
  pthread_mutex_destroy(&d->mu);
  pthread_cond_destroy(&d->cv);
  free(d->ar);
  free(d);
}

/* dsound.c's mixer (SDL's audio thread): the cutscene's HD sound into acc.
   It is lined up with the frame the game shows when a branch starts (or if
   it is ever 250 ms off), then plays at its own pace, the HD picture
   following it (sa_hd_present); it pauses while the game shows no new
   frames (a choice, the pause key). */
void sa_hd_mix(s32 *acc, int frames, int rate) {
  pthread_mutex_lock(&g_amu);
  Dec *d = g_adec;
  double since = (double)(SDL_GetPerformanceCounter() - g_astamp) / (double)SDL_GetPerformanceFrequency();
  if (d && d->rate == rate && since < 0.25) {
    double now = g_awant + since;
    pthread_mutex_lock(&d->mu);
    int i = 0;
    if (d->an) {
      double late = now - d->at;
      if (late > g_aworst) g_aworst = late;
      if (-late > g_aworst) g_aworst = -late;
      if (!d->aligned || late > 0.25 || late < -0.25) {
        if (late > 0) {   /* behind: drop */
          int k = (int)(late * rate);
          if (k >= d->an) k = d->an; else d->aligned = 1;
          d->ah = (d->ah + k) % AR_FRAMES; d->an -= k; d->at += (double)k / rate;
          g_adrops++;
        } else {   /* ahead: wait */
          i = (int)(-late * rate);
          if (i > frames) i = frames; else d->aligned = 1;
          g_awaits++;
        }
      }
    }
    for (; i < frames && d->an; i++) {
      const s16 *s = d->ar + 2 * d->ah;
      acc[2 * i] += s[0];
      acc[2 * i + 1] += s[1];
      d->ah = (d->ah + 1) % AR_FRAMES; d->an--; d->at += 1.0 / rate;
    }
    pthread_cond_signal(&d->cv);
    pthread_mutex_unlock(&d->mu);
    g_amixes++;
  }
  pthread_mutex_unlock(&g_amu);
}

/* ---- the movie being played */
static struct {
  int on;
  char dir[512];
  const IniMovie *ini;      /* its movies.ini section (0: the name as is) */
  char name[24];            /* MVE name, lower case, no extension */
  int active;               /* a movie is playing */
  int audio_opt;            /* the HD sound wanted (WC3SA_HDAUDIO != 0) */
  int audio;                /* ... and this movie has sound: decoders read it */
  void *dsb;                /* the movie's sound buffer (muted while the HD sound plays) */
  int muted;
  u32 list[12];             /* this segment's branches */
  int seg, last_frame;
  double frame_s;
  Dec *cur, *next;
  double want;              /* the frame time to show */
  double offset;            /* the clip time where the game's branch started (a clip running across -1 branches) */
  int lead;                 /* cur is the next branch's clip, played from its start over -1 branches before it */
  int rx, ry, rw, rh;       /* the movie's rectangle on the 640x480 screen */
  u8 ref[640 * 480];        /* the decoded movie frame, as drawn there */
  int ref_ok;
  double frame_at;          /* when the game showed its frame (now_s) */
  int pic_ok;               /* the picture texture holds a frame of this movie */
  int shown_hd;             /* the last present drew the HD picture */
  int n_new, n_held, n_low;  /* (WC3SA_HDLOG: HD frames shown, presents held, game pictures shown) */
  double t_open;
  void *ovl;
  u32 ovl_px[640 * 480];
  pthread_mutex_t mu;       /* hook (game threads) against present */
} H = {.mu = PTHREAD_MUTEX_INITIALIZER};

/* the mp4 for a branch, or 0 */
static int branch_path(u32 branch, char *out, int size) {
  if (branch >= 26) return 0;
  const char *stem = H.ini ? H.ini->stem : H.name;
  char letter[4] = {(char)('a' + branch), 0};
  if (H.ini && H.ini->map[branch][0]) {
    if (!strcmp(H.ini->map[branch], "-1")) return 0;
    snprintf(letter, sizeof letter, "%s", H.ini->map[branch]);
  }
  snprintf(out, size, "%s/%s%s.mp4", H.dir, stem, letter);
  return access(out, R_OK) == 0;
}

static Dec *open_branch(u32 branch) {
  char p[600];
  return branch_path(branch, p, sizeof p) ? dec_open(p, branch, 0, H.audio) : 0;
}

/* make `branch` the current decoder (the prefetched one if it matches) and
   prefetch `after` */
static void select_branch(u32 branch, u32 after) {
  if (getenv("WC3SA_HDLOG")) {
    char p[600];
    sa_log("hd branch %s %u: %s (next %d)\n", H.name, branch, branch_path(branch, p, sizeof p) ? p : "none", (int)after);
  }
  if (!H.cur || H.cur->branch != branch) {
    if (H.next && H.next->branch == branch) { dec_close(H.cur); H.cur = H.next; H.next = 0; }
    else { dec_close(H.cur); H.cur = open_branch(branch); }
  }
  if (after == 0xffffffffu || after == branch) return;
  if (H.next && H.next->branch == after) return;
  dec_close(H.next);
  H.next = open_branch(after);
}

/* movies.ini marks the branch -1: the HD set has no clip of its own for
   it, its picture being part of the clip of the branch before or after */
static int is_skip(u32 b) { return H.ini && b < 26 && !strcmp(H.ini->map[b], "-1"); }

/* the game starts H.list[k], the branch before it having shown prev
   frames of prev_fs s. A -1 branch continues the clip playing (its time
   added on), or, with none, plays the next listed branch's clip from its
   start, that branch then continuing it: the game keeps its own branches
   and their running time, and the HD picture runs on unbroken. */
static void start_branch(int k, int prev, double prev_fs) {
  u32 b = H.list[k];
  double run = (prev > 0 && prev != 0x7fffffff ? prev : 0) * prev_fs;
  if (is_skip(b)) {
    if (H.cur && !H.cur->failed) {
      H.offset += run;
      if (getenv("WC3SA_HDLOG")) sa_log("hd branch %s %u: -1, clip %u runs on at %.2f s\n", H.name, b, H.cur->branch, H.offset);
      return;
    }
    for (int j = k + 1; j < 11 && H.list[j] != 0xffffffffu; j++)
      if (!is_skip(H.list[j])) {
        select_branch(H.list[j], 0xffffffffu);
        H.offset = 0;
        H.lead = H.cur != 0;
        if (getenv("WC3SA_HDLOG")) sa_log("hd branch %s %u: -1, clip %u from its start\n", H.name, b, H.list[j]);
        return;
      }
    return;
  }
  if (H.lead && H.cur && H.cur->branch == b) {   /* the clip started over the -1 branches before this one */
    H.offset += run;
    H.lead = 0;
    if (getenv("WC3SA_HDLOG")) sa_log("hd branch %s %u: its clip runs on at %.2f s\n", H.name, b, H.offset);
    u32 after = H.list[k + 1];
    if (after != 0xffffffffu && after != b && !(H.next && H.next->branch == after)) { dec_close(H.next); H.next = open_branch(after); }
    return;
  }
  H.lead = 0;
  H.offset = 0;
  select_branch(b, H.list[k + 1]);
}

void sa_dsound_mute(void *dsb, int on);

static void close_all(void) {
  if (getenv("WC3SA_HDLOG") && H.active && H.t_open > 0) {
    double s = now_s() - H.t_open;
    sa_log("hd movie %s: %.1f s, %d HD frames (%.1f/s), %d held, %d game pictures\n", H.name, s, H.n_new, s > 0 ? H.n_new / s : 0, H.n_held, H.n_low);
  }
  H.n_new = H.n_held = H.n_low = 0;
  H.t_open = 0;
  if (getenv("WC3SA_HDLOG") && g_amixes)
    sa_log("hd sound %s: %d mixes, %d drops, %d waits, worst offset %.0f ms\n", H.name, g_amixes, g_adrops, g_awaits, g_aworst * 1000);
  g_amixes = g_adrops = g_awaits = 0; g_aworst = 0;
  if (H.muted) sa_dsound_mute(H.dsb, 0);
  H.muted = 0;
  H.dsb = 0;
  audio_set(0, 0);
  dec_close(H.cur);
  dec_close(H.next);
  H.cur = H.next = 0;
  H.offset = 0;
  H.lead = 0;
  H.active = 0;
  H.ref_ok = 0;
  H.pic_ok = 0;
  H.shown_hd = 0;
}

/* ---- in-flight comm clips (inflight/ in the folder). A pilot's radio
   line has its own mp4, <profile>_<letter>, the letters going through the
   profile's lines that have clips in their MSGS order; other profiles'
   clips (the mission broadcasts) come as the whole movie, <mve>.mp4, the
   line playing its part of it. Either is shown where the game blits the
   clip on the VDU. */
static char (*g_inflight)[48];   /* inflight/ file names */
static int g_ninflight;

static int inflight_path(const char *stem, char *out, int size) {
  char want[48];
  snprintf(want, sizeof want, "%s.mp4", stem);
  for (int i = 0; i < g_ninflight; i++)
    if (!strcasecmp(g_inflight[i], want)) { snprintf(out, size, "%s/inflight/%s", H.dir, g_inflight[i]); return 1; }
  return 0;
}

static struct {
  char line_file[40];       /* the delivered line's own clip (<profile>_<letter>), or "" */
  char mve[24];             /* the open clip's movie, lower case, no extension */
  int open, per_line;
  Dec *dec;
  double want;
  int x, y, w, h;           /* where the clip goes on the screen */
  u8 ref[640 * 480];        /* the clip frame, w x h */
  int ref_ok;
  void *ovl;
  int ow, oh;
  u32 ovl_px[640 * 480];
} C;

static void comm_close(void) {
  dec_close(C.dec);
  C.dec = 0;
  C.open = 0;
  C.ref_ok = 0;
}

/* the line's letter: its place among the MSGS records that have a clip
   (record: line id, clip (0xff none), 3 longs, text) */
static int line_letter(const u8 *m, int size, int id) {
  int n = 0;
  for (int o = 0; o + 14 <= size;) {
    if (m[o] == id) return m[o + 1] != 0xff ? n : -1;
    if (m[o + 1] != 0xff) n++;
    const u8 *z = memchr(m + o + 14, 0, size - o - 14);
    if (!z) break;
    o = (int)(z - m) + 1;
  }
  return -1;
}

static void stem_of(const char *s, char *out, int size) {   /* base name, lower case, no extension */
  const char *b = s;
  for (const char *q = s; *q; q++) if (*q == '\\' || *q == '/') b = q + 1;
  int k = 0;
  for (; b[k] && b[k] != '.' && k < size - 1; k++) out[k] = (char)(b[k] >= 'A' && b[k] <= 'Z' ? b[k] + 32 : b[k]);
  out[k] = 0;
}

static SA_CDECL void hook(s32 ev, const void *p, s32 a, s32 b, s32 c, s32 d) {
  pthread_mutex_lock(&H.mu);
  switch (ev) {
    case MOVIE_OPEN: {
      close_all();
      const char *n = strrchr((const char *)p, '\\');
      n = n ? n + 1 : (const char *)p;
      int k = 0;
      for (; n[k] && n[k] != '.' && k < (int)sizeof H.name - 1; k++) H.name[k] = (char)(n[k] >= 'A' && n[k] <= 'Z' ? n[k] + 32 : n[k]);
      H.name[k] = 0;
      H.ini = 0;
      for (int i = 0; i < g_nini; i++)
        if (!strcasecmp(g_ini[i].sec, H.name)) H.ini = &g_ini[i];
      H.active = 1;
      H.t_open = now_s();
      break;
    }
    case MOVIE_SEGMENT: {
      const u32 *l = p;
      int i = 0;
      for (; i < 11 && l[i] != 0xffffffffu; i++) H.list[i] = l[i];
      H.list[i] = 0xffffffffu;
      H.seg = 0;
      int prev = H.last_frame;
      double prev_fs = H.frame_s;
      H.last_frame = 0x7fffffff;
      H.frame_s = a / 1e6;
      if (b != (s32)(size_t)H.dsb && H.muted) { sa_dsound_mute(H.dsb, 0); H.muted = 0; }
      H.dsb = (void *)(size_t)b;
      H.audio = H.audio_opt && H.dsb;
      if (H.active && H.list[0] != 0xffffffffu) start_branch(0, prev, prev_fs);
      break;
    }
    case MOVIE_FRAME: {
      if (!H.active) break;
      if (c < H.last_frame && H.last_frame != 0x7fffffff && H.list[H.seg + 1] != 0xffffffffu) {
        H.seg++;                      /* the next queued branch has started */
        start_branch(H.seg, H.last_frame, H.frame_s);
      }
      H.last_frame = c;
      H.want = H.offset + (c - 1) * H.frame_s;
      {   /* the HD sound for this branch, if it has one, in place of the game's */
        int use = H.audio && H.cur && !H.cur->failed && H.cur->has_audio != 0;
        audio_set(use ? H.cur : 0, H.want);
        if (use != H.muted) { sa_dsound_mute(H.dsb, use); H.muted = use; }
      }
      const u8 *scr = p;
      int w = d & 0xffff, h = (u32)d >> 16;
      H.rx = a % b; H.ry = a / b; H.rw = w; H.rh = h;
      if (c == 1 && getenv("WC3SA_HDLOG")) sa_log("hd frame: screen %p offset %d pitch %d size %dx%d branch %u seg %d\n", p, a, b, w, h, H.list[H.seg], H.seg);
      memset(H.ref, 0, sizeof H.ref);
      for (int y = 0; y < h && H.ry + y < 480; y++)
        memcpy(H.ref + (H.ry + y) * 640 + H.rx, scr + a + y * b, w <= 640 - H.rx ? w : 640 - H.rx);
      H.ref_ok = 1;
      H.frame_at = now_s();
      break;
    }
    case MOVIE_CLOSE:
      close_all();
      break;
    case COMM_LINE: {
      char prof[24];
      stem_of(p, prof, sizeof prof);
      int k = b ? line_letter((const u8 *)b, c, a) : -1;
      C.line_file[0] = 0;
      if (k >= 0 && k < 26) snprintf(C.line_file, sizeof C.line_file, "%s_%c", prof, 'a' + k);
      if (getenv("WC3SA_HDLINE")) snprintf(C.line_file, sizeof C.line_file, "%s", getenv("WC3SA_HDLINE"));   /* (a test: this clip for every line) */
      if (getenv("WC3SA_HDLOG")) sa_log("hd comm line: profile %s line %d -> %s\n", (const char *)p, a, C.line_file[0] ? C.line_file : "none");
      break;
    }
    case COMM_OPEN:
      comm_close();
      stem_of((const char *)p + 0x1c, C.mve, sizeof C.mve);
      C.open = 1;
      break;
    case COMM_FRAME: {
      if (!C.open) break;
      if (!C.dec) {   /* the first frame shown: the line's own clip, or its part of the whole movie */
        char path[600];
        if (C.line_file[0] && inflight_path(C.line_file, path, sizeof path)) { C.per_line = 1; C.dec = dec_open(path, 0, 0, 0); }
        else if (inflight_path(C.mve, path, sizeof path)) { C.per_line = 0; C.dec = dec_open(path, 0, (a - 1) / 15.0, 0); }
        if (getenv("WC3SA_HDLOG")) sa_log("hd comm clip %s (line %s) frame %d start %d: %s\n", C.mve, C.line_file, a, b, C.dec ? path : "none");
        if (!C.dec) { C.open = 0; break; }   /* none: the game's own clip */
      }
      C.want = C.per_line ? (a - 1 - b) / 15.0 : (a - 1) / 15.0;
      C.x = c & 0xffff; C.y = (u32)c >> 16; C.w = d & 0xffff; C.h = (u32)d >> 16;
      if (C.w > 640 || C.h > 480 || C.x + C.w > 640 || C.y + C.h > 480) { C.ref_ok = 0; break; }
      memcpy(C.ref, p, C.w * C.h);
      C.ref_ok = 1;
      break;
    }
    case COMM_STOP:
      comm_close();
      C.line_file[0] = 0;
      break;
  }
  pthread_mutex_unlock(&H.mu);
}

/* a decoded picture on the GPU: the texture and which decoder's frame it holds */
typedef struct { void *tex; int tw, th; const void *shown; int n; } Pic;   /* (n: frames uploaded) */

/* the newest frame of d due at `want` (or its first, for a new decoder)
   into pic; 0 if pic holds none of d's frames yet */
static int upload(void *ren, Dec *d, double want, Pic *pic) {
  if (!d) return 0;
  AVFrame *f = 0;
  int first = pic->shown != d;
  pthread_mutex_lock(&d->mu);
  while (d->qn && (d->qt[d->qh] <= want + 0.001 || (first && !f))) {
    if (f) p_av_frame_free(&f);
    f = d->q[d->qh];
    d->qh = (d->qh + 1) % QN;
    d->qn--;
    pthread_cond_signal(&d->cv);
  }
  pthread_mutex_unlock(&d->mu);
  if (f) {   /* the texture keeps it until the next frame is due */
    if (!pic->tex || pic->tw != f->width || pic->th != f->height) {
      if (pic->tex) SDL_DestroyTexture(pic->tex);
      SDL_SetHint("SDL_RENDER_SCALE_QUALITY", "linear");
      pic->tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_IYUV, SDL_TEXTUREACCESS_STREAMING, f->width, f->height);
      SDL_SetHint("SDL_RENDER_SCALE_QUALITY", "nearest");
      pic->tw = f->width; pic->th = f->height;
    }
    if (pic->tex) {
      SDL_UpdateYUVTexture(pic->tex, 0, f->data[0], f->linesize[0], f->data[1], f->linesize[1], f->data[2], f->linesize[2]);
      pic->shown = d;
      pic->n++;
    }
    p_av_frame_free(&f);
  }
  return pic->tex && pic->shown == d;
}
static Pic g_movie_pic, g_comm_pic;
static u32 g_lut[256];   /* the screen's colours (ARGB), as last presented */

/* the movie time to show: the HD sound's clock while it plays (less the
   output's delay), else the game's frame time and the time since the game
   showed it (up to its next frame), so the picture runs at the mp4's rate
   and not only at the game's */
static double hd_want(void) {
  double want = H.want, el = now_s() - H.frame_at;
  if (el > 0) want += el < H.frame_s ? el : H.frame_s;
  pthread_mutex_lock(&g_amu);
  if (g_adec && g_adec == H.cur && H.cur->aligned) want = H.cur->at - 0.03;
  pthread_mutex_unlock(&g_amu);
  return want;
}

/* the screen the game last presented (its DIB: the same memory throughout) */
static const u8 *g_bits;
static int g_bw, g_bh, g_bpitch;
static void *g_ren;
static pthread_t g_game_thread;
static int g_game_thread_set;

/* draw the HD picture with the game's drawing over it; fresh: the game has
   just presented (the overlay is computed again) */
static int hd_draw(void *ren, const u8 *bits, int w, int h, int pitch, const u32 *lut, int fresh) {
  int have = H.ref_ok && w == 640 && h == 480 && H.cur && !H.cur->failed;
  if (!have) return 0;
  int got = upload(ren, H.cur, hd_want(), &g_movie_pic);
  static int seen;
  if (got) { H.pic_ok = 1; if (g_movie_pic.n != seen) { seen = g_movie_pic.n; H.n_new++; } }
  else if (fresh) H.n_held++;
  /* no frame of this branch decoded yet (it has just been opened): the last
     picture stays (between branches) or the screen is black (at the start),
     for up to 2 s, rather than the game's own picture flashing up first */
  else if (now_s() - H.cur->opened > 2.0) return 0;
  else if (!fresh) return 1;   /* (a redraw: nothing new) */
  if (!H.ovl) {
    H.ovl = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 640, 480);
    if (H.ovl) SDL_SetTextureBlendMode(H.ovl, 1);   /* SDL_BLENDMODE_BLEND */
  }
  if (fresh && H.ovl) {
    /* the game's own drawing over the movie, everything else transparent */
    for (int y = 0; y < 480; y++) {
      const u8 *s = bits + (pitch < 0 ? (h - 1 - y) * -pitch : y * pitch);
      const u8 *r = H.ref + y * 640;
      u32 *o = H.ovl_px + y * 640;
      for (int x = 0; x < 640; x++) o[x] = s[x] != r[x] ? lut[s[x]] : 0;
    }
    SDL_UpdateTexture(H.ovl, 0, H.ovl_px, 640 * 4);
  }
  SDL_RenderClear(ren);
  if (H.pic_ok && g_movie_pic.tex) {
    /* the picture's brightness follows the palette (the end fade) */
    int sum = 0;
    for (int i = 0; i < 256; i++) sum += (lut[i] & 0xff) + (lut[i] >> 8 & 0xff) + (lut[i] >> 16 & 0xff);
    static int peak;
    if (sum > peak || H.last_frame == 1) peak = sum;
    int mod = peak ? sum * 255 / peak : 255;
    SDL_SetTextureColorMod(g_movie_pic.tex, mod, mod, mod);
    /* the picture across the whole output (not the game's 4:3 area: no bars
       at the sides on a wide screen), in its own aspect, centred; on an
       output wider than the picture, as high as the output */
    int ow = 0, oh = 0;
    SDL_RenderSetLogicalSize(ren, 0, 0);   /* (output pixels for the picture) */
    SDL_GetRendererOutputSize(ren, &ow, &oh);
    int pw = ow, ph = (int)((long)ow * g_movie_pic.th / g_movie_pic.tw);
    if (ph > oh) { ph = oh; pw = (int)((long)oh * g_movie_pic.tw / g_movie_pic.th); }
    SDL_Rect dst = {(ow - pw) / 2, (oh - ph) / 2, pw, ph};
    SDL_RenderCopy(ren, g_movie_pic.tex, 0, &dst);
    SDL_RenderSetLogicalSize(ren, 640, 480);   /* (the game's drawing, and the mouse, in 640x480 again) */
  }
  if (H.ovl) SDL_RenderCopy(ren, H.ovl, 0, 0);
  SDL_RenderPresent(ren);
  return 1;
}

/* video.c: draw the screen with the HD frame; 0 = not now (draw as usual).
   bits: 8-bit rows (pitch < 0: bottom-up); lut: ARGB per colour. */
int sa_hd_present(void *ren, const u8 *bits, int w, int h, int pitch, const u32 *lut) {
  memcpy(g_lut, lut, sizeof g_lut);
  g_bits = bits; g_bw = w; g_bh = h; g_bpitch = pitch; g_ren = ren;
  if (!g_game_thread_set) { g_game_thread = pthread_self(); g_game_thread_set = 1; }
  if (!H.on || !H.active) { H.shown_hd = 0; return 0; }
  pthread_mutex_lock(&H.mu);
  int ok = hd_draw(ren, bits, w, h, pitch, lut, 1);
  H.shown_hd = ok;
  if (!ok && H.cur && ++H.n_low <= 4 && getenv("WC3SA_HDLOG"))
    sa_log("hd game picture %s: ref %d frame %d %dx%d failed %d opened %.2f s ago\n", H.name, H.ref_ok, H.last_frame, w, h, H.cur->failed, now_s() - H.cur->opened);
  pthread_mutex_unlock(&H.mu);
  return ok;
}

/* between the game's frames (while it waits for its next one: the sound
   position polls, Sleep): the next HD frame when it is due. On the game's
   thread only (it owns the renderer). */
void sa_hd_tick(void) {
  if (!H.on || !H.active || !H.shown_hd || !g_game_thread_set || !pthread_equal(pthread_self(), g_game_thread)) return;
  static double last;
  double t = now_s();
  if (t - last < 0.004) return;   /* (the polls come thousands of times a second) */
  last = t;
  pthread_mutex_lock(&H.mu);
  Dec *d = H.cur;
  if (d && !d->failed && H.pic_ok && g_movie_pic.shown == d) {
    double want = hd_want();
    pthread_mutex_lock(&d->mu);
    int due = d->qn && d->qt[d->qh] <= want + 0.001;
    pthread_mutex_unlock(&d->mu);
    if (due) hd_draw(g_ren, g_bits, g_bw, g_bh, g_bpitch, g_lut, 0);
  }
  pthread_mutex_unlock(&H.mu);
}

/* video.c, after drawing the screen: the HD comm clip over the VDU where
   the screen still shows the game's clip frame (anything the game drew
   over it stays on top) */
void sa_hd_comm_draw(void *ren, const u8 *bits, int w, int h, int pitch) {
  if (!H.on || !C.open || !C.ref_ok || w != 640 || h != 480) return;
  pthread_mutex_lock(&H.mu);
  int same = 0;
  for (int y = 0; y < C.h; y++) {
    const u8 *s = bits + (pitch < 0 ? (h - 1 - C.y - y) * -pitch : (C.y + y) * pitch) + C.x, *r = C.ref + y * C.w;
    for (int x = 0; x < C.w; x++) same += s[x] == r[x];
  }
  /* (not on the VDU just now, e.g. another page: the screen as drawn) */
  if (same * 100 >= C.w * C.h * 85 && upload(ren, C.dec, C.want, &g_comm_pic)) {
    SDL_Rect dst = {C.x, C.y, C.w, C.h};
    SDL_RenderCopy(ren, g_comm_pic.tex, 0, &dst);
    if (!C.ovl || C.ow != C.w || C.oh != C.h) {
      if (C.ovl) SDL_DestroyTexture(C.ovl);
      C.ovl = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, C.w, C.h);
      if (C.ovl) SDL_SetTextureBlendMode(C.ovl, 1);
      C.ow = C.w; C.oh = C.h;
    }
    if (C.ovl && same < C.w * C.h) {
      for (int y = 0; y < C.h; y++) {
        const u8 *s = bits + (pitch < 0 ? (h - 1 - C.y - y) * -pitch : (C.y + y) * pitch) + C.x, *r = C.ref + y * C.w;
        u32 *o = C.ovl_px + y * C.w;
        for (int x = 0; x < C.w; x++) o[x] = s[x] != r[x] ? g_lut[s[x]] : 0;
      }
      SDL_UpdateTexture(C.ovl, 0, C.ovl_px, C.w * 4);
      SDL_RenderCopy(ren, C.ovl, 0, &dst);
    }
  }
  pthread_mutex_unlock(&H.mu);
}

void sa_hd_init(void) {
  const char *e = getenv("WC3SA_HDMOVIES");
  if (e && !strcmp(e, "0")) return;
  if (e && *e && strcmp(e, "1")) snprintf(H.dir, sizeof H.dir, "%s", e);
  else {
    char real[512];   /* (WC3W.EXE in the run folder may be a link to the GOG install) */
    snprintf(H.dir, sizeof H.dir, "%s", realpath(sa_exe_path, real) ? real : sa_exe_path);
    char *sl = strrchr(H.dir, '/');
    snprintf(sl ? sl + 1 : H.dir, sizeof H.dir - (sl ? sl + 1 - H.dir : 0), "Master_FMVs_Upscaled");
  }
  char ini[600];
  snprintf(ini, sizeof ini, "%s/movies.ini", H.dir);
  if (access(H.dir, R_OK) != 0) { sa_log("hd movies: no folder %s (the game's own movies)\n", H.dir); return; }
  if (!av_load()) { sa_log("hd movies: off (the game's own movies)\n"); return; }
  ini_load(ini);
  char dir[600];
  snprintf(dir, sizeof dir, "%s/inflight", H.dir);
  DIR *dd = opendir(dir);
  for (struct dirent *e; dd && (e = readdir(dd));)
    if (strlen(e->d_name) < 48) {
      g_inflight = realloc(g_inflight, (g_ninflight + 1) * sizeof *g_inflight);
      snprintf(g_inflight[g_ninflight++], 48, "%s", e->d_name);
    }
  if (dd) closedir(dd);
  H.on = 1;
  const char *ae = getenv("WC3SA_HDAUDIO");
  H.audio_opt = !(ae && !strcmp(ae, "0"));
  port_movie_hook = hook;
  sa_log("hd movies: %s (%d movies.ini entries, %d comm clips)\n", H.dir, g_nini, g_ninflight);
}
