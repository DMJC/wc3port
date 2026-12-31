/* The radio: the queue of messages between ships (8 entries of 0x24 bytes
   at 0x4ab670), delivering them to their addressee, the subtitle with its
   %C / %N / %# substitutions, and the voice / video playback. Ported from
   the assembly.

   Entry: +0 timer, +4 to (ship), +8 from (pilot), +0xc line, +0x10 line
   still to play (-1 once played), +0x14 video clip, +0x18..+0x20 clip
   arguments. Pilot: +0x54 voice, +0x5c message set, +0x60 sound set,
   +0x64 clip set, +0x6c + line * 20 line table (+0 text offset, +4 clip,
   +8..0x10 clip arguments), +0x5a8 ship, +0x5bb callsign. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define B(a) GLOBAL(a, u8)
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define crt_strchr ORIG(0x00490dc0, char *(__cdecl *)(const char *, int))
#define crt_toupper ORIG(0x00490cc0, s32(__cdecl *)(s32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Mem_LargestFreeBlock ORIG(0x00480d7e, u32(__cdecl *)(void))
#define Comms_NextFor_ ORIG(0x00431e50, u8 *(__cdecl *)(u8 *))
#define Comms_Deliver_ ORIG(0x00431f00, u8(__cdecl *)(u8 *))
#define Comms_StopPilot_ ORIG(0x004332f0, u8(__fastcall *)(u8 *))
#define Comms_ShowSubtitle_ ORIG(0x004334d0, u8(__thiscall *)(u8 *, u8 *))
#define Comms_UpdatePlayback_ ORIG(0x004336e0, void(__cdecl *)(void))
#define Pilot_GetLineText_ ORIG(0x00433400, char *(__thiscall *)(u8 *, s32))
#define Text_SkipLines_ ORIG(0x00433430, char *(__thiscall *)(u8 *, char *, s32))
#define Text_CopyLine_ ORIG(0x00433470, u8(__thiscall *)(u8 *, char *, const char *))
#define Text_CountSpaces_ ORIG(0x00433870, s32(__thiscall *)(u8 *, const char *))
#define Comms_Nop ORIG(0x00431b90, void(__cdecl *)(void))
#define CommEntry_ctor ORIG(0x00431b80, u8 *(__fastcall *)(u8 *))
#define Video_StopClip ORIG(0x00423050, void(__cdecl *)(void))
#define Music_SetVolume ORIG(0x00439370, void(__thiscall *)(u8 *, s32))
#define Sound_StopChannel ORIG(0x004390c0, void(__thiscall *)(u8 *, s32, s32))
#define Sound_IsPlaying ORIG(0x004391b0, u8(__thiscall *)(u8 *, s32))
#define SoundBank_PlayIfFree ORIG(0x00438e10, void(__thiscall *)(u8 *, u8 *, s32, s32, s32))
#define Subtitle_Show ORIG(0x004593f0, void(__thiscall *)(u8 *, const char *, s32))
#define SoundSetCache_FreeAll ORIG(0x004326a0, void(__fastcall *)(u8 *))
#define ClipSetCache_FreeAll ORIG(0x00432aa0, void(__fastcall *)(u8 *))
#define MsgSetCache_FreeAll ORIG(0x004323b0, void(__fastcall *)(u8 *))
#define g_Sounds ((u8 *)0x004a9580)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define Q ((u8 *)0x004ab670)
#define ENT(i) (Q + (i) * 0x24)
#define g_CommCount GLOBAL(0x004a3340, s32)
#define g_CommCurrent GLOBAL(0x004a3344, u8 *P32)
#define g_CommSample GLOBAL(0x004a334c, u8 *P32)      /* voice sample waiting to play */
#define g_CommSpeaker GLOBAL(0x004a3350, u8 *P32)
#define g_CommVoice GLOBAL(0x004a3354, s32)        /* playing voice channel */
#define g_CommClip GLOBAL(0x004a3358, u8 *P32)        /* comm video clip */
#define g_RadioText GLOBAL(0x004a335c, u8 *P32)
#define g_Subtitle GLOBAL(0x004a3360, char *P32)
#define g_CommRetries GLOBAL(0x004a3364, s32)
#define g_RadioTextSize GLOBAL(0x004a3368, u32)
#define g_SubtitleTime GLOBAL(0x004ab668, s32)
#define g_SubtitleBuf ((char *)0x004ab7b8)
#define g_MusicVolume GLOBAL(0x004ab7b0, s32)

