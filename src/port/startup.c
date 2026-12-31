/* Start-up: the command line and WC3.CON switches, the CD's data paths
   (WC3.CON's [CDn] sections into the seven tree files), the key map,
   Game_Init (memory checks, tree files, the resource strings, the CD, the
   heaps, the game globals, then the top-level mode loop), the single
   instance check, the window's client size, locking and unlocking the
   DirectDraw surfaces (or the DIB section) for drawing; and two small
   front-end helpers (the callsign store, the pointer's creation).
   Ported from the assembly (WC3W.EXE 403d40-404cce, 407c60, 40f680).
   Not ported: App_Main (running when the hooks go in), App_PrintAndExit
   (exits), the static initialisers (run before the hooks). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define B(a) GLOBAL(a, u8)

#define LANGUAGE GLOBAL(0x004a9720, s32)
#define MODE GLOBAL(0x004a3580, s32)
#define CD GLOBAL(0x0049f72c, s32)
#define FILES ((u8 *P32 *)0x004a95d8)     /* the seven tree files */
#define LINE_POS GLOBAL(0x004a95f4, s32)
#define LINE ((char *)0x004a95f8)
#define HINST GLOBAL(0x004a5aa8, u32)
#define PRIMARY GLOBAL(0x004a3294, u8 *P32)
#define BACK GLOBAL(0x004a3298, u8 *P32)
#define DIB_MODE B(0x0049f984)
#define NO_FLIP B(0x0049f98c)
#define STILL_DRAWING 0x8876021cu
#define SURFACE_LOST 0x887601c2u

typedef int(__stdcall *LoadStringA_t)(u32, u32, char *, int);
typedef u32(__stdcall *CreateMutexA_t)(void *, int, const char *);
typedef u32(__stdcall *GetLastError_t)(void);
typedef int(__stdcall *DeleteObject_t)(u32);
typedef s32(__stdcall *GetWindowLongA_t)(u32, int);
typedef int(__stdcall *GetSystemMetrics_t)(int);
typedef int(__stdcall *SetWindowPos_t)(u32, u32, int, int, int, int, u32);
#define LoadStringA NAT(GLOBAL(0x004b5428, LoadStringA_t P32))
#define CreateMutexA NAT(GLOBAL(0x004b5364, CreateMutexA_t P32))
#define GetLastError_ NAT(GLOBAL(0x004b5378, GetLastError_t P32))
#define DeleteObject NAT(GLOBAL(0x004b52ec, DeleteObject_t P32))
#define GetWindowLongA NAT(GLOBAL(0x004b5438, GetWindowLongA_t P32))
#define GetSystemMetrics NAT(GLOBAL(0x004b5430, GetSystemMetrics_t P32))
#define SetWindowPos NAT(GLOBAL(0x004b542c, SetWindowPos_t P32))

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define crt_printf ORIG(0x00491000, s32(__cdecl *)(const char *, ...))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define crt_atoi ORIG(0x00490b10, s32(__cdecl *)(const char *))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define crt_strncmp ORIG(0x00490e80, s32(__cdecl *)(const char *, const char *, u32))
#define crt_strchr ORIG(0x00490dc0, char *(__cdecl *)(const char *, s32))
#define crt_strcmpi ORIG(0x0049a850, s32(__cdecl *)(const char *, const char *))
#define crt_strnicmp ORIG(0x0049a8e0, s32(__cdecl *)(const char *, const char *, u32))
#define crt_toupper ORIG(0x00490cc0, s32(__cdecl *)(s32))
#define crt_isctype ORIG(0x00490c20, s32(__cdecl *)(s32, s32))
#define crt_srand ORIG(0x00491040, void(__cdecl *)(u32))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_Exists ORIG(0x00485190, s32(__cdecl *)(const char *))
#define TreeFile_ctor ORIG(0x00484910, u8 *(__fastcall *)(u8 *))
#define TreeFile_Open ORIG(0x00484a80, s32(__thiscall *)(u8 *, const char *))
#define ConfigReader_Open ORIG(0x00431990, void(__thiscall *)(u8 *, const char *, const char *))
#define ConfigReader_NextToken ORIG(0x00431a20, char *(__fastcall *)(u8 *))
#define Keyboard_SetKeyMap ORIG(0x00482960, void(__cdecl *)(u8 *))
#define X_BuildGammaTable ORIG(0x0041db50, void(__cdecl *)(u32))
#define Video_PresentRows ORIG(0x00405890, void(__cdecl *)(s32, s32, s32))
#define X_JoystickCalibrate ORIG(0x00407f90, void(__thiscall *)(u8 *, s32))
#define Pointer_ctor ORIG(0x00458960, u8 *(__thiscall *)(u8 *, u8 *, u32))
#define X_ParseArgs ORIG(0x00403e90, void(__cdecl *)(const char *))
#define X_ReadLine ORIG(0x00404200, char *(__cdecl *)(u8 *))
#define X_ChangeCD ORIG(0x004042d0, s32(__cdecl *)(s32))
#define X_PrintAndExit ORIG(0x00404540, void(__cdecl *)(const char *))
#define X_KeymapLoad ORIG(0x00403d40, void(__cdecl *)(void))
#define X_FindCD ORIG(0x00404980, s32(__cdecl *)(void))
#define CALL0(a) ORIG(a, void(__cdecl *)(void))()

static int str_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void str_cat(char *d, const char *s) { d += str_len(d); while ((*d++ = *s++)) {} }
/* the file object's fields the inline constructor clears */
static void file_init(u8 *f) { I32(f, 0x78) = 0; I32(f, 0x7c) = 0; I32(f, 0x6c) = 0; f[0x4f] = 0; f[0] = 0; f[0x74] = 0; }

/* 00403d40: keycode<e|f|g>.dat into the keyboard's table (the original adds
   to a path it never clears: it starts empty there) */
void __cdecl Keymap_Load(void) {
  u8 f[0x88];
  char path[0x50];
  u8 tab[0x80];
  file_init(f);
  path[0] = 0;
  str_cat(path, (const char *)0x0049f748);
  str_cat(path, (const char *)(B(0x0049f710) ? 0x0049f760 : B(0x0049f714) ? 0x0049f75c : 0x0049f758));
  str_cat(path, (const char *)0x0049f750);
  if (File_Open(f, path, 1, 0, 0) == 1) {
    for (int i = 0; i < 0x80; i += 4) *(u32 *)(tab + i) = 0xffffffffu;
    File_Read(f, tab, 0x80);
    Keyboard_SetKeyMap(tab);
  }
  File_dtor(f);
}
static int ctype(s8 c, int m) {
  if (GLOBAL(0x004a82ec, s32) > 1) return crt_isctype(c, m);
  return GLOBAL(0x004a80e0, u16 *P32)[c] & m;
}
/* 00403e90: the switches (-C cd, -D dead zone or no ..., -H, -L language,
   -M mission or Mitchell, -N no interlace / no pixel doubling, -S safe or
   ..., -V, -W) and the starting mode with its numbers */
