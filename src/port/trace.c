/* Call tracer for tests of glue code: callees are redirected (port_redirect)
   to numbered thunks that log (callee, ecx, stack arguments) and return a
   chosen value, popping the callee's argument bytes. Run the original and
   the port through the same stubs and compare the logs. */
#include "../port.h"
#include "trace.h"

static const TraceDef *g_tdefs;
static int g_tn;
static u8 g_tsave[TRACE_MAX][5];
u32 g_trace_pop, g_trace_edx;
TraceRec g_trace_log[TRACE_LOG];
u32 g_trace_n;

u32 __cdecl trace_record(u32 i, u32 ecx, const u32 *args) {
  const TraceDef *d = &g_tdefs[i];
  if (g_trace_n < TRACE_LOG) {
    TraceRec *r = &g_trace_log[g_trace_n];
    u32 sp = (u32)&d;   /* stack addresses differ between the two runs: logged as one value */
    r->id = i; r->ecx = d->thiscall ? (ecx - sp < 0x20000 ? 0x57ac0000u : ecx) : 0;
    for (int k = 0; k < 6; k++) r->a[k] = k < d->nargs ? (args[k] - sp < 0x20000 ? 0x57ac0000u : args[k]) : 0;
  }
  g_trace_n++;
  g_trace_pop = d->cdecl_ ? 0 : 4u * d->nargs;
  g_trace_edx = d->edx;
  return d->fn ? d->fn(d->thiscall ? ecx : 0, args) : d->ret;   /* (ecx means nothing to other calls: whatever the caller left) */
}
__asm__(
  ".text\n" SYM(trace_common) ":\n"
  "  pushl %ecx\n  pushl %edx\n"
  "  leal 16(%esp), %eax\n  pushl %eax\n"   /* args */
  "  pushl 8(%esp)\n"                       /* ecx */
  "  pushl 16(%esp)\n"                      /* index */
  "  call " SYM(trace_record) "\n  addl $12, %esp\n"
  "  popl %edx\n  popl %ecx\n  addl $4, %esp\n"
  "  popl %ecx\n  addl " SYM(g_trace_pop) ", %esp\n  pushl %ecx\n"
  "  movl " SYM(g_trace_edx) ", %edx\n  ret\n"
  ".irp i,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95\n"
  SYM(trace_thunk_) "\\i: pushl $\\i\n  jmp " SYM(trace_common) "\n.endr\n"
  ".data\n.globl " SYM(g_trace_thunks) "\n" SYM(g_trace_thunks) ":\n"
  ".irp i,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95\n"
  "  .long " SYM(trace_thunk_) "\\i\n.endr\n.text\n");

void trace_begin(const TraceDef *defs, int n) {
  g_tdefs = defs; g_tn = n; g_trace_n = 0;
  for (int i = 0; i < n; i++) if (defs[i].addr) port_redirect(defs[i].addr, g_trace_thunks[i], g_tsave[i]);
}
void trace_end(void) {
  for (int i = g_tn - 1; i >= 0; i--) if (g_tdefs[i].addr) port_redirect(g_tdefs[i].addr, 0, g_tsave[i]);
}
/* a hash of the log so far (count included) */
u32 trace_hash(void) {
  u32 h = 0x811c9dc5u ^ g_trace_n;
  u32 n = g_trace_n < TRACE_LOG ? g_trace_n : TRACE_LOG;
  for (u32 i = 0; i < n; i++) {
    const u32 *w = (const u32 *)&g_trace_log[i];
    for (u32 k = 0; k < sizeof(TraceRec) / 4; k++) h = (h ^ w[k]) * 0x01000193u;
  }
  return h;
}
