/* kernel32 over POSIX: files, directory searches, memory, threads,
   critical sections, mutexes, resources (from the mapped .rsrc), modules
   (dsound.dll answers with the platform's DirectSoundCreate), time. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "sa.h"
#include "sdl.h"

typedef int BOOL;
typedef u32 DWORD;
typedef void *HANDLE;
#define INVALID ((HANDLE)-1)

static __thread DWORD t_lasterr;
static void set_err_errno(void) { t_lasterr = errno == ENOENT ? 2 : errno == ENOTDIR ? 3 : errno == EACCES ? 5 : errno == EEXIST ? 80 : 31; }

/* ---- handles */
enum { H_FREE, H_FILE, H_THREAD, H_MUTEX, H_FIND, H_MODULE };
typedef struct {
  int kind;
  int fd;
  pthread_t th;
  void *stack; int stack_slot;   /* a thread's (g_stacks: reused once joined) */
  DIR *dir;
  char dirpath[1024], pattern[256];
} Handle;
enum { NHANDLES = 512 };
static Handle g_h[NHANDLES];
static pthread_mutex_t g_hlock = PTHREAD_MUTEX_INITIALIZER;
static HANDLE h_new(int kind) {
  pthread_mutex_lock(&g_hlock);
  for (int i = 1; i < NHANDLES; i++)
    if (g_h[i].kind == H_FREE) {
      memset(&g_h[i], 0, sizeof g_h[i]);
      g_h[i].kind = kind;
      pthread_mutex_unlock(&g_hlock);
      return (HANDLE)(0x1000 + 4 * i);
    }
  pthread_mutex_unlock(&g_hlock);
  sa_fatal("out of handles");
}
static Handle *h_get(HANDLE h, int kind) {
  u32 v = (u32)h;
  if (v < 0x1004 || v >= 0x1000 + 4 * NHANDLES || (v & 3)) return 0;
  Handle *p = &g_h[(v - 0x1000) / 4];
  return p->kind == kind || (kind < 0 && p->kind != H_FREE) ? p : 0;
}

