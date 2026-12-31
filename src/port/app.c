/* Application start-up (App_*). */
#include "../win32.h"
#include "../port.h"

/* 00405600: the span renderers patch their own code (0x476080..+0x772e).
   The original passes NULL for the old-protection pointer, which only
   Windows 95 accepts; NT and Wine fail the call and the game exits via
   FatalErrorResource(4). Same behaviour with a valid pointer. */
void __cdecl App_MakeRasterCodeWritable(void) {
  DWORD old;
  if (!VirtualProtect((void *)0x00476080, 0x772e, PAGE_EXECUTE_READWRITE, &old))
    ORIG(0x004703b0, void(__cdecl *)(int))(4);
  port_install_deferred();
}

/* ---- imports, called through their slots as the original does (so a
   test can trade a slot for a trace thunk) */
#define u_LoadStringA NAT(*(u32(__stdcall *P32 *)(u32, u32, char *, u32))0x004b5428)
#define k_InitializeCriticalSection NAT(*(void(__stdcall *P32 *)(void *))0x004b535c)
#define k_GetCurrentProcess NAT(*(u32(__stdcall *P32 *)(void))0x004b53c8)
#define k_SetPriorityClass NAT(*(u32(__stdcall *P32 *)(u32, u32))0x004b53cc)
#define u_LoadIconA NAT(*(u32(__stdcall *P32 *)(u32, u32))0x004b5470)
#define u_LoadCursorA NAT(*(u32(__stdcall *P32 *)(u32, u32))0x004b5434)
#define g_GetStockObject NAT(*(u32(__stdcall *P32 *)(u32))0x004b52f4)
#define u_RegisterClassA NAT(*(u32(__stdcall *P32 *)(const u32 *))0x004b5474)
#define u_LoadAcceleratorsA NAT(*(u32(__stdcall *P32 *)(u32, u32))0x004b544c)
#define u_GetSystemMetrics NAT(*(s32(__stdcall *P32 *)(u32))0x004b5430)
#define u_CreateWindowExA NAT(*(u32(__stdcall *P32 *)(u32, const char *, const char *, u32, u32, u32, s32, s32, u32, u32, u32, u32))0x004b5448)
#define k_QueryPerformanceFrequency NAT(*(u32(__stdcall *P32 *)(void *))0x004b5360)
#define g_CreatePalette NAT(*(u32(__stdcall *P32 *)(void *))0x004b52f0)
#define u_ShowWindow NAT(*(u32(__stdcall *P32 *)(u32, u32))0x004b5444)
#define u_SendMessageA NAT(*(u32(__stdcall *P32 *)(u32, u32, u32, u32))0x004b5440)
#define u_ShowCursor NAT(*(s32(__stdcall *P32 *)(u32))0x004b543c)
#define u_MessageBoxA NAT(*(s32(__stdcall *P32 *)(u32, const char *, const char *, u32))0x004b549c)

#define B8(a) (*(u8 *)(a))
#define D32(a) (*(u32 *)(a))
#define HWND_ (D32(0x004a5aac))                  /* the main window */
#define APP_NAME ((char *)0x004a5a80)             /* class name and title (string 1) */
#define vsprintf_ ORIG(0x00492760, s32(__cdecl *)(char *, const char *, void *))
#define exit_ ORIG(0x00490ef0, void(__cdecl *)(s32))
#define exit2_ ORIG(0x00490f10, void(__cdecl *)(s32))
#define strstr_ ORIG(0x00491090, char *(__cdecl *)(const char *, const char *))
#define atexit_ ORIG(0x00490a00, s32(__cdecl *)(void *))
#define new_ ORIG(0x00491080, void *(__cdecl *)(u32))
#define Mem_Alloc_ ORIG(0x00480b0b, void *(__cdecl *)(u32))
#define alldiv_ ORIG(0x00490890, s64(__stdcall *)(s64, s64))
#define App_FatalError_ ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define App_FatalErrorRes_ ORIG(0x004703b0, void(__cdecl *)(u32))

/* 004702b0 FatalError(fmt, ...): the message box over the game (the
   full-screen mode left first), then the window closed and the game left
   with exit(1). A second call while the first box is up asks "Re-entered
   Fatal. Continue?": yes returns, no ends it (490f10) and goes on. */
