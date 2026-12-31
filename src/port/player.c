/* The movie player (WC3W.EXE 0x41b700-0x41cd25): Movie_Play and the
   MoviePlayer subclass of SigMovie that decodes and shows each frame, the
   window-message hook used while a movie plays, skip / gamma keys, the
   half-resolution DirectDraw path, the end fade, and the small streamer
   wrapper used for in-flight comm videos (InflightMovie).

   A movie is one MVE stream of BRCH-separated segments. Movie_Play plays
   the segment g_MovieBranch[0] and then asks the gameflow
   (Gameflow_HandleMovie) what comes next, until a seek fails. While a
   segment plays, PresentFrame hands the next queued segment
   (g_MovieBranch[1 + g_MovieBranchIdx]) to a helper thread that seeks the
   stream while the critical section is released. */
#include "../movie.h"
#include "../crt.h"

PortMovieHook port_movie_hook;

/* ---- original globals */
#define g_MoviePlayer GLOBAL(0x004a24cc, MoviePlayer *P32)
#define g_MovieFramesShown GLOBAL(0x004a24bc, s32)
#define g_MovieFramesLate GLOBAL(0x004a24e0, s32)
#define g_MovieSubBuf GLOBAL(0x004a24c0, u8 *P32)       /* 640x38 subtitle strip */
#define g_MovieSkip GLOBAL(0x004a24c4, u8)
#define g_MovieJoySkip GLOBAL(0x004a24c8, u8)
#define g_MovieLastShot GLOBAL(0x004a24d0, u8)
#define g_MovieBranchIdx GLOBAL(0x004a24d4, s32)
#define g_CreditsPlayer GLOBAL(0x004a24d8, u8 *P32)
#define g_GammaKeyRepeat GLOBAL(0x004a24e4, s32)
#define g_MovieBranch ((u32 *)0x004aaa50)            /* [0] current, [1+i] queued */
#define g_MovieBranchSubs ((void *P32 *)0x004aaa80)
#define g_MoviePalette GLOBAL(0x004aacf8, u8 *P32)
#define g_JoyLastPress GLOBAL(0x004aad00, s64)
#define g_JoyHeld GLOBAL(0x004aabe8, u8)
#define g_DoublePressTicks GLOBAL(0x004aabf0, s64)
#define g_PaletteRGB6 ((u8 *)0x004a9778)
#define g_PerfFrequency GLOBAL(0x004a9768, s64)
#define g_MovieLock ((void *)0x004a9a80)
#define g_HalfResOk GLOBAL(0x0049f73c, u8)
#define g_HalfResOption GLOBAL(0x0049f740, u8)
#define g_Gamma GLOBAL(0x0049f744, u32)
#define g_ScreenBuf GLOBAL(0x0049f980, u8 *P32 *P32)
#define g_GameUpdates GLOBAL(0x0049f98c, u8)          /* cleared while a movie plays */
#define g_MenuCommand GLOBAL(0x0049f988, u8)
#define g_Paused GLOBAL(0x0049f984, u8)
#define g_Fading GLOBAL(0x0049f9a0, u8)
#define g_AppActive GLOBAL(0x004a7e48, u8)
#define g_DDPrimary GLOBAL(0x004a3294, void *P32)
#define g_DDBack GLOBAL(0x004a3298, void *P32)
#define g_DDHalfRes GLOBAL(0x004a329c, void *P32)
#define g_ScreenPitch GLOBAL(0x004a32ac, s32)
#define g_KeyDown ((volatile u8 *)0x004b2180)
#define g_KeyEventCount GLOBAL(0x004a7e28, u32)
typedef struct { s32 key, unk, type; } KeyEvent;
#define g_KeyEvents ((KeyEvent *)0x004b2208)
#define g_JoyEnabled GLOBAL(0x004a7e30, u8)
#define g_JoyButtons (*(volatile u8 *)0x004b2334)
#define MOVIEPLAYER_VTABLE ((const SigMovieVtbl *)0x0049bc58)
#define CB_READ ((XlReadFn)0x0041c1c0)
#define CB_SEEK ((XlSeekFn)0x0041c1e0)
#define S_SIGSTREAMER_INIT ((const char *)0x004a2584)
#define S_SIGMOVIE_INIT ((const char *)0x004a256c)
#define S_NO_THREAD ((const char *)0x004a2554)
#define S_BAD_BRANCH ((const char *)0x004a2534)
#define S_INFLIGHT_MEM ((const char *)0x004a2524)
#define S_INFLIGHT_INIT ((const char *)0x004a2500)
#define S_INFLIGHT_XAN ((const char *)0x004a24e8)

