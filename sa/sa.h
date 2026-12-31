/* The standalone build: the port's code in a 32-bit Linux process, the
   game's data sections mapped from WC3W.EXE at their original addresses, and
   this platform layer (Win32 API, DirectDraw, DirectSound, the C runtime)
   over glibc and SDL2.

   Calls between the platform layer and the game's code use the game's
   conventions (stdcall for the Win32 API, thiscall-like stdcall for COM
   methods, cdecl for the C runtime). Platform entry points realign the stack
   (SA_ENTRY): the game's code keeps only 4-byte alignment, glibc and SDL
   expect 16. */
#pragma once
#include <stdarg.h>
#include <stddef.h>

typedef unsigned char u8; typedef signed char s8; typedef unsigned short u16; typedef short s16;
typedef unsigned int u32; typedef int s32; typedef long long s64; typedef unsigned long long u64;

#define SA_ENTRY __attribute__((force_align_arg_pointer))
#define WINAPI __stdcall
#define SA_WINAPI SA_ENTRY __stdcall
#define SA_CDECL SA_ENTRY __cdecl

#define IMAGE_BASE 0x00400000u
#define TEXT_START 0x00401000u
#define TEXT_END   0x0049b000u
#define IMAGE_END  0x004c5000u

/* loader.c */
void sa_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void sa_vlog(const char *fmt, va_list ap);
void sa_fatal(const char *fmt, ...) __attribute__((format(printf, 1, 2), noreturn));
const char *sa_func_name(u32 addr, u32 *start);   /* the original function holding addr */
int sa_env(const char *name);                      /* set and not "0" */
extern const char *sa_exe_path;
extern char sa_cmdline[1024];                      /* "WC3W.EXE args..." as GetCommandLineA gives it */

/* one platform function standing in for an original address (a C runtime
   function) or an import (by DLL and name) */
typedef struct { u32 addr; void *fn; const char *name; } SaAddrFn;
typedef struct { const char *dll, *name; void *fn; } SaImport;
extern const SaAddrFn sa_crt_table[];              /* crt.c */
extern const SaImport sa_k32_imports[];            /* k32.c */
extern const SaImport sa_u32_imports[];            /* u32.c */
extern const SaImport sa_gdi_imports[];            /* gdi.c */
extern const SaImport sa_mm_imports[];             /* winmm.c */
extern const SaImport sa_dd_imports[];             /* ddraw.c */

/* loader.c: n bytes of zeroed memory the game can point at (64-bit: below 2 GB) */
void *sa_low_map(unsigned long n);
void sa_backtrace(const char *why);

/* paths.c: a game path (backslashes, any case) to a host path */
int sa_path(const char *in, char *out, int size);

/* sdl.c */
int sa_sdl_load(void);
