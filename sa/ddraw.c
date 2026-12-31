/* DirectDraw: not offered, so the game keeps its windowed DIB mode (the
   frame shown with StretchDIBits, gdi.c). */
#include "sa.h"
SA_WINAPI s32 dd_DirectDrawCreate(void *guid, void **dd, void *outer) { if (dd) *dd = 0; return (s32)0x80004005; }
const SaImport sa_dd_imports[] = {
  {"WC3EN.dll", "DirectDrawCreate", (void *)dd_DirectDrawCreate},
  {0, 0, 0}};
