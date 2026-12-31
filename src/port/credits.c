/* The end credits (WC3W.EXE 0x41cd30-0x41db2f). Credits_Play scrolls a
   CRED form (MOVIES\CREDITS.IFF, or GAMEFLOW\SCEN0054.IFF) up the screen
   at 30 rows a second, over a 640x480 ring buffer, with an optional WAV
   played by a XANLIB WAVEPLAYER on its own thread. Credits_HandleChunk
   renders chunks (TEXT, CRED two-column lines, VFX shapes, PALT, ALIG
   alignment, LOOP, TIME) into a text strip just ahead of the scroll.
   At the end the music fades over 300 rows, then a resource picture is
   shown for two seconds. Returns 1, or 0 if skipped. */
#include "../movie.h"
#include "../crt.h"
#include "../gfx.h"

#pragma pack(push, 4)
typedef struct CreditsState {
  s32 unk00;
  s32 filled;               /* 0x04 rows rendered into text.pixels */
  s32 consumed;             /* 0x08 rows already scrolled onto the screen */
  Surface screen;         /* 0x0c pixels = top row of the ring */
  Surface text;           /* 0x20 */
  SurfaceClip screen_clip;       /* 0x34 */
  SurfaceClip text_clip;         /* 0x48 */
  u8 *P32 scratch;              /* 0x5c chunk data (300000 bytes) */
  s8 align;                 /* 0x60 -1 left, 1 right, else centred */
  u8 palette[0x300];        /* 0x61 */
  u8 pad361[3];
  s32 loop;                 /* 0x364 LOOP chunk (unused) */
  volatile u8 wave_state;   /* 0x368 1 playing, |0x80 stop, 0 finished */
  u8 pad369[3];
  s64 start;                /* 0x36c scroll clock, zeroed by Movie_WndProc */
} CreditsState;
#pragma pack(pop)
SIZE_CHECK(CreditsState, 0x374);
OFFSET_CHECK(CreditsState, wave_state, 0x368);

typedef struct CreditsWave {         /* XANLIB WAVEPLAYER, vtable 0x49bc70 */
  void *P32 *P32 vtable;
  s32 frames_left;                   /* 0x04 */
  StreamHandler *P32 stream;             /* 0x08 */
  u8 pad0c[0x18];
  void *P32 dsbuffer;                    /* 0x24 */
  u8 pad28[0x38];
  CreditsState *P32 owner;               /* 0x60 */
} CreditsWave;
SIZE_CHECK(CreditsWave, 0x64);