static int priority(s32 id) { return id == 0xa || (id >= 0x39 && id <= 0x42); }   /* wingman lines go first */
static void copy_entry(u8 *d, const u8 *s) {
  I32(d, 0) = I32(s, 0); I32(d, 4) = I32(s, 4); I32(d, 8) = I32(s, 8); I32(d, 0xc) = I32(s, 0xc); I32(d, 0x10) = I32(s, 0x10);
  U8(d, 0x14) = U8(s, 0x14);
  I32(d, 0x18) = I32(s, 0x18); I32(d, 0x1c) = I32(s, 0x1c); I32(d, 0x20) = I32(s, 0x20);
}
static void str_copy(char *d, const char *s) { while ((*d++ = *s++)) {} }
static void str_cat(char *d, const char *s) { while (*d) d++; str_copy(d, s); }

void __cdecl CommMsgs_StaticInit(void) { for (int i = 0; i < 8; i++) CommEntry_ctor(ENT(i)); }   /* 00431b60 */
/* 00431ba0: age the queue, dropping expired messages */
void __cdecl Comms_Tick(void) {
  for (s32 i = 0; i < g_CommCount;) {
    u8 *e = ENT(i);
    I32(e, 0) -= g_FrameTime;
    if (I32(e, 0) > 0) { i++; continue; }
    if (--g_CommCount) copy_entry(e, ENT(g_CommCount));
    if (e == g_CommCurrent) g_CommCurrent = 0;
  }
  Comms_Nop();
  Comms_UpdatePlayback_();
}
/* 00431c70: queue a line from `comm` to `to`; when full, replace the
   oldest (the scan starts from the slot past the end, as in the original) */
void __cdecl Comms_Queue(u8 *comm, u8 *to, s32 id) {
  if (!to) return;
  s32 n = g_CommCount, idx;
  if (n < 8) { g_CommCount++; idx = n; }
  else {
    s32 best = I32(ENT(n), 0);
    idx = 0;
    for (s32 i = 0; i < g_CommCount; i++) if (I32(ENT(i), 0) < best) { best = I32(ENT(i), 0); idx = i; }
  }
  u8 *e = ENT(idx);
  if (e == g_CommCurrent) g_CommCurrent = 0;
  I32(e, 0) = 0x800;
  PTR(e, 4) = to;
  PTR(e, 8) = comm;
  I32(e, 0xc) = id;
  I32(e, 0x10) = id;
  U8(e, 0x14) = 0xff;
  if (id < 0x43) {
    u8 *ln = comm + id * 20 + 0x6c;
    U8(e, 0x14) = U8(ln, 4);
    I32(e, 0x18) = I32(ln, 8); I32(e, 0x1c) = I32(ln, 0xc); I32(e, 0x20) = I32(ln, 0x10);
  }
  if (id == 0x7f || id == 0x80) { B(0x004a4198) = 0; B(0x004a419c) = 1; if (id == 0x7f) B(0x004a4198) = 1; }
  if (priority(id)) Comms_Deliver_(PTR(g_Player, 0x94) + 0xc);
}
/* 00431d90: drop every message from a pilot */
void __cdecl Comms_RemoveFrom(u8 *pilot) {
  u8 *last = ENT(g_CommCount);
  for (s32 i = 0; i < g_CommCount;) {
    u8 *e = ENT(i);
    if (PTR(e, 8) != pilot) { i++; continue; }
    last -= 0x24;
    g_CommCount--;
    if (last != Q) copy_entry(e, last);
    if (e == g_CommCurrent) g_CommCurrent = 0;
  }
}
/* 00431e50: the next message for a pilot's ship: the playing one, a
   wingman line, or the oldest other */
u8 *__cdecl Comms_NextFor(u8 *comm) {
  u8 *ship = PTR(comm, 0x5a8);
  if (!g_CommCount) return 0;
  if (g_CommRetries && g_CommCurrent && PTR(g_CommCurrent, 4) == ship) return g_CommCurrent;
  u8 *best = 0;
  s32 t = 0x900;
  for (s32 i = 0; i < g_CommCount; i++) {
    u8 *e = ENT(i);
    if (PTR(e, 4) != ship) continue;
    s32 id = I32(e, 0xc);
    if (priority(id)) return e;
    if (id != -1 && I32(e, 0) < t) { t = I32(e, 0); best = e; }
  }
  return best;
}
/* 00431f00: deliver the next message to `comm` (copied to +0x5f4); a
   message to or from the player waits its turn for the voice and the
   subtitle */
