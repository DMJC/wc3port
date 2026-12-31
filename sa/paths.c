/* Game paths to host paths: backslashes to slashes, a drive letter dropped
   (the game's files are all under the working directory), and each
   component matched without regard to case when the exact name is not
   there (the GOG files are upper case, the game asks in any case). A path
   that does not exist yet keeps its last component as given, so files can
   be created. */
#define _GNU_SOURCE
#include <dirent.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include "sa.h"

static int find_ci(const char *dir, const char *name, char *out, int size) {
  DIR *d = opendir(*dir ? dir : ".");
  if (!d) return 0;
  struct dirent *e;
  int ok = 0;
  while ((e = readdir(d)))
    if (!strcasecmp(e->d_name, name)) {
      int n = strlen(e->d_name);
      if (n < size) { memcpy(out, e->d_name, n + 1); ok = 1; }
      break;
    }
  closedir(d);
  return ok;
}

int sa_path(const char *in, char *out, int size) {
  char tmp[1024];
  int n = 0;
  if (in[0] && in[1] == ':') in += 2;   /* C:\... */
  for (; *in && n < (int)sizeof tmp - 1; in++) tmp[n++] = *in == '\\' ? '/' : *in;
  tmp[n] = 0;
  int o = 0;
  const char *p = tmp;
  if (*p == '/') { if (size < 2) return 0; out[o++] = '/'; while (*p == '/') p++; }
  out[o] = 0;
  while (*p) {
    const char *e = strchr(p, '/');
    int len = e ? (int)(e - p) : (int)strlen(p);
    char comp[256];
    if (len >= (int)sizeof comp) return 0;
    memcpy(comp, p, len); comp[len] = 0;
    if (o + len + 2 >= size) return 0;
    char cand[1024];
    memcpy(cand, out, o); memcpy(cand + o, comp, len + 1);
    struct stat st;
    if (strcmp(comp, ".") && strcmp(comp, "..") && stat(cand, &st) != 0) {
      char real[256];
      out[o] = 0;
      if (find_ci(out, comp, real, sizeof real)) { len = strlen(real); memcpy(comp, real, len + 1); }
    }
    memcpy(out + o, comp, len); o += len;
    p += len;
    while (*p == '/') p++;
    if (*p) out[o++] = '/';
    out[o] = 0;
  }
  if (!o) { out[0] = '.'; out[1] = 0; }
  return 1;
}