/* ---- original functions */
#define Palette_ApplyGamma ORIG(0x004607a9, void(__cdecl *)(u8 *, s32))
#define DDSurface_ColorFill ORIG(0x00431390, void(__cdecl *)(void *, u32))
#define Video_ClearScreen ORIG(0x004057e0, void(__cdecl *)(void))
#define Video_SetPaletteRange ORIG(0x00405760, void(__cdecl *)(u8 *, s32, s32))
#define Video_LockSurface ORIG(0x00404a70, u8 *(__cdecl *)(void))
#define Video_UnlockSurface ORIG(0x00404b20, void(__cdecl *)(void))
#define Video_BuildGammaTable ORIG(0x0041db50, void(__cdecl *)(u32))
#define Video_CreateHalfResSurface ORIG(0x004313d0, u8(__cdecl *)(void))
#define Subtitle_Render ORIG(0x00446830, void(__cdecl *)(void *, u8 *))
#define Keyboard_Poll ORIG(0x00482920, void(__cdecl *)(void))
#define Joystick_ReadButtons ORIG(0x00482ba0, void(__cdecl *)(void))
#define Timer_QueryPerfCounter ORIG(0x0041f520, s64(__cdecl *)(void))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define WndProc_PushHandler ORIG(0x00483090, void(__cdecl *)(void *))
#define WndProc_RemoveHandler ORIG(0x004830d0, void(__cdecl *)(void *))
#define WndProc_Default ORIG(0x00483240, void(__cdecl *)(HANDLE, u32, u32, u32))
#define Movie_PickFont ORIG(0x0040fce0, u8(__cdecl *)(s32))
#define MovieText_SelectFont ORIG(0x004467d0, void(__cdecl *)(u32))
#define MovieText_ClearFont ORIG(0x00446820, void(__cdecl *)(void))
#define Mem_Calloc ORIG(0x00480dae, u8 *(__cdecl *)(u32, u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define DSound_GetPrimaryBuffer ORIG(0x0041e0f0, void *(__cdecl *)(void))
#define DSound_GetDevice ORIG(0x0041e0e0, void *(__cdecl *)(void))
#define Gameflow_HandleMovie ORIG(0x0040fd20, void(__cdecl *)(s32 *))
#define Lib_Free ORIG(0x004563d0, void(__cdecl *)(void *))
#define op_new ORIG(0x00491080, void *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define ll_div ORIG(0x00490890, s64(__stdcall *)(s64, s64))
typedef HANDLE(__stdcall *CreateThreadFn)(void *, u32, void *, void *, u32, u32 *);
#define k_CreateThread NAT(*(CreateThreadFn P32 *)0x004b5320)
#define k_TerminateThread NAT(*(BOOL(__stdcall *P32 *)(HANDLE, u32))0x004b531c)
#define k_CloseHandle NAT(*(BOOL(__stdcall *P32 *)(HANDLE))0x004b5314)

#define COM(obj, off, type) ((type)((*(void *P32 *P32 *)(obj))[(off) / 4]))
typedef s32(__stdcall *DdsLockFn)(void *, void *, void *, u32, void *);
typedef s32(__stdcall *DdsUnlockFn)(void *, void *);
typedef s32(__stdcall *DdsBltFn)(void *, void *, void *, void *, u32, void *);
typedef s32(__stdcall *DdsFlipFn)(void *, void *, u32);
typedef void(__thiscall *MpStopFn)(MoviePlayer *);
#define MP_StopAudio(mp) ((MpStopFn)((void *P32 *)(mp)->base.vtable)[5])(mp)

static void load_palette(void) {
  mem_cpy(g_PaletteRGB6, g_MoviePalette, 0x300);
  Palette_ApplyGamma(g_PaletteRGB6, 0x100);
}