void __cdecl App_FatalError(const char *fmt, ...) {
  char buf[0x100];
  if (B8(0x004a5a78)) {
    if (u_MessageBoxA(HWND_, (const char *)0x004a5ab0, APP_NAME, 0x10034) == 6) return;
    exit2_(1);
  }
  __builtin_va_list ap;
  __builtin_va_start(ap, fmt);
  vsprintf_(buf, fmt, ap);
  __builtin_va_end(ap);
  B8(0x004a5a78) = 1;
  if (!B8(0x0049f984) && HWND_) u_SendMessageA(HWND_, 0x111, 0x9c42, 0);   /* (WM_COMMAND: to windowed mode) */
  u_ShowCursor(1);
  u_MessageBoxA(HWND_, buf, APP_NAME, 0x10010);
  if (HWND_) {
    u_SendMessageA(HWND_, 0x10, 0, 0);   /* WM_CLOSE */
    while (HWND_) ORIG(0x00482fb0, void(__cdecl *)(u32, u32))(0, 0);   /* (the pump, until WM_DESTROY clears it) */
  }
  exit_(1);
}

/* 004703b0 FatalErrorResource(id): FatalError with string resource id
   (as the format), "Unknown error." when there is none */
void __cdecl App_FatalErrorResource(u32 id) {
  char buf[0x100];
  if (!u_LoadStringA(D32(0x004a5aa8), id, buf, 0x100)) { App_FatalError_((const char *)0x004a5acc); return; }
  App_FatalError_(buf);
}

/* 004840a0 File_ReportError(id, ...): string resource id formatted with
   the arguments, given to the handler at 4a09d4 (when one is set and the
   module handle is) */
void __cdecl File_ReportError(u32 id, ...) {
  char fmt[0x100], buf[0x100];
  if (!D32(0x004a7e60) || !D32(0x004a09d4)) return;
  if (!u_LoadStringA(D32(0x004a7e64), id, fmt, 0x100)) return;
  __builtin_va_list ap;
  __builtin_va_start(ap, id);
  vsprintf_(buf, fmt, ap);
  __builtin_va_end(ap);
  ((void(__cdecl *)(char *))D32(0x004a09d4))(buf);
}

/* 00404cd0 App_Main (WinMain): the window class and the window (640x480
   client, frame and caption added), the timer rates, the palette and the
   DIB the game draws into, the two clip rectangles, sound (unless
   -no_sound), then Game_Init with the command line. Its value is
   Game_Init's. */