#define g_CreditsPlayer GLOBAL(0x004a24d8, CreditsState *P32)
#define g_MovieSkip GLOBAL(0x004a24c4, u8)
#define g_MovieJoySkip GLOBAL(0x004a24c8, u8)
#define g_ScreenClip GLOBAL(0x0049f97c, SurfaceClip *P32)
#define g_ScreenBuf GLOBAL(0x0049f980, u8 *P32 *P32)
#define g_GameUpdates GLOBAL(0x0049f98c, u8)
#define g_PerfFrequency GLOBAL(0x004a9768, s64)
#define g_ScreenPitch GLOBAL(0x004a32ac, s32)
#define g_KeyDown ((volatile u8 *)0x004b2180)
#define g_hInstance GLOBAL(0x004a5aa8, HANDLE P32)
typedef void(__cdecl *PresentFn)(SurfaceClip *, s32, s32, s32, s32);
#define g_ScreenPresent NAT(GLOBAL(0x0049f9bc, PresentFn P32))
#define CREDITS_WAVE_VTABLE ((void *P32 *)0x0049bc70)
#define CB_READ ((void *)0x0041c1c0)
#define CB_SEEK ((void *)0x0041c1e0)
#define MOVIE_WNDPROC ((void *)0x0041c700)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Video_SetPaletteRange ORIG(0x00405760, void(__cdecl *)(u8 *, s32, s32))
#define Video_LockSurface ORIG(0x00404a70, u8 *(__cdecl *)(void))
#define Video_UnlockSurface ORIG(0x00404b20, void(__cdecl *)(void))
#define Video_ClearScreen ORIG(0x004057e0, void(__cdecl *)(void))
#define Palette_ApplyGamma ORIG(0x004607a9, void(__cdecl *)(u8 *, s32))
#define Palette_FadeIn ORIG(0x00405c00, void(__cdecl *)(u8 *))
#define Palette_FadeOut ORIG(0x00405a50, void(__cdecl *)(u8 *))
#define MovieText_DrawLeft ORIG(0x00446a20, s32(__cdecl *)(SurfaceClip *, const u8 *, s32, s32))
#define MovieText_DrawCentred ORIG(0x00446a60, s32(__cdecl *)(SurfaceClip *, const u8 *, s32, s32, s32))
#define MovieText_DrawRight ORIG(0x00446ac0, s32(__cdecl *)(SurfaceClip *, const u8 *, s32, s32, s32))
#define MovieText_SelectFont ORIG(0x004467d0, void(__cdecl *)(u32))
#define MovieText_ClearFont ORIG(0x00446820, void(__cdecl *)(void))
#define Keyboard_Poll ORIG(0x00482920, void(__cdecl *)(void))
#define Timer_QueryPerfCounter ORIG(0x0041f520, s64(__cdecl *)(void))
#define WndProc_PushHandler ORIG(0x00483090, void(__cdecl *)(void *))
#define WndProc_RemoveHandler ORIG(0x004830d0, void(__cdecl *)(void *))
#define DSound_GetPrimaryBuffer ORIG(0x0041e0f0, void *(__cdecl *)(void))
#define DSound_GetDevice ORIG(0x0041e0e0, void *(__cdecl *)(void))
#define ll_div ORIG(0x00490890, s64(__stdcall *)(s64, s64))
#define ll_mul ORIG(0x00490940, s64(__stdcall *)(s64, s64))
typedef CreditsWave *(__thiscall *WpCtorFn)(CreditsWave *);
typedef void(__thiscall *WpDtorFn)(CreditsWave *);
typedef s32(__thiscall *WpInitFn)(CreditsWave *, void *, void *, StreamHandler *, u32);
typedef StreamHandler *(__thiscall *WshCtorFn)(StreamHandler *);
#define WAVEPLAYER_ctor XL(0x4b54e8, WpCtorFn)
#define WAVEPLAYER_dtor XL(0x4b54bc, WpDtorFn)
#define WAVEPLAYER_init XL(0x4b54b8, WpInitFn)
#define WAVESTREAMHANDLER_ctor XL(0x4b5504, WshCtorFn)
typedef HANDLE(__stdcall *CreateThreadFn)(void *, u32, void *, void *, u32, u32 *);
#define k_CreateThread NAT(*(CreateThreadFn P32 *)0x004b5320)
#define k_CloseHandle NAT(*(BOOL(__stdcall *P32 *)(HANDLE))0x004b5314)
#define k_Sleep NAT(*(void(__stdcall *P32 *)(u32))0x004b5310)
#define k_FindResourceA NAT(*(HANDLE(__stdcall *P32 *)(HANDLE, u32, u32))0x004b532c)
#define k_LoadResource NAT(*(HANDLE(__stdcall *P32 *)(HANDLE, HANDLE))0x004b5328)
#define k_LockResource NAT(*(void *(__stdcall *P32 *)(HANDLE))0x004b5324)
typedef s32(__thiscall *ShInitCbFn)(StreamHandler *, void *, void *, void *, void *, s32);
typedef s32(__thiscall *ShSeekFrameFn)(StreamHandler *, s32);
typedef s32(__thiscall *WpRunFn)(CreditsWave *, s32);
typedef s32(__stdcall *SetVolumeFn)(void *, s32);   /* IDirectSoundBuffer::SetVolume */
#define S_WAVE_OPEN ((const char *)0x004a2608)
#define S_WAVE_INIT ((const char *)0x004a25ec)
#define S_THE_END ((const u8 *)0x004a25e4)
#define S_VFX_BIG ((const char *)0x004a25bc)
#define S_BAD_CHUNK ((const char *)0x004a25a4)