/* 0041bfa0 */
u8 *__cdecl Movie_GetPalette(void) { return g_MoviePalette; }

/* 0041bb80: clear and lock the 320x165 half-resolution surface. */
u8 *__cdecl DDHalfRes_ClearAndLock(void) {
  u32 desc[0x1b];
  DDSurface_ColorFill(g_DDHalfRes, 0);
  mem_set(desc, 0, sizeof desc);
  desc[0] = 0x6c;
  COM(g_DDHalfRes, 0x64, DdsLockFn)(g_DDHalfRes, 0, desc, 1, 0);
  return (u8 *)desc[9];                  /* lpSurface */
}

/* 0041bbd0: unlock it and stretch it to the screen (rows 75-405); a failed
   blit turns the half-resolution mode off. */
void __cdecl DDHalfRes_BltToScreen(void) {
  s32 src[4] = {0, 0, 320, 165}, dst[4] = {0, 75, 640, 405};
  u32 fx[25];
  mem_set(fx, 0, sizeof fx);
  fx[0] = 100;
  fx[2] = 0xcc0020;                      /* SRCCOPY */
  COM(g_DDHalfRes, 0x80, DdsUnlockFn)(g_DDHalfRes, 0);
  if (COM(g_DDBack, 0x14, DdsBltFn)(g_DDBack, dst, g_DDHalfRes, src, 0x1020000, fx) != 0) {
    g_HalfResOk = 0;
    g_HalfResOption = 0;
  }
}

/* 0041bc80: copy `rows` 640-byte rows to the screen. */
void __cdecl Screen_CopyRows(u8 *dst, const u8 *src, u32 rows) {
  if (g_ScreenPitch == 640) { mem_cpy(dst, src, rows * 640); return; }
  while (rows--) { mem_cpy(dst, src, 640); dst += g_ScreenPitch; src += 640; }
}

/* frame position on the screen: centred, or doubled for pixel-doubled
   frames */
static s32 frame_offset(const StreamHandler *s) {
  s32 half = g_ScreenPitch / 2;
  if (g_HalfResOption && !g_HalfResOk) return (240 - s->height) * half * 2 + 320 - s->width;
  return ((480 - s->height) & ~1) * half - s->width / 2 + 320;
}

/* 0041bce0: a double press of joystick button 1 or 2 skips the movie. */
void __cdecl MoviePlayer_CheckSkipButton(void) {
  if (!(g_JoyEnabled & 3)) return;
  Joystick_ReadButtons();
  if (g_JoyButtons & 3) {
    if (g_JoyHeld) return;
    s64 now = Timer_QueryPerfCounter();
    if (g_JoyLastPress != 0 && now - g_JoyLastPress < g_DoublePressTicks) {
      g_MovieSkip = 1;
      g_MovieJoySkip = 1;
    }
    g_JoyLastPress = now;
    g_JoyHeld = 1;
  } else if (g_JoyHeld == 1) {
    g_JoyHeld = 0;
    g_JoyLastPress = Timer_QueryPerfCounter();
  }
}

/* 0041be00: Escape pressed (an event or held), or a skip request. */
s32 __cdecl Movie_CheckSkip(void) {
  u32 n = g_KeyEventCount, i = 0;
  int found = n != 0;
  KeyEvent ev;
  if (found) ev = g_KeyEvents[0];
  while (found && !(ev.key == 1 && ev.type == 1)) {
    found = ++i < n;
    if (found) ev = g_KeyEvents[i];
  }
  if (g_MovieSkip) { g_MovieSkip = 0; return 1; }
  if ((found && ev.key == 1) || g_KeyDown[1] == 1) return 1;
  return 0;
}

/* 0041bed0: Ctrl (or key 0x55) with Left / Right steps the gamma, once
   per press. */
void __cdecl Gamma_HandleKeys(void) {
  if (g_KeyDown[0x1d] != 1 && g_KeyDown[0x55] != 1) { g_GammaKeyRepeat = 0; return; }
  s32 rep = g_GammaKeyRepeat;
  u32 g = g_Gamma;
  if (g_KeyDown[0x4b] == 1) { if (!rep && g > 0x1e) g -= 10; }
  else if (g_KeyDown[0x4d] == 1) { if (!rep && g < 0x80) g += 10; }
  else { g_GammaKeyRepeat = 0; return; }
  g_Gamma = g;
  if (rep) return;
  Video_BuildGammaTable(g);
  load_palette();
  Video_SetPaletteRange(g_PaletteRGB6, 0, 0x100);
  g_GammaKeyRepeat++;
}

