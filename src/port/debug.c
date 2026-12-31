/* Diagnostics, installed only with WC3PORT_TRACE=1: FatalError logs its
   message and the return-address chain (EBP frames) before showing it;
   exit logs its code and the return addresses on the stack. */
#include "../win32.h"
#include "../port.h"

static void log_callers(void) {
  u32 *fp = (u32 *)__builtin_frame_address(0);
  for (int i = 0; i < 12 && fp && (u32)fp > 0x10000 && ((u32)fp & 3) == 0; i++) {
    log_fmt("  caller %x\n", fp[1]);
    u32 *next = (u32 *)fp[0];
    if (next <= fp) break;
    fp = next;
  }
}

/* 004702b0 FatalError(const char *msg): original body is replaced, so show
   the message with MessageBoxA-free fallback: log, then exit. */
IMP void WINAPI ExitProcess(unsigned code);
void __cdecl Debug_FatalError(const char *msg) {
  log_fmt("FatalError: %s\n", msg ? msg : "(null)");
  log_callers();
  ExitProcess(3);
}

/* 004840a0 File_ReportError(code, ...): log code, caller and first arg. */
void __cdecl Debug_ReportError(u32 code, u32 arg) {
  log_fmt("File_ReportError %x from %x arg %x", code, (u32)__builtin_return_address(0), arg);
  if (arg > 0x10000 && arg < 0x80000000) {
    const char *s = (const char *)arg; char nm[84]; int i = 0;
    while (i < 80 && s[i] >= 32 && s[i] < 127) { nm[i] = s[i]; i++; }
    nm[i] = 0; log_fmt(" \"%s\"", nm);
  }
  log_str("\n");
  ExitProcess(4);
}

/* 00490ef0 exit(code): log the code and the words on the stack that look
   like return addresses into the exe (most of its code keeps no EBP
   frames), then leave without the atexit handlers. */
void __cdecl Debug_Exit(s32 code) {
  log_fmt("exit(%d)\n", code);
  u32 *sp = (u32 *)__builtin_frame_address(0);
  int n = 0;
  for (int i = 0; i < 0x400 && n < 24; i++) {
    u32 v = sp[i];
    u32 self = (u32)Debug_Exit;
    if (v - (self & ~0xfffffu) < 0x300000u && v > 0x10005) {   /* in this DLL */
      const u8 *c = (const u8 *)v;
      if (c[-5] == 0xe8 || c[-2] == 0xff || c[-3] == 0xff || c[-6] == 0xff) {
        log_fmt("  stack+%x dll %x\n", i * 4, v);   /* (less the "dll at" base, plus 10000000, for the map) */
        n++;
      }
      continue;
    }
    if (v < 0x00401005 || v >= 0x0049b000) continue;
    const u8 *c = (const u8 *)v;
    if (c[-5] == 0xe8 || (c[-6] == 0xff && (c[-5] & 0x38) == 0x10) || (c[-2] == 0xff && (c[-1] & 0x38) == 0x10) || (c[-3] == 0xff && (c[-2] & 0x38) == 0x10)) {
      log_fmt("  stack+%x %x\n", i * 4, v);
      n++;
    }
  }
  ExitProcess((unsigned)code);
}

const Hook debug_hooks[] = {
  {0x00490ef0, (void *)Debug_Exit, "Debug_Exit"},
  {0x004840a0, (void *)Debug_ReportError, "Debug_ReportError"},
  {0x004702b0, (void *)Debug_FatalError, "Debug_FatalError"},
  {0}
};
