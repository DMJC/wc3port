/* Shared declarations for the WC3W.EXE incremental port.
   The original exe (GOG Kilrathi Saga WC3W.EXE, 760,192 bytes) loads at its
   preferred base 0x400000, so original functions and globals are reached at
   their Ghidra addresses. */
#pragma once
typedef unsigned char u8; typedef signed char s8; typedef unsigned short u16; typedef short s16;
typedef unsigned int u32; typedef int s32; typedef long long s64; typedef unsigned long long u64;

/* P32 marks a pointer stored in the game's memory: 4 bytes, as in the
   exe. The 64-bit standalone build keeps everything the game can point to
   below 4 GB and stores such pointers 32 bits wide (clang's __ptr32);
   in the 32-bit builds P32 is nothing. */
#if defined(__x86_64__)
#define P32 __ptr32 __uptr
#else
#define P32
#endif

/* NAT(f): a function pointer read from the game's memory (P32), made a
   native one to be called (clang cannot call a __ptr32 function pointer). */
#if defined(__x86_64__)
#define NAT(f) ((__typeof_unqual__(*(f)) *)(f))
#else
#define NAT(f) (f)
#endif

/* VTBL32(name, n) = {f, ...}: a table of function addresses the game's
   code reads in 4-byte slots (a vtable the port builds). The 64-bit build
   fills a u32 table from a native one at start-up (a static initialiser
   cannot hold an address in 32 bits). VTBL32_EXTERN declares one. */
#if defined(__x86_64__)
#define VTBL32(name, n) \
  u32 name[n]; \
  static const void *const name##_fns[n]; \
  __attribute__((constructor)) static void name##_init(void) { for (int i_ = 0; i_ < (n); i_++) name[i_] = (u32)(unsigned long)name##_fns[i_]; } \
  static const void *const name##_fns[n]
#define VTBL32_EXTERN(name, n) extern u32 name[n]
#else
#define VTBL32(name, n) const void *const name[n]
#define VTBL32_EXTERN(name, n) extern const void *const name[n]
#endif

/* THIS_(decl): a first parameter only the 64-bit build has: the `this` a
   thiscall caller passes (in ecx on 32-bit, where a stdcall callee never
   sees it; first in line on 64-bit). THISARG_(v) passes one in a direct call. */
#if defined(__x86_64__)
#define THIS_(decl) decl,
#define THISARG_(v) v,
#else
#define THIS_(decl)
#define THISARG_(v)
#endif

/* Pointer to an original function / global at a fixed exe address. */
#define ORIG(addr, type) ((type)(addr))
#define GLOBAL(addr, type) (*(type *)(addr))
/* A C symbol named in inline assembly: Windows prefixes cdecl names with _
   and decorates fastcall ones as @name@bytes; ELF (the standalone build) does neither. */
#ifdef _WIN32
#define SYM(x) "_" #x
#define FASTSYM(x, n) "@" #x "@" #n
#else
#define SYM(x) #x
#define FASTSYM(x, n) #x
#endif

void log_str(const char *s);
void log_hex(const char *label, u32 v);
int port_env(const char *name);      /* environment variable set and not 0 */
void log_fmt(const char *fmt, ...); /* %s %d %u %x only */

/* One replaced function: JMP from the original address to `fn`. */
typedef struct { u32 addr; void *fn; const char *name; } Hook;
/* One self-test: returns number of mismatches against the original. */
typedef struct { const char *name; int (*run)(void); } Test;