/* 0041bdb0: run on the seek thread. */
void __fastcall MoviePlayer_SeekBranch(MoviePlayer *mp) {
  mp->seek_state = 1;
  s32 ok = SigStreamer_SeekBranch(mp->base.stream, g_MovieBranch[1 + g_MovieBranchIdx]);
  mp->base.seeking = 0;
  mp->seek_state = ok ? 4 : 2;
}

/* 0041b700 */
u32 __stdcall Movie_StreamThread(void *arg) {
  (void)arg;
  for (;;) {
    EnterCriticalSection(g_MovieLock);
    if (g_MoviePlayer->base.seeking) MoviePlayer_SeekBranch(g_MoviePlayer);
    LeaveCriticalSection(g_MovieLock);
    Sleep(0);
  }
}

/* 0041b740 (vtable 0): decode the head frame and show it, unless `late`
   (sound underrun) and the palette did not change. Returns 0 to stop the
   movie (skip). */
s32 __thiscall MoviePlayer_PresentFrame(MoviePlayer *mp, s32 late) {
  SigMovie *m = &mp->base;
  StreamHandler *st = &m->stream->base;
  u8 *screen = 0;
  u8 shot = m->shots[m->head];
  u8 new_pal = shot != g_MovieLastShot;
  g_MovieLastShot = shot;
  void *frame = m->frames[m->head];
  if (new_pal) NAT(st->vtable->getPalette)(st, shot, &g_MoviePalette);
  XanDecoder_DecodeFrame(g_MoviePlayer->decoder, frame, 0);
  if (new_pal && !g_DDBack) {
    load_palette();
    if (g_DDPrimary) DDSurface_ColorFill(g_DDPrimary, 0);
    else Video_ClearScreen();
    Video_SetPaletteRange(g_PaletteRGB6, 0, 0x100);
  }
  u8 skip_draw = (late & 1) && !new_pal;
  if (skip_draw) g_MovieFramesLate++;
  else if (g_HalfResOk && g_HalfResOption && g_DDBack) {
    u8 *p = DDHalfRes_ClearAndLock();
    if (p) {
      XanDecoder_CopyFrame(g_MoviePlayer->decoder, p, 320, 1);
      DDHalfRes_BltToScreen();
    }
    if (!(screen = Video_LockSurface())) return 1;
  } else {
    if (!(screen = Video_LockSurface())) return 1;
    XanDecoder_CopyFrame(g_MoviePlayer->decoder, screen + frame_offset(st), g_ScreenPitch, 1);
    if (port_movie_hook)
      port_movie_hook(MOVIE_FRAME, screen, frame_offset(st), g_ScreenPitch, (s32)m->frame_no[m->head],
                      g_HalfResOption && !g_HalfResOk ? st->width * 2 | st->height * 2 << 16   /* pixel-doubled */
                                                      : st->width | st->height << 16);
  }
  if (m->texts[m->head]) Subtitle_Render(m->texts[m->head], g_MovieSubBuf);
  if (!skip_draw) {
    if (st->language >= 0 || g_MovieBranchSubs[g_MovieBranchIdx])
      Screen_CopyRows(screen + g_ScreenPitch * 440, g_MovieSubBuf, 38);
    if (new_pal && g_DDBack) {
      load_palette();
      COM(g_DDBack, 0x80, DdsUnlockFn)(g_DDBack, 0);
      DDSurface_ColorFill(g_DDPrimary, 0);
      Video_SetPaletteRange(g_PaletteRGB6, 0, 0x100);
      COM(g_DDPrimary, 0x2c, DdsFlipFn)(g_DDPrimary, 0, 1);
    } else {
      Video_UnlockSurface();
    }
  }
  g_MovieFramesShown++;
  Keyboard_Poll();
  Gamma_HandleKeys();
  MoviePlayer_CheckSkipButton();
  if (Movie_CheckSkip()) return 0;
  while (g_Paused && !g_AppActive) Keyboard_Poll();
  if (g_KeyDown[0x54] == 1) {            /* pause: stop the sound until released */
    MP_StopAudio(mp);
    while (g_KeyDown[0x54] == 1) Keyboard_Poll();
  }
  /* segment fully read: seek to the next queued one on the helper thread */
  if (m->frames_left <= 0 && g_MovieBranch[1 + g_MovieBranchIdx] < st->branch_count) {
    if (mp->seek_state == 0) {
      mp->seek_state = 1;
      m->seeking = 1;
      LeaveCriticalSection(g_MovieLock);
    }
    if (m->frames_pending <= 1) while (*(volatile u32 *)&mp->seek_state & 1) Sleep(0);
    if (mp->seek_state & 4) {
      g_MovieBranchIdx++;
      if (g_MovieBranchSubs[g_MovieBranchIdx]) Subtitle_Render(g_MovieBranchSubs[g_MovieBranchIdx], g_MovieSubBuf);
      EnterCriticalSection(g_MovieLock);
      mp->seek_state = 0;
      m->frames_pending = 0x7fffffff;
      m->frames_left = 0x7fffffff;
    }
  }
  return 1;
}