void __cdecl Config_ParseArgs(const char *cmd) {
  u8 cr[0x130];
  s32 pos = 1;
  ConfigReader_Open(cr, cmd, (const char *)0x0049f798);
  char *t;
  while ((t = ConfigReader_NextToken(cr))) {
    s32 c = crt_toupper(*t);
    if (c != '-') {
      if (c < '0') { pos++; continue; }
      if (c > '9') { pos++; continue; }
      if (pos == 1) MODE = crt_atoi(t);
      if (pos == 2) {
        s32 m = MODE;
        if (m == 3 || m == 5) { pos++; GLOBAL(0x004a3588, s32) = crt_atoi(t); continue; }
        if (m == 4) GLOBAL(0x004a3584, s32) = crt_atoi(t);
      }
      pos++;
      continue;
    }
    char *e;
    switch (crt_toupper(t[1])) {
      case 'C': pos++; GLOBAL(0x0049f730, s32) = crt_atoi(t + 2); break;
      case 'D':
        if (crt_strnicmp((const char *)0x0049f770, t + 2, 8)) { B(0x0049f990) = 0; pos++; break; }
        e = t + 0xb;
        if (!ctype(*e, 0x80)) { pos++; break; }
        if (ctype(*e, 4)) GLOBAL(0x004a7e40, s32) = *e - '0';
        else GLOBAL(0x004a7e40, s32) = (s8)(*e | 0x20) - 'a';
        pos++;
        break;
      case 'H': pos++; B(0x0049f738) = 1; break;
      case 'L':
        e = t + 2;
        if (!ctype(*e, 4)) { pos++; break; }
        LANGUAGE = *e - '0';
        if (LANGUAGE == 1) { pos++; B(0x0049f710) = 1; B(0x0049f714) = 0; break; }
        B(0x0049f710) = 0;
        if (LANGUAGE == 2) { pos++; B(0x0049f714) = 1; break; }
        B(0x0049f714) = 0;
        LANGUAGE = 0;
        pos++;
        break;
      case 'M':
        if (!crt_strcmpi((const char *)0x0049f768, t + 2)) { pos++; B(0x0049f718) = 1; }
        else { pos++; crt_strncpy((char *)0x0049f720, t + 2, 9); }
        break;
      case 'N':
        if (!crt_strcmpi((const char *)0x0049f78c, t + 2)) B(0x0049f73c) = 1;
        if (crt_strcmpi((const char *)0x0049f77c, t + 2)) { pos++; break; }
        B(0x0049f740) = 0;
        pos++;
        break;
      case 'S':
        if (!crt_strcmpi((const char *)0x0049f764, t + 2)) {
          if (B(0x0049f718)) B(0x0049f71c) = 1;
          pos++;
        } else {
          pos++;
          GLOBAL(0x004a9724, s32) = 1;
          GLOBAL(0x004a0fdc, s32) = 1;
        }
        break;
      case 'V': pos++; B(0x0049f70c) = 1; break;
      case 'W': pos++; GLOBAL(0x0049f734, s32) = crt_atoi(t + 2); break;
      default: pos++; break;
    }
  }
  File_dtor(cr);
}
/* 00404200: the next line of an open file (up to 0xa0 bytes at the line
   position), or 0 at its end */
char *__cdecl File_ReadLine(u8 *f) {
  if (!I32(f, 0x6c)) return 0;
  s32 size = I32(f, 0x64);
  if (LINE_POS >= size) return 0;
  I32(f, 0x60) = LINE_POS;
  s32 n = File_Read(f, LINE, 0xa0);
  char *start = LINE;
  int seen = 0, done = 0;
  s32 i = 0;
  do {
    char *p = LINE + i;
    s32 c = *p;
    if (c == 0 || c == 0x1b) {
      *p = 0;
      if (!i) start = 0;
      LINE_POS = size;
      done = 1;
    } else if (c == '\r' || c == '\n') {
      if (*start) seen = 1;
      i++;
      *p = 0;
    } else if (seen) done = 1;
    else {
      if (!start) start = p;
      i++;
      if (i == n) LINE[i] = 0;
    }
  } while (!done && i < n);
  LINE_POS += i;
  return start;
}
/* 004042d0: the tree files from WC3.CON's section CDn (lines "=path"; a
   path with no drive or folder that is not found here is taken from the
   first file's drive); 0 if the section is missing or the first file fails */
s32 __cdecl Game_ChangeCD(s32 cd) {
  u8 f[0x88];
  char sect[8], name[0x50];
  for (int k = 0; k < 7; k++) File_Close(FILES[k]);
  CD = 0;
  if (cd <= 0) FatalError((const char *)0x0049f7a8, cd);
  file_init(f);
  File_Open(f, (const char *)0x0049f798, 1, 1, 0);
  LINE_POS = 0;
  crt_sprintf(sect, (const char *)0x0049f7a0, cd);
  s32 size = I32(f, 0x64);
  for (;;) {
    char *l = X_ReadLine(f);
    if (!crt_strncmp(sect, l, 3) || LINE_POS >= size) break;
  }
  if (LINE_POS >= size) {
    File_dtor(f);
    return 0;
  }
  s32 i = 0;
  u8 drive = 0, ok = 0;
  char *l = X_ReadLine(f);
  while (l[0] != 'C' && LINE_POS < size && i < 7) {
    if (l[0] == '=') {
      char *p = l + 1;
      if (drive && !File_Exists(p) && !crt_strchr(p, '\\') && !crt_strchr(p, ':')) {
        name[0] = (char)drive;
        name[1] = ':';
        crt_strncpy(name + 2, p, 0x4d);
      } else crt_strncpy(name, p, 0x4f);
      name[0x4f] = 0;
      ok = 1;
      if (TreeFile_Open(FILES[i], name) != 1) {
        if (!i) {
          for (int k = 0; k < 7; k++) File_Close(FILES[k]);
          File_dtor(f);
          return 0;
        }
        ok = 0;
        File_Close(FILES[i]);
      }
      if (!i && !crt_strchr(p, '\\') && !crt_strchr(p, ':') && FILES[0][1] == ':') drive = FILES[0][0];
      if (ok) i++;
    }
    l = X_ReadLine(f);
  }
  CD = cd;
  File_dtor(f);
  return cd;
}
/* 00404560: the set-up, then the mode loop (0 ends it) */
s32 __cdecl Game_Init(const char *cmd) {
  X_BuildGammaTable(GLOBAL(0x0049f744, u32));
  if (!B(0x004a3a48)) {
    GLOBAL(0x004a9724, s32) = 1;
    GLOBAL(0x004a0fdc, s32) = 1;
  }
  GLOBAL(0x0049f6e4, u32) = ORIG(0x00480d4a, u32(__cdecl *)(void))();
  if (ORIG(0x00485dd0, s32(__cdecl *)(u32, u32, u32, u32, u32))(1000000, 2000000, 0, 0, 0)) FatalError((const char *)0x0049f930);
  B(0x004a7e8c) = 1;
  GLOBAL(0x004a7e84, u32) = 0;
  CALL0(0x00485610);
  crt_printf((const char *)0x0049f910);
  if (GLOBAL(0x0049f6e4, u32) < 0x448000) FatalError((const char *)0x0049f8dc);
  crt_printf((const char *)0x0049f8c0);
  for (int k = 0; k < 7; k++) {
    u8 *e = op_new(0x128);
    FILES[k] = e ? TreeFile_ctor(e) : 0;
  }
  crt_printf((const char *)0x0049f8bc);
  LoadStringA(HINST, 0x16, (char *)0x004a9698, 8);
  GLOBAL(0x004a9570, s32) = crt_atoi((const char *)0x004a9698);
  LoadStringA(HINST, 0x17, (char *)0x004a9698, 8);
  GLOBAL(0x004a96a0, s32) = crt_atoi((const char *)0x004a9698);
  LoadStringA(HINST, 0x18, (char *)0x004a9698, 8);
  GLOBAL(0x004a3584, s32) = 0x270f;
  GLOBAL(0x004a3588, s32) = 0;
  MODE = 1;
  crt_printf((const char *)0x0049f8bc);
  X_ParseArgs(cmd);
  if (!B(0x0049f718)) {
    GLOBAL(0x004a3584, s32) = 0x270f;
    GLOBAL(0x004a3588, s32) = 0;
    MODE = 1;
  }
  X_JoystickCalibrate((u8 *)0x004a957c, 1);
  for (int k = 0; k < 3; k++) crt_printf((const char *)0x0049f8bc);
  crt_printf((const char *)0x0049f8b8);
  ORIG(0x00470410, void(__thiscall *)(u8 *, u32, u32))((u8 *)0x004a9578, 0xd101, 0);
  crt_printf((const char *)0x0049f8b8);
  if (GLOBAL(0x0049f730, s32) == -1) CD = X_FindCD();
  else {
    CD = GLOBAL(0x0049f730, s32);
    if (!X_ChangeCD(GLOBAL(0x0049f730, s32))) X_PrintAndExit((const char *)0x0049f8a0);
  }
  crt_printf((const char *)0x0049f8b8);
  CALL0(0x00485e90);
  s32 r = ORIG(0x00485dd0, s32(__cdecl *)(u32, u32, u32, u32, u32))(1000000, 2000000, 0, 0, 0);
  if (r == 1) FatalError((const char *)0x0049f880);
  else if (r == 2) FatalError((const char *)0x0049f824);
  u32 m = ORIG(0x00486010, u32(__cdecl *)(void))();
  B(0x004a7e8c) = 1;
  GLOBAL(0x004a7e84, u32) = m < 0x5b8d80 ? 0x20000 : 0x2dc6c0;
  CALL0(0x00485610);
  crt_printf((const char *)0x0049f8b8);
  crt_printf((const char *)0x0049f8b8);
  CALL0(0x00424b90);
  crt_printf((const char *)0x0049f8b8);
  crt_printf((const char *)0x0049f8b8);
  X_KeymapLoad();
  ORIG(0x0040f740, void(__fastcall *)(u8 *))((u8 *)0x004a9578);
  CALL0(0x00406c30);
  CALL0(0x0040fc80);
  crt_srand(ORIG(0x0041f520, u32(__cdecl *)(void))());
  GLOBAL(0x004ab7b0, s32) = 10;
  ORIG(0x00439370, void(__thiscall *)(u8 *, s32))((u8 *)0x004a9580, 10);
  for (int k = 0; k < 0x60; k++) ((s32 *)0x004ab840)[k] = -1;
  for (int k = 0; k < 0x100; k++) ((s32 *)0x004aba08)[k] = 0;
  GLOBAL(0x004ab8d0, s32) = 1;
  GLOBAL(0x004ab860, s32) = 0;
  if (GLOBAL(0x004a96f0, s32) >= 0xd) GLOBAL(0x004ab8d0, s32) = 0;
  static const u32 zero[] = {0x004ab868, 0x004ab86c, 0x004ab8d4, 0x004ab8e4, 0x004ab8fc, 0x004ab900, 0x004ab920, 0x004ab91c};
  for (int k = 0; k < 8; k++) GLOBAL(zero[k], s32) = 0;
  if (GLOBAL(0x0049f734, s32) != -1) {
    ORIG(0x00408e70, void(__cdecl *)(s32))(GLOBAL(0x0049f734, s32));
    GLOBAL(0x004ab864, s32) = 0;
  }
  static const u32 run[6] = {0x00435e70, 0x00435220, 0x004352e0, 0x00435f20, 0x00435300, 0x00436080};
  for (;;) {
    if ((u32)MODE > 5) {
      FatalError((const char *)0x0049f7d4, MODE, 0x0049f80c, 0x451);
      continue;
    }
    s32 md = MODE;
    ORIG(run[md], void(__cdecl *)(void))();
    if (!md) return 0;
  }
}
/* 00404980: the first CD (1-4) found */
s32 __cdecl Game_FindCD(void) {
  for (s32 i = 1; i <= 4; i++)
    if (X_ChangeCD(i)) return i;
  return 0;
}
/* 004049b0: the video, the open movie and the sound let go */
typedef u32(__stdcall *Imp1)(u32);
void __cdecl App_Shutdown(void) {
  NAT(GLOBAL(0x004b53cc, Imp1 P32))(NAT(GLOBAL(0x004b53c8, Imp1 P32))(0x20));
  if (GLOBAL(0x0049f978, u32)) DeleteObject(GLOBAL(0x0049f978, u32));
  GLOBAL(0x0049f978, u32) = 0;
  ORIG(0x00404cb0, u8(__cdecl *)(void))();
  u8 *m = GLOBAL(0x004a3a74, u8 *P32);
  if (m) {
    ORIG(0x00444b30, void(__fastcall *)(u8 *))(m);
    ORIG(0x00490810, void(__cdecl *)(void *))(m);
  }
  GLOBAL(0x004a3a74, u8 *P32) = 0;
  ORIG(0x0041e200, u8(__cdecl *)(void))();
  ORIG(0x00430ec0, u8(__cdecl *)(void))();
}
/* 00404a10: the named mutex (resource string 8) is new */
u8 __cdecl App_CheckSingleInstance(u32 hinst) {
  char name[0x100];
  if (!LoadStringA(hinst, 8, name, 0x100)) return 0;
  GLOBAL(0x0049f994, u32) = CreateMutexA(0, 0, name);
  if (!GLOBAL(0x0049f994, u32)) return 0;
  return GetLastError_() == 0;
}
typedef u32(__stdcall *Com0)(u8 *);
typedef u32(__stdcall *Com2)(u8 *, u32, u32);
typedef u32(__stdcall *ComLock)(u8 *, void *, void *, u32, u32);
#define COM(o, off, T) ((T)(*(void *P32 *P32 *)(o))[(off) / 4])
/* 00404a70: the drawing surface's memory (the DIB's, or the back or primary
   surface locked; its pitch into 4a32ac) */