/* Per-module tables, terminated by {0}. */
extern const Hook math_hooks[];
extern const Hook trig_hooks[];
extern const Hook apprinst_hooks[];
extern const Test apprinst_tests[];
extern const Hook laser_hooks[];
extern const Test laser_tests[];
extern const Hook terrain_hooks[];
extern const Test terrain_tests[];
extern const Hook asteroid_hooks[];
extern const Test asteroid_tests[];
extern const Test asteroid_late_tests[];
extern const Hook rmisc_hooks[];
extern const Test rmisc_tests[];
extern const Hook objcore_hooks[];
extern const Test objcore_tests[];
extern const Hook typereg_hooks[];
extern const Test typereg_tests[];
extern const Test typereg_late_tests[];
extern const Hook collide_hooks[];
extern const Hook world_hooks[], clipset_hooks[];
extern const Test world_tests[], clipset_tests[];
extern const Hook dynamics_hooks[], weapons_hooks[], parts_hooks[], missile_hooks[], turret_hooks[], capweap_hooks[], shields_hooks[], damage_hooks[], ship_hooks[], maneuver_hooks[], fighter_hooks[], capital_hooks[], aimissile_hooks[], playerctl_hooks[], flight_hooks[], comms_hooks[], radioset_hooks[], pilot_hooks[], objtypes_hooks[], camviews_hooks[], camman_hooks[], autocam_hooks[], cockpit_hooks[], instrument_hooks[], cptext_hooks[], radar_hooks[], ctarget_hooks[], ckeys_hooks[], hudmsg_hooks[], navroute_hooks[], movietext_hooks[], navmap_hooks[], navitems_hooks[], missionvm_hooks[], mparts_hooks[], mflow_hooks[], starfield_hooks[], animscreen_hooks[], sndctl_hooks[], sndbank_hooks[], mapblock_hooks[], dsound_hooks[], musicbank_hooks[], debugstats_hooks[], flyentry_hooks[], inputpoll_hooks[], kbmouse_hooks[], gameflow_hooks[], savegame_hooks[], gamedata_hooks[], gumpcore_hooks[], gumpbase_hooks[], gumpimg_hooks[], pointer_hooks[], gumpload_hooks[], gumpctl_hooks[], gumplist_hooks[], gumpchoice_hooks[], gumphint_hooks[], gumpopt_hooks[], gumpbrief_hooks[], gumpcall_hooks[], gumpdebug_hooks[], gumploadout_hooks[], flightopt_hooks[], startup_hooks[], video_hooks[], ddmode_hooks[], globload_hooks[], winproc_hooks[], heap_hooks[], pakfile_hooks[], room_hooks[], statics_hooks[], facehit_hooks[], replay_hooks[], statinit_hooks[], statinit_ctor_hooks[], inner_hooks[], ptrlist_hooks[];
extern const Test dynamics_tests[], weapons_tests[], parts_tests[], missile_tests[], turret_tests[], capweap_tests[], shields_tests[], damage_tests[], ship_tests[], maneuver_tests[], fighter_tests[], capital_tests[], aimissile_tests[], playerctl_tests[], flight_tests[], comms_tests[], radioset_tests[], pilot_tests[], objtypes_tests[], camviews_tests[], camman_tests[], autocam_tests[], cockpit_tests[], instrument_tests[], cptext_tests[], radar_tests[], ctarget_tests[], ckeys_tests[], hudmsg_tests[], navroute_tests[], movietext_tests[], navmap_tests[], navitems_tests[], missionvm_tests[], mparts_tests[], mflow_tests[], starfield_tests[], animscreen_tests[], sndctl_tests[], sndbank_tests[], mapblock_tests[], dsound_tests[], musicbank_tests[], debugstats_tests[], flyentry_tests[], inputpoll_tests[], kbmouse_tests[], gameflow_tests[], savegame_tests[], gamedata_tests[], gumpcore_tests[], gumpbase_tests[], gumpimg_tests[], pointer_tests[], gumpload_tests[], gumpctl_tests[], gumplist_tests[], gumpchoice_tests[], gumphint_tests[], gumpopt_tests[], gumpbrief_tests[], gumpcall_tests[], gumpdebug_tests[], gumploadout_tests[], flightopt_tests[], startup_tests[], video_tests[], ddmode_tests[], globload_tests[], winproc_tests[], heap_tests[], pakfile_tests[], room_tests[], statics_tests[], facehit_tests[], replay_tests[], statinit_tests[], inner_tests[];
extern const Test collide_tests[];
extern const Hook facemat_hooks[];
extern const Test facemat_tests[];
extern const Hook loader_hooks[];
extern const Test loader_late_tests[];
extern const Hook vecmat_hooks[];
extern const Test vecmat_tests[];
extern const Test trig_tests[];
extern const Hook camera_hooks[];
extern const Test camera_tests[];
extern const Test math_tests[];
extern const Hook app_hooks[], app_error_hooks[];
extern const Test app_tests[];
extern const Hook file_hooks[];
extern const Test file_tests[];
extern const Hook mem_hooks[];
extern const Test mem_tests[];
extern const Hook xan_hooks[];
extern const Test xan_tests[];
extern const Hook sig_hooks[];
extern const Test sig_tests[];
extern const Hook sigmovie_hooks[];
extern const Test sigmovie_tests[];
extern const Hook player_hooks[];
extern const Hook gfmovie_hooks[];
extern const Hook credits_hooks[];
extern const Hook xanlib_hooks[];
extern const Test xanlib_tests[];
extern const Hook gfx2d_hooks[];
extern const Test gfx2d_tests[];
extern const Hook palette_hooks[];
extern const Test palette_tests[];
extern const Hook raster_hooks[];
extern const Test raster_tests[];
extern const Hook polydraw_hooks[];
extern const Hook polyface_hooks[];
extern const Hook appr_hooks[];
extern const Hook render_hooks[];
extern const Test render_tests[];
extern const Test render_late_tests[];
extern const Hook face_hooks[];
extern const Test face_tests[];
extern const Test face_late_tests[];
extern const Hook light_hooks[];
extern const Test light_tests[];
extern const Hook list_hooks[];
extern const Test list_tests[];
extern const Hook hit_hooks[];
extern const Test hit_tests[];
extern const Hook frame_hooks[];
extern const Test frame_tests[];
extern const Hook sky_hooks[];
extern const Test sky_tests[];
extern const Test appr_tests[];
extern const Test polyface_tests[];
s32 __cdecl Int_MulDiv(s32 a, s32 b, s32 c);
s32 __cdecl Fixed30_Mul(s32 a, s32 b);
s32 __cdecl Fixed30_Div(s32 a, s32 b);
extern const Test polydraw_tests[];
void port_run_late_tests(void);   /* VERIFY tests needing an initialised game */
void port_set_hooks(const Hook *t, int on);   /* tests after install: 0 = original code back */
void port_redirect(u32 addr, void *fn, u8 *save);
void port_hooks_swap(void);   /* late tests: installed hooks <-> original bytes */   /* tests: temporary JMP, fn 0 restores */
void port_install_deferred(void);
extern const Hook debug_hooks[];

