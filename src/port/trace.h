/* see trace.c */
#define TRACE_MAX 96
#define TRACE_LOG 256
typedef struct {
  u32 addr;            /* 0: not redirected (use g_trace_thunks[i] as a pointer) */
  u8 nargs, thiscall, cdecl_;
  s32 ret, edx;
  s32 (*P32 fn)(u32 ecx, const u32 *args);   /* optional: computes the return value */
} TraceDef;
typedef struct { u32 id, ecx, a[6]; } TraceRec;
extern void *g_trace_thunks[TRACE_MAX];
extern TraceRec g_trace_log[TRACE_LOG];
extern u32 g_trace_n;
void trace_begin(const TraceDef *defs, int n);
void trace_end(void);
u32 trace_hash(void);