/* ---- files */
SA_WINAPI HANDLE k_CreateFileA(const char *name, DWORD access, DWORD share, void *sec, DWORD disp, DWORD flags, HANDLE tmpl) {
  char p[1024];
  if (!name || !sa_path(name, p, sizeof p)) { t_lasterr = 3; return INVALID; }
  int o = (access & 0x40000000) ? ((access & 0x80000000) ? O_RDWR : O_WRONLY) : O_RDONLY;
  switch (disp) {
    case 1: o |= O_CREAT | O_EXCL; break;
    case 2: o |= O_CREAT | O_TRUNC; break;
    case 4: o |= O_CREAT; break;
    case 5: o |= O_TRUNC; break;
  }
  int fd = open(p, o, 0644);
  if (fd < 0) { set_err_errno(); return INVALID; }
  struct stat st;
  if (!fstat(fd, &st) && S_ISDIR(st.st_mode)) { close(fd); t_lasterr = 5; return INVALID; }
  HANDLE h = h_new(H_FILE);
  h_get(h, H_FILE)->fd = fd;
  t_lasterr = 0;
  return h;
}
SA_WINAPI BOOL k_ReadFile(HANDLE h, void *buf, DWORD n, DWORD *got, void *ov) {
  Handle *f = h_get(h, H_FILE);
  if (got) *got = 0;
  if (!f) { t_lasterr = 6; return 0; }
  ssize_t r = read(f->fd, buf, n);
  if (r < 0) { set_err_errno(); return 0; }
  if (got) *got = (DWORD)r;
  return 1;
}
SA_WINAPI BOOL k_WriteFile(HANDLE h, const void *buf, DWORD n, DWORD *put, void *ov) {
  Handle *f = h_get(h, H_FILE);
  if (put) *put = 0;
  if (!f) {
    if ((u32)h == 0xfffffff5u || (u32)h == 0xfffffff4u) { fwrite(buf, 1, n, stderr); if (put) *put = n; return 1; }   /* std handles */
    t_lasterr = 6; return 0;
  }
  ssize_t r = write(f->fd, buf, n);
  if (r < 0) { set_err_errno(); return 0; }
  if (put) *put = (DWORD)r;
  return 1;
}
SA_WINAPI DWORD k_SetFilePointer(HANDLE h, s32 dist, s32 *high, DWORD method) {
  Handle *f = h_get(h, H_FILE);
  if (!f) { t_lasterr = 6; return 0xffffffffu; }
  s64 d = high ? ((s64)*high << 32) | (u32)dist : dist;
  off_t r = lseek(f->fd, (off_t)d, method == 0 ? SEEK_SET : method == 1 ? SEEK_CUR : SEEK_END);
  if (r < 0) { t_lasterr = 131; return 0xffffffffu; }
  if (high) *high = 0;
  return (DWORD)r;
}
SA_WINAPI BOOL k_SetEndOfFile(HANDLE h) {
  Handle *f = h_get(h, H_FILE);
  if (!f) return 0;
  return ftruncate(f->fd, lseek(f->fd, 0, SEEK_CUR)) == 0;
}
SA_WINAPI BOOL k_FlushFileBuffers(HANDLE h) { Handle *f = h_get(h, H_FILE); if (f) fsync(f->fd); return 1; }
SA_WINAPI DWORD k_GetFileType(HANDLE h) { return 1; }
SA_WINAPI DWORD k_GetFileAttributesA(const char *name) {
  char p[1024]; struct stat st;
  if (!sa_path(name, p, sizeof p) || stat(p, &st)) { t_lasterr = 2; return 0xffffffffu; }
  return S_ISDIR(st.st_mode) ? 0x10 : 0x80;
}
SA_WINAPI BOOL k_DeleteFileA(const char *name) {
  char p[1024];
  if (!sa_path(name, p, sizeof p) || unlink(p)) { set_err_errno(); return 0; }
  return 1;
}
SA_WINAPI BOOL k_GetDiskFreeSpaceA(const char *root, DWORD *spc, DWORD *bps, DWORD *nfree, DWORD *total) {
  if (spc) *spc = 8; if (bps) *bps = 512; if (nfree) *nfree = 0x40000; if (total) *total = 0x80000;   /* 1 GB free of 2 */
  return 1;
}
/* drives: C: (the working directory) only; it is a fixed disk */
SA_WINAPI DWORD k_GetLogicalDriveStringsA(DWORD n, char *buf) {
  static const char s[] = "C:\\\0";
  if (n < sizeof s) return sizeof s;
  memcpy(buf, s, sizeof s);
  return sizeof s - 1;
}
SA_WINAPI unsigned k_GetDriveTypeA(const char *root) { return root && (root[0] | 0x20) == 'c' ? 3 : 1; }

