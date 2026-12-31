/* The C runtime functions the game's code calls by address, as platform
   functions: glibc for the standard ones; rand, the 64-bit helpers, _ftol
   and ctype exactly as MSVC's (the game's results depend on them). The C
   runtime's own globals that the game reads (the rand seed, the ctype table)
   stay in the mapped data. */
#define _GNU_SOURCE
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include "sa.h"

#define G(addr, type) (*(type *)(addr))

/* ---- exit and atexit (the handlers are game functions: called by address) */
static void (*g_atexit[256])(void);
static int g_natexit;
SA_CDECL void *sa_onexit(void (*fn)(void)) {
  if (g_natexit >= 256) return 0;
  g_atexit[g_natexit++] = fn;
  return (void *)fn;
}
SA_CDECL int sa_atexit(void (*fn)(void)) { return sa_onexit(fn) ? 0 : -1; }
void sa_platform_shutdown(void);
SA_CDECL void sa_exit(int code) {
  static int in_exit;
  sa_log("exit(%d)\n", code);
  if (!in_exit++) while (g_natexit > 0) g_atexit[--g_natexit]();
  sa_platform_shutdown();
  fflush(0);
  _exit(code);
}
SA_CDECL void sa__exit(int code) { sa_log("_exit(%d)\n", code); sa_platform_shutdown(); _exit(code); }
SA_CDECL void sa_amsg_exit(int n) { sa_fatal("runtime error R60%02d", n); }
SA_CDECL void sa_purecall(void) { sa_fatal("pure virtual function call"); }

/* ---- operator new / delete: the game's heap (Mem_AllocThunk(n, 1), Mem_Free) */
SA_CDECL void *sa_new(u32 n) { return ((void *(__cdecl *)(u32, u32))0x00480afb)(n, 1); }
SA_CDECL void sa_delete(void *p) { ((void(__cdecl *)(void *))0x00480c92)(p); }

/* ---- formatted output */
#if defined(__x86_64__)
/* MSVC's formats on the 64-bit build: l is 32 bits, I64 and ll 64; a string
   or pointer argument is a 32-bit address (the port passes some as u32: the
   rest of an 8-byte vararg slot may be garbage) */