u8 __cdecl Comms_Deliver(u8 *comm) {
  u8 got = 0, consume = 0;
  u8 *e = Comms_NextFor_(comm);
  if (e) {
    got = 1; consume = 1;
    if (PTR(comm, 0x5a8) != g_Player && PTR(PTR(e, 8), 0x5a8) != g_Player) goto done;
    if (GLOBAL(0x004ab8d4, s32) && I32(e, 0xc) == 0xa) { Comms_StopPilot_(PTR(e, 8)); Comms_StopPilot_(comm); }
    if ((g_Subtitle || g_CommVoice || g_CommClip) && priority(I32(e, 0xc))) {   /* interrupts: sound only */
      if (Comms_StopPilot_(PTR(e, 8))) { got = 0; consume = 0; goto done; }
      u8 *set = PTR(PTR(e, 8), 0x60);
      if (!set) goto done;
      u8 *snd = PTR(set, 0x14) + I32(e, 0x10) * 24;
      if (snd && B(0x004a3338) && B(0x004a3a48)) SoundBank_PlayIfFree(g_Sounds, snd, 0x8000, GLOBAL(0x004a3a88, s32), 0);
      I32(e, 0xc) = -1;
      goto done;
    }
    if (g_Subtitle || ((g_CommVoice || g_CommClip) && (g_Subtitle || !g_CommRetries))) { got = 0; consume = 0; goto done; }
    got = 1;
    g_CommCurrent = e;
    consume = 1;
    u8 *set = PTR(PTR(e, 8), 0x60);
    if (set && I32(e, 0x10) != -1) {
      if (B(0x004a3338) && B(0x004a3a48)) {
        u8 *snd = PTR(set, 0x14) + I32(e, 0x10) * 24;
        g_CommSample = snd;
        if (*(u32 *)snd) g_CommSpeaker = PTR(e, 8);
        else g_CommSample = 0;
      }
      g_CommClip = 0;
      if (PTR(PTR(e, 8), 0x64) && U8(e, 0x14) != 0xff && B(0x004a333c) && (s32)Mem_LargestFreeBlock() > 0x186a0) {
        u8 *v = PTR(PTR(PTR(e, 8), 0x64), 0x14) + (u32)U8(e, 0x14) * 56;
        g_CommClip = v;
        PTR(v, 0) = PTR(e, 8);
        I32(g_CommClip, 0xc) = I32(e, 0x18);
        I32(g_CommClip, 0x10) = I32(e, 0x1c);
        I32(g_CommClip, 0x14) = I32(e, 0x20);
        if (U8(g_CommClip, 4) == 0xff) g_CommClip = 0;
        if (g_CommClip && port_movie_hook) {   /* (the standalone's HD clips) */
          u8 *ms = PTR(PTR(e, 8), 0x5c);
          port_movie_hook(COMM_LINE, PTR(e, 8) + 4, I32(e, 0xc), ms ? (s32)PTR(ms, 0x14) : 0, ms ? I32(ms, 0x18) : 0, 0);
        }
      }
      I32(e, 0x10) = -1;
    }
    if (Comms_ShowSubtitle_(comm, e)) g_CommRetries = 0;
    else { I32(e, 0) = 0x700; g_CommRetries++; consume = 0; }   /* more lines: show the next later */
  }
done:
  if (got) copy_entry(comm + 0x600, e);
  if (consume) {
    if (--g_CommCount) copy_entry(e, ENT(g_CommCount));
    if (e == g_CommCurrent) g_CommCurrent = 0;
  }
  return got;
}
/* 004332f0: stop what a pilot is saying (clip, voice, subtitle) */
u8 __fastcall Comms_StopPilot(u8 *p) {
  u8 r = 0;
  if (g_CommClip && PTR(g_CommClip, 0) == p) { g_CommClip = 0; Video_StopClip(); r = 1; }
  s32 mask = (s32)((u32)g_CommVoice & 0xffff0000u);
  if (g_CommSpeaker == p || I32(p, 0x54) == mask || (g_CommCurrent && PTR(g_CommCurrent, 8) == p)) {
    s32 ch = g_CommVoice;
    g_Subtitle = 0; g_CommRetries = 0; g_CommSample = 0; g_CommSpeaker = 0;
    Sound_StopChannel(g_Sounds, ch, -1);
    s32 vol = g_MusicVolume;
    g_CommVoice = 0;
    GLOBAL(0x004a3a84, s32) = 7;
    Music_SetVolume(g_Sounds, vol);
    r = 1;
  }
  return r;
}
void __cdecl Comms_ClearAll(void) {                                                                 /* 00433390 */
  g_Subtitle = 0; g_SubtitleTime = 0; g_CommRetries = 0;
  if (g_CommClip) { g_CommClip = 0; Video_StopClip(); }
  Mem_Free(g_RadioText);
  g_RadioText = 0;
  SoundSetCache_FreeAll((u8 *)0x004ab7a8);
  ClipSetCache_FreeAll((u8 *)0x004ab798);
  MsgSetCache_FreeAll((u8 *)0x004ab790);
  g_CommVoice = 0;
}
char *__thiscall Pilot_GetLineText(u8 *p, s32 id) {                                                 /* 00433400 */
  if (id >= 0x43) return 0;
  s32 off = I32(p, id * 20 + 0x6c);
  if (!off || !PTR(p, 0x5c)) return 0;
  return (char *)PTR(PTR(p, 0x5c), 0x14) + off;
}
char *__thiscall Text_SkipLines(u8 *self, char *s, s32 n) {                                         /* 00433430 */
  (void)self;
  if (!n) return s;
  while (*s) {
    s = crt_strchr(s, '\n');
    if (!s) return 0;
    s++;
    if (!--n) return s;
  }
  return s;
}
/* 00433470: copy one line; false if more follow */
u8 __thiscall Text_CopyLine(u8 *self, char *d, const char *s) {
  (void)self;
  s32 i = 0;
  if (!s || !*s) { d[0] = 0; return 1; }
  for (;;) {
    char c = s[i];
    if (c == '\n') { d[i] = 0; return s[i + 1] ? 0 : 1; }
    d[i++] = c;
    if (!s[i]) { d[i] = 0; return 1; }
  }
}
/* 004334d0: format the subtitle "callsign: line" (one line of it per
   call); %C and %N name the addressee's pilot, %# its kill count. Other
   codes take the line's first four bytes as a string, as in the original */