/* 0041c9a0: draw the last frame again (twice: both buffers). */
void __cdecl Movie_BlitFrame(void) {
  if (!g_MovieFramesShown) return;
  MoviePlayer *mp = g_MoviePlayer;
  for (int pass = 0; pass < 2; pass++) {
    if (g_HalfResOk && g_HalfResOption && g_DDBack) {
      u8 *p = DDHalfRes_ClearAndLock();
      if (p) {
        XanDecoder_CopyFrame(g_MoviePlayer->decoder, p, 320, 1);
        DDHalfRes_BltToScreen();
      }
      if (!Video_LockSurface()) return;
      Video_UnlockSurface();
    } else {
      u8 *s = Video_LockSurface();
      if (!s) return;
      XanDecoder_CopyFrame(g_MoviePlayer->decoder, s + frame_offset(&g_MoviePlayer->base.stream->base),
                           g_ScreenPitch, 1);
      Video_UnlockSurface();
    }
  }
  (void)mp;
}

/* 0041cba0: fade the palette to black over 16 steps of 1/20 s. The palette
   is first clipped to 6 bits and its entry 256 set white (3 bytes past the
   end, as in the original). */
void __cdecl Movie_FadeOut(void) {
  u8 *pal = g_MoviePalette, orig[0x300];
  s32 level[64];
  for (int i = 0; i < 0x300; i++) pal[i] &= 0x3f;
  pal[0x300] = pal[0x301] = pal[0x302] = 0x3f;
  mem_cpy(orig, pal, 0x300);
  for (int i = 0; i < 64; i++) level[i] = i * 16;
  s64 t = Timer_QueryPerfCounter();
  s64 step = ll_div(g_PerfFrequency, 20);
  g_Fading = 1;
  for (int n = 0; n < 16;) {
    if (Timer_QueryPerfCounter() - t < step) continue;
    t += step;
    for (int i = 0; i < 64; i++) level[i] -= i;
    for (int k = 0; k < 0x300; k++) pal[k] = (u8)(level[orig[k]] / 16);
    n++;
    Video_SetPaletteRange(pal, 0, 0x100);
  }
  g_Fading = 0;
  mem_set(orig, 0, sizeof orig);
  Video_SetPaletteRange(orig, 0, 0x100);
}

/* 0041c700: window-message hook while a movie or the credits play.
   Returns 1 if the message was handled. */
