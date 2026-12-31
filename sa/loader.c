/* The standalone loader: maps the game's data sections from WC3W.EXE at
   their original addresses, fills the original code section with int3 and
   puts a jump to the port at every ported function (so vtables, callbacks
   and the port's own calls by address all reach the port), generates the
   one-instruction stubs, points the import slots at the platform layer,
   then runs what the C runtime's entry did: the heap, the static
   initialisers and WinMain (App_Main).

   A call into code that is not ported stops at its int3: the signal handler
   names the function and its callers. No original instruction runs.

   Environment:
     WC3SA_EXE   path of WC3W.EXE (default: ./WC3W.EXE, then the GOG install)
     WC3SA_LOG   log file (default wc3sa.log in the working directory)
     WC3SA_QUIET no log copy on stderr */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>
#include "sa.h"
#include "../src/port.h"
#include "../src/hooklist.h"

/* ---- log */
static FILE *g_log;
static int g_quiet;
void sa_vlog(const char *fmt, va_list ap) {
  va_list aq;
  va_copy(aq, ap);
  if (g_log) { vfprintf(g_log, fmt, ap); fflush(g_log); }
  if (!g_quiet) vfprintf(stderr, fmt, aq);
  va_end(aq);
}
void sa_log(const char *fmt, ...) { va_list ap; va_start(ap, fmt); sa_vlog(fmt, ap); va_end(ap); }
void sa_fatal(const char *fmt, ...) {
  va_list ap; va_start(ap, fmt); sa_vlog(fmt, ap); va_end(ap);
  sa_log("\n");
  _exit(70);
}
int sa_env(const char *name) { const char *v = getenv(name); return v && *v && *v != '0'; }

/* the harness's log functions, used by the port's code */
void log_str(const char *s) { sa_log("%s", s); }
void log_hex(const char *label, u32 v) { sa_log("%s %08x\n", label, v); }
void log_fmt(const char *fmt, ...) {   /* %s %d %u %x (as the DLL's: %x is 8 digits) */
  char buf[1024], *p = buf, *end = buf + sizeof buf - 16;
  va_list ap; va_start(ap, fmt);
  for (; *fmt && p < end; fmt++) {
    if (*fmt != '%') { *p++ = *fmt; continue; }
    switch (*++fmt) {
      case 's': { const char *s = va_arg(ap, const char *); while (s && *s && p < end) *p++ = *s++; break; }
      case 'd': p += snprintf(p, end - p, "%d", va_arg(ap, int)); break;
      case 'u': p += snprintf(p, end - p, "%u", va_arg(ap, unsigned)); break;
      case 'x': p += snprintf(p, end - p, "%08x", va_arg(ap, unsigned)); break;
      default: *p++ = *fmt;
    }
  }
  va_end(ap); *p = 0; sa_log("%s", buf);
}
int port_env(const char *name) { return sa_env(name); }

/* ---- the original functions' names */
typedef struct { u32 addr, size; const char *name; } Func;
static const Func g_funcs[] = {
#include "gen/funcs.h"
};
enum { NFUNCS = sizeof g_funcs / sizeof g_funcs[0] };
const char *sa_func_name(u32 a, u32 *start) {
  int lo = 0, hi = NFUNCS - 1, k = -1;
  while (lo <= hi) { int m = (lo + hi) / 2; if (g_funcs[m].addr <= a) { k = m; lo = m + 1; } else hi = m - 1; }
  if (k < 0 || a >= g_funcs[k].addr + g_funcs[k].size) { if (start) *start = a; return 0; }
  if (start) *start = g_funcs[k].addr;
  return g_funcs[k].name;
}
/* an address in words: "Name+off" for the image, "symbol+off" for this binary */
static void describe(u32 a, char *out, int n) {
  u32 st;
  const char *nm = a >= TEXT_START && a < TEXT_END ? sa_func_name(a, &st) : 0;
  if (nm) { snprintf(out, n, "%06x %s+%x", a, nm, a - st); return; }
  Dl_info di;
  if (dladdr((void *)a, &di) && di.dli_sname) { snprintf(out, n, "%08x %s+%x", a, di.dli_sname, a - (u32)di.dli_saddr); return; }
  if (dladdr((void *)a, &di) && di.dli_fname) { snprintf(out, n, "%08x (%s)", a, di.dli_fname); return; }
  snprintf(out, n, "%08x", a);
}