s32 __thiscall Movie_ReopenDirect(FileBase *f, SigStreamer *s);
void __cdecl Screen_CopyRows(u8 *dst, const u8 *src, u32 rows);
s32 __cdecl Movie_CheckSkip(void);
void __fastcall IffFile_ReadChunkHeader(IffFile *f);
void __thiscall IffFile_OpenForm(IffFile *f, const char *name, u32 type);
u32 __fastcall File_ReadByte(FileBase *f);
u32 __fastcall File_ReadLong(FileBase *f);

#define ROW 640

/* 0041cd30: WAVEPLAYER frame hook. Stops when asked; loops the music. */
s32 __thiscall CreditsWave_Present(CreditsWave *w, s32 unused) {
  if (w->owner->wave_state & 0x80) return 0;
  if (w->frames_left < 1) {
    ((ShSeekFrameFn)((void *P32 *)w->stream->vtable)[8])(w->stream, 0);
    w->frames_left = 0x7fffffff;
  }
  return 1;
}

/* 0041cd70: music thread. */
u32 __stdcall CreditsWave_Thread(CreditsWave *w) {
  ((WpRunFn)w->vtable[4])(w, 0x7fffffff);
  while (w->owner->wave_state == 1) k_Sleep(10);
  w->owner->wave_state = 0;
  return 0;
}

static void read_chunk(IffFile *f, void *buf) {
  u32 n = f->chunk_len;
  f->file.pos = f->chunk_start + 8;
  File_Read(&f->file, buf, n);
}

/* 0041cdc0: keep at least `rows` rendered rows ahead of the scroll. */
void __cdecl Credits_HandleChunk(IffFile *f, CreditsState *st, s32 rows) {
  if (st->filled > st->consumed) {
    if (st->consumed > 0x14) {
      mem_cpy(st->text.pixels,             /* forward copy, as rep movsd */
               st->text.pixels + st->consumed * ROW, (st->filled - st->consumed) * ROW);
      st->filled -= st->consumed;
      st->consumed = 0;
    }
  } else {
    st->filled = 0;
    st->consumed = 0;
  }
  while (st->filled < st->consumed + rows) {
    f->file.pos = ((f->chunk_len + 1) & ~1) + f->chunk_start + 8;
    IffFile_ReadChunkHeader(f);
    if (f->form_stack) { if (f->form_stack->end <= f->file.pos) return; }
    else if (f->file.size <= f->file.pos) return;
    u8 *line = st->text.pixels + st->filled * ROW;
    switch (f->chunk_id) {
    case 0x44455243: {                                   /* CRED: right | left */
      mem_set(line, 0, 20 * ROW);
      read_chunk(f, st->scratch);
      u8 n = st->scratch[0];
      s32 h = MovieText_DrawRight(&st->text_clip, st->scratch + 1, -0x154, st->filled, st->screen_clip.x1 + 1);
      MovieText_DrawLeft(&st->text_clip, st->scratch + 1 + (u8)(n + 1), 0x154, st->filled);
      st->filled += h;
      break;
    }
    case 0x20584656: {                                   /* VFX shape */
      if (f->chunk_len > 300000) FatalError(S_VFX_BIG);
      read_chunk(f, st->scratch);
      u32 d = Shape_FrameDims(st->scratch, 0);
      s32 h = d & 0xffff, w = (d >> 16) & 0xffff;
      if (st->filled + h > 0x280) h = 0x280 - st->filled;   /* sic: 640 */
      mem_set(st->text.pixels + st->filled * ROW, 0, h * ROW);
      s32 x = st->align == -1 ? 0 : st->align == 1 ? 0x280 - w : (0x280 - w) / 2;
      Shape_Blit(&st->text_clip, st->scratch, 0, x, st->filled);
      st->filled += h;
      break;
    }
    case 0x47494c41: st->align = (s8)File_ReadByte(&f->file); break;  /* ALIG */
    case 0x454d4954: break;                                            /* TIME */
    case 0x504f4f4c: st->loop = File_ReadLong(&f->file); break;        /* LOOP */
    case 0x544c4150:                                                   /* PALT */
      File_Read(&f->file, st->palette, 0x300);
      st->palette[0x2fd] = st->palette[0x2fe] = st->palette[0x2ff] = 0xff;
      Palette_ApplyGamma(st->palette, 0x100);
      Video_SetPaletteRange(st->palette, 0, 0x100);
      for (int i = 0; i < 0x300; i++) st->palette[i] &= 0x3f;
      break;
    case 0x54584554: {                                   /* TEXT */
      mem_set(line, 0, 20 * ROW);
      read_chunk(f, st->scratch);
      s32 y = st->filled, h;
      if (st->align == -1) h = MovieText_DrawLeft(&st->text_clip, st->scratch, 0, y);
      else if (st->align == 1) h = MovieText_DrawRight(&st->text_clip, st->scratch, 0, y, st->screen_clip.x1 + 1);
      else h = MovieText_DrawCentred(&st->text_clip, st->scratch, 0, y, st->screen_clip.x1 + 1);
      st->filled = h + y;
      break;
    }
    default: FatalError(S_BAD_CHUNK);
    }
  }
}