static int vformat(char *out, size_t size, const char *f, va_list ap) {
  size_t n = 0;
  char spec[32], tmp[512];
  while (*f) {
    if (*f != '%') { if (n + 1 < size) out[n] = *f; n++; f++; continue; }
    const char *s = f++;
    int k = 0, wide = 0;
    spec[k++] = '%';
    while (*f && strchr("-+ #0", *f) && k < 20) spec[k++] = *f++;
    if (*f == '*') { k += snprintf(spec + k, sizeof spec - k, "%d", va_arg(ap, int)); f++; }
    else while (*f >= '0' && *f <= '9' && k < 24) spec[k++] = *f++;
    if (*f == '.') {
      spec[k++] = *f++;
      if (*f == '*') { k += snprintf(spec + k, sizeof spec - k, "%d", va_arg(ap, int)); f++; }
      else while (*f >= '0' && *f <= '9' && k < 28) spec[k++] = *f++;
    }
    for (;;) {   /* the size: h, l (32 bits), ll / I64 (64), L */
      if (*f == 'h' || *f == 'l' || *f == 'L' || *f == 'w') { if (f[0] == 'l' && f[1] == 'l') { wide = 1; f++; } f++; }
      else if (f[0] == 'I' && f[1] == '6' && f[2] == '4') { wide = 1; f += 3; }
      else if (f[0] == 'I' && f[1] == '3' && f[2] == '2') f += 3;
      else break;
    }
    char c = *f ? *f++ : 0;
    int m = 0;
    switch (c) {
      case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': case 'c':
        if (wide && c != 'c') { spec[k++] = 'l'; spec[k++] = 'l'; spec[k++] = c; spec[k] = 0; m = snprintf(tmp, sizeof tmp, spec, va_arg(ap, long long)); }
        else { spec[k++] = c; spec[k] = 0; m = snprintf(tmp, sizeof tmp, spec, va_arg(ap, int)); }
        break;
      case 's': { spec[k++] = 's'; spec[k] = 0; const char *str = (const char *)(unsigned long)(u32)va_arg(ap, unsigned long);
                  m = snprintf(tmp, sizeof tmp, spec, str ? str : "(null)"); break; }
      case 'p': m = snprintf(tmp, sizeof tmp, "%08X", (u32)va_arg(ap, unsigned long)); break;
      case 'n': *(int *)(unsigned long)(u32)va_arg(ap, unsigned long) = (int)n; break;
      case 'e': case 'E': case 'f': case 'g': case 'G': case 'a': case 'A':
        spec[k++] = c; spec[k] = 0; m = snprintf(tmp, sizeof tmp, spec, va_arg(ap, double)); break;
      case '%': tmp[0] = '%'; m = 1; break;
      default: m = (int)(f - s); if (m > (int)sizeof tmp - 1) m = sizeof tmp - 1; memcpy(tmp, s, m); break;
    }
    if (m > (int)sizeof tmp - 1) m = sizeof tmp - 1;
    for (int i = 0; i < m; i++) { if (n + 1 < size) out[n] = tmp[i]; n++; }
  }
  if (size) out[n < size ? n : size - 1] = 0;
  return (int)n;
}
SA_CDECL int sa_vsprintf(char *b, const char *f, va_list ap) { return vformat(b, 0x7fffffff, f, ap); }
SA_CDECL int sa_sprintf(char *b, const char *f, ...) { va_list ap; va_start(ap, f); int r = vformat(b, 0x7fffffff, f, ap); va_end(ap); return r; }
SA_CDECL int sa_printf(const char *f, ...) { char b[4096]; va_list ap; va_start(ap, f); vformat(b, sizeof b, f, ap); va_end(ap); sa_log("%s", b); return 0; }
SA_CDECL int sa_fprintf(FILE *fp, const char *f, ...) { char b[4096]; va_list ap; va_start(ap, f); int r = vformat(b, sizeof b, f, ap); va_end(ap); fputs(b, fp); return r; }
#else
SA_CDECL int sa_sprintf(char *b, const char *f, ...) { va_list ap; va_start(ap, f); int r = vsprintf(b, f, ap); va_end(ap); return r; }
SA_CDECL int sa_vsprintf(char *b, const char *f, va_list ap) { return vsprintf(b, f, ap); }
SA_CDECL int sa_printf(const char *f, ...) { va_list ap; va_start(ap, f); sa_vlog(f, ap); va_end(ap); return 0; }
SA_CDECL int sa_fprintf(FILE *fp, const char *f, ...) { va_list ap; va_start(ap, f); int r = vfprintf(fp, f, ap); va_end(ap); return r; }
#endif
SA_CDECL int sa_sscanf(const char *s, const char *f, ...) { va_list ap; va_start(ap, f); int r = vsscanf(s, f, ap); va_end(ap); return r; }

/* ---- files (stdio) */
SA_CDECL FILE *sa_fsopen(const char *name, const char *mode, int sh) {
  char p[1024];
  if (!sa_path(name, p, sizeof p)) return 0;
  char m[8]; int k = 0;
  for (const char *c = mode; *c && k < 6; c++) if (*c != 't') m[k++] = *c;   /* (no text mode on Linux) */
  m[k] = 0;
  return fopen(p, m);
}
SA_CDECL int sa_fclose(FILE *f) { return f ? fclose(f) : -1; }
SA_CDECL int sa_fflush(FILE *f) { return fflush(f); }

