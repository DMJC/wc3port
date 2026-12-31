/* The DLL harness's functions that the port's code calls (its self-tests,
   which the standalone build never runs, and two hook points). */
#include "sa.h"
#include "../src/port.h"
static u32 g_rng = 0x12345678;
u32 rng_next(void) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return g_rng; }
u32 rng_scrub(u32 v) { return v; }
void rng_fill(void *p, u32 n) { u8 *b = p; for (u32 i = 0; i < n; i++) b[i] = (u8)rng_next(); }
void port_set_hooks(const Hook *t, int on) {}
void port_redirect(u32 addr, void *fn, u8 *save) {}
void port_hooks_swap(void) {}
void port_run_late_tests(void) {}       /* (the DLL runs its late tests here) */
void port_install_deferred(void) {}     /* (the DLL installs its hooks here, from App_MakeRasterCodeWritable) */