static int at_end(IffFile *f) {
  s32 end = f->form_stack ? f->form_stack->end : f->file.size;
  return end <= f->file.pos;
}

/* Copy (or clear, src = 0) `rows` rows into the ring ending at row `top`. */
static void ring_fill(u8 *ring, s32 top, s32 rows, const u8 *src) {
  s32 r0 = top - rows;
  if (r0 < 0) r0 += 480;
  s32 over = rows + r0 - 480;
  s32 n1 = over > 0 ? rows - over : rows;
  if (src) mem_cpy(ring + r0 * ROW, src, n1 * ROW); else mem_set(ring + r0 * ROW, 0, n1 * ROW);
  if (over > 0) {
    if (src) mem_cpy(ring, src + n1 * ROW, over * ROW); else mem_set(ring, 0, over * ROW);
  }
}

static void show_screen(const u8 *src) {
  u8 *dst = Video_LockSurface();
  if (dst) { Screen_CopyRows(dst, src, 480); Video_UnlockSurface(); }
}

/* 0041d130 */
s32 __cdecl Credits_Play(const char *name, const char *wave, u8 sound, u32 font) {
  CreditsWave wp;
  IffFile iff;
  FileBase wfile;
  CreditsState st;
  StreamHandler *stream = 0;
  s32 ring_row = 0;
  WAVEPLAYER_ctor(&wp);
  wp.owner = 0;
  mem_set(&wfile, 0, sizeof wfile);
  wp.vtable = CREDITS_WAVE_VTABLE;
  IffFile_ctor(&iff);
  mem_set(&st, 0, sizeof st);
  u8 played = 0, faded_in = 0;
  g_CreditsPlayer = &st;
  wp.owner = &st;
  g_MovieSkip = 0;
  g_MovieJoySkip = 0;
  s32 result = 1, fade_rows = 300, volume = 0;
  st.screen_clip = *g_ScreenClip;
  mem_cpy(&st.screen, st.screen_clip.surface, sizeof st.screen);
  st.screen_clip.surface = &st.screen;
  u8 *ring = Mem_Alloc(0x4b000);
  st.screen.pixels = ring;
  mem_set(ring, 0, 0x4b000);
  if (st.screen.unk_10) mem_set(st.screen.unk_10, 0xff, 0x4b000);
  st.text_clip = (SurfaceClip){&st.text, 0, 0, 0x27f, 0x1df};
  st.text.max_x = 0x27f;
  st.text.max_y = 0x1df;
  st.text.pixels = Mem_Alloc(0x4b000);
  st.text.unk_0c = 0;
  st.text.unk_10 = 0;
  st.scratch = Mem_Alloc(300000);
  Video_SetPaletteRange(st.palette, 0, 0x100);
  mem_cpy(*g_ScreenBuf, st.screen.pixels, 0x4b000);
  g_ScreenPresent(&st.screen_clip, st.screen_clip.x0, st.screen_clip.y0, st.screen_clip.x1, st.screen_clip.y1);
  IffFile_OpenForm(&iff, name, 0x44455243);
  sound = sound && wave;
  if (sound) {
    File_Open(&wfile, wave, 1, 1, 0);
    void *mem = XL_new(0xb0);
    stream = mem ? WAVESTREAMHANDLER_ctor(mem) : 0;
    if (!((ShInitCbFn)((void *P32 *)stream->vtable)[2])(stream, CB_READ, &wfile, CB_SEEK, &wfile, 1))
      FatalError(S_WAVE_OPEN, wave);
    Movie_ReopenDirect(&wfile, (SigStreamer *)stream);
    sound = (stream->flags & 4) >> 2;
    if (sound && !WAVEPLAYER_init(&wp, DSound_GetDevice(), DSound_GetPrimaryBuffer(), stream, 0x80))
      FatalError(S_WAVE_INIT);
    u32 tid;
    HANDLE h = k_CreateThread(0, 0, (void *)0x0041cd70, &wp, 0, &tid);
    if (h) { st.wave_state = 1; k_CloseHandle(h); }
  }
  MovieText_SelectFont(font);
  g_GameUpdates = 0;
  mem_set(st.text.pixels, 0, 20 * ROW);
  MovieText_DrawCentred(&st.text_clip, S_THE_END, 0, 0, st.screen_clip.x1 + 1);
  mem_cpy(st.screen.pixels + 220 * ROW, st.text.pixels, 20 * ROW);
  WndProc_PushHandler(MOVIE_WNDPROC);
  Keyboard_Poll();
  show_screen(st.screen.pixels);
  s64 ticks = ll_div(g_PerfFrequency, 30);
  st.start = 0;
  Keyboard_Poll();
  for (;;) {
    if (at_end(&iff) && fade_rows <= 0) goto finish;
    Keyboard_Poll();
    if (Movie_CheckSkip()) break;
    while (g_KeyDown[0x54] == 1) { Keyboard_Poll(); st.start = 0; k_Sleep(10); }
    played = 1;
    s64 now = Timer_QueryPerfCounter();
    if (st.start == 0) st.start = now;
    s64 elapsed = now - st.start;
    if (!faded_in) {                       /* fade colour 255 in to the text colour */
      s64 half = ll_div(ticks, 2);
      if (elapsed < half) { k_Sleep(0); continue; }
      st.start += half;
      u8 v = ++st.palette[0x2fd];
      st.palette[0x2fe] = v;
      st.palette[0x2ff] = v;
      Video_SetPaletteRange(st.palette + 0x2fd, 0xff, 1);
      if (st.palette[0x2fd] >= 0x3c) { faded_in = 1; st.start = 0; }
      continue;
    }
    if (ticks > elapsed && g_KeyDown[0x36] != 1) continue;   /* right shift: fast */
    if (at_end(&iff)) {
      volume -= 20;
      fade_rows--;
      if (sound) ((SetVolumeFn)(*(void *P32 *P32 *)wp.dsbuffer)[0x3c / 4])(wp.dsbuffer, volume);
    }
    s32 rows = (s32)ll_div(elapsed, ticks);
    if (rows > 20) rows = 20;
    st.start += ll_mul((s64)rows, ticks);
    if (rows < 1) rows = 4;
    ring_row += rows;
    Credits_HandleChunk(&iff, &st, rows);
    st.screen.pixels += rows * ROW;
    if (ring_row >= 480) {
      st.screen.pixels = ring + (ring_row - 480) * ROW;
      ring_row -= 480;
    }
    ring_fill(ring, ring_row, rows, st.filled > st.consumed ? st.text.pixels + st.consumed * ROW : 0);
    st.consumed += rows;
    u8 *dst = Video_LockSurface();
    if (dst) {
      Screen_CopyRows(dst, st.screen.pixels, 480 - ring_row);
      if (ring_row) Screen_CopyRows(dst + (480 - ring_row) * g_ScreenPitch, ring, ring_row);
      Video_UnlockSurface();
    }
  }
  result = 0;                              /* skipped */
  played = 0;
  if (st.wave_state == 1) st.wave_state |= 0x80;
  Keyboard_Poll();
finish:
  if (played) {
    mem_set(st.palette, 0, 0x300);
    Video_SetPaletteRange(st.palette, 0, 0x100);
    HANDLE r = k_FindResourceA(g_hInstance, 0x67, 0x101), m;
    void *p;
    if (r && (m = k_LoadResource(g_hInstance, r)) && (p = k_LockResource(m))) {
      mem_cpy(st.palette, p, 0x300);
      Palette_ApplyGamma(st.palette, 0x100);
    }
    r = k_FindResourceA(g_hInstance, 0x68, 0x101);
    if (r && (m = k_LoadResource(g_hInstance, r)) && (p = k_LockResource(m)))
      Shape_Blit(g_ScreenClip, p, 0, 0, 0);
    show_screen(*g_ScreenBuf);
    Palette_FadeIn(st.palette);
    k_Sleep(2000);
    Palette_FadeOut(st.palette);
  }
  mem_set(*g_ScreenBuf, 0, 0x4b000);
  g_ScreenPresent(g_ScreenClip, 0, 0, g_ScreenClip->x1, g_ScreenClip->y1);
  Video_ClearScreen();
  if (st.wave_state == 1) st.wave_state |= 0x80;
  while (st.wave_state != 0) Keyboard_Poll();
  g_CreditsPlayer = 0;
  MovieText_ClearFont();
  g_GameUpdates = 1;
  Mem_Free(ring);
  Mem_Free(st.scratch);
  Mem_Free(st.text.pixels);
  if (stream) NAT(stream->vtable->deleting_dtor)(stream, 1);
  WndProc_RemoveHandler(MOVIE_WNDPROC);
  File_Close(&iff.file);
  File_Close(&wfile);
  WAVEPLAYER_dtor(&wp);
  return result;
}