u8 __cdecl Movie_WndProc(HANDLE hwnd, u32 msg, u32 wp, u32 lp) {
  switch (msg) {
  case 2:                                /* WM_DESTROY: let the credits thread stop */
    if (g_CreditsPlayer) {
      u8 *st = g_CreditsPlayer + 0x368;
      if (*st == 1) *st |= 0x80;
      while (*(volatile u8 *)(g_CreditsPlayer + 0x368)) Sleep(1);
    }
    return 0;
  case 7: case 8: case 0x1c: case 0x116: /* focus / activation / menu */
    if (g_MoviePlayer) MP_StopAudio(g_MoviePlayer);
    if (g_CreditsPlayer) { *(u32 *)(g_CreditsPlayer + 0x36c) = 0; *(u32 *)(g_CreditsPlayer + 0x370) = 0; }
    return 0;
  case 0xf:                              /* WM_PAINT */
    if (!g_MoviePlayer) return 0;
    WndProc_Default(hwnd, msg, wp, lp);
    Movie_BlitFrame();
    return 1;
  case 0x111:                            /* WM_COMMAND 40002 */
    if (!g_MoviePlayer || (u16)wp != 0x9c42) return 0;
    g_MenuCommand = 1;
    WndProc_Default(hwnd, msg, wp, lp);
    g_MenuCommand = 0;
    if (g_HalfResOk && g_DDBack && !g_DDHalfRes && !Video_CreateHalfResSurface()) {
      g_HalfResOk = 0;
      g_HalfResOption = 0;
    }
    return 0;
  case 0x203: case 0x206:                /* double click skips */
    g_MovieSkip = 1;
    return 0;
  }
  return 0;
}

/* 0041bfb0: reopen a movie file that lies inside a .tre directly, so that
   the stream reads it unbuffered; the stream's file_base becomes the
   member's offset. */
s32 __thiscall Movie_ReopenDirect(FileBase *f, SigStreamer *s) {
  HANDLE P32 h;
  if (f->is_open && !(f->flags & 0x40)) {
    FileBase *r = f->root ? (FileBase *)f->root : f;
    if (File_OpenWin32(r->name, 1, &h, 0x20000000) == 0) {
      s32 pos = f->pos;
      File_Close(f);
      s->base.file_base = f->base_offset;
      f->pos = f->base_offset + pos;
      if (f->root) f->size = f->root->size;
      f->os_pos = 0;
      f->base_offset = 0;
      f->parent = 0;
      f->root = 0;
      f->is_open = 1;
      f->handle = h;
    }
  }
  return 1;
}

/* 0041c6e0 */
MoviePlayer *__thiscall MoviePlayer_DeletingDtor(MoviePlayer *mp, u32 flags) {
  SigMovie_dtor(&mp->base);
  if (flags & 1) Lib_Free(mp);
  return mp;
}

/* 0041c240: play a movie. language < 0 hides subtitles; `sound` uses
   DirectSound; `fade` fades out at the end if any frame was shown. The
   gameflow passes (name, 1, language, sound, fade, 0x12f, 0x87); argument
   2 is unused except that the font byte is stored in its slot, and the
   last two are unused. */
