/* The generic singly linked list (WC3W.EXE SList_* / List_*). Ported from
   the assembly. List: +4 head, +8 tail. Node: +0 vtable (slot 0: deleting
   destructor (flags)), +4 next. Append does not clear the node's next. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
static void node_delete(u8 *n) { ((void(__thiscall *)(u8 *, u32))(**(void *P32 *P32 *)n))(n, 1); }

/* 004704a0 */
void __thiscall SList_Append(u8 *l, u8 *n) {
  if (!n) return;
  if (PTR(l, 8)) { I32(PTR(l, 8), 4) = (s32)n; I32(l, 8) = (s32)n; }
  else { I32(l, 4) = (s32)n; I32(l, 8) = (s32)n; }
}
/* 004704f0: unlink n; prev 0 = search for it (not found: nothing) */
void __thiscall List_Unlink(u8 *l, u8 *n, u8 *prev) {
  if (!prev) {
    u8 *p = PTR(l, 4);
    while (p && p != n) { prev = p; p = PTR(p, 4); }
    if (!p) return;
  }
  if (!prev) {   /* n is the head */
    u8 *h = PTR(PTR(l, 4), 4);
    I32(l, 4) = (s32)h;
    if (!h) I32(l, 8) = 0;
    return;
  }
  if (PTR(l, 8) == n) { I32(l, 8) = (s32)prev; I32(prev, 4) = 0; return; }
  I32(prev, 4) = I32(n, 4);
  if (PTR(l, 4) == n) I32(l, 4) = I32(n, 4);
}
/* 004704d0 */
void __thiscall List_RemoveAndDelete(u8 *l, u8 *n, u8 *prev) {
  List_Unlink(l, n, prev);
  if (n) node_delete(n);
}
/* 00470570 */
void __fastcall SList_DeleteAll(u8 *l) {
  while (PTR(l, 4)) {
    u8 *n = PTR(l, 4), *next = PTR(n, 4);
    node_delete(n);
    I32(l, 4) = (s32)next;
  }
  I32(l, 8) = 0;
  I32(l, 4) = 0;
}
/* 004705b0 */
s32 __fastcall List_Count(u8 *l) { s32 c = 0; for (u8 *n = PTR(l, 4); n; n = PTR(n, 4)) c++; return c; }

const Hook list_hooks[] = {
  {0x004704a0, (void *)SList_Append, "SList_Append"}, {0x004704f0, (void *)List_Unlink, "List_Unlink"},
  {0x004704d0, (void *)List_RemoveAndDelete, "List_RemoveAndDelete"}, {0x00470570, (void *)SList_DeleteAll, "SList_DeleteAll"},
  {0x004705b0, (void *)List_Count, "List_Count"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests (early): twin lists of static nodes, deletes logged */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
#define NN 8
static u8 g_ln[2][NN][0xc], g_ll[2][0xc];
static u32 g_llog[2][32], g_llog_n[2];
static int g_side;
static void __thiscall ln_delete(u8 *n, u32 flags) { if (g_llog_n[g_side] < 32) g_llog[g_side][g_llog_n[g_side]] = (u32)n[8] << 8 | flags; g_llog_n[g_side]++; }
static void *g_lnvt[1] = {(void *)ln_delete};
static s32 lidx(int s, u8 *p) {
  if (!p) return -1;
  for (int i = 0; i < NN; i++) if (p == g_ln[s][i]) return i;
  return -2;
}
static int t_list(void) {
  int bad = 0;
  for (int it = 0; it < 20000; it++) {
    for (int s = 0; s < 2; s++) {
      for (int i = 0; i < NN; i++) { I32(g_ln[s][i], 0) = (s32)g_lnvt; I32(g_ln[s][i], 4) = 0; g_ln[s][i][8] = (u8)i; }
      I32(g_ll[s], 4) = I32(g_ll[s], 8) = 0;
      g_llog_n[s] = 0;
    }
    int in[NN] = {0}, ops = fr(1, 30);
    for (int k = 0; k < ops; k++) {
      int op = fr(0, 9), i = fr(0, NN - 1);
      /* a node not in the list: clear its next in the twin lists only when
         the test chooses to (Append keeps a stale next, sic) */
      if (op <= 3 && in[i]) op = 7;
      int clear = fr(0, 1);
      /* the previous node of i, when asked to pass it */
      int pi = -1;
      if (op == 4 || op == 5) { u8 *p = 0; for (u8 *q = PTR(g_ll[0], 4); q && q != g_ln[0][i]; q = PTR(q, 4)) p = q; pi = in[i] && fr(0, 1) ? lidx(0, p) : -1; }
      s32 r[2] = {0, 0};
      for (int s = 0; s < 2; s++) {
        g_side = s;
        u8 *l = g_ll[s], *n = g_ln[s][i], *pv = pi >= 0 ? g_ln[s][pi] : 0;
        switch (op) {
          case 0: case 1: case 2: case 3:
            if (clear) I32(n, 4) = 0;
            if (s) SList_Append(l, n); else ORIG(0x4704a0, void(__thiscall *)(u8 *, u8 *))(l, n);
            break;
          case 4: if (s) List_Unlink(l, n, pv); else ORIG(0x4704f0, void(__thiscall *)(u8 *, u8 *, u8 *))(l, n, pv); break;
          case 5: if (s) List_RemoveAndDelete(l, n, pv); else ORIG(0x4704d0, void(__thiscall *)(u8 *, u8 *, u8 *))(l, n, pv); break;
          case 6: if (s) SList_DeleteAll(l); else ORIG(0x470570, void(__fastcall *)(u8 *))(l); break;
          default: r[s] = s ? List_Count(l) : ORIG(0x4705b0, s32(__fastcall *)(u8 *))(l); break;
        }
      }
      if (op <= 3) in[i] = 1;
      if (op == 4 || op == 5) in[i] = 0;
      if (op == 6) for (int j = 0; j < NN; j++) in[j] = 0;
      /* a stale next can make a cycle: stop counting before looping */
      int d = r[0] != r[1] || lidx(0, PTR(g_ll[0], 4)) != lidx(1, PTR(g_ll[1], 4)) || lidx(0, PTR(g_ll[0], 8)) != lidx(1, PTR(g_ll[1], 8));
      for (int j = 0; j < NN; j++) d |= lidx(0, PTR(g_ln[0][j], 4)) != lidx(1, PTR(g_ln[1][j], 4));
      d |= g_llog_n[0] != g_llog_n[1];
      for (u32 j = 0; j < g_llog_n[0] && j < 32; j++) d |= g_llog[0][j] != g_llog[1][j];
      if (d) { if (bad < 5) log_fmt("  list case %d op %d (%d)\n", it, k, op); bad++; break; }
      /* keep the list acyclic for Count / DeleteAll: rebuild "in" from a walk */
      int seen = 0; for (u8 *q = PTR(g_ll[0], 4); q && seen <= NN; q = PTR(q, 4)) seen++;
      if (seen > NN) break;
      for (int j = 0; j < NN; j++) in[j] = 0;
      for (u8 *q = PTR(g_ll[0], 4); q; q = PTR(q, 4)) in[lidx(0, q)] = 1;
    }
  }
  return bad;
}
const Test list_tests[] = {{"SList / List", t_list}, {0}};
#else
const Test list_tests[] = {{0}};
#endif