u8 *__cdecl Video_LockSurface(void) {
  u8 desc[0x6c];
  if (DIB_MODE) return GLOBAL(0x0049f968, u8 *P32);
  u8 *s = BACK;
  if (NO_FLIP || !s) s = PRIMARY;
  I32(desc, 0) = 0x6c;
  ComLock lock = COM(s, 0x64, ComLock);
  u32 r;
  do {
    r = lock(s, 0, desc, 0, 0);
    if (r == SURFACE_LOST) {
      COM(PRIMARY, 0x6c, Com0)(PRIMARY);
      r = lock(s, 0, desc, 0, 0);
    }
  } while (r == STILL_DRAWING);
  if (r) return 0;
  GLOBAL(0x004a32ac, s32) = desc[4] & 8 ? I32(desc, 0x10) : 0x280;
  return P(desc, 0x24);
}
/* 00404b20 */
u8 __cdecl Video_UnlockSurface(void) {
  if (DIB_MODE) {
    Video_PresentRows(0, 0, 0x1e0);
    return 1;
  }
  if (!NO_FLIP && BACK) {
    ((u32(__stdcall *)(u8 *, u32))(*(void *P32 *P32 *)BACK)[0x80 / 4])(BACK, 0);
    while (COM(PRIMARY, 0x2c, Com2)(PRIMARY, 0, 0) == STILL_DRAWING) {}
    return 1;
  }
  ((u32(__stdcall *)(u8 *, u32))(*(void *P32 *P32 *)PRIMARY)[0x80 / 4])(PRIMARY, 0);
  return 1;
}
/* 00404b90: a captioned window resized to anything but 320x240 or 640x480
   is set back to the client size 640x480 (or 320x240 when smaller) */