s32 __cdecl Movie_Play(const char *name, u32 arg2, s32 language, u8 sound, u8 fade) {
  FileBase file;
  MoviePlayer mp;
  u32 tid;
  SigMovie_ctor(&mp.base);
  mp.thread = 0;
  mp.decoder = 0;
  mp.seek_state = 0;
  g_MovieFramesShown = 0;
  g_MoviePlayer = &mp;
  g_MovieFramesLate = 0;
  g_JoyLastPress = 0;
  g_JoyHeld = 0;
  file.cleanup.next = 0;
  file.cleanup.callback = 0;
  file.is_open = 0;
  file.name[0x4f] = 0;
  file.name[0] = 0;
  file.flags = 0;
  g_MovieBranchIdx = 0;
  mp.base.vtable = MOVIEPLAYER_VTABLE;
  g_MovieLastShot = 0xff;
  File_Open(&file, name, 1, 1, 0);
  if (port_movie_hook) port_movie_hook(MOVIE_OPEN, name, 0, 0, 0, 0);
  void *mem = XL_new(0xb0);
  SigStreamer *s = mem ? SigStreamer_ctor(mem) : 0;
  StreamHandler *st = &s->base;
  if (!((XlInitCbFn)st->vtable->initStreamer_callbacks)(st, CB_READ, (u32)&file, CB_SEEK, (u32)&file, 0))
    FatalError(S_SIGSTREAMER_INIT, name);
  NAT(st->vtable->setLanguage)(st, (s8)language);
  Keyboard_Poll();
  WndProc_PushHandler((void *)0x0041c700);
  Movie_ReopenDirect(&file, s);
  NAT(st->vtable->getPalette)(st, st->shot, &g_MoviePalette);
  g_GameUpdates = 0;
  u8 font = Movie_PickFont(1);
  if (st->width != 320 || st->height != 165) g_HalfResOk = g_HalfResOption = 0;
  if (g_HalfResOk && g_DDBack && !g_DDHalfRes && !Video_CreateHalfResSurface()) g_HalfResOk = 0;
  mp.decoder = XanDecoder_Create(st->width, st->height, g_HalfResOption && !g_HalfResOk ? 1 : 0, st->version);
  g_MovieSubBuf = Mem_Calloc(0x5f00, 1);
  void *primary = sound ? DSound_GetPrimaryBuffer() : 0;
  void *ds = sound ? DSound_GetDevice() : 0;
  if (!SigMovie_Init(&mp.base, ds, primary, s, 0)) FatalError(S_SIGMOVIE_INIT);
  EnterCriticalSection(g_MovieLock);
  mp.thread = k_CreateThread(0, 0, (void *)0x0041b700, 0, 0, &tid);
  if (!mp.thread) FatalError(S_NO_THREAD);
  if (!SigStreamer_SeekBranch(s, g_MovieBranch[0])) FatalError(S_BAD_BRANCH);
  /* the original passes argument 2's slot with the font in its low byte */
  MovieText_SelectFont((arg2 & ~0xffu) | font);
  g_MovieSkip = 0;
  g_DoublePressTicks = ll_div(g_PerfFrequency, 3);
  Video_ClearScreen();
  mem_set(*g_ScreenBuf, 0, 640 * 480);
  Video_BuildGammaTable(g_Gamma);
  load_palette();
  Video_SetPaletteRange(g_PaletteRGB6, 0, 0x100);
  do {
    g_MovieJoySkip = 0;
    while (XL_read_ahead(st)) {}
    if (g_MovieBranchSubs[0]) Subtitle_Render(g_MovieBranchSubs[0], g_MovieSubBuf);
    Keyboard_Poll();
    if (port_movie_hook) port_movie_hook(MOVIE_SEGMENT, g_MovieBranch, st->frame_us, (s32)mp.base.dsbuffer, 0, 0);
    SigMovie_RunFrames(&mp.base, 0x7fffffff);
    if (mp.seek_state) {                 /* a seek was in flight: take the lock back */
      EnterCriticalSection(g_MovieLock);
      mp.seek_state = 0;
    }
    Movie_BlitFrame();
    if (g_MovieJoySkip) while (g_JoyButtons & 3) Joystick_ReadButtons();
    Gameflow_HandleMovie(0);
    g_MovieBranchIdx = 0;
  } while (SigStreamer_SeekBranch(s, g_MovieBranch[0]));
  if (fade && g_MovieFramesShown > 0) {
    Movie_FadeOut();
    Video_ClearScreen();
    mem_set(*g_ScreenBuf, 0, 640 * 480);
  }
  if (port_movie_hook) port_movie_hook(MOVIE_CLOSE, 0, 0, 0, 0, 0);
  k_TerminateThread(mp.thread, 0);
  k_CloseHandle(mp.thread);
  LeaveCriticalSection(g_MovieLock);
  WndProc_RemoveHandler((void *)0x0041c700);
  g_GameUpdates = 1;
  g_MoviePlayer = 0;
  Mem_Free(g_MovieSubBuf);
  g_MovieSubBuf = 0;
  if (s) NAT(st->vtable->deleting_dtor)(st, 1);
  XanDecoder_Destroy(mp.decoder);
  MovieText_ClearFont();
  File_Close(&file);
  SigMovie_dtor(&mp.base);
  return 1;
}

/* ---- in-flight comm videos */

static void inflight_free(InflightMovie *v) {
  if (v->streamer) NAT(v->streamer->base.vtable->deleting_dtor)(&v->streamer->base, 1);
  if (v->file) { File_Close(v->file); op_delete(v->file); }
  XanDecoder_Destroy(v->decoder);
}

/* 0041c040 */
void __fastcall InflightMovie_Close(InflightMovie *v) {
  inflight_free(v);
  v->streamer = 0;
  v->file = 0;
  v->decoder = 0;
}