/* Deterministic test input generator. */
u32 rng_next(void);
u32 rng_scrub(u32 v);
void rng_fill(void *p, u32 n);

/* The standalone build's HD movie layer (sa/hdmovie.c) is told about the
   movie as it plays; null in the DLL. Events: MOVIE_OPEN (p = file name),
   MOVIE_SEGMENT (p = g_MovieBranch: the branch about to play, then the
   queued ones, ending in 0xffffffff; a = microseconds per frame, b = the
   movie's sound buffer or 0),
   MOVIE_FRAME (a frame just drawn: p = screen, a = its offset there,
   b = screen pitch, c = frame number in its branch from 1, d = its width |
   height << 16 on the screen, doubled in the pixel-doubled mode), MOVIE_CLOSE.
   In-flight comm clips: COMM_LINE (a radio line with a clip is delivered:
   p = the sender's profile name (Pilot+4), a = the line id, b = the raw
   MSGS chunk of its message set, c = its size), COMM_OPEN (the clip's
   movie opened: p = the clip entry, its file name at +0x1c), COMM_FRAME
   (a clip frame about to be drawn on the VDU: p = the frame, a = its
   number in the movie from 1, b = the frames before the line's start,
   c = x | y << 16 on the screen, d = width | height << 16), COMM_STOP. */
enum { MOVIE_OPEN, MOVIE_SEGMENT, MOVIE_FRAME, MOVIE_CLOSE, COMM_LINE, COMM_OPEN, COMM_FRAME, COMM_STOP };
typedef void(__cdecl *PortMovieHook)(s32 ev, const void *p, s32 a, s32 b, s32 c, s32 d);
extern PortMovieHook port_movie_hook;