u8 __thiscall Comms_ShowSubtitle(u8 *comm, u8 *e) {
  s32 id = I32(e, 0xc);
  char *line = Pilot_GetLineText_(PTR(e, 8), id);
  if (!line || !B(0x004a3334)) return 1;
  char name[16], buf[0x80], num[16];
  str_copy(name, (const char *)PTR(e, 8) + 0x5bb);
  char *p = Text_SkipLines_(comm, line, g_CommRetries);
  u8 last = Text_CopyLine_(comm, buf, p);
  if (id == 0x19) crt_sprintf(g_SubtitleBuf, (const char *)0x004a05a4, buf);
  else crt_sprintf(g_SubtitleBuf, (const char *)0x004a346c, name, buf);
  const char *sub = *(const char *P32 *)buf;
  char *q;
  while ((q = crt_strchr(g_SubtitleBuf, '%'))) {
    s32 code = crt_toupper(q[1]);
    char *rest = q + 2, keep = *rest;
    q[1] = 's';
    *rest = 0;
    if (code == 'C') sub = (const char *)PTR(PTR(e, 4), 0x94) + 0x5c7;
    if (code == 'N') sub = (const char *)PTR(PTR(e, 4), 0x94) + 0x5b8;
    if (code == '#') { crt_sprintf(num, (const char *)0x004a1428, I32(PTR(e, 8), 0x5f8)); sub = num; }
    crt_sprintf(buf, g_SubtitleBuf, sub);
    *rest = keep;
    str_cat(buf, rest);
    str_copy(g_SubtitleBuf, buf);
  }
  s32 t = Text_CountSpaces_(comm, g_SubtitleBuf) >> 1;   /* a second per two words, 1..4 */
  if (t < 1) t = 1;
  else if (t > 4) t = 4;
  g_Subtitle = g_SubtitleBuf;
  g_SubtitleTime = t << 8;
  return last;
}
/* 004336e0: end a finished voice, start a waiting one (music ducked),
   and keep the subtitle up */
void __cdecl Comms_UpdatePlayback(void) {
  if (g_CommVoice && !Sound_IsPlaying(g_Sounds, g_CommVoice)) {
    s32 vol = g_MusicVolume;
    g_CommSpeaker = 0;
    GLOBAL(0x004a3a84, s32) = 7;
    g_CommVoice = 0;
    Music_SetVolume(g_Sounds, vol);
  }
  if (g_CommSample && B(0x004a3338)) {
    if ((!g_CommClip || !I32(g_CommClip, 0x14)) && !g_CommVoice) {
      SoundBank_PlayIfFree(g_Sounds, g_CommSample, 0x8000, GLOBAL(0x004a3a88, s32), 0);
      s32 vol = g_MusicVolume - 4;
      g_CommVoice = I32(g_CommSample, 4);
      g_CommSample = 0;
      GLOBAL(0x004a3a84, s32) = 2;
      if (vol < 0) vol = 0;
      Music_SetVolume(g_Sounds, vol);
    }
  } else g_CommSample = 0;
  if (g_Subtitle) {
    g_SubtitleTime -= g_FrameTime;
    if (g_SubtitleTime <= 0) { g_SubtitleTime = 0; g_Subtitle = 0; }
    if (g_Subtitle && !B(0x004ab1f8)) Subtitle_Show((u8 *)0x004ab128, g_Subtitle, g_SubtitleTime);
  }
}
s32 __thiscall CommTarget_GetMenuItem(u8 *c, s32 i) { return I32(c, 0x5cc) > i ? I32(c, i * 4 + 0x5d8) : -1; }   /* 00433810 */
/* 00433830: the radio text entry for an id: id byte, then a string */
u8 *__cdecl RadioText_Find(u32 id) {
  u8 *p = g_RadioText, *end = p + g_RadioTextSize;
  while (end > p) {
    u8 c = *p++;
    if (c == id) return p;
    while (*p++) {}
  }
  return 0;
}
s32 __thiscall Text_CountSpaces(u8 *self, const char *s) {                                          /* 00433870 */
  (void)self;
  s32 n = 0;
  for (; *s; s++) if (*s == ' ') n++;
  return n;
}