/* directory searches: WIN32_FIND_DATAA (attributes 0, sizes 28/32, name 44) */
static int find_next(Handle *f, u8 *data) {
  struct dirent *e;
  while ((e = readdir(f->dir))) {
    if (fnmatch(f->pattern, e->d_name, FNM_CASEFOLD)) continue;
    char full[1400]; struct stat st;
    snprintf(full, sizeof full, "%s/%s", f->dirpath, e->d_name);
    if (stat(full, &st)) continue;
    memset(data, 0, 320);
    *(u32 *)data = S_ISDIR(st.st_mode) ? 0x10 : 0x80;
    *(u32 *)(data + 32) = (u32)st.st_size;
    snprintf((char *)data + 44, 260, "%s", e->d_name);
    return 1;
  }
  return 0;
}
SA_WINAPI HANDLE k_FindFirstFileA(const char *pat, u8 *data) {
  char g[1024], dir[1024];
  snprintf(g, sizeof g, "%s", pat);
  for (char *c = g; *c; c++) if (*c == '/') *c = '\\';
  char *sl = strrchr(g, '\\');
  const char *base = sl ? sl + 1 : g;
  if (sl) { *sl = 0; if (!sa_path(*g ? g : "\\", dir, sizeof dir)) return INVALID; } else strcpy(dir, ".");
  if (g[0] && g[1] == ':' && !g[2]) strcpy(dir, ".");
  DIR *d = opendir(dir);
  if (!d) { t_lasterr = 3; return INVALID; }
  HANDLE h = h_new(H_FIND);
  Handle *f = h_get(h, H_FIND);
  f->dir = d;
  snprintf(f->dirpath, sizeof f->dirpath, "%s", dir);
  snprintf(f->pattern, sizeof f->pattern, "%s", base);
  if (!strcmp(f->pattern, "*.*")) strcpy(f->pattern, "*");
  if (!find_next(f, data)) { closedir(d); f->kind = H_FREE; t_lasterr = 2; return INVALID; }
  return h;
}
SA_WINAPI BOOL k_FindNextFileA(HANDLE h, u8 *data) {
  Handle *f = h_get(h, H_FIND);
  if (!f || !find_next(f, data)) { t_lasterr = 18; return 0; }
  return 1;
}
SA_WINAPI BOOL k_FindClose(HANDLE h) {
  Handle *f = h_get(h, H_FIND);
  if (!f) return 0;
  closedir(f->dir);
  f->kind = H_FREE;
  return 1;
}

/* ---- threads */
typedef struct { u32(__stdcall *fn)(void *); void *arg; } ThreadStart;
void sa_fpu_init(void);
static void *thread_main(void *p) {
  ThreadStart s = *(ThreadStart *)p;
  free(p);
  sa_fpu_init();
  pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, 0);
  return (void *)(unsigned long)s.fn(s.arg);
}
/* the game's threads run on stacks the game can point at; a closed
   thread's stack is reused once the thread has been joined */
typedef struct { void *p; unsigned long n; pthread_t th; int state; } Stack;   /* state 0 free, 1 in use, 2 closed (to join) */
static Stack g_stacks[64];
static void *stack_get(unsigned long n, int *slot) {
  pthread_mutex_lock(&g_hlock);
  for (int i = 0; i < 64; i++)
    if (g_stacks[i].state == 2 && pthread_tryjoin_np(g_stacks[i].th, 0) == 0) g_stacks[i].state = 0;
  int k = -1;
  for (int i = 0; i < 64 && k < 0; i++) if (g_stacks[i].state == 0 && g_stacks[i].p && g_stacks[i].n >= n) k = i;
  for (int i = 0; i < 64 && k < 0; i++) if (!g_stacks[i].p) k = i;
  if (k < 0) { pthread_mutex_unlock(&g_hlock); return 0; }
  if (!g_stacks[k].p) { g_stacks[k].p = sa_low_map(n); g_stacks[k].n = n; }
  g_stacks[k].state = 1;
  pthread_mutex_unlock(&g_hlock);
  *slot = k;
  return g_stacks[k].p;
}
SA_WINAPI HANDLE k_CreateThread(void *sec, DWORD stack, u32(__stdcall *fn)(void *), void *arg, DWORD flags, DWORD *id) {
  ThreadStart *s = malloc(sizeof *s);
  s->fn = fn; s->arg = arg;
  HANDLE h = h_new(H_THREAD);
  Handle *t = h_get(h, H_THREAD);
  pthread_attr_t at;
  pthread_attr_init(&at);
  unsigned long ssz = stack > 0x100000 ? (stack + 0xffff) & ~0xffffu : 0x100000;
  int slot = -1;
  void *stk = stack_get(ssz, &slot);
  if (stk) { pthread_attr_setstack(&at, stk, g_stacks[slot].n); t->stack = stk; t->stack_slot = slot; }
  else pthread_attr_setstacksize(&at, ssz);
  if (pthread_create(&t->th, &at, thread_main, s)) { t->kind = H_FREE; free(s); if (stk) g_stacks[slot].state = 0; return 0; }
  if (stk) g_stacks[slot].th = t->th;
  pthread_attr_destroy(&at);
  if (id) *id = (DWORD)(u32)h;
  return h;
}
SA_WINAPI BOOL k_TerminateThread(HANDLE h, DWORD code) {
  Handle *t = h_get(h, H_THREAD);
  if (!t) return 0;
  pthread_cancel(t->th);
  pthread_join(t->th, 0);
  t->th = 0;
  if (t->stack) { g_stacks[t->stack_slot].state = 0; t->stack = 0; }
  return 1;
}
SA_WINAPI BOOL k_CloseHandle(HANDLE h) {
  Handle *p = h_get(h, -1);
  if (!p) return 0;
  if (p->kind == H_FILE) close(p->fd);
  if (p->kind == H_THREAD && p->th) {
    if (p->stack) g_stacks[p->stack_slot].state = 2;   /* (joined when its stack is next wanted) */
    else pthread_detach(p->th);
  } else if (p->kind == H_THREAD && p->stack) g_stacks[p->stack_slot].state = 0;
  if (p->kind == H_FIND) closedir(p->dir);
  p->kind = H_FREE;
  return 1;
}
void sa_hd_tick(void);
SA_WINAPI void k_Sleep(DWORD ms) { sa_hd_tick(); if (ms) SDL_Delay(ms); else sched_yield(); }