/* ---- strings */
SA_CDECL int sa_atoi(const char *s) { return atoi(s); }
SA_CDECL long sa_atol(const char *s) { return atol(s); }
SA_CDECL char *sa_strncpy(char *d, const char *s, u32 n) { return strncpy(d, s, n); }
SA_CDECL char *sa_strncat(char *d, const char *s, u32 n) { return strncat(d, s, n); }
SA_CDECL char *sa_strchr(const char *s, int c) { return (char *)strchr(s, c); }
SA_CDECL int sa_strncmp(const char *a, const char *b, u32 n) { return strncmp(a, b, n); }
SA_CDECL char *sa_strstr(const char *a, const char *b) { return (char *)strstr(a, b); }
SA_CDECL void *sa_memcpy(void *d, const void *s, u32 n) { return memmove(d, s, n); }   /* (MSVC's handles overlap) */
SA_CDECL char *sa_strupr(char *s) { for (char *p = s; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32; return s; }
SA_CDECL int sa_strcmpi(const char *a, const char *b) {   /* MSVC: lower-cased difference */
  for (;; a++, b++) {
    int x = (u8)*a, y = (u8)*b;
    if (x >= 'A' && x <= 'Z') x += 32;
    if (y >= 'A' && y <= 'Z') y += 32;
    if (x != y || !x) return x - y;
  }
}
SA_CDECL int sa_strnicmp(const char *a, const char *b, u32 n) {
  for (; n; n--, a++, b++) {
    int x = (u8)*a, y = (u8)*b;
    if (x >= 'A' && x <= 'Z') x += 32;
    if (y >= 'A' && y <= 'Z') y += 32;
    if (x != y || !x) return x - y;
  }
  return 0;
}
SA_CDECL char *sa_itoa(int v, char *buf, int radix) {
  char t[40]; int n = 0, neg = radix == 10 && v < 0;
  u32 u = neg ? (u32)-v : (u32)v;
  do { int d = u % radix; t[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); u /= radix; } while (u);
  char *p = buf;
  if (neg) *p++ = '-';
  while (n) *p++ = t[--n];
  *p = 0;
  return buf;
}
/* the "C" locale (the game never sets another) */
SA_CDECL int sa_toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
SA_CDECL int sa_tolower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
SA_CDECL int sa_isctype(int c, int mask) {   /* _pctype (its pointer at 4a80e0) for -1..255 */
  if ((u32)(c + 1) <= 0x100) return ((u16 *)(unsigned long)G(0x004a80e0, u32))[c] & mask;   /* (a 4-byte pointer) */
  return 0;
}

/* ---- rand: MSVC's generator, its seed where the game keeps it */
SA_CDECL int sa_rand(void) {
  u32 s = G(0x004a834c, u32) * 214013u + 2531011u;
  G(0x004a834c, u32) = s;
  return (s >> 16) & 0x7fff;
}

/* ---- arithmetic helpers (MSVC conventions: the 64-bit ones pop their
   arguments; _ftol takes st0 and returns edx:eax, truncating) */
s64 __stdcall sa_alldiv(s64 a, s64 b) { return a / b; }
s64 __stdcall sa_allmul(s64 a, s64 b) { return (s64)((u64)a * (u64)b); }
u64 __stdcall sa_aulldiv(u64 a, u64 b) { return a / b; }
u64 __stdcall sa_aullrem(u64 a, u64 b) { return a % b; }
#if defined(__x86_64__)   /* (x87-stack conventions: only the original's code called these) */
void sa_ftol(void) { sa_fatal("_ftol called"); }
#else
__attribute__((naked)) void sa_ftol(void) {
  __asm__ volatile(
      "pushl %ebp\n\tmovl %esp, %ebp\n\tsubl $12, %esp\n\t"
      "fnstcw -2(%ebp)\n\tmovw -2(%ebp), %ax\n\torb $0x0c, %ah\n\tmovw %ax, -4(%ebp)\n\t"
      "fldcw -4(%ebp)\n\tfistpll -12(%ebp)\n\tfldcw -2(%ebp)\n\t"
      "movl -12(%ebp), %eax\n\tmovl -8(%ebp), %edx\n\tleave\n\tret");
}
#endif
SA_CDECL double sa_floor(double x) { return floor(x); }
#if defined(__x86_64__)
void sa_cipow(void) { sa_fatal("_CIpow called"); }
void sa_adj_fdiv_m32i(void) { sa_fatal("_adj_fdiv_m32i called"); }
#else
/* _CIpow: x in st1, y in st0, pow(x, y) left in st0 (one popped) */
__attribute__((naked)) void sa_cipow(void) {
  __asm__ volatile("subl $16, %esp\n\tfstpl 8(%esp)\n\tfstpl (%esp)\n\tcall pow\n\taddl $16, %esp\n\tret");
}
/* _adj_fdiv_m32i: st0 divided by the int32 argument (the Pentium FDIV
   workaround's entry; the division is the same) */
__attribute__((naked)) void sa_adj_fdiv_m32i(void) {
  __asm__ volatile("fidivl 4(%esp)\n\tret $4");
}
#endif
SA_CDECL void sa_srand(u32 s) { G(0x004a834c, u32) = s; }
SA_CDECL FILE *sa_fopen(const char *name, const char *mode) { return sa_fsopen(name, mode, 0x40); }
SA_CDECL int sa_remove(const char *name) { char p[1024]; sa_path(name, p, sizeof p); return unlink(p) ? -1 : 0; }
SA_CDECL int sa_getche(void) { int c = getchar(); return c == EOF ? 0x1b : c; }   /* (the debug console: stdin) */
/* _splitpath: drive ("C:"), directory (up to the last separator), name and
   extension (from the last dot after it); any of the four may be null */
SA_CDECL void sa_splitpath(const char *p, char *drive, char *dir, char *fname, char *ext) {
  const char *s = p;
  if (s[0] && s[1] == ':') { if (drive) { drive[0] = s[0]; drive[1] = ':'; drive[2] = 0; } s += 2; }
  else if (drive) drive[0] = 0;
  const char *sep = 0, *dot = 0;
  for (const char *q = s; *q; q++) {
    if (*q == '\\' || *q == '/') { sep = q; dot = 0; }
    else if (*q == '.') dot = q;
  }
  const char *name = sep ? sep + 1 : s;
  if (dir) { size_t n = (size_t)(name - s); if (n > 255) n = 255; memcpy(dir, s, n); dir[n] = 0; }
  const char *end = dot ? dot : name + strlen(name);
  if (fname) { size_t n = (size_t)(end - name); if (n > 255) n = 255; memcpy(fname, name, n); fname[n] = 0; }
  if (ext) { size_t n = dot ? strlen(dot) : 0; if (n > 255) n = 255; memcpy(ext, dot ? dot : "", n); ext[n] = 0; }
}

const SaAddrFn sa_crt_table[] = {
  {0x00490810, (void *)sa_delete, "operator delete"},
  {0x00490820, (void *)sa_sprintf, "sprintf"},
  {0x00490890, (void *)sa_alldiv, "_alldiv"},
  {0x00490940, (void *)sa_allmul, "_allmul"},
  {0x00490980, (void *)sa_onexit, "_onexit"},
  {0x00490a00, (void *)sa_atexit, "atexit"},
  {0x00490a60, (void *)sa_atol, "atol"},
  {0x00490b10, (void *)sa_atoi, "atoi"},
  {0x00490b20, (void *)sa_strncpy, "strncpy"},
  {0x00490c20, (void *)sa_isctype, "_isctype"},
  {0x00490cc0, (void *)sa_toupper, "toupper"},
  {0x00490dc0, (void *)sa_strchr, "strchr"},
  {0x00490e80, (void *)sa_strncmp, "strncmp"},
  {0x00490ef0, (void *)sa_exit, "exit"},
  {0x00490f10, (void *)sa__exit, "_exit"},
  {0x00491000, (void *)sa_printf, "printf"},
  {0x00491050, (void *)sa_rand, "rand"},
  {0x00491080, (void *)sa_new, "operator new"},
  {0x00491090, (void *)sa_strstr, "strstr"},
  {0x00491110, (void *)sa_ftol, "_ftol"},
  {0x004911b0, (void *)sa_purecall, "_purecall"},
  {0x004911c0, (void *)sa_tolower, "tolower"},
  {0x004912b0, (void *)sa_sscanf, "sscanf"},
  {0x00491300, (void *)sa_fclose, "fclose"},
  {0x00491370, (void *)sa_fprintf, "fprintf"},
  {0x004913b0, (void *)sa_fsopen, "_fsopen"},
  {0x00491400, (void *)sa_strncat, "strncat"},
  {0x00491530, (void *)sa_floor, "floor"},
  {0x00491672, (void *)sa_cipow, "_CIpow"},
  {0x00491d48, (void *)sa_adj_fdiv_m32i, "_adj_fdiv_m32i"},
  {0x00491040, (void *)sa_srand, "srand"},
  {0x004913e0, (void *)sa_fopen, "fopen"},
  {0x0049ac80, (void *)sa_remove, "remove"},
  {0x0049ab30, (void *)sa_getche, "_getche"},
  {0x00492430, (void *)sa_splitpath, "_splitpath"},
  {0x00492730, (void *)sa_amsg_exit, "_amsg_exit"},
  {0x00492760, (void *)sa_vsprintf, "vsprintf"},
  {0x004927d0, (void *)sa_memcpy, "memcpy"},
  {0x00492920, (void *)sa_strupr, "_strupr"},
  {0x00494fa0, (void *)sa_fflush, "fflush"},
  {0x00497770, (void *)sa_aulldiv, "_aulldiv"},
  {0x004977e0, (void *)sa_aullrem, "_aullrem"},
  {0x0049a850, (void *)sa_strcmpi, "_strcmpi"},
  {0x0049a8e0, (void *)sa_strnicmp, "_strnicmp"},
  {0x0049a990, (void *)sa_itoa, "_itoa"},
  {0, 0, 0}};