const Hook comms_hooks[] = {
  {0x00431b60, (void *)CommMsgs_StaticInit, "CommMsgs_StaticInit"}, {0x00431ba0, (void *)Comms_Tick, "Comms_Tick"},
  {0x00431c70, (void *)Comms_Queue, "Comms_Queue"}, {0x00431d90, (void *)Comms_RemoveFrom, "Comms_RemoveFrom"},
  {0x00431e50, (void *)Comms_NextFor, "Comms_NextFor"}, {0x00431f00, (void *)Comms_Deliver, "Comms_Deliver"},
  {0x004332f0, (void *)Comms_StopPilot, "Comms_StopPilot"}, {0x00433390, (void *)Comms_ClearAll, "Comms_ClearAll"},
  {0x00433400, (void *)Pilot_GetLineText, "Pilot_GetLineText"}, {0x00433430, (void *)Text_SkipLines, "Text_SkipLines"},
  {0x00433470, (void *)Text_CopyLine, "Text_CopyLine"}, {0x004334d0, (void *)Comms_ShowSubtitle, "Comms_ShowSubtitle"},
  {0x004336e0, (void *)Comms_UpdatePlayback, "Comms_UpdatePlayback"}, {0x00433810, (void *)CommTarget_GetMenuItem, "CommTarget_GetMenuItem"},
  {0x00433830, (void *)RadioText_Find, "RadioText_Find"}, {0x00433870, (void *)Text_CountSpaces, "Text_CountSpaces"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test */
typedef struct {
  u8 pad[0x10], pilot[3][0x700], ship[3][0x100], set5c[0x20], set60[0x20], set64[0x20], snd[0x700], clip[8 * 56], text[0x200], radio[0x80], dst[0x100];
} MSide2;
static MSide2 g_cm[2];
static int g_cmd;
static u32 g_cmlog[2][128], g_cmln[2], g_cmstream[32], g_cmpos[2];
static void cmlog(u32 v) { if (g_cmln[g_cmd] < 128) g_cmlog[g_cmd][g_cmln[g_cmd]] = v; g_cmln[g_cmd]++; }
static u32 cmoff(u32 v, int s) {
  u32 b = (u32)&g_cm[s];
  return v - b < sizeof(MSide2) ? 0x80000000u | (v - b) : v;
}
static u32 cmnext(void) { return g_cmstream[g_cmpos[g_cmd]++ & 31]; }
static void __cdecl cr_vstop(void) { cmlog(0x900); }
static void __thiscall cr_vol(u8 *s, s32 v) { cmlog(0x901); cmlog((u32)s); cmlog((u32)v); }
static void __thiscall cr_stopch(u8 *s, s32 c, s32 h) { cmlog(0x902); cmlog((u32)c); cmlog((u32)h); }
static u8 __thiscall cr_playing(u8 *s, s32 c) { cmlog(0x903); cmlog((u32)c); return (u8)(cmnext() & 1); }
static void __thiscall cr_playif(u8 *s, u8 *p, s32 a, s32 b, s32 c) { cmlog(0x904); cmlog(cmoff((u32)p, g_cmd)); cmlog((u32)a); cmlog((u32)b); cmlog((u32)c); }
static void __thiscall cr_subshow(u8 *h, const char *t, s32 v) { cmlog(0x905); cmlog(cmoff((u32)t, g_cmd)); cmlog((u32)v); }
static u32 __cdecl cr_largest(void) { cmlog(0x906); return cmnext() & 1 ? 0x200000 : 0x1000; }
static void __cdecl cr_free(void *p) { cmlog(0x907); cmlog(cmoff((u32)p, g_cmd)); }
static void __fastcall cr_cache(u8 *c) { cmlog(0x908); cmlog((u32)c); }
static s32 cmrnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static const char *g_cmlines[6] = {"Hello %c there\nSecond %N line\nThird %# kills", "Short", "Two words\nmore here", "%n is it", "", "A b c d e f g h i j"};
static void cm_build(MSide2 *S) {
  rng_fill(S, sizeof(MSide2));
  u32 at = 1;
  s32 offs[6];
  S->text[0] = 0;
  for (int i = 0; i < 6; i++) {
    offs[i] = (s32)at;
    const char *l = g_cmlines[i];
    while (*l) S->text[at++] = (u8)*l++;
    S->text[at++] = 0;
  }
  PTR(S->set5c, 0x14) = S->text; PTR(S->set60, 0x14) = S->snd; PTR(S->set64, 0x14) = S->clip;
  for (int i = 0; i < 0x700 / 4; i++) ((u32 *)S->snd)[i] = cmrnd(0, 3) ? rng_next() : 0;
  for (int i = 0; i < 8; i++) U8(S->clip + i * 56, 4) = (u8)(cmrnd(0, 3) ? cmrnd(0, 9) : 0xff);
  for (int p = 0; p < 3; p++) {
    u8 *pl = S->pilot[p];
    I32(pl, 0x54) = (s32)(cmrnd(0, 1) ? 0x30000 : rng_next());
    PTR(pl, 0x5c) = cmrnd(0, 4) ? S->set5c : 0;
    PTR(pl, 0x60) = cmrnd(0, 4) ? S->set60 : 0;
    PTR(pl, 0x64) = cmrnd(0, 2) ? S->set64 : 0;
    for (int id = 0; id < 0x43; id++) {
      u8 *ln = pl + 0x6c + id * 20;
      I32(ln, 8) = cmrnd(-0x1000, 0x1000); I32(ln, 0xc) = cmrnd(-0x1000, 0x1000); I32(ln, 0x10) = cmrnd(-0x1000, 0x1000);
      I32(ln, 0) = cmrnd(0, 3) ? offs[cmrnd(0, 5)] : 0;
      U8(ln, 4) = (u8)(cmrnd(0, 3) ? cmrnd(0, 7) : 0xff);
    }
    I32(pl, 0x58) = offs[cmrnd(0, 5)];   /* line -1 reads the slot before the table */
    PTR(pl, 0x5a8) = S->ship[cmrnd(0, 2)];
    static const char *cs[3] = {"Maniac", "Hobbes", "Flint"};
    const char *c = cs[p];
    int k = 0;
    for (; c[k]; k++) { U8(pl, 0x5bb + k) = (u8)c[k]; U8(pl, 0x5ac + k) = (u8)c[k]; }   /* callsign, name (%C, %N via ship +0x94 = pilot - 0xc) */
    U8(pl, 0x5bb + k) = 0; U8(pl, 0x5ac + k) = 0;
    I32(pl, 0x5f8) = cmrnd(0, 200);
    I32(pl, 0x5cc) = cmrnd(-1, 6);
  }
  for (int i = 0; i < 3; i++) PTR(S->ship[i], 0x94) = S->pilot[cmrnd(0, 2)] - 0xc;
  u32 rat = 0;
  for (int i = 0; i < 6; i++) { S->radio[rat++] = (u8)cmrnd(0, 9); for (int k = cmrnd(0, 5); k > 0; k--) S->radio[rat++] = 'x'; S->radio[rat++] = 0; }
}
static const struct { u32 at, len; } g_cmreg[] = {
  {0x004ab670, 0x24 * 9}, {0x004a3340, 0x2c}, {0x004ab668, 4}, {0x004ab7b8, 0x80}, {0x004a4198, 1}, {0x004a419c, 1}, {0x004ab8d4, 4},
  {0x004a3334, 1}, {0x004a3338, 1}, {0x004a333c, 1}, {0x004a3a48, 1}, {0x004a3a84, 4}, {0x004a3a88, 4}, {0x004ab1f8, 1}, {0x004ab7b0, 4}};
enum { NCM = sizeof g_cmreg / sizeof g_cmreg[0] };
static int t_comms(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x423050, (void *)cr_vstop}, {0x439370, (void *)cr_vol}, {0x4390c0, (void *)cr_stopch}, {0x4391b0, (void *)cr_playing},
    {0x438e10, (void *)cr_playif}, {0x4593f0, (void *)cr_subshow}, {0x480d7e, (void *)cr_largest}, {0x480c92, (void *)cr_free},
    {0x4326a0, (void *)cr_cache}, {0x432aa0, (void *)cr_cache}, {0x4323b0, (void *)cr_cache}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5], gsave[0x400], gval[0x400], gres[2][0x400];
  u32 psave[2];
  u32 n = 0;
  for (int i = 0; i < NCM; i++) for (u32 j = 0; j < g_cmreg[i].len; j++) gsave[n++] = *(u8 *)(g_cmreg[i].at + j);
  psave[0] = GLOBAL(0x004ab280, u32); psave[1] = GLOBAL(0x004ab3c0, u32);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 30000; it++) {
    int op = it % 16;
    MSide2 *S0 = &g_cm[0];
    cm_build(S0);
    for (int i = 0; i < 32; i++) g_cmstream[i] = rng_next();
    for (u32 i = 0; i < n; i++) gval[i] = (u8)rng_next();
    for (u32 i = 0; i + 4 <= n; i++) {   /* (no random word that reads as a side address: the compare maps those) */
      u32 w = *(u32 *)(gval + i);
      if (cmoff(w, 0) != w || cmoff(w, 1) != w) gval[i + 3] ^= 0x40;
    }
    /* the queue: count, entries pointing at side 0 */
    s32 cnt = cmrnd(0, 8);
    for (int i = 0; i < 9; i++) {
      u8 *e = gval + i * 0x24;
      I32(e, 0) = cmrnd(-0x40, 0x900);
      PTR(e, 4) = S0->ship[cmrnd(0, 2)];
      PTR(e, 8) = S0->pilot[cmrnd(0, 2)];
      static const s32 ids[8] = {0xa, 0x39, 0x42, 0x19, -1, 0x7f, 0x80, 0x43};
      I32(e, 0xc) = cmrnd(0, 1) ? ids[cmrnd(0, 7)] : cmrnd(0, 0x42);
      I32(e, 0x10) = cmrnd(0, 3) ? I32(e, 0xc) : -1;
      if (I32(e, 0x10) >= 0x43 || I32(e, 0x10) < -1) I32(e, 0x10) = -1;
      U8(e, 0x14) = (u8)(cmrnd(0, 3) ? cmrnd(0, 7) : 0xff);
      U8(e, 0x15) = U8(e, 0x16) = U8(e, 0x17) = 0;
      I32(e, 0x18) = cmrnd(-0x1000, 0x1000); I32(e, 0x1c) = cmrnd(-0x1000, 0x1000); I32(e, 0x20) = cmrnd(-0x1000, 0x1000);
    }
    u8 *gq = gval + 0x24 * 9;   /* 0x4a3340.. */
    I32(gq, 0) = cnt;
    PTR(gq, 4) = cmrnd(0, 1) && cnt ? ENT(cmrnd(0, cnt - 1)) : 0;
    PTR(gq, 0xc) = cmrnd(0, 1) ? S0->snd + cmrnd(0, 0x40) * 24 : 0;
    PTR(gq, 0x10) = cmrnd(0, 1) ? S0->pilot[cmrnd(0, 2)] : 0;
    I32(gq, 0x14) = cmrnd(0, 1) ? (s32)(cmrnd(0, 1) ? 0x30000 | (u32)cmrnd(0, 5) : 0) : 0;
    PTR(gq, 0x18) = cmrnd(0, 1) ? S0->clip + cmrnd(0, 7) * 56 : 0;
    PTR(gq, 0x1c) = S0->radio;
    PTR(gq, 0x20) = cmrnd(0, 1) ? (u8 *)g_SubtitleBuf : 0;
    I32(gq, 0x24) = cmrnd(0, 3);
    I32(gq, 0x28) = cmrnd(0, 0x40);
    u8 *gr = gq + 0x2c;
    I32(gr, 0) = cmrnd(-0x100, 0x400);
    gr += 4;
    for (int i = 0; i < 0x80; i++) gr[i] = (u8)(i < 20 ? 'a' + i % 7 : 0);
    gr += 0x80;
    for (int i = 0; i < 8; i++) gr[i] = (u8)cmrnd(0, 1);   /* 4198 419c b8d4.. 3334 3338 333c 3a48 */
    I32(gr, 2) = cmrnd(0, 1);
    gr += 6;
    gr[0] = gr[1] = gr[2] = gr[3] = 1;
    if (!cmrnd(0, 3)) gr[cmrnd(0, 3)] = 0;
    gr += 4;
    I32(gr, 0) = cmrnd(0, 9); I32(gr, 4) = cmrnd(0, 0x7f); gr[8] = (u8)cmrnd(0, 1); I32(gr, 9) = cmrnd(0, 9);
    s32 ft = cmrnd(1, 0x200);
    u32 a = rng_next(), r[2];
    const u8 *A = (const u8 *)&g_cm[0]; u8 *Bp = (u8 *)&g_cm[1];
    for (u32 i = 0; i + 4 <= sizeof(MSide2); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v - (u32)A < sizeof(MSide2)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + i) = v;
    }
    for (int s = 0; s < 2; s++) {
      MSide2 *S = &g_cm[s];
      g_cmd = s; g_cmln[s] = 0; g_cmpos[s] = 0;
      u32 o = 0;
      for (int i = 0; i < NCM; i++) for (u32 j = 0; j < g_cmreg[i].len; j++) *(u8 *)(g_cmreg[i].at + j) = gval[o++];
      if (s) for (u32 i = 0; i < 0x24 * 9 + 0x2c; i += 4) {   /* relocate pointers into side 1 */
        u32 *w = (u32 *)(0x004ab670 + (i < 0x24 * 9 ? i : 0)), v;
        if (i >= 0x24 * 9) w = (u32 *)(0x004a3340 + i - 0x24 * 9);
        v = *w;
        if (v - (u32)A < sizeof(MSide2)) *w = v - (u32)A + (u32)Bp;
      }
      GLOBAL(0x004ab280, s32) = ft;
      GLOBAL(0x004ab3c0, u8 *P32) = S->ship[a % 3];
      u8 *pl = S->pilot[a % 3], *sh = S->ship[(a >> 2) % 3], *e = ENT((a >> 4) % 8);
      s32 id = (s32)((a >> 8) % 0x46) - 1;
      switch (op) {
        case 0: if (s) CommMsgs_StaticInit(); else ORIG(0x00431b60, void(__cdecl *)(void))(); r[s] = 0; break;
        case 1: if (s) Comms_Tick(); else ORIG(0x00431ba0, void(__cdecl *)(void))(); r[s] = 0; break;
        case 2: {
          u8 *to = (a >> 20) & 7 ? sh : 0;
          if (id < 0) id = 0;   /* Say never queues -1; Queue would read a pointer byte as the clip */
          if (s) Comms_Queue(pl, to, id); else ORIG(0x00431c70, void(__cdecl *)(u8 *, u8 *, s32))(pl, to, id);
          r[s] = 0; break;
        }
        case 3: if (s) Comms_RemoveFrom(pl); else ORIG(0x00431d90, void(__cdecl *)(u8 *))(pl); r[s] = 0; break;
        case 4: r[s] = cmoff((u32)(s ? Comms_NextFor(pl) : Comms_NextFor_(pl)), s); break;
        case 5: r[s] = s ? Comms_Deliver(pl) : Comms_Deliver_(pl); break;
        case 6: r[s] = s ? Comms_StopPilot(pl) : Comms_StopPilot_(pl); break;
        case 7: if (s) Comms_ClearAll(); else ORIG(0x00433390, void(__cdecl *)(void))(); r[s] = 0; break;
        case 8: r[s] = cmoff((u32)(s ? Pilot_GetLineText(pl, id) : Pilot_GetLineText_(pl, id)), s); break;
        case 9: {
          char *t = (char *)S->text + 1 + (a >> 20) % 40;
          r[s] = cmoff((u32)(s ? Text_SkipLines(pl, t, (s32)(a >> 12 & 3)) : Text_SkipLines_(pl, t, (s32)(a >> 12 & 3))), s);
          break;
        }
        case 10: {
          const char *t = (a >> 28) & 1 ? 0 : (char *)S->text + 1 + (a >> 20) % 40;
          r[s] = s ? Text_CopyLine(pl, (char *)S->dst, t) : Text_CopyLine_(pl, (char *)S->dst, t);
          break;
        }
        case 11: {
          if (s) { /* the entry copy on side 1 is relocated already */ }
          r[s] = s ? Comms_ShowSubtitle(pl, e) : Comms_ShowSubtitle_(pl, e);
          break;
        }
        case 12: if (s) Comms_UpdatePlayback(); else Comms_UpdatePlayback_(); r[s] = 0; break;
        case 13: r[s] = (u32)(s ? CommTarget_GetMenuItem(pl, id % 8) : ORIG(0x00433810, s32(__thiscall *)(u8 *, s32))(pl, id % 8)); break;
        case 14: r[s] = cmoff((u32)(s ? RadioText_Find((u32)(a % 12)) : ORIG(0x00433830, u8 *(__cdecl *)(u32))((u32)(a % 12))), s); break;
        case 15: r[s] = s ? Text_CountSpaces(pl, (char *)S->text + 1) : Text_CountSpaces_(pl, (char *)S->text + 1); break;
      }
      o = 0;
      for (int i = 0; i < NCM; i++) for (u32 j = 0; j < g_cmreg[i].len; j++) gres[s][o++] = *(u8 *)(g_cmreg[i].at + j);
      for (u32 i = 0; i < 0x24 * 9 + 0x2c; i += 4) *(u32 *)(gres[s] + i) = cmoff(*(u32 *)(gres[s] + i), s);
    }
    int ld = g_cmln[0] != g_cmln[1];
    for (u32 i = 0; !ld && i < g_cmln[0] && i < 128; i++) ld = g_cmlog[0][i] != g_cmlog[1][i];
    int gd = 0;
    for (u32 i = 0; i < n; i++) if (gres[0][i] != gres[1][i]) { gd = (int)i + 1; break; }
    int md = 0;
    for (u32 i = 0; i < sizeof(MSide2); i++) {
      if (A[i] == Bp[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(MSide2); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(Bp + j);
        if (p - (u32)A < sizeof(MSide2) && p - (u32)A == q - (u32)Bp) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int dd = ld || gd || md || r[0] != r[1];
    if (dd && bad < 10) log_fmt("  op %d step %d: log %d (%u/%u) globals %x mem %x ret %x/%x\n", op, it, ld, g_cmln[0], g_cmln[1], gd ? gd - 1 : 0, md ? md - 1 : 0, r[0], r[1]);
    bad += dd;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  n = 0;
  for (int i = 0; i < NCM; i++) for (u32 j = 0; j < g_cmreg[i].len; j++) *(u8 *)(g_cmreg[i].at + j) = gsave[n++];
  GLOBAL(0x004ab280, u32) = psave[0]; GLOBAL(0x004ab3c0, u32) = psave[1];
  return bad;
}
const Test comms_tests[] = {{"comms", t_comms}, {0}};
#else
const Test comms_tests[] = {{0}};
#endif
