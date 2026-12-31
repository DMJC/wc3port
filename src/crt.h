/* Small C runtime pieces for the freestanding build (ASCII, as MSVC's "C"
   locale). */
#pragma once
#include "port.h"
static inline void str_ncpy(char *d, const char *s, u32 n) { while (n && *s) { *d++ = *s++; n--; } while (n--) *d++ = 0; }
static inline void str_cpy(char *d, const char *s) { while ((*d++ = *s++)) {} }
static inline void str_upr(char *s) { for (; *s; s++) if (*s >= 'a' && *s <= 'z') *s -= 32; }
static inline u32 str_len(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static inline int str_cmp(const char *a, const char *b) {
  for (;; a++, b++) { if (*a != *b) return (u8)*a < (u8)*b ? -1 : 1; if (!*a) return 0; }
}
static inline int str_ncmp(const char *a, const char *b, u32 n) {
  for (; n; n--, a++, b++) { if (*a != *b) return (u8)*a - (u8)*b; if (!*a) return 0; }
  return 0;
}
/* _strcmpi: compares lower-cased */
static inline int str_icmp(const char *a, const char *b) {
  for (;; a++, b++) {
    int x = (u8)*a, y = (u8)*b;
    if (x >= 'A' && x <= 'Z') x += 32;
    if (y >= 'A' && y <= 'Z') y += 32;
    if (x != y) return x - y;
    if (!x) return 0;
  }
}
static inline const char *str_chr(const char *s, char c) { for (; *s; s++) if (*s == c) return s; return c ? 0 : s; }
static inline void mem_cpy(void *d, const void *s, u32 n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; }
static inline void mem_set(void *d, u8 v, u32 n) { u8 *p = d; while (n--) *p++ = v; }