/* ---- WC3PORT_CREDITS=1: run from the first gameflow call, once the game's
   fonts and video are up. Checks Credits_HandleChunk against the original
   on SCEN0054.IFF (the original is run by putting its first five
   bytes back for the call), then plays the credits through Credits_Play
   (the port, or the original with WC3PORT_SKIP=Credits_Play). */
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
typedef void(__cdecl *HandleChunkFn)(IffFile *, CreditsState *, s32);

static void swap5(u8 *p, u8 *b) {
  DWORD old;
  VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
  for (int i = 0; i < 5; i++) { u8 t = p[i]; p[i] = b[i]; b[i] = t; }
  VirtualProtect(p, 5, old, &old);
  FlushInstructionCache(GetCurrentProcess(), p, 5);
}

static void cr_setup(CreditsState *st, IffFile *f, const char *path) {
  mem_set(st, 0, sizeof *st);
  st->screen_clip = *g_ScreenClip;
  st->text.pixels = Mem_Alloc(0x4b000);
  mem_set(st->text.pixels, 0x55, 0x4b000);
  st->text.max_x = 0x27f; st->text.max_y = 0x1df;
  st->text_clip = (SurfaceClip){&st->text, 0, 0, 0x27f, 0x1df};
  st->scratch = Mem_Alloc(300000);
  IffFile_ctor(f);
  IffFile_OpenForm(f, path, 0x44455243);
}