/* 0041c090: open a movie by name, or (name null) from a memory block. */
void __thiscall InflightMovie_Open(InflightMovie *v, const char *name, MemBlock *block) {
  if (v->file) inflight_free(v);
  FileBase *f = op_new(0x80);
  if (f) {
    f->cleanup.next = 0;
    f->cleanup.callback = 0;
    f->is_open = 0;
    f->name[0x4f] = 0;
    f->name[0] = 0;
    f->flags = 0;
  }
  v->file = f;
  void *mem = XL_new(0xb0);
  v->streamer = mem ? SigStreamer_ctor(mem) : 0;
  v->decoder = 0;
  v->frame = 0;
  if (!name) File_OpenMemBlock(v->file, S_INFLIGHT_MEM, block);
  else File_Open(v->file, name, 1, 1, 0);
  StreamHandler *st = &v->streamer->base;
  if (!((XlInitCbFn)st->vtable->initStreamer_callbacks)(st, CB_READ, (u32)v->file, CB_SEEK, (u32)v->file, 1))
    FatalError(S_INFLIGHT_INIT, v->file);
  v->height = st->height;
  v->width = st->width;
  v->decoder = XanDecoder_Create(v->width, v->height, 0, st->version);
  if (!v->decoder) FatalError(S_INFLIGHT_XAN);
}

/* 0041c1c0 / 0041c1e0: stream callbacks over a FileBase */
s32 __cdecl Movie_StreamRead(u32 ctx, void *buf, u32 n) { return File_Read((FileBase *)ctx, buf, n); }
s32 __cdecl Movie_StreamSeek(u32 ctx, u32 pos) { ((FileBase *)ctx)->pos = pos; return pos; }

/* 0041c1f0 */
s32 __thiscall Movie_DecodeNextFrame(InflightMovie *v, u8 *out) {
  void *P32 frame;
  StreamHandler *st = &v->streamer->base;
  if (!NAT(st->vtable->readNextVideoFrame)(st, &frame)) return 0;
  XanDecoder_DecodeFrame(v->decoder, frame, out);
  v->frame++;
  return 1;
}

const Hook player_hooks[] = {
  {0x0041b700, (void *)Movie_StreamThread, "Movie_StreamThread"},
  {0x0041b740, (void *)MoviePlayer_PresentFrame, "MoviePlayer_PresentFrame"},
  {0x0041bb80, (void *)DDHalfRes_ClearAndLock, "DDHalfRes_ClearAndLock"},
  {0x0041bbd0, (void *)DDHalfRes_BltToScreen, "DDHalfRes_BltToScreen"},
  {0x0041bc80, (void *)Screen_CopyRows, "Screen_CopyRows"},
  {0x0041bce0, (void *)MoviePlayer_CheckSkipButton, "MoviePlayer_CheckSkipButton"},
  {0x0041bdb0, (void *)MoviePlayer_SeekBranch, "MoviePlayer_SeekBranch"},
  {0x0041be00, (void *)Movie_CheckSkip, "Movie_CheckSkip"},
  {0x0041bed0, (void *)Gamma_HandleKeys, "Gamma_HandleKeys"},
  {0x0041bfa0, (void *)Movie_GetPalette, "Movie_GetPalette"},
  {0x0041bfb0, (void *)Movie_ReopenDirect, "Movie_ReopenDirect"},
  {0x0041c040, (void *)InflightMovie_Close, "InflightMovie_Close"},
  {0x0041c090, (void *)InflightMovie_Open, "InflightMovie_Open"},
  {0x0041c1c0, (void *)Movie_StreamRead, "Movie_StreamRead"},
  {0x0041c1e0, (void *)Movie_StreamSeek, "Movie_StreamSeek"},
  {0x0041c1f0, (void *)Movie_DecodeNextFrame, "Movie_DecodeNextFrame"},
  {0x0041c240, (void *)Movie_Play, "Movie_Play"},
  {0x0041c6e0, (void *)MoviePlayer_DeletingDtor, "MoviePlayer_DeletingDtor"},
  {0x0041c700, (void *)Movie_WndProc, "Movie_WndProc"},
  {0x0041c9a0, (void *)Movie_BlitFrame, "Movie_BlitFrame"},
  {0x0041cba0, (void *)Movie_FadeOut, "Movie_FadeOut"},
  {0}};