/* ---- the image */
typedef struct { const char *name; u32 va, vsize, raw, rawsize; } Section;
static const Section g_sections[] = {
#include "gen/sections.h"
};
const char *sa_exe_path;
static const char *find_exe(void) {
  static const char *const tries[] = {"WC3W.EXE", "wc3w.exe", 0};
  const char *e = getenv("WC3SA_EXE");
  if (e) return e;
  for (int i = 0; tries[i]; i++) if (access(tries[i], R_OK) == 0) return tries[i];
  static char gog[512];
  snprintf(gog, sizeof gog, "%s/Games/gog/wing-commander-iii-heart-of-the-tiger-30th-anniversary-edition/Kilrathi_Saga/WC3W.EXE", getenv("HOME") ? getenv("HOME") : "");
  return gog;
}
static void map_image(void) {
  sa_exe_path = find_exe();
  int fd = open(sa_exe_path, O_RDONLY);
  if (fd < 0) sa_fatal("cannot open %s (set WC3SA_EXE to the game's WC3W.EXE)", sa_exe_path);
  struct stat st;
  fstat(fd, &st);
  if (st.st_size != 760192) sa_fatal("%s: %ld bytes, not the GOG Kilrathi Saga WC3W.EXE (760192)", sa_exe_path, (long)st.st_size);
  u8 *file = malloc(st.st_size);
  if (read(fd, file, st.st_size) != st.st_size) sa_fatal("cannot read %s", sa_exe_path);
  close(fd);
  void *m = mmap((void *)IMAGE_BASE, IMAGE_END - IMAGE_BASE, PROT_READ | PROT_WRITE | PROT_EXEC,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
  if (m != (void *)IMAGE_BASE) sa_fatal("cannot map the image at %x", IMAGE_BASE);
  memcpy((void *)IMAGE_BASE, file, 0x400);   /* the headers (some code checks the MZ word) */
  for (u32 i = 0; i < sizeof g_sections / sizeof g_sections[0]; i++) {
    const Section *s = &g_sections[i];
    if (!strcmp(s->name, ".text")) {   /* no original code, only the tables the port reads there */
      memset((void *)s->va, 0xcc, s->vsize);
      static const u32 tables[][2] = {
        {0x0046eaec, 0x0046f127},   /* cos (0x169 bytes), acos and tan (u16): trig.c */
      };
      for (u32 k = 0; k < sizeof tables / sizeof tables[0]; k++)
        memcpy((void *)tables[k][0], file + s->raw + (tables[k][0] - s->va), tables[k][1] - tables[k][0]);
      continue;
    }
    if (!strcmp(s->name, ".reloc")) continue;
    memcpy((void *)s->va, file + s->raw, s->rawsize < s->vsize ? s->rawsize : s->vsize);
  }
  free(file);
}

/* ---- jumps to the port */
static u8 g_written[(TEXT_END - TEXT_START + 7) / 8];
static int g_nconflict;
static int text_write(u32 at, const u8 *b, int n, const char *what) {
  for (int i = 0; i < n; i++) {
    u32 k = at + i - TEXT_START;
    if (g_written[k >> 3] & (1 << (k & 7))) {
      if (g_nconflict++ < 20) sa_log("conflict: %s at %06x overlaps another jump\n", what, at);
      return 0;
    }
  }
  for (int i = 0; i < n; i++) { u32 k = at + i - TEXT_START; g_written[k >> 3] |= 1 << (k & 7); ((u8 *)at)[i] = b[i]; }
  return 1;
}
static int put_jump(u32 at, void *fn, const char *what) {
  if (at >= 0x004b5000 && at < 0x004b6000) { *(void **)at = fn; return 1; }   /* an import slot */
  if (at < TEXT_START || at + 5 > TEXT_END) { sa_log("hook %s at %x: not in the code section\n", what, at); return 0; }
  u8 b[5] = {0xe9};
  *(s32 *)(b + 1) = (s32)((u32)fn - (at + 5));
  return text_write(at, b, 5, what);
}
/* one-instruction stubs, from their kind:
   0 ret n; 1 xor eax,eax; ret n; 2 mov al,v; ret n; 3 mov eax,ecx; ret n;
   4 mov eax,v; ret n; 5 xor al,al; ret n; 6 jmp [v] (an import thunk);
   7 jmp v (a jump thunk); 8 mov eax,[ecx+v]; ret n; 9 lea eax,[ecx+v]; ret n */
typedef struct { u32 addr; int kind; u32 value; int pop; } Stub;
static const Stub g_stubs[] = {
#include "gen/stubs.h"
};
static int put_stub(const Stub *s) {
  u8 b[12]; int n = 0;
  if (s->kind == 7) { b[0] = 0xe9; *(s32 *)(b + 1) = (s32)(s->value - (s->addr + 5)); return text_write(s->addr, b, 5, "jump thunk"); }
  if (s->kind == 6) { b[0] = 0xff; b[1] = 0x25; memcpy(b + 2, &s->value, 4); return text_write(s->addr, b, 6, "import thunk"); }
  switch (s->kind) {
    case 1: b[n++] = 0x31; b[n++] = 0xc0; break;
    case 2: b[n++] = 0xb0; b[n++] = (u8)s->value; break;
    case 3: b[n++] = 0x89; b[n++] = 0xc8; break;
    case 4: b[n++] = 0xb8; memcpy(b + n, &s->value, 4); n += 4; break;
    case 5: b[n++] = 0x30; b[n++] = 0xc0; break;
    case 8: b[n++] = 0x8b; b[n++] = 0x41; b[n++] = (u8)s->value; break;
    case 9: b[n++] = 0x8d; b[n++] = 0x41; b[n++] = (u8)s->value; break;
  }
  if (s->pop) { b[n++] = 0xc2; b[n++] = (u8)s->pop; b[n++] = (u8)(s->pop >> 8); } else b[n++] = 0xc3;
  return text_write(s->addr, b, n, "stub");
}

/* ---- imports */
typedef struct { u32 slot; const char *dll, *name; } ImportRow;
static const ImportRow g_imports[] = {
#include "gen/imports.h"
};
enum { NIMPORTS = sizeof g_imports / sizeof g_imports[0] };
static const SaImport *const g_import_tables[] = {sa_k32_imports, sa_u32_imports, sa_gdi_imports, sa_mm_imports, sa_dd_imports, 0};
SA_CDECL void sa_missing_import(u32 i) {
  sa_fatal("unimplemented import %s!%s (slot %x)", g_imports[i].dll, g_imports[i].name, g_imports[i].slot);
}
static u8 *g_thunks;   /* the missing imports' thunks (16 bytes each) */
static void fill_imports(void) {
  u8 *th = g_thunks = mmap(0, NIMPORTS * 16, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  int nmiss = 0;
  for (int i = 0; i < NIMPORTS; i++) {
    void *fn = 0;
    for (int t = 0; g_import_tables[t] && !fn; t++)
      for (const SaImport *s = g_import_tables[t]; s->name; s++)
        if (!strcasecmp(s->dll, g_imports[i].dll) && !strcmp(s->name, g_imports[i].name)) { fn = s->fn; break; }
    if (!fn) {   /* push i; call sa_missing_import */
      u8 *p = th + 16 * i;
      p[0] = 0x68; memcpy(p + 1, &i, 4);
      p[5] = 0xe8; *(s32 *)(p + 6) = (s32)((u32)sa_missing_import - (u32)(p + 10));
      fn = p; nmiss++;
    }
    *(void **)g_imports[i].slot = fn;
  }
  (void)nmiss;
}
static void report_imports(void) {   /* (after the hooks: some slots are the port's) */
  int n = 0;
  for (int i = 0; i < NIMPORTS; i++) {
    u32 v = *(u32 *)g_imports[i].slot;
    if (v - (u32)g_thunks < (u32)NIMPORTS * 16) n++;
  }
  sa_log("imports: %d slots, %d not implemented (used only by the C runtime's own code)\n", NIMPORTS, n);
}

/* ---- traps and faults */
static void on_signal(int sig, siginfo_t *si, void *ucv) {
  ucontext_t *uc = ucv;
  u32 eip = uc->uc_mcontext.gregs[REG_EIP], esp = uc->uc_mcontext.gregs[REG_ESP];
  char d[160];
  if (sig == SIGTRAP && eip - 1 >= TEXT_START && eip - 1 < TEXT_END) {
    u32 at = eip - 1, st;
    const char *nm = sa_func_name(at, &st);
    sa_log("\n*** unported code: %06x %s%s\n", at, nm ? nm : "(no function)", nm && st != at ? " (inside)" : "");
  } else {
    describe(eip, d, sizeof d);
    sa_log("\n*** signal %d at %s, address %p\n", sig, d, si->si_addr);
    sa_log("    eax %08x ebx %08x ecx %08x edx %08x esi %08x edi %08x ebp %08x esp %08x\n",
           (u32)uc->uc_mcontext.gregs[REG_EAX], (u32)uc->uc_mcontext.gregs[REG_EBX], (u32)uc->uc_mcontext.gregs[REG_ECX],
           (u32)uc->uc_mcontext.gregs[REG_EDX], (u32)uc->uc_mcontext.gregs[REG_ESI], (u32)uc->uc_mcontext.gregs[REG_EDI],
           (u32)uc->uc_mcontext.gregs[REG_EBP], esp);
  }
  /* return addresses on the stack: into the image's jumps' callers (this binary) */
  extern char __executable_start[], etext[];
  int n = 0;
  u32 top = esp + 8192;
  pthread_attr_t at;
  void *sb; size_t ssz;
  if (!pthread_getattr_np(pthread_self(), &at)) {   /* (not past the stack's end) */
    if (!pthread_attr_getstack(&at, &sb, &ssz) && (u32)sb + ssz > esp) top = (u32)sb + ssz;
    pthread_attr_destroy(&at);
  }
  for (int i = 0; i < 2048 && n < 16 && esp + 4 * i + 4 <= top; i++) {
    u32 v = ((u32 *)esp)[i];
    if (v >= (u32)__executable_start && v < (u32)etext) {
      const u8 *c = (const u8 *)v;
      if (c[-5] != 0xe8 && c[-2] != 0xff && c[-3] != 0xff && c[-6] != 0xff) continue;   /* after a call */
      describe(v, d, sizeof d);
      sa_log("    stack+%04x %s\n", i * 4, d);
      n++;
    }
  }
  _exit(70);
}
static void install_signals(void) {
  static u8 alt[65536];
  stack_t ss = {.ss_sp = alt, .ss_size = sizeof alt};
  sigaltstack(&ss, 0);
  struct sigaction sa;
  memset(&sa, 0, sizeof sa);
  sa.sa_sigaction = on_signal;
  sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
  int sigs[] = {SIGTRAP, SIGSEGV, SIGILL, SIGFPE, SIGBUS};
  for (u32 i = 0; i < sizeof sigs / sizeof sigs[0]; i++) sigaction(sigs[i], &sa, 0);
}

/* the x87 state MSVC's runtime starts threads with: 53-bit precision,
   round to nearest, every exception masked */
void sa_fpu_init(void) { u16 cw = 0x027f; __asm__ volatile("fldcw %0" ::"m"(cw)); }

/* ---- start */
typedef struct { u32 a, b; } Init;
static const Init g_inits[] = {
#include "gen/inits.h"
};
char sa_cmdline[1024];
int main(int argc, char **argv) {
  const char *ln = getenv("WC3SA_LOG");
  g_log = fopen(ln ? ln : "wc3sa.log", "w");
  g_quiet = sa_env("WC3SA_QUIET");
  int k = snprintf(sa_cmdline, sizeof sa_cmdline, "WC3W.EXE");
  for (int i = 1; i < argc; i++) k += snprintf(sa_cmdline + k, sizeof sa_cmdline - k, " %s", argv[i]);
  install_signals();
  map_image();
  fill_imports();
  int nh = 0, ns = 0, nc = 0;
  for (const Hook *h = app_hooks; h->addr; h++) nh += put_jump(h->addr, h->fn, h->name);
  for (const Hook *h = app_error_hooks; h->addr; h++) nh += put_jump(h->addr, h->fn, h->name);
  for (int t = 0; hook_tables[t]; t++)
    for (const Hook *h = hook_tables[t]; h->addr; h++) nh += put_jump(h->addr, h->fn, h->name);
  for (const SaAddrFn *c = sa_crt_table; c->addr; c++) nc += put_jump(c->addr, c->fn, c->name);
  for (u32 i = 0; i < sizeof g_stubs / sizeof g_stubs[0]; i++) ns += put_stub(&g_stubs[i]);
  report_imports();
  sa_log("wc3sa: %s mapped; %d port functions, %d runtime functions, %d stubs, %d conflicts\n", sa_exe_path, nh, nc, ns, g_nconflict);
  if (!sa_sdl_load()) sa_fatal("SDL2 not found (libSDL2-2.0.so.0, 32-bit; set WC3SA_SDL2 to its path)");
  sa_fpu_init();
  /* the C runtime's entry: the heap, the initialisers, WinMain */
  if (!((s32(__cdecl *)(void))0x0048096a)()) sa_fatal("no memory for the game's heap");
  for (u32 i = 0; i < sizeof g_inits / sizeof g_inits[0]; i++) {
    ((void(__cdecl *)(void))g_inits[i].a)();
    if (g_inits[i].b) ((void(__cdecl *)(void))g_inits[i].b)();
  }
  sa_log("wc3sa: static initialisers done\n");
  const char *args = strchr(sa_cmdline, ' ');
  s32 r = ((s32(__stdcall *)(u32, u32, const char *, s32))0x00404cd0)(IMAGE_BASE, 0, args ? args + 1 : "", 10);
  ((void(__cdecl *)(s32))0x00490ef0)(r);   /* exit() */
  return r;
}