static int cr_compare(const char *path) {
  static CreditsState a, b;
  IffFile fa, fb;
  u8 orig[5] = {0x53, 0x56, 0x57, 0x55, 0x8b};     /* push ebx/esi/edi/ebp; mov */
  int bad = 0, calls = 0;
  cr_setup(&a, &fa, path);
  cr_setup(&b, &fb, path);
  u8 *sa = a.scratch, *sb = b.scratch;
  for (s32 i = 0; !at_end(&fa) && calls < 20000; i++, calls++) {
    s32 rows = 1 + (i * 7) % 20;
    swap5((u8 *)0x0041cdc0, orig);
    ((HandleChunkFn)0x0041cdc0)(&fa, &a, rows);
    swap5((u8 *)0x0041cdc0, orig);
    Credits_HandleChunk(&fb, &b, rows);
    a.consumed += rows; b.consumed += rows;
    int m = a.filled != b.filled || a.consumed != b.consumed || a.align != b.align || a.loop != b.loop ||
            fa.file.pos != fb.file.pos || fa.chunk_id != fb.chunk_id;
    for (int k = 0; k < 0x300 && !m; k++) m = a.palette[k] != b.palette[k];
    for (u32 k = 0; k < 0x4b000 && !m; k++) m = a.text.pixels[k] != b.text.pixels[k];
    if (m && bad++ < 5)
      log_fmt("  credits %s call %d: filled %d/%d consumed %d/%d pos %x/%x\n", path, i, a.filled, b.filled,
              a.consumed, b.consumed, fa.file.pos, fb.file.pos);
  }
  log_fmt("  %s: %d calls, end at %x, %d mismatches\n", path, calls, fa.file.pos, bad);
  Mem_Free(a.text.pixels); Mem_Free(b.text.pixels); Mem_Free(sa); Mem_Free(sb);
  File_Close(&fa.file); File_Close(&fb.file);
  return bad;
}