u32 __stdcall App_Main(u32 inst, u32 prev, char *cmd, u32 show) {
  u32 wc[10];
  D32(0x004a5aa8) = inst;
  u_LoadStringA(inst, 1, APP_NAME, 0x28);
  if (!ORIG(0x00404a10, u8(__cdecl *)(u32))(inst)) App_FatalErrorRes_(0x14);   /* App_CheckSingleInstance */
  k_InitializeCriticalSection((void *)0x004a9a80);
  D32(0x004a7e60) = 1;
  if (inst) D32(0x004a7e64) = inst;
  k_SetPriorityClass(k_GetCurrentProcess(), 0x80);   /* HIGH_PRIORITY_CLASS */
  atexit_((void *)0x004049b0);
  wc[0] = 0xb;                 /* CS_VREDRAW | CS_HREDRAW | CS_DBLCLKS */
  wc[1] = 0x00483130;          /* WndProc */
  wc[2] = 0;
  wc[3] = 0;
  wc[4] = inst;
  wc[5] = u_LoadIconA(inst, 0x65);
  wc[6] = u_LoadCursorA(0, 0x7f00);   /* IDC_ARROW */
  wc[7] = g_GetStockObject(4);        /* BLACK_BRUSH */
  wc[8] = 0;
  wc[9] = (u32)APP_NAME;
  u_RegisterClassA(wc);
  D32(0x004a9770) = u_LoadAcceleratorsA(inst, 0x66);
  s32 w = 2 * u_GetSystemMetrics(0x20) + 0x280;         /* SM_CXFRAME */
  s32 fy = 2 * u_GetSystemMetrics(0x21);                /* SM_CYFRAME */
  s32 h = fy + u_GetSystemMetrics(4) + 0x1e0;           /* SM_CYCAPTION */
  HWND_ = u_CreateWindowExA(8, APP_NAME, APP_NAME, 0xce0000, 0x80000000u, 0x80000000u, w, h, 0, 0, inst, 0);
  if (!HWND_) App_FatalError_((const char *)0x0049f9e0);
  if (!k_QueryPerformanceFrequency((void *)0x004a9768)) { HWND_ = 0; App_FatalErrorRes_(2); }
  *(s64 *)0x004a9760 = alldiv_(*(s64 *)0x004a9768, 4);
  *(s64 *)0x004a9a78 = alldiv_(*(s64 *)0x004a9768, 0x18);
  D32(0x0049f964) = (u32)new_(0x428);
  D32(0x0049f974) = (u32)Mem_Alloc_(0x408);              /* LOGPALETTE: version 0x300, 0x100 entries */
  D32(0x0049f970) = D32(0x0049f974) + 4;
  *(u16 *)D32(0x0049f974) = 0x300;
  *(u16 *)(D32(0x0049f974) + 2) = 0x100;
  for (int i = 0; i < 0x100; i++) ((u32 *)D32(0x0049f970))[i] = 0;
  D32(0x0049f978) = g_CreatePalette((void *)D32(0x0049f974));
  if (!ORIG(0x004054b0, u8(__cdecl *)(void *))((void *)0x004a9778)) { HWND_ = 0; App_FatalErrorRes_(3); }   /* Video_CreateDIBSection */
  D32(0x0049f9a8) = 0x280;
  D32(0x0049f9ac) = 0x1e0;
  D32(0x0049f97c) = (u32)new_(0x14);
  D32(0x0049f980) = (u32)new_(0x14);
  u32 *a = (u32 *)D32(0x0049f97c), *b = (u32 *)D32(0x0049f980);   /* (the stores in the original's order) */
  a[0] = (u32)b;
  b[0] = D32(0x0049f968);
  b[1] = 0x27f;
  b[2] = 0x1df;
  b[3] = 0;
  b[4] = 0;
  a[1] = 0;
  a[2] = 0;
  a[3] = 0x27f;
  a[4] = 0x1df;
  ORIG(0x00483090, void(__cdecl *)(void *))((void *)0x00405090);   /* WndProc_PushHandler */
  if (!strstr_(cmd, (const char *)0x0049f9d4)) {                   /* -no_sound */
    u8 ok = ORIG(0x0041e100, u8(__cdecl *)(u32))(HWND_);            /* DSound_Init */
    B8(0x004a3a48) = ok;
    if (ok) ORIG(0x004055b0, void(__cdecl *)(void))();               /* Audio_SetPrimaryFormat */
  }
  ORIG(0x00405600, void(__cdecl *)(void))();                         /* App_MakeRasterCodeWritable */
  ORIG(0x00405060, void(__cdecl *)(u32))(HWND_);                     /* Video_QueryBitDepth */
  if (strstr_(cmd, (const char *)0x0049f9c4)) u_ShowWindow(HWND_, 1);   /* -no_full_screen */
  else u_SendMessageA(HWND_, 0x111, 0x9c42, 0);                      /* WM_COMMAND: full screen */
  u_ShowCursor(0);
  return ORIG(0x00404560, u32(__cdecl *)(char *))(cmd);            /* Game_Init */
}

const Hook app_hooks[] = {
  {0x00405600, (void *)App_MakeRasterCodeWritable, "App_MakeRasterCodeWritable"},
  {0x00404cd0, (void *)App_Main, "App_Main"},
  {0x004703b0, (void *)App_FatalErrorResource, "App_FatalErrorResource"},
  {0}
};
/* FatalError and File_ReportError: in their own table, so that the
   harness's diagnostic versions (debug.c, WC3PORT_TRACE) can stand in */
const Hook app_error_hooks[] = {
  {0x004702b0, (void *)App_FatalError, "App_FatalError"},
  {0x004840a0, (void *)File_ReportError, "File_ReportError"},
  {0}
};
#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
#include "app_test.h"
#else
const Test app_tests[] = {{0}};
#endif
