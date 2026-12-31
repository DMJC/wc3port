/* WC3PORT_PROBE=1: a one-shot probe on every unported function in
   probe_list.h (made by genprobe.py from the unported list): its first 5
   bytes become a JMP to a thunk that logs "probe <addr> <name>" the first
   time it runs, puts the bytes back and goes on into the function. The log
   then lists the unported code the game reached. */
#include "../win32.h"
#include "../port.h"
#include "probe_list.h"

enum { NPROBE = sizeof g_probe_addrs / sizeof g_probe_addrs[0] - 1 };
static u8 g_probe_save[NPROBE][5];
static u8 g_probe_hit[NPROBE];
static u32 g_probe_count;

static void put5(u32 addr, const u8 *b) {
  u8 *p = (u8 *)addr; DWORD old;
  VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
  for (int i = 0; i < 5; i++) p[i] = b[i];
  VirtualProtect(p, 5, old, &old);
  FlushInstructionCache(GetCurrentProcess(), p, 5);
}
/* the first hit: the bytes back, the address to go on at */
u32 __cdecl probe_mark(u32 i) {
  u32 a = g_probe_addrs[i];
  if (!g_probe_hit[i]) {
    g_probe_hit[i] = 1;
    put5(a, g_probe_save[i]);
    log_fmt("probe %x %s (%u)\n", a, g_probe_names[i], ++g_probe_count);
  }
  return a;
}
/* entered from a thunk with the probe's index pushed over the caller's
   frame: that slot becomes the function's address, and ret goes there */
__asm__(".text\n.globl " SYM(probe_common) "\n" SYM(probe_common) ":\n"
        "\tpushfl\n\tpushal\n\tmovl 36(%esp), %eax\n\tpushl %eax\n\tcalll " SYM(probe_mark) "\n\taddl $4, %esp\n"
        "\tmovl %eax, 36(%esp)\n\tpopal\n\tpopfl\n\tret\n");
extern void probe_common(void);

void port_probe_install(void) {
  u8 *th = (u8 *)VirtualAlloc(0, NPROBE * 10, 0x3000, PAGE_EXECUTE_READWRITE);
  if (!th) { log_str("probe: no memory\n"); return; }
  for (u32 i = 0; i < NPROBE; i++) {
    u32 a = g_probe_addrs[i];
    u8 *t = th + i * 10, j[5];
    t[0] = 0x68; *(u32 *)(t + 1) = i;                                       /* push i */
    t[5] = 0xE9; *(s32 *)(t + 6) = (s32)((u32)probe_common - ((u32)t + 10)); /* jmp common */
    for (int k = 0; k < 5; k++) g_probe_save[i][k] = ((u8 *)a)[k];
    j[0] = 0xE9; *(s32 *)(j + 1) = (s32)((u32)t - (a + 5));
    put5(a, j);
  }
  log_fmt("probe: %u probes in\n", (u32)NPROBE);
}