u8 __cdecl Window_FixClientSize(u32 hwnd, u32 size) {
  if (!(GetWindowLongA(hwnd, -16) & 0xc00000)) return 0;
  s32 w = size & 0xffff, h = size >> 16;
  if (w == 0x140) {
    GLOBAL(0x0049f9a8, s32) = w;
    GLOBAL(0x0049f9ac, s32) = h;
    if (h == 0xf0) return 0;
  }
  GLOBAL(0x0049f9a8, s32) = w;
  GLOBAL(0x0049f9ac, s32) = h;
  if (w == 0x280 && h == 0x1e0) return 0;
  if (GetSystemMetrics(0) < 0x280) return 0;
  if (GetSystemMetrics(1) < 0x1e0) return 0;
  int big = GLOBAL(0x0049f9a8, s32) >= 0x280 && GLOBAL(0x0049f9ac, s32) >= 0x1e0;
  s32 cy = GetSystemMetrics(0x21) * 2 + (big ? 0x1e0 : 0xf0);
  cy += GetSystemMetrics(4);
  s32 cx = GetSystemMetrics(0x20) * 2 + (big ? 0x280 : 0x140);
  SetWindowPos(hwnd, 0, 0, 0, cx, cy, 0x106);
  return 1;
}
/* 00404cb0 */
u8 __cdecl Video_FreeDibSection(void) {
  if (GLOBAL(0x0049f96c, u32)) DeleteObject(GLOBAL(0x0049f96c, u32));
  GLOBAL(0x0049f96c, u32) = 0;
  GLOBAL(0x0049f968, u32) = 0;
  return 1;
}
/* 0041db50: the gamma table (256 levels, 0-253) for a gamma of 64/g */
static const double g_gm_64 = 64.0, g_gm_256 = 256.0, g_gm_half = 0.5, g_gm_step = 0.00390625;
static const u32 g_gm_pow = 0x00491672, g_gm_floor = 0x00491530, g_gm_ftol = 0x00491110, g_gm_fdiv = 0x00491d48;
static s32 g_gm_g;
static double g_gm_e, g_gm_x;
void __cdecl Video_BuildGammaTable(s32 g) {
  if (g <= 0) g = 1;
  g_gm_g = g;
#if defined(__x86_64__)   /* (the same operations in C: _CIpow is pow, the products 53-bit as the x87's) */
  g_gm_e = g_gm_64 / g_gm_g;
  g_gm_x = 0;
  for (int i = 0; i < 0x100; i++) {
    s32 n = (s32)(s64)__builtin_floor(__builtin_pow(g_gm_x, g_gm_e) * g_gm_256 + g_gm_half);
    if (n >= 0xfd) n = 0xfd;
    ((u8 *)0x004aabf8)[i] = (u8)n;
    g_gm_x += g_gm_step;
  }
  (void)g_gm_pow; (void)g_gm_floor; (void)g_gm_ftol; (void)g_gm_fdiv;
#else
  if (!GLOBAL(0x004a835c, s32)) __asm__ volatile("fldl %1\n\tfidivl %2\n\tfstpl %0" : "=m"(g_gm_e) : "m"(g_gm_64), "m"(g_gm_g) : "memory");
  else __asm__ volatile("fldl %1\n\tpushl %2\n\tcalll *%3\n\tfstpl %0" : "=m"(g_gm_e) : "m"(g_gm_64), "m"(g_gm_g), "m"(g_gm_fdiv) : "eax", "ecx", "edx", "memory", "cc");
  g_gm_x = 0;
  for (int i = 0; i < 0x100; i++) {
    s32 n;
    __asm__ volatile("fldl %1\n\tfldl %2\n\tcalll *%3\n\tfmull %4\n\tsubl $8, %%esp\n\tfaddl %5\n\tfstpl (%%esp)\n\t"
                     "calll *%6\n\taddl $8, %%esp\n\tcalll *%7"
                     : "=a"(n) : "m"(g_gm_x), "m"(g_gm_e), "m"(g_gm_pow), "m"(g_gm_256), "m"(g_gm_half), "m"(g_gm_floor), "m"(g_gm_ftol)
                     : "ecx", "edx", "memory", "cc");
    if (n >= 0xfd) n = 0xfd;
    ((u8 *)0x004aabf8)[i] = (u8)n;
    g_gm_x += g_gm_step;
  }
#endif
}
#define JS(a) GLOBAL(a, s32)
#define Joystick_Detect ORIG(0x00482a70, u8(__cdecl *)(void))
#define Joystick_Poll ORIG(0x00482a90, void(__cdecl *)(void))
#define Joystick_Apply ORIG(0x00482c00, void(__cdecl *)(s32))
/* a calibrated range's half width (at least 1) times 8 */
static s32 js_margin(s32 d) { return (d > 0 ? d : 1) << 3; }
/* 00407f90: stick 2's or 1's calibration reset, the stick looked for, and
   stick 1 calibrated (centre; 200 samples of the range, widened; the dead
   band a tenth of the way to the range); the second stick's branches the
   original has here are unreachable (they need stick 1 to be 2) */
void __thiscall Joystick_Calibrate(u8 *unused, s32 which) {
  s32 n = which < 0 ? -which : which;
  if (n == 2) {
    JS(0x004b24dc) = JS(0x004b24d8) = JS(0x004b2514) = JS(0x004b2510) = JS(0x004b24ec) = JS(0x004b24e8) = 0;
    JS(0x004b2500) = JS(0x004b24f8) = 1;
  } else if (n == 1) {
    JS(0x004b22dc) = JS(0x004b22d8) = JS(0x004b2314) = JS(0x004b2310) = JS(0x004b22ec) = JS(0x004b22e8) = 0;
    JS(0x004b2300) = JS(0x004b22f8) = 1;
  }
  B(0x004a7e30) = 0;
  if (!Joystick_Detect()) return;
  u8 f = B(0x004a7e30);
  if (B(0x004b2398) & 0x10) f |= 4;
  B(0x004a7e30) = f | 3;
  Joystick_Poll();
  if (n != 1) return;
  while (B(0x004b2334) & 0xf) {   /* buttons let go first */
    Joystick_Poll();
    if (!B(0x004a7e30)) return;
  }
  JS(0x004b22e0) = JS(0x004b231c);
  JS(0x004b22e4) = JS(0x004b232c);
  JS(0x004b2308) = 0;
  JS(0x004b230c) = 0;
  JS(0x004b2310) = 0xffff;
  JS(0x004b2314) = 0xffff;
  for (int k = 0; k < 200; k++) {
    Joystick_Poll();
    s32 x = JS(0x004b231c), y = JS(0x004b232c);
    if (x < JS(0x004b2310)) JS(0x004b2310) = x;
    if (x > JS(0x004b2308)) JS(0x004b2308) = x;
    if (y < JS(0x004b2314)) JS(0x004b2314) = y;
    if (y > JS(0x004b230c)) JS(0x004b230c) = y;
  }
  JS(0x004b22e0) = (JS(0x004b2310) + JS(0x004b2308)) >> 1;
  JS(0x004b22e4) = (JS(0x004b2314) + JS(0x004b230c)) >> 1;
  JS(0x004b2310) -= js_margin(JS(0x004b22e0) - JS(0x004b2310));
  JS(0x004b2308) += js_margin(JS(0x004b2308) - JS(0x004b22e0));
  JS(0x004b2314) -= js_margin(JS(0x004b22e4) - JS(0x004b2314));
  s32 m = js_margin(JS(0x004b230c) - JS(0x004b22e4));
  s32 y0 = JS(0x004b2364), x0 = JS(0x004b235c);
  JS(0x004b230c) += m;
  JS(0x004b232c) = y0;
  JS(0x004b231c) = x0;
  JS(0x004b22d8) = x0;
  JS(0x004b22dc) = y0;
  s32 x1 = JS(0x004b2360), y1 = JS(0x004b2368);
  JS(0x004b231c) = x1;
  JS(0x004b232c) = y1;
  JS(0x004b22e8) = x1;
  JS(0x004b22ec) = y1;
  JS(0x004b22d8) += (JS(0x004b2310) - JS(0x004b22d8)) / 10;
  JS(0x004b22e8) += (JS(0x004b2308) - JS(0x004b22e8)) / 10;
  JS(0x004b22dc) += (JS(0x004b2314) - JS(0x004b22dc)) / 10;
  JS(0x004b22ec) += (JS(0x004b230c) - JS(0x004b22ec)) / 10;
  Joystick_Apply(0);
}
/* 00470410: the screen's mode set through its first method (the word
   argument goes in a register whose high half still holds the object's
   address: so it is passed), and the first time, its release at exit */
void __thiscall Screen_SetMode(u8 *scr, u32 mode, u32 flags) {
  ((void(__thiscall *)(u8 *, u32, u32))(*(void *P32 *P32 *)scr)[0])(scr, ((u32)scr & 0xffff0000u) | (u16)mode, flags);
  if (!B(0x004a5ae0)) {
    GLOBAL(0x004a5adc, u8 *P32) = scr;
    ORIG(0x00490a00, s32(__cdecl *)(void *))((void *)0x00470450);
    B(0x004a5ae0) = 1;
  }
}
/* 00407c60: the callsign (15 bytes at most; GYPSY sets 4a4cdc) */
void __cdecl Callsign_Store(const char *s) {
  u32 n = (u32)str_len(s) + 1;
  if ((s32)n > 0xf) n = 0xf;
  crt_strncpy((char *)0x004a9b20, s, n);
  const char *a = s, *b = (const char *)0x0049fe30;
  while (*a == *b && *a) { a++; b++; }
  B(0x004a4cdc) = *a == *b;
}
/* 0040f680 */
u8 *__stdcall Pointer_Create(u8 *f) {
  u8 *p = op_new(0x58);
  return p ? Pointer_ctor(p, f, 0x52544e50) : 0;
}