void credits_debug(void) {
  char iff[80], wav[80], scen[80];
  Path_Build(iff, (const char *)0x004aa0d0, (const char *)0x004a4d28, (const char *)0x0049fb18);
  Path_Build(wav, (const char *)0x004aa0d0, (const char *)0x004a4d28, (const char *)0x004a4d20);
  Path_Build(scen, (const char *)0x004aa4c0, (const char *)0x004a4d14, (const char *)0x0049fb18);
  log_fmt("credits: %s %s %s\n", iff, wav, scen);
  MovieText_SelectFont(1);
  int bad = cr_compare(scen);     /* CREDITS.IFF is only in the disc 3/4 movie archives */
  MovieText_ClearFont();
  log_fmt("test Credits_HandleChunk (in game): %s (%d mismatches)\n", bad ? "FAIL" : "ok", bad);
  s64 t0 = Timer_QueryPerfCounter();
  s32 r = ((s32(__cdecl *)(const char *, const char *, u8, u32))0x0041d130)(scen, wav, 1, 1);
  s64 t1 = Timer_QueryPerfCounter();
  log_fmt("credits: Credits_Play returned %d after %d ms\n", r, (s32)ll_div(ll_mul(t1 - t0, 1000), g_PerfFrequency));
}

const Hook credits_hooks[] = {
  {0x0041cd30, (void *)CreditsWave_Present, "CreditsWave_Present"},
  {0x0041cd70, (void *)CreditsWave_Thread, "CreditsWave_Thread"},
  {0x0041cdc0, (void *)Credits_HandleChunk, "Credits_HandleChunk"},
  {0x0041d130, (void *)Credits_Play, "Credits_Play"},
  {0}};