/* critical sections: a recursive mutex, its pointer in the struct's first word */
SA_WINAPI void k_InitializeCriticalSection(u32 *cs) {
  pthread_mutex_t *m = malloc(sizeof *m);
  pthread_mutexattr_t a;
  pthread_mutexattr_init(&a);
  pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
  pthread_mutex_init(m, &a);
  memset(cs, 0, 24);
  cs[0] = (u32)(unsigned long)m;   /* (the C heap: below 2 GB in the 64-bit build) */
}
SA_WINAPI void k_EnterCriticalSection(u32 *cs) { pthread_mutex_lock((pthread_mutex_t *)(unsigned long)cs[0]); }
SA_WINAPI void k_LeaveCriticalSection(u32 *cs) { pthread_mutex_unlock((pthread_mutex_t *)(unsigned long)cs[0]); }
/* the single-instance mutex: never already there */
SA_WINAPI HANDLE k_CreateMutexA(void *sec, BOOL own, const char *name) { t_lasterr = 0; return h_new(H_MUTEX); }
SA_WINAPI DWORD k_GetLastError(void) { return t_lasterr; }

/* ---- memory */
SA_WINAPI void *k_VirtualAlloc(void *addr, DWORD size, DWORD type, DWORD prot) {
  if (addr && !(type & 0x2000)) return addr;   /* a commit inside a reservation made here */
  if (!addr) return sa_low_map(size);
  void *p = mmap(addr, size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
  return p == MAP_FAILED ? 0 : p;
}
SA_WINAPI BOOL k_VirtualFree(void *addr, DWORD size, DWORD type) { return type == 0x8000 ? 1 : 1; }   /* (kept: the game frees only at exit) */
SA_WINAPI BOOL k_VirtualProtect(void *addr, DWORD size, DWORD prot, DWORD *old) { if (old) *old = 0x40; return 1; }
SA_WINAPI BOOL k_FlushInstructionCache(HANDLE p, const void *a, DWORD n) { return 1; }
SA_WINAPI void *k_LocalAlloc(DWORD flags, DWORD n) { return (flags & 0x40) ? calloc(1, n) : malloc(n); }
SA_WINAPI void *k_LocalFree(void *p) { free(p); return 0; }
typedef struct { DWORD len, load, total_phys, avail_phys, total_page, avail_page, total_virt, avail_virt; } MEMSTAT;
SA_WINAPI void k_GlobalMemoryStatus(MEMSTAT *m) {
  m->len = sizeof *m; m->load = 10;
  m->total_phys = 0x10000000; m->avail_phys = 0x0c000000;
  m->total_page = 0x20000000; m->avail_page = 0x18000000;
  m->total_virt = 0x7ffe0000; m->avail_virt = 0x70000000;
}

/* ---- time */
SA_WINAPI BOOL k_QueryPerformanceFrequency(s64 *f) { *f = (s64)SDL_GetPerformanceFrequency(); return 1; }
SA_WINAPI BOOL k_QueryPerformanceCounter(s64 *c) { *c = (s64)SDL_GetPerformanceCounter(); return 1; }
SA_WINAPI DWORD k_GetTickCount(void) { return SDL_GetTicks(); }

/* ---- the process */
SA_WINAPI HANDLE k_GetCurrentProcess(void) { return (HANDLE)-1; }
SA_WINAPI BOOL k_SetPriorityClass(HANDLE p, DWORD c) { return 1; }
SA_WINAPI DWORD k_GetVersion(void) { return 0xc0000a04u; }   /* Windows 98 */
SA_WINAPI const char *k_GetCommandLineA(void) { return sa_cmdline; }
SA_WINAPI void k_GetStartupInfoA(u8 *si) { memset(si, 0, 68); *(u32 *)si = 68; }
void sa_platform_shutdown(void);
SA_WINAPI void k_ExitProcess(unsigned code) { sa_log("ExitProcess(%u)\n", code); sa_platform_shutdown(); _exit((int)code); }
SA_WINAPI BOOL k_TerminateProcess(HANDLE p, unsigned code) { k_ExitProcess(code); return 1; }
SA_WINAPI DWORD k_GetModuleFileNameA(HANDLE m, char *buf, DWORD n) { snprintf(buf, n, "C:\\WC3\\WC3W.EXE"); return strlen(buf); }
SA_WINAPI DWORD k_GetEnvironmentVariableA(const char *name, char *buf, DWORD n) {
  const char *v = getenv(name);
  if (!v) return 0;
  DWORD l = strlen(v);
  if (l + 1 > n) return l + 1;
  memcpy(buf, v, l + 1);
  return l;
}
SA_WINAPI void k_OutputDebugStringA(const char *s) { sa_log("%s", s); }
SA_WINAPI unsigned k_GetSystemDirectoryA(char *buf, unsigned n) { snprintf(buf, n, "C:\\WINDOWS\\SYSTEM"); return strlen(buf); }
SA_WINAPI HANDLE k_GetStdHandle(DWORD n) { return (HANDLE)n; }

/* ---- modules: the exe, and dsound.dll from the platform */
void *sa_dsound_create_fn(void);
static int g_dsound_loaded;
static int is_dsound(const char *name) {
  const char *b = strrchr(name, '\\');
  b = b ? b + 1 : name;
  return !strcasecmp(b, "dsound.dll") || !strcasecmp(b, "dsound");
}
SA_WINAPI HANDLE k_GetModuleHandleA(const char *name) {
  if (!name) return (HANDLE)IMAGE_BASE;
  return g_dsound_loaded && is_dsound(name) ? (HANDLE)0x7d500000 : 0;
}
SA_WINAPI HANDLE k_LoadLibraryA(const char *name) {
  if (is_dsound(name)) { g_dsound_loaded = 1; return (HANDLE)0x7d500000; }
  sa_log("LoadLibraryA(%s): not available\n", name);
  t_lasterr = 126;
  return 0;
}
SA_WINAPI BOOL k_FreeLibrary(HANDLE m) { return 1; }
SA_WINAPI void *k_GetProcAddress(HANDLE m, const char *name) {
  if ((u32)m == 0x7d500000 && (u32)name > 0xffff && !strcmp(name, "DirectSoundCreate")) return sa_dsound_create_fn();
  sa_log("GetProcAddress(%x, %s): not available\n", (u32)m, (u32)name > 0xffff ? name : "#");
  return 0;
}

/* ---- resources: the mapped .rsrc tree */
#define RSRC 0x004b6000u
static const u8 *rsrc_find(u32 dir, u32 id, const char *name) {
  const u8 *d = (const u8 *)(RSRC + dir);
  int nnamed = *(u16 *)(d + 12), nid = *(u16 *)(d + 14);
  const u32 *e = (const u32 *)(d + 16);
  for (int i = 0; i < nnamed + nid; i++, e += 2) {
    int match;
    if (e[0] & 0x80000000u) {
      if (!name) continue;
      const u16 *s = (const u16 *)(RSRC + (e[0] & 0x7fffffff));
      int n = s[0], k = 0;
      for (; k < n && name[k] && (s[1 + k] | 0x20) == (u16)((u8)name[k] | 0x20); k++) {}
      match = k == n && !name[k];
    } else match = !name && e[0] == id;
    if (match) return (const u8 *)e;
  }
  return 0;
}
/* type, name (an id or a string), any language: the data entry */
static const u8 *rsrc_lookup(const char *type, const char *name) {
  u32 ti = (u32)type <= 0xffff ? (u32)type : 0, ni = (u32)name <= 0xffff ? (u32)name : 0;
  const char *ts = ti ? 0 : type, *ns = ni ? 0 : name;
  if (ts && ts[0] == '#') { ti = atoi(ts + 1); ts = 0; }
  if (ns && ns[0] == '#') { ni = atoi(ns + 1); ns = 0; }
  const u32 *e = (const u32 *)rsrc_find(0, ti, ts);
  if (!e || !(e[1] & 0x80000000u)) return 0;
  e = (const u32 *)rsrc_find(e[1] & 0x7fffffff, ni, ns);
  if (!e || !(e[1] & 0x80000000u)) return 0;
  const u8 *d = (const u8 *)(RSRC + (e[1] & 0x7fffffff));
  const u32 *l = (const u32 *)(d + 16);   /* the first language */
  if (!(*(u16 *)(d + 12) + *(u16 *)(d + 14)) || (l[1] & 0x80000000u)) return 0;
  return (const u8 *)(RSRC + l[1]);
}
SA_WINAPI void *k_FindResourceA(HANDLE m, const char *name, const char *type) { return (void *)rsrc_lookup(type, name); }
SA_WINAPI void *k_LoadResource(HANDLE m, void *r) { return r ? (void *)(IMAGE_BASE + *(u32 *)r) : 0; }
SA_WINAPI void *k_LockResource(void *d) { return d; }
SA_WINAPI DWORD k_SizeofResource(HANDLE m, void *r) { return r ? ((u32 *)r)[1] : 0; }
/* a string from the RT_STRING blocks (16 per block, length-prefixed UTF-16) */
int sa_load_string(u32 id, char *buf, int n) {
  const u8 *e = rsrc_lookup((const char *)6, (const char *)(id / 16 + 1));
  if (!e || n <= 0) { if (n > 0) buf[0] = 0; return 0; }
  const u16 *s = (const u16 *)(IMAGE_BASE + *(u32 *)e);
  for (u32 i = 0; i < id % 16; i++) s += 1 + s[0];
  int len = s[0], k = 0;
  for (; k < len && k < n - 1; k++) buf[k] = s[1 + k] < 0x100 ? (char)s[1 + k] : '?';
  buf[k] = 0;
  return k;
}

const SaImport sa_k32_imports[] = {
  {"KERNEL32.dll", "CreateFileA", (void *)k_CreateFileA},
  {"KERNEL32.dll", "ReadFile", (void *)k_ReadFile},
  {"KERNEL32.dll", "WriteFile", (void *)k_WriteFile},
  {"KERNEL32.dll", "SetFilePointer", (void *)k_SetFilePointer},
  {"KERNEL32.dll", "SetEndOfFile", (void *)k_SetEndOfFile},
  {"KERNEL32.dll", "FlushFileBuffers", (void *)k_FlushFileBuffers},
  {"KERNEL32.dll", "GetFileType", (void *)k_GetFileType},
  {"KERNEL32.dll", "GetFileAttributesA", (void *)k_GetFileAttributesA},
  {"KERNEL32.dll", "DeleteFileA", (void *)k_DeleteFileA},
  {"KERNEL32.dll", "GetDiskFreeSpaceA", (void *)k_GetDiskFreeSpaceA},
  {"KERNEL32.dll", "GetLogicalDriveStringsA", (void *)k_GetLogicalDriveStringsA},
  {"KERNEL32.dll", "GetDriveTypeA", (void *)k_GetDriveTypeA},
  {"KERNEL32.dll", "FindFirstFileA", (void *)k_FindFirstFileA},
  {"KERNEL32.dll", "FindNextFileA", (void *)k_FindNextFileA},
  {"KERNEL32.dll", "FindClose", (void *)k_FindClose},
  {"KERNEL32.dll", "CreateThread", (void *)k_CreateThread},
  {"KERNEL32.dll", "TerminateThread", (void *)k_TerminateThread},
  {"KERNEL32.dll", "CloseHandle", (void *)k_CloseHandle},
  {"KERNEL32.dll", "Sleep", (void *)k_Sleep},
  {"KERNEL32.dll", "InitializeCriticalSection", (void *)k_InitializeCriticalSection},
  {"KERNEL32.dll", "EnterCriticalSection", (void *)k_EnterCriticalSection},
  {"KERNEL32.dll", "LeaveCriticalSection", (void *)k_LeaveCriticalSection},
  {"KERNEL32.dll", "CreateMutexA", (void *)k_CreateMutexA},
  {"KERNEL32.dll", "GetLastError", (void *)k_GetLastError},
  {"KERNEL32.dll", "VirtualAlloc", (void *)k_VirtualAlloc},
  {"KERNEL32.dll", "VirtualFree", (void *)k_VirtualFree},
  {"KERNEL32.dll", "VirtualProtect", (void *)k_VirtualProtect},
  {"KERNEL32.dll", "LocalFree", (void *)k_LocalFree},
  {"KERNEL32.dll", "GlobalMemoryStatus", (void *)k_GlobalMemoryStatus},
  {"KERNEL32.dll", "QueryPerformanceFrequency", (void *)k_QueryPerformanceFrequency},
  {"KERNEL32.dll", "QueryPerformanceCounter", (void *)k_QueryPerformanceCounter},
  {"KERNEL32.dll", "GetCurrentProcess", (void *)k_GetCurrentProcess},
  {"KERNEL32.dll", "SetPriorityClass", (void *)k_SetPriorityClass},
  {"KERNEL32.dll", "GetVersion", (void *)k_GetVersion},
  {"KERNEL32.dll", "GetCommandLineA", (void *)k_GetCommandLineA},
  {"KERNEL32.dll", "GetStartupInfoA", (void *)k_GetStartupInfoA},
  {"KERNEL32.dll", "ExitProcess", (void *)k_ExitProcess},
  {"KERNEL32.dll", "TerminateProcess", (void *)k_TerminateProcess},
  {"KERNEL32.dll", "GetModuleFileNameA", (void *)k_GetModuleFileNameA},
  {"KERNEL32.dll", "GetStdHandle", (void *)k_GetStdHandle},
  {"KERNEL32.dll", "GetModuleHandleA", (void *)k_GetModuleHandleA},
  {"KERNEL32.dll", "LoadLibraryA", (void *)k_LoadLibraryA},
  {"KERNEL32.dll", "FreeLibrary", (void *)k_FreeLibrary},
  {"KERNEL32.dll", "GetProcAddress", (void *)k_GetProcAddress},
  {"KERNEL32.dll", "FindResourceA", (void *)k_FindResourceA},
  {"KERNEL32.dll", "LoadResource", (void *)k_LoadResource},
  {"KERNEL32.dll", "LockResource", (void *)k_LockResource},
  {0, 0, 0}};

/* the functions the port's own code links to by name (win32.h): the same
   implementations under the Windows names */
#define ALIAS(n, ...) __attribute__((alias("k_" #n))) __VA_ARGS__;
SA_WINAPI BOOL VirtualProtect(void *, DWORD, DWORD, DWORD *) __attribute__((alias("k_VirtualProtect")));
SA_WINAPI BOOL FlushInstructionCache(HANDLE, const void *, DWORD) __attribute__((alias("k_FlushInstructionCache")));
SA_WINAPI HANDLE GetCurrentProcess(void) __attribute__((alias("k_GetCurrentProcess")));
SA_WINAPI HANDLE LoadLibraryA(const char *) __attribute__((alias("k_LoadLibraryA")));
SA_WINAPI void *GetProcAddress(HANDLE, const char *) __attribute__((alias("k_GetProcAddress")));
SA_WINAPI unsigned GetSystemDirectoryA(char *, unsigned) __attribute__((alias("k_GetSystemDirectoryA")));
SA_WINAPI HANDLE CreateFileA(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE) __attribute__((alias("k_CreateFileA")));
SA_WINAPI BOOL WriteFile(HANDLE, const void *, DWORD, DWORD *, void *) __attribute__((alias("k_WriteFile")));
SA_WINAPI BOOL FlushFileBuffers(HANDLE) __attribute__((alias("k_FlushFileBuffers")));
SA_WINAPI DWORD GetEnvironmentVariableA(const char *, char *, DWORD) __attribute__((alias("k_GetEnvironmentVariableA")));
SA_WINAPI DWORD GetTickCount(void) __attribute__((alias("k_GetTickCount")));
SA_WINAPI void OutputDebugStringA(const char *) __attribute__((alias("k_OutputDebugStringA")));
SA_WINAPI DWORD SetFilePointer(HANDLE, s32, s32 *, DWORD) __attribute__((alias("k_SetFilePointer")));
SA_WINAPI BOOL CloseHandle(HANDLE) __attribute__((alias("k_CloseHandle")));
SA_WINAPI BOOL ReadFile(HANDLE, void *, DWORD, DWORD *, void *) __attribute__((alias("k_ReadFile")));
SA_WINAPI DWORD GetFileAttributesA(const char *) __attribute__((alias("k_GetFileAttributesA")));
SA_WINAPI DWORD GetLogicalDriveStringsA(DWORD, char *) __attribute__((alias("k_GetLogicalDriveStringsA")));
SA_WINAPI unsigned GetDriveTypeA(const char *) __attribute__((alias("k_GetDriveTypeA")));
SA_WINAPI void Sleep(DWORD) __attribute__((alias("k_Sleep")));
SA_WINAPI void EnterCriticalSection(u32 *) __attribute__((alias("k_EnterCriticalSection")));
SA_WINAPI void LeaveCriticalSection(u32 *) __attribute__((alias("k_LeaveCriticalSection")));
SA_WINAPI BOOL QueryPerformanceFrequency(s64 *) __attribute__((alias("k_QueryPerformanceFrequency")));
SA_WINAPI BOOL QueryPerformanceCounter(s64 *) __attribute__((alias("k_QueryPerformanceCounter")));
SA_WINAPI void *VirtualAlloc(void *, DWORD, DWORD, DWORD) __attribute__((alias("k_VirtualAlloc")));
SA_WINAPI void *LocalAlloc(DWORD, DWORD) __attribute__((alias("k_LocalAlloc")));
SA_WINAPI void *LocalFree(void *) __attribute__((alias("k_LocalFree")));
SA_WINAPI BOOL VirtualFree(void *, DWORD, DWORD) __attribute__((alias("k_VirtualFree")));
SA_WINAPI void GlobalMemoryStatus(MEMSTAT *) __attribute__((alias("k_GlobalMemoryStatus")));
SA_WINAPI void ExitProcess(unsigned) __attribute__((alias("k_ExitProcess")));