const Hook startup_hooks[] = {
  {0x00403d40, (void *)Keymap_Load, "Keymap_Load"},
  {0x00403e90, (void *)Config_ParseArgs, "Config_ParseArgs"},
  {0x00404200, (void *)File_ReadLine, "File_ReadLine"},
  {0x004042d0, (void *)Game_ChangeCD, "Game_ChangeCD"},
  {0x00404560, (void *)Game_Init, "Game_Init"},
  {0x00404980, (void *)Game_FindCD, "Game_FindCD"},
  {0x004049b0, (void *)App_Shutdown, "App_Shutdown"},
  {0x00404a10, (void *)App_CheckSingleInstance, "App_CheckSingleInstance"},
  {0x00404a70, (void *)Video_LockSurface, "Video_LockSurface"},
  {0x00404b20, (void *)Video_UnlockSurface, "Video_UnlockSurface"},
  {0x00404b90, (void *)Window_FixClientSize, "Window_FixClientSize"},
  {0x00404cb0, (void *)Video_FreeDibSection, "Video_FreeDibSection"},
  {0x00407f90, (void *)Joystick_Calibrate, "Joystick_Calibrate"},
  {0x0041db50, (void *)Video_BuildGammaTable, "Video_BuildGammaTable"},
  {0x00470410, (void *)Screen_SetMode, "Screen_SetMode"},
  {0x00407c60, (void *)Callsign_Store, "Callsign_Store"},
  {0x0040f680, (void *)Pointer_Create, "Pointer_Create"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_su_seed, g_su_fold, g_su_lvt[40], g_su_cnt, g_su_still;
static u8 g_su_files[7][0x80], g_su_pool[4][0x130], g_su_surf[2][8];
static u16 g_su_ctype[0x180];
static char g_su_tok[10][16], g_su_lines[6][24];
static int g_su_nt, g_su_nl, g_su_tn, g_su_ln;
static u32 su_rand(void) { g_su_seed = g_su_seed * 1103515245u + 12345u; return g_su_seed >> 8; }
static s32 su_r(s32 lo, s32 hi) { return lo + (s32)(su_rand() % (u32)(hi - lo + 1)); }
static u32 su_word(void) { return ((su_rand() << 8) ^ su_rand()) | 0x10000000u; }
static u32 su_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void su_mix(u32 v) { g_su_fold = g_su_fold * 31 + v; }
static s32 su_fold_n(u32 ecx, const u32 *a, int n) { u32 v = su_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + su_canon(a[i]); su_mix(v); return (s32)su_word(); }
static s32 su_f0(u32 ecx, const u32 *a) { return su_fold_n(ecx, a, 0); }
static s32 su_f1(u32 ecx, const u32 *a) { return su_fold_n(ecx, a, 1); }
static s32 su_f2(u32 ecx, const u32 *a) { return su_fold_n(ecx, a, 2); }
static s32 su_f3(u32 ecx, const u32 *a) { return su_fold_n(ecx, a, 3); }
static s32 su_f7(u32 ecx, const u32 *a) { return su_fold_n(ecx, a, 7); }
static s32 su_bool1(u32 ecx, const u32 *a) { su_fold_n(ecx, a, 1); return su_rand() & 1 ? (s32)su_word() : 0; }
static s32 su_bool2(u32 ecx, const u32 *a) { su_fold_n(ecx, a, 2); return su_rand() & 1 ? (s32)su_word() : 0; }
static s32 su_cmp(u32 ecx, const u32 *a) { su_fold_n(ecx, a, 3); return su_rand() & 1 ? 0 : su_r(-3, 3); }
static s32 su_cmp2(u32 ecx, const u32 *a) { su_fold_n(ecx, a, 2); return su_rand() & 1 ? 0 : su_r(-3, 3); }
static s32 su_bool0(u32 ecx, const u32 *a) { su_mix(41); return su_rand() & 1 ? (s32)su_word() : 0; }
static s32 su_upper(u32 ecx, const u32 *a) { su_mix(a[0]); s32 c = (s32)a[0]; return c >= 'a' && c <= 'z' ? c - 0x20 : c; }
static s32 su_atoi(u32 ecx, const u32 *a) { su_mix(su_canon(a[0])); return su_r(-2, 9); }
static s32 su_strchr(u32 ecx, const u32 *a) { su_mix(su_canon(a[0]) * 3 + a[1]); return su_rand() % 3 ? 0 : (s32)a[0]; }
static s32 su_token(u32 ecx, const u32 *a) { su_mix(su_canon(ecx) + 5); return g_su_tn < g_su_nt ? (s32)g_su_tok[g_su_tn++] : 0; }
static s32 su_line(u32 ecx, const u32 *a) {
  su_mix(su_canon(a[0]) + 7);
  LINE_POS += su_r(0, 40);
  return (s32)g_su_lines[g_su_ln++ % g_su_nl];
}
static s32 su_open(u32 ecx, const u32 *a) {
  su_fold_n(ecx, a, 4);
  for (const char *q = (const char *)a[0]; *q; q++) su_mix((u8)*q); I32(ecx, 0x64) = su_r(0, 200); return su_r(0, 2); }
static s32 su_read(u32 ecx, const u32 *a) {   /* into the line buffer: text, line ends, a stray end */
  su_fold_n(ecx, a, 2);
  u8 *d = (u8 *)a[0];
  if (a[0] == (u32)LINE) for (int i = 0; i < 0xa0; i++) { s32 k = su_r(0, 15); d[i] = k == 0 ? '\r' : k == 1 ? '\n' : k == 2 && su_rand() % 8 == 0 ? (su_rand() & 1 ? 0 : 0x1b) : (u8)('a' + k); }
  if (a[0] == (u32)LINE && su_rand() % 6 == 0) d[0] = su_rand() & 1 ? 0 : 0x1b;   /* nothing on the line */
  return su_rand() % 8 ? su_r(1, 0xa0) : su_r(-1, 0);
}
static s32 su_tree(u32 ecx, const u32 *a) { su_fold_n(ecx, a, 1); return su_rand() % 4 ? 1 : su_r(0, 2); }
static s32 su_this(u32 ecx, const u32 *a) { su_fold_n(ecx, a, 2); return su_rand() % 4 ? (s32)ecx : (s32)g_su_pool[1]; }
static s32 su_new(u32 ecx, const u32 *a) { su_mix(a[0]); return su_rand() % 5 ? (s32)g_su_pool[su_r(0, 3)] : 0; }
static s32 su_ctor(u32 ecx, const u32 *a) { su_mix(su_canon(ecx)); return su_rand() % 4 ? (s32)ecx : (s32)su_word(); }
static s32 su_rnd(u32 ecx, const u32 *a) {   /* the memory sizes' limits half the time */
  static const u32 lim[4] = {0x447fff, 0x448000, 0x5b8d7f, 0x5b8d80};
  su_mix(11);
  return (s32)(su_rand() % 3 ? su_word() : su_rand() & 1 ? lim[su_r(0, 3)] : (u32)su_r(0, 0x600000));
}
static s32 su_mem2(u32 ecx, const u32 *a) { su_fold_n(ecx, a, 5); return su_rand() % 3 ? 0 : su_r(1, 3); }
static s32 su_mode(u32 ecx, const u32 *a) { su_mix(13); MODE = ++g_su_cnt >= 5 || su_rand() % 3 == 0 ? 0 : su_r(0, 7); return 0; }
static s32 su_fatal(u32 ecx, const u32 *a) { su_mix(a[0]); if ((u32)MODE > 5) MODE = su_r(0, 5); return 0; }
static s32 su_printf(u32 ecx, const u32 *a) { su_mix(a[0]); return 0; }
static s32 su_sprintf(u32 ecx, const u32 *a) { su_mix(su_canon(a[0]) * 3 + a[1] * 5 + a[2]); ((char *)a[0])[0] = 'C'; ((char *)a[0])[1] = 0; return 1; }
static s32 su_lstr(u32 ecx, const u32 *a) { su_fold_n(ecx, a, 4); return su_rand() % 4 ? su_r(1, 8) : 0; }
static s32 su_gsm(u32 ecx, const u32 *a) {
  static const s32 lim[4] = {0x1df, 0x1e0, 0x27f, 0x280};
  su_mix(a[0] + 17);
  return su_rand() % 6 ? su_r(640, 1300) : su_rand() & 1 ? lim[su_r(0, 3)] : su_r(0, 700);
}
static s32 su_lock(u32 ecx, const u32 *a) {
  su_fold_n(ecx, a, 5);
  u8 *d = (u8 *)a[2];
  I32(d, 4) = (s32)su_word() ^ (su_rand() & 8); I32(d, 0x10) = su_r(0, 2000); I32(d, 0x24) = (s32)su_word();
  if (g_su_still < 3 && su_rand() % 3 == 0) { g_su_still++; return (s32)STILL_DRAWING; }
  if (su_rand() % 5 == 0) return (s32)SURFACE_LOST;
  return su_rand() % 5 ? 0 : (s32)su_word();
}
static s32 su_flip(u32 ecx, const u32 *a) { su_fold_n(ecx, a, 3); if (g_su_still < 3 && su_rand() & 1) { g_su_still++; return (s32)STILL_DRAWING; } return 0; }
/* bytes and words the functions read or write */
static const u32 g_su_b[] = {0x0049f710, 0x0049f714, 0x0049f718, 0x0049f71c, 0x0049f70c, 0x0049f738, 0x0049f73c, 0x0049f740, 0x0049f990,
                             0x004a7e8c, 0x0049f984, 0x0049f98c, 0x004a3a48, 0x004a4cdc};
static const u32 g_su_w[] = {0x0049f730, 0x0049f734, 0x004a7e40, 0x004a9720, 0x004a3580, 0x004a3584, 0x004a3588, 0x004a9724, 0x004a0fdc,
                             0x0049f72c, 0x004a95d8, 0x004a95dc, 0x004a95e0, 0x004a95e4, 0x004a95e8, 0x004a95ec, 0x004a95f0, 0x004a95f4,
                             0x004a9570, 0x004a96a0, 0x0049f6e4, 0x004a7e84, 0x004ab7b0, 0x004ab8d0, 0x004ab860, 0x004a96f0, 0x004ab868,
                             0x004ab86c, 0x004ab8d4, 0x004ab8e4, 0x004ab8fc, 0x004ab900, 0x004ab920, 0x004ab91c, 0x004ab864, 0x0049f994,
                             0x004a32ac, 0x0049f968, 0x0049f96c, 0x0049f9a8, 0x0049f9ac, 0x0049f744, 0x004a82ec, 0x004a80e0, 0x004a3294,
                             0x004a3298, 0x004a5aa8, 0x0049f978, 0x004a3a74, 0x004b53c8, 0x004b53cc, 0x004b5428, 0x004b5364, 0x004b5378, 0x004b52ec, 0x004b5438, 0x004b5430, 0x004b542c};
static const struct { u32 a, n; } g_su_blk[] = {{0x0049f720, 12}, {0x004a95f8, 0xa4}, {0x004a9698, 8}, {0x004a9b20, 16}, {0x004ab840, 0x180}, {0x004aba08, 0x400}};
enum { SU_NB = sizeof g_su_b / 4, SU_NW = sizeof g_su_w / 4, SU_NK = sizeof g_su_blk / sizeof g_su_blk[0] };
static u32 su_state(void) {
  u32 h = 0;
  for (int i = 0; i < SU_NB; i++) h = h * 31 + B(g_su_b[i]);
  for (int i = 0; i < SU_NW; i++) h = h * 31 + *(u32 *)g_su_w[i];
  for (int k = 0; k < SU_NK; k++) for (u32 i = 0; i < g_su_blk[k].n; i++) h = h * 31 + ((u8 *)g_su_blk[k].a)[i];
  for (int k = 0; k < 4; k++) for (int i = 0; i < 0x130; i += 4) h = h * 31 + *(u32 *)(g_su_pool[k] + i);
  return h;
}
/* a cdecl call with the stack below cleared first (Keymap_Load adds to a path it never clears) */
static u32 su_call_cleared(void *fn) {
  u32 r;
  __asm__ volatile("leal -4(%%esp), %%edx\n\tleal -0x1000(%%esp), %%ecx\n1:\n\tmovl $0, (%%edx)\n\tsubl $4, %%edx\n\tcmpl %%ecx, %%edx\n\tjae 1b\n\t"
                   "calll *%%ebx" : "=a"(r) : "b"(fn) : "ecx", "edx", "memory", "cc");
  return r;
}
static int t_startup(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 1, 0, 1, 0, 0, su_fatal}, {0x00491000, 1, 0, 1, 0, 0, su_printf}, {0x00490820, 3, 0, 1, 0, 0, su_sprintf},
    {0x00490b10, 1, 0, 1, 0, 0, su_atoi}, {0x00490b20, 3, 0, 1, 0, 0, su_f3}, {0x00490e80, 3, 0, 1, 0, 0, su_cmp},
    {0x00490dc0, 2, 0, 1, 0, 0, su_strchr}, {0x0049a850, 2, 0, 1, 0, 0, su_cmp2}, {0x0049a8e0, 3, 0, 1, 0, 0, su_cmp},
    {0x00490cc0, 1, 0, 1, 0, 0, su_upper}, {0x00490c20, 2, 0, 1, 0, 0, su_bool2}, {0x00491040, 1, 0, 1, 0, 0, su_f1},
    {0x00491080, 1, 0, 1, 0, 0, su_new}, {0x00483a00, 4, 1, 0, 0, 0, su_open}, {0x00483c50, 2, 1, 0, 0, 0, su_read},
    {0x00483b10, 0, 1, 0, 0, 0, su_f0}, {0x00484090, 0, 1, 0, 0, 0, su_f0}, {0x00485190, 1, 0, 1, 0, 0, su_bool1},
    {0x00484910, 0, 1, 0, 0, 0, su_ctor}, {0x00484a80, 1, 1, 0, 0, 0, su_tree}, {0x00431990, 2, 1, 0, 0, 0, su_f2},
    {0x00431a20, 0, 1, 0, 0, 0, su_token}, {0x00482960, 1, 0, 1, 0, 0, su_f1}, {0x0041db50, 1, 0, 1, 0, 0, su_f1},
    {0x00405890, 3, 0, 1, 0, 0, su_f3}, {0x00407f90, 1, 1, 0, 0, 0, su_f1}, {0x00458960, 2, 1, 0, 0, 0, su_this},
    {0x00403e90, 1, 0, 1, 0, 0, su_f1}, {0x00404200, 1, 0, 1, 0, 0, su_line}, {0x004042d0, 1, 0, 1, 0, 0, su_bool1},
    {0x00404540, 1, 0, 1, 0, 0, su_f1}, {0x00403d40, 0, 0, 1, 0, 0, su_f0}, {0x00404980, 0, 0, 1, 0, 0, su_rnd},
    {0x00480d4a, 0, 0, 1, 0, 0, su_rnd}, {0x00485dd0, 5, 0, 1, 0, 0, su_mem2}, {0x00485610, 0, 0, 1, 0, 0, su_f0},
    {0x00470410, 2, 1, 0, 0, 0, su_f2}, {0x00485e90, 0, 0, 1, 0, 0, su_f0}, {0x00486010, 0, 0, 1, 0, 0, su_rnd},
    {0x00424b90, 0, 0, 1, 0, 0, su_f0}, {0x0040f740, 0, 1, 0, 0, 0, su_f0}, {0x00406c30, 0, 0, 1, 0, 0, su_f0},
    {0x0040fc80, 0, 0, 1, 0, 0, su_f0}, {0x0041f520, 0, 0, 1, 0, 0, su_rnd}, {0x00439370, 1, 1, 0, 0, 0, su_f1},
    {0x00408e70, 1, 0, 1, 0, 0, su_f1}, {0x00435e70, 0, 0, 1, 0, 0, su_mode}, {0x00435220, 0, 0, 1, 0, 0, su_mode},
    {0x004352e0, 0, 0, 1, 0, 0, su_mode}, {0x00435f20, 0, 0, 1, 0, 0, su_mode}, {0x00435300, 0, 0, 1, 0, 0, su_mode},
    {0x00436080, 0, 0, 1, 0, 0, su_mode}, {0x00404cb0, 0, 0, 1, 0, 0, su_bool1}, {0x00444b30, 0, 1, 0, 0, 0, su_f0},
    {0x00490810, 1, 0, 1, 0, 0, su_f1}, {0x0041e200, 0, 0, 1, 0, 0, su_bool1}, {0x00430ec0, 0, 0, 1, 0, 0, su_bool1},
    /* imports (stdcall) and the surfaces' methods */
    {0, 4, 0, 0, 0, 0, su_lstr}, {0, 3, 0, 0, 0, 0, su_bool2}, {0, 0, 0, 0, 0, 0, su_bool0}, {0, 1, 0, 0, 0, 0, su_f1},
    {0, 2, 0, 0, 0, 0, su_bool2}, {0, 1, 0, 0, 0, 0, su_gsm}, {0, 7, 0, 0, 0, 0, su_f7},
    {0, 5, 0, 0, 0, 0, su_lock}, {0, 1, 0, 0, 0, 0, su_f1}, {0, 2, 0, 0, 0, 0, su_f2}, {0, 3, 0, 0, 0, 0, su_flip},
    {0, 1, 0, 0, 0, 0, su_f1}, {0, 1, 0, 0, 0, 0, su_f1},
  };
  enum { ND = sizeof defs / sizeof defs[0], T0 = ND - 13, NH = sizeof startup_hooks / sizeof startup_hooks[0] - 1 };
  static TraceDef wd[ND];
  static const u32 iat[7] = {0x004b5428, 0x004b5364, 0x004b5378, 0x004b52ec, 0x004b5438, 0x004b5430, 0x004b542c};
  static const u32 iat2[2] = {0x004b53c8, 0x004b53cc};
  g_su_lvt[0x64 / 4] = (u32)g_trace_thunks[T0 + 7];
  g_su_lvt[0x6c / 4] = (u32)g_trace_thunks[T0 + 8];
  g_su_lvt[0x80 / 4] = (u32)g_trace_thunks[T0 + 9];
  g_su_lvt[0x2c / 4] = (u32)g_trace_thunks[T0 + 10];
  u8 keepb[SU_NB];
  u32 keepw[SU_NW];
  static u8 keepk[0x180 + 0x400 + 0x100];
  for (int i = 0; i < SU_NB; i++) keepb[i] = B(g_su_b[i]);
  for (int i = 0; i < SU_NW; i++) keepw[i] = *(u32 *)g_su_w[i];
  { u32 o = 0; for (int k = 0; k < SU_NK; k++) for (u32 i = 0; i < g_su_blk[k].n; i++) keepk[o++] = ((u8 *)g_su_blk[k].a)[i]; }
  int bad = 0;
  for (int it = 0; it < 6500; it++) {
    const Hook *hk = &startup_hooks[it % NH];
    if (hk->addr == 0x00407f90 || hk->addr == 0x0041db50 || hk->addr == 0x00470410) continue;
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_su_seed = seed; g_su_fold = 0; g_su_cnt = 0; g_su_still = 0; g_su_tn = 0; g_su_ln = 0;
      for (int i = 0; i < SU_NB; i++) B(g_su_b[i]) = su_rand() & 1 ? 0 : (u8)(su_rand() & 1 ? 1 : su_rand());
      for (int i = 0; i < SU_NW; i++) *(u32 *)g_su_w[i] = su_rand() & 1 ? (u32)su_r(-1, 6) : su_word();
      for (int k = 0; k < SU_NK; k++) for (u32 i = 0; i < g_su_blk[k].n; i++) ((u8 *)g_su_blk[k].a)[i] = (u8)su_rand();
      for (int k = 0; k < 4; k++) for (int i = 0; i < 0x130; i += 4) *(u32 *)(g_su_pool[k] + i) = su_word();
      for (int k = 0; k < 7; k++) {
        for (int i = 0; i < 0x80; i += 4) *(u32 *)(g_su_files[k] + i) = su_word();
        if (su_rand() & 1) { g_su_files[k][0] = (u8)('C' + su_r(0, 3)); g_su_files[k][1] = ':'; }
        FILES[k] = g_su_files[k];
      }
      for (int i = 0; i < 0x180; i++) g_su_ctype[i] = (u16)su_rand();
      GLOBAL(0x004a80e0, u16 *P32) = g_su_ctype + 0x80;
      GLOBAL(0x004a82ec, s32) = su_r(1, 2);
      for (int k = 0; k < 2; k++) { *(u32 *P32 *)g_su_surf[k] = g_su_lvt; }
      PRIMARY = g_su_surf[0];
      BACK = su_rand() & 1 ? g_su_surf[1] : 0;
      for (int k = 0; k < 7; k++) GLOBAL(iat[k], u32) = (u32)g_trace_thunks[T0 + k];
      for (int k = 0; k < 2; k++) GLOBAL(iat2[k], u32) = (u32)g_trace_thunks[T0 + 11 + k];
      GLOBAL(0x004a3a74, u32) = su_rand() & 1 ? su_word() : 0;
      MODE = su_r(0, 6);
      if (su_rand() & 1) GLOBAL(0x0049f730, s32) = -1;
      if (su_rand() & 1) GLOBAL(0x0049f734, s32) = -1;
      if (su_rand() & 1) GLOBAL(0x004a96f0, s32) = su_r(0xc, 0xd);
      /* the switches */
      static const char lets[] = "CDHLMNSVWXcdl";
      g_su_nt = su_r(0, 10);
      for (int k = 0; k < 10; k++) {
        char *t = g_su_tok[k];
        for (int i = 0; i < 16; i++) t[i] = (char)('a' + su_r(0, 25));
        int kind = su_r(0, 3);
        if (kind < 2) { t[0] = '-'; t[1] = lets[su_r(0, sizeof lets - 2)]; t[2] = (char)(su_rand() & 1 ? '0' + su_r(0, 3) : 'a' + su_r(0, 7)); t[0xb] = t[2]; }
        else if (kind == 2) t[0] = (char)('0' + su_r(0, 9));
        else t[0] = (char)(su_rand() & 1 ? '+' : 'z');
        t[su_r(3, 15)] = 0;
      }
      /* WC3.CON's lines */
      g_su_nl = su_r(1, 6);
      for (int k = 0; k < 6; k++) {
        char *l = g_su_lines[k];
        for (int i = 0; i < 24; i++) l[i] = (char)('a' + su_r(0, 25));
        l[0] = su_rand() % 3 == 0 ? 'C' : su_rand() % 4 ? '=' : 'x';
        l[su_r(1, 23)] = 0;
      }
      s32 a1 = su_rand() & 1 ? su_r(-1, 5) : (s32)su_word();
      u32 sz = (u32)(su_rand() & 1 ? 0x140 : su_rand() & 1 ? 0x280 : su_r(0, 900)) | (u32)(su_rand() & 1 ? 0xf0 : su_rand() & 1 ? 0x1e0 : su_r(0, 700)) << 16;
      static const char *const names[] = {"GYPSY", "GYPS", "GYPSYX", "Maniac", "ABCDEFGHIJKLMNOPQ", ""};
      const char *nm = names[su_r(0, 5)];
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00403d40: su_call_cleared(fn); break;
        case 0x00403e90: case 0x00404560: r = ((u32(__cdecl *)(const char *))fn)((const char *)g_su_pool[2]); if (x == 0x00403e90) r = 0; break;
        case 0x00404200: r = ((u32(__cdecl *)(u8 *))fn)(g_su_pool[3]); break;
        case 0x004042d0: r = ((u32(__cdecl *)(s32))fn)(a1); break;
        case 0x004049b0: ((void(__cdecl *)(void))fn)(); break;
        case 0x00404980: r = ((u32(__cdecl *)(void))fn)(); break;
        case 0x00404a10: r = ((u8(__cdecl *)(u32))fn)((u32)a1); break;
        case 0x00404a70: r = ((u32(__cdecl *)(void))fn)(); break;
        case 0x00404b20: case 0x00404cb0: r = ((u8(__cdecl *)(void))fn)(); break;
        case 0x00404b90: r = ((u8(__cdecl *)(u32, u32))fn)((u32)a1, sz); break;
        case 0x00407c60: ((void(__cdecl *)(const char *))fn)(nm); break;
        case 0x0040f680: r = ((u32(__stdcall *)(u8 *))fn)(g_su_pool[0]); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = su_state(); rv[s] = r; fo[s] = g_su_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  { u32 o = 0; for (int k = 0; k < SU_NK; k++) for (u32 i = 0; i < g_su_blk[k].n; i++) ((u8 *)g_su_blk[k].a)[i] = keepk[o++]; }
  for (int i = SU_NW - 1; i >= 0; i--) *(u32 *)g_su_w[i] = keepw[i];
  for (int i = 0; i < SU_NB; i++) B(g_su_b[i]) = keepb[i];
  return bad;
}

/* gamma and the joystick's calibration */
static u32 g_js_seed, g_js_fold, g_js_polls;
static u32 js_rand(void) { g_js_seed = g_js_seed * 1103515245u + 12345u; return g_js_seed >> 8; }
static s32 js_r(s32 lo, s32 hi) { return lo + (s32)(js_rand() % (u32)(hi - lo + 1)); }
static s32 js_detect(u32 ecx, const u32 *a) { g_js_fold = g_js_fold * 31 + 1; return (s32)(js_rand() << 8) | (js_rand() % 4 ? 1 : 0); }
static s32 js_poll(u32 ecx, const u32 *a) {
  g_js_fold = g_js_fold * 31 + 2 + (u32)JS(0x004b2310) * 3 + (u32)JS(0x004b2308) * 5;
  g_js_polls++;
  JS(0x004b231c) = js_r(0, 0x1ff) * (js_rand() & 1 ? 1 : 0x80);
  JS(0x004b232c) = js_r(0, 0x1ff) * (js_rand() & 1 ? 1 : 0x80);
  JS(0x004b235c) = js_r(0, 0xffff); JS(0x004b2360) = js_r(0, 0xffff); JS(0x004b2364) = js_r(0, 0xffff); JS(0x004b2368) = js_r(0, 0xffff);
  B(0x004b2334) = g_js_polls < 4 && js_rand() & 1 ? (u8)js_rand() : (u8)(js_rand() & 0xf0);
  if (js_rand() % 8 == 0) B(0x004a7e30) = 0;
  return 0;
}
static s32 js_apply(u32 ecx, const u32 *a) { g_js_fold = g_js_fold * 31 + 3 + a[0]; return 0; }
static u32 js_state(void) {
  u32 h = B(0x004a7e30) + 7u * B(0x004b2398);
  for (u32 a = 0x004b22d0; a < 0x004b2520; a++) h = h * 31 + B(a);
  for (int i = 0; i < 0x100; i++) h = h * 31 + ((u8 *)0x004aabf8)[i];
  return h;
}
static int t_gamma_joystick(void) {
  static const TraceDef defs[] = {{0x00482a70, 0, 0, 1, 0, 0, js_detect}, {0x00482a90, 0, 0, 1, 0, 0, js_poll}, {0x00482c00, 1, 0, 1, 0, 0, js_apply}};
  enum { ND = sizeof defs / sizeof defs[0] };
  static u8 keep[0x250], keept[0x100];
  for (int i = 0; i < 0x250; i++) keep[i] = B(0x004b22d0 + i);
  for (int i = 0; i < 0x100; i++) keept[i] = ((u8 *)0x004aabf8)[i];
  u8 keepf = B(0x004a7e30);
  s32 keepd = GLOBAL(0x004a835c, s32);
  int bad = 0;
  for (int it = 0; it < 1200; it++) {
    u32 x = it & 1 ? 0x0041db50 : 0x00407f90, seed = rng_next(), h[2], st[2], fo[2];
    void *port = it & 1 ? (void *)Video_BuildGammaTable : (void *)Joystick_Calibrate;
    for (int s = 0; s < 2; s++) {
      g_js_seed = seed; g_js_fold = 0; g_js_polls = 0;
      for (int i = 0; i < 0x250; i++) B(0x004b22d0 + i) = (u8)js_rand();
      for (int i = 0; i < 0x100; i++) ((u8 *)0x004aabf8)[i] = (u8)js_rand();
      B(0x004a7e30) = (u8)js_rand();
      GLOBAL(0x004a835c, s32) = js_rand() % 4 ? 0 : 1;
      s32 a = js_rand() & 1 ? js_r(-3, 3) : js_r(-5, 300);
      trace_begin(defs, ND);
      void *fn = s ? port : (void *)x;
      if (x == 0x0041db50) ((void(__cdecl *)(s32))fn)(a);
      else ((void(__thiscall *)(u8 *, s32))fn)((u8 *)0x004a957c, a);
      trace_end();
      h[s] = trace_hash(); st[s] = js_state(); fo[s] = g_js_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %x step %d: hash %x/%x (%u calls) state %x/%x fold %x/%x\n", x, it, h[0], h[1], g_trace_n, st[0], st[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = 0; i < 0x250; i++) B(0x004b22d0 + i) = keep[i];
  for (int i = 0; i < 0x100; i++) ((u8 *)0x004aabf8)[i] = keept[i];
  B(0x004a7e30) = keepf;
  GLOBAL(0x004a835c, s32) = keepd;
  return bad;
}
/* the screen's mode */
static u32 g_sm_vt[4], g_sm_fold;
static u8 g_sm_obj[8];
static s32 sm_method(u32 ecx, const u32 *a) { g_sm_fold = g_sm_fold * 31 + ecx * 3 + a[0] * 5 + a[1]; return 0; }
static s32 sm_atexit(u32 ecx, const u32 *a) { g_sm_fold = g_sm_fold * 31 + a[0]; return 0; }
static int t_screen_mode(void) {
  static const TraceDef defs[] = {{0x00490a00, 1, 0, 1, 0, 0, sm_atexit}, {0, 2, 1, 0, 0, 0, sm_method}};
  g_sm_vt[0] = (u32)g_trace_thunks[1];
  *(u32 *P32 *)g_sm_obj = g_sm_vt;
  u8 keepb = B(0x004a5ae0);
  u32 keepw = GLOBAL(0x004a5adc, u32);
  int bad = 0;
  for (int it = 0; it < 400; it++) {
    u32 seed = rng_next(), h[2], st[2], fo[2];
    for (int s = 0; s < 2; s++) {
      u32 r = seed;
      g_sm_fold = 0;
      B(0x004a5ae0) = (u8)(r & 1 ? 0 : r >> 8);
      GLOBAL(0x004a5adc, u32) = r * 7;
      trace_begin(defs, 2);
      void *fn = s ? (void *)Screen_SetMode : (void *)0x00470410;
      ((void(__thiscall *)(u8 *, u32, u32))fn)(g_sm_obj, r * 13, r >> 3);
      trace_end();
      h[s] = trace_hash(); st[s] = B(0x004a5ae0) + 3 * GLOBAL(0x004a5adc, u32); fo[s] = g_sm_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || fo[0] != fo[1];
    if (dd && bad < 8) log_fmt("  Screen_SetMode step %d: hash %x/%x state %x/%x fold %x/%x\n", it, h[0], h[1], st[0], st[1], fo[0], fo[1]);
    bad += dd;
  }
  B(0x004a5ae0) = keepb;
  GLOBAL(0x004a5adc, u32) = keepw;
  return bad;
}
const Test startup_tests[] = {{"startup", t_startup}, {"gamma and joystick calibration", t_gamma_joystick}, {"screen mode", t_screen_mode}, {0}};
#else
const Test startup_tests[] = {{0}};
#endif
