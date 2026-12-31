/* The gump (UI element) tree and the event dispatcher: the child lists,
   the Gump base class (drawing the tree, routing events by rectangle,
   mask and key filter, the per-type handler slots), the gump stack
   (4b2000, top index 4a7b4c), the 40-entry event ring (4b19d8, read
   4a7b50, write 4a7b54), the current event (4b1ee8), pointer capture
   (4a7b58), the keyboard / pointer / tick event sources and the modal
   loop. Ported from the assembly (WC3W.EXE 481040-4826b3). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(g, o) (*(void *P32 *P32 *)(g))[(o) / 4]

typedef struct { u32 w[8]; } GEv;

#define EVQ GLOBAL(0x004a7b48, u8 *P32)
#define TOP GLOBAL(0x004a7b4c, s32)
#define STACK ((u8 *P32 *)0x004b2000)
#define RD GLOBAL(0x004a7b50, s32)
#define WR GLOBAL(0x004a7b54, s32)
#define RING ((GEv *)0x004b19d8)
#define CUR ((u32 *)0x004b1ee8)
#define CAPTURE GLOBAL(0x004a7b58, u8 *P32)
#define RFLAGS GLOBAL(0x004a7b60, u32)
#define DRAW_ON GLOBAL(0x004a7b64, s32)
#define HELD ((u32 *)0x004b1ed8)       /* the held key: code, modifiers, state */
#define KEY ((u32 *)0x004b2018)        /* the key being read */
#define KEYQ ((u32 *)0x004b2208)       /* the keyboard's queue (3 words each) */
#define KEYQ_N GLOBAL(0x004a7e28, u32)
#define POINTER GLOBAL(0x004b19a4, u8 *P32)
#define SRC_DISP ((const char *)0x004a7bbc)
#define SRC_GUMP ((const char *)0x004a7b0c)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define List_Append ORIG(0x0049a780, void(__thiscall *)(u8 *, u8 *))
#define List_Remove ORIG(0x0049a7b0, void(__thiscall *)(u8 *, u8 *))
#define List_DeleteAll ORIG(0x0049a810, void(__fastcall *)(u8 *))
#define Obj4706f0_ctor ORIG(0x004706f0, u8 *(__fastcall *)(u8 *))
#define Mouse_Present ORIG(0x004709d0, u32(__cdecl *)(void))
#define Mouse_State ORIG(0x004833f0, u8 *(__cdecl *)(void))
#define Input_Read470750 ORIG(0x00470750, u32 *(__cdecl *)(u8 *))
#define Input_TranslateQueued ORIG(0x00481b30, void(__thiscall *)(u8 *, u8 *))
#define Input_PollPointer ORIG(0x00481c00, u32(__thiscall *)(u8 *, u8 *))
#define Keyboard_Poll ORIG(0x00482920, void(__cdecl *)(void))
/* the hooks, through their original addresses */
#define X_ListCtor ORIG(0x00481040, u8 *(__fastcall *)(u8 *))
#define X_ListDtor ORIG(0x004810b0, void(__fastcall *)(u8 *))
#define X_ListAppend ORIG(0x004810d0, void(__thiscall *)(u8 *, u8 *))
#define X_ListRemove ORIG(0x004810e0, s32(__thiscall *)(u8 *, u8 *))
#define X_ListFind ORIG(0x00481140, u8 *(__thiscall *)(u8 *, s32))
#define X_GumpCtor ORIG(0x004811b0, u8 *(__thiscall *)(u8 *, s32, u8 *, u32))
#define X_GumpDtor ORIG(0x00481260, void(__fastcall *)(u8 *))
#define X_Left ORIG(0x004812a0, s32(__fastcall *)(u8 *))
#define X_Top ORIG(0x004812c0, s32(__fastcall *)(u8 *))
#define X_DrawTree ORIG(0x004812e0, void(__thiscall *)(u8 *, s32))
#define X_Contains ORIG(0x004813c0, s32(__thiscall *)(u8 *, u32 *))
#define X_Receive ORIG(0x00481400, void(__thiscall *)(u8 *, u32 *, u32))
#define X_Dispatch ORIG(0x00481490, void(__thiscall *)(u8 *, u32 *, u32))
#define X_AcceptsKey ORIG(0x00481630, s32(__thiscall *)(u8 *, u32 *))
#define X_StackPush ORIG(0x00481970, void(__thiscall *)(u8 *, u8 *))
#define X_StackPop ORIG(0x004819b0, void(__fastcall *)(u8 *))
#define X_QPush ORIG(0x00481a00, void(__thiscall *)(u8 *, GEv))
#define X_QPop ORIG(0x00481a80, s32(__fastcall *)(u8 *))
#define X_NextEvent ORIG(0x00481ec0, void(__fastcall *)(u8 *))
#define X_Process ORIG(0x004821a0, void(__fastcall *)(u8 *))
#define X_TightCtor ORIG(0x00482370, u8 *(__thiscall *)(u8 *, s32 *))
#define X_TightBegin ORIG(0x00482400, u8 *(__thiscall *)(u8 *, u8 *, s32 *))
#define X_TightEnd ORIG(0x004824a0, void(__fastcall *)(u8 *))
#define X_TightWait ORIG(0x004824e0, void(__fastcall *)(u8 *))
#define X_EvInit ORIG(0x00482630, u8 *(__fastcall *)(u8 *))
#define X_EvSet ORIG(0x00482650, u8 *(__thiscall *)(u8 *, u32, u32, u32, u32, u32, u32, u32))
#define X_EvDtor ORIG(0x00482690, void(__fastcall *)(u8 *))

/* ---- the child list: +0 vtable, +4 head, +8 tail; a gump's +4 / +8 are
   its next / previous */
/* 00481040 */
u8 *__fastcall GumpList_ctor(u8 *l) {
  *(u32 *)l = 0x0049d5d4;
  I32(l, 4) = 0;
  I32(l, 8) = 0;
  *(u32 *)l = 0x0049d5d0;
  return l;
}
/* 00481060: the base list's deleting destructor */
u8 *__thiscall GumpListBase_DeletingDtor(u8 *l, u32 flags) {
  *(u32 *)l = 0x0049d5d4;
  List_DeleteAll(l);
  if (flags & 1) op_delete(l);
  return l;
}
/* 004810b0: (deletes the children) */
void __fastcall GumpList_dtor(u8 *l) {
  *(u32 *)l = 0x0049d5d0;
  List_DeleteAll(l);
  *(u32 *)l = 0x0049d5d4;
  List_DeleteAll(l);
}
/* 00481090 */
u8 *__thiscall GumpList_DeletingDtor(u8 *l, u32 flags) {
  X_ListDtor(l);
  if (flags & 1) op_delete(l);
  return l;
}
/* 004810d0 */
void __thiscall GumpList_Append(u8 *l, u8 *g) { List_Append(l, g); }
/* 004810e0 */
s32 __thiscall GumpList_Remove(u8 *l, u8 *g) {
  for (u8 *p = P(l, 4); p; p = P(p, 4))
    if (p == g) { List_Remove(l, p); return 1; }
  return 0;
}
/* 00481140: depth first */
u8 *__thiscall GumpList_FindById(u8 *l, s32 id) {
  u8 *found = 0;
  for (u8 *p = P(l, 4); p && !found; p = P(p, 4))
    found = I32(p, 0xc) == id ? p : X_ListFind(p + 0x14, id);
  return found;
}

/* ---- Gump: +c id, +10 parent, +14 children, +20 event mask, +24-+30
   rectangle (relative to the parent), +34 key filter (0 ended, -1 all),
   +38 hidden, +3c blocked, +40 dirty */
/* 004811b0 */
u8 *__thiscall Gump_ctor(u8 *g, s32 id, u8 *parent, u32 mask) {
  *(u32 *)g = 0x0049d5d8;
  I32(g, 4) = 0;
  I32(g, 8) = 0;
  X_ListCtor(g + 0x14);
  *(u32 *)g = 0x0049d5e0;
  I32(g, 0xc) = id;
  P(g, 0x10) = parent;
  I32(g, 0x20) = (s32)mask;
  I32(g, 0x34) = 0;
  I32(g, 0x38) = 0;
  I32(g, 0x3c) = 0;
  I32(g, 0x40) = 1;
  if (parent) X_ListAppend(parent + 0x14, g);
  return g;
}
/* 00481210: the base's deleting destructor */
u8 *__thiscall GumpBase_DeletingDtor(u8 *g, u32 flags) {
  *(u32 *)g = 0x0049d5d8;
  if (flags & 1) op_delete(g);
  return g;
}
/* 00481230 */
void __thiscall Gump_Draw(u8 *g, s32 x, s32 y) { I32(g, 0x40) = 0; }
/* 00481260 */
void __fastcall Gump_dtor(u8 *g) {
  *(u32 *)g = 0x0049d5e0;
  op_delete(P(g, 0x34));
  if (P(g, 0x10)) X_ListRemove(P(g, 0x10) + 0x14, g);
  X_ListDtor(g + 0x14);
  *(u32 *)g = 0x0049d5d8;
}
/* 00481240 */
u8 *__thiscall Gump_Destroy(u8 *g, u32 flags) {
  X_GumpDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 004812a0 */
s32 __fastcall Gump_ScreenLeft(u8 *g) { return P(g, 0x10) ? X_Left(P(g, 0x10)) + I32(g, 0x24) : I32(g, 0x24); }
/* 004812c0 */
s32 __fastcall Gump_ScreenTop(u8 *g) { return P(g, 0x10) ? X_Top(P(g, 0x10)) + I32(g, 0x28) : I32(g, 0x28); }
/* 004812e0: draws the dirty gumps (all of them below one drawn) */
void __thiscall Gump_DrawTree(u8 *g, s32 force) {
  if (I32(g, 0x38)) return;
  if ((DRAW_ON && I32(g, 0x40)) || force) {
    s32 x = P(g, 0x10) ? X_Left(P(g, 0x10)) : 0;
    s32 y = P(g, 0x10) ? X_Top(P(g, 0x10)) : 0;
    ((void(__thiscall *)(u8 *, s32, s32))VT(g, 4))(g, I32(g, 0x24) + x, I32(g, 0x28) + y);
    for (u8 *c = P(g, 0x18); c; c = P(c, 4)) X_DrawTree(c, 1);
  } else {
    for (u8 *c = P(g, 0x18); c; c = P(c, 4)) X_DrawTree(c, 0);
  }
}
/* 004813c0 */
s32 __thiscall Gump_ContainsPoint(u8 *g, u32 *ev) {
  s32 x = (s32)ev[1], y = (s32)ev[2];
  return I32(g, 0x24) <= x && I32(g, 0x2c) >= x && I32(g, 0x28) <= y && I32(g, 0x30) >= y;
}
/* 00481400: flags 1 always, 2 any type, 4 even hidden */
void __thiscall Gump_ReceiveEvent(u8 *g, u32 *ev, u32 flags) {
  if (!ev) FatalError((const char *)0x004a7ae0, SRC_GUMP, 0xf2);
  if (!(flags & 4) && I32(g, 0x38)) return;
  if (!(flags & 2) && !(ev[0] & (u32)I32(g, 0x20))) return;
  void(__thiscall *h)(u8 *, u32 *) = (void(__thiscall *)(u8 *, u32 *))VT(g, 8);
  if (flags & 1) { h(g, ev); return; }
  if (X_Contains(g, ev)) { h(g, ev); return; }
  if (ev[0] & 0xf01) { h(g, ev); return; }
  if ((ev[0] & 0x80) && X_AcceptsKey(g, ev)) h(g, ev);
}
/* 00481490: the event to the gump and down its tree, the position made
   relative on the way (not for keys, broadcasts and ticks) */
void __thiscall Gump_DispatchToTree(u8 *g, u32 *ev, u32 flags) {
  X_Receive(g, ev, flags);
  if (I32(g, 0x38) || I32(g, 0x3c)) return;
  if (!(ev[0] & 0x780)) { ev[1] -= (u32)I32(g, 0x24); ev[2] -= (u32)I32(g, 0x28); }
  for (u8 *c = P(g, 0x18); c; c = P(c, 4)) X_Dispatch(c, ev, flags);
  if (!(ev[0] & 0x780)) { ev[1] += (u32)I32(g, 0x24); ev[2] += (u32)I32(g, 0x28); }
}
/* 00481540: adds the keys (0 ended) to the gump's filter; none clears it */
u8 *__cdecl Gump_AddKeyFilter(u8 *g, ...) {
  __builtin_va_list ap;
  __builtin_va_start(ap, g);
#if defined(__x86_64__)
  u32 keys[64];   /* (the keys read as arguments: a 64-bit va_list is no pointer into the stack) */
  {
    int k = 0;
    do keys[k] = (u32)__builtin_va_arg(ap, s32); while (keys[k] && ++k < 63);
    keys[63] = 0;
  }
#else
  u32 *keys = (u32 *)ap;   /* (the keys in place on the stack) */
#endif
  s32 n = 0;
  if (keys[0]) while (keys[++n]) {}
  if (!n) {
    if (P(g, 0x34)) { op_delete(P(g, 0x34)); P(g, 0x34) = 0; }
    I32(g, 0x20) &= ~0x80;
    __builtin_va_end(ap);
    return g;
  }
  s32 m = 0;
  u32 *old = (u32 *)P(g, 0x34);
  if (old && old[0]) while (old[++m]) {}
  u32 *nw = (u32 *)op_new((u32)(m + n + 1) * 4);
  if (P(g, 0x34)) {
    for (s32 i = 0; i < m; i++) nw[i] = ((u32 *)P(g, 0x34))[i];
    op_delete(P(g, 0x34));
  }
  for (s32 i = 0; i <= n; i++) nw[m + i] = keys[i];
  I32(g, 0x20) |= 0x80;
  P(g, 0x34) = (u8 *)nw;
  __builtin_va_end(ap);
  return g;
}
/* 00481630 */
s32 __thiscall Gump_AcceptsKey(u8 *g, u32 *ev) {
  s32 *f = (s32 *)P(g, 0x34);
  if (!f) return 0;
  if (f[0] == -1) return 1;
  for (; *f; f++) if ((s32)ev[3] == *f) return 1;
  return 0;
}
/* 00481680 */
u8 *__thiscall Gump_FindById(u8 *g, s32 id) { return I32(g, 0xc) == id ? g : X_ListFind(g + 0x14, id); }
/* 004816a0: to the handler slot for the event's type */
s32 __thiscall Gump_HandleEvent(u8 *g, u32 *ev) {
  if (!ev) FatalError((const char *)0x004a7ae0, SRC_GUMP, 0x1ab);
  u32 o;
  switch (ev[0]) {
    case 1: o = 0xc; break;
    case 2: o = 0x10; break;
    case 4: o = 0x14; break;
    case 0x10: o = 0x18; break;
    case 0x20: o = 0x1c; break;
    case 0x40: o = 0x20; break;
    case 0x80: o = 0x28; break;
    case 0x100: o = 0x24; break;
    case 0x200: o = 0x2c; break;
    case 0x400: o = 0x30; break;
    case 0x800: o = 0x34; break;
    default: return ((s32(__cdecl *)(const char *, ...))0x004702b0)((const char *)0x004a7b2c, SRC_GUMP, 0x1dd);  /* (eax as the fatal error's) */
  }
  return ((s32(__thiscall *)(u8 *, u32 *))VT(g, o))(g, ev);
}

/* ---- events (0x20): +0 type, +4 x / state, +8 y / modifiers, +c key,
   +14 target */
/* 00482630 */
u8 *__fastcall GumpEvent_Init(u8 *e) {
  I32(e, 0) = 1;
  for (int o = 4; o <= 0x18; o += 4) I32(e, o) = 0;
  return e;
}
/* 00482650 */
u8 *__thiscall GumpEvent_Set(u8 *e, u32 t, u32 a, u32 b, u32 c, u32 d, u32 f, u32 h) {
  u32 *w = (u32 *)e;
  w[0] = t; w[1] = a; w[2] = b; w[3] = c; w[4] = d; w[5] = f; w[6] = h;
  return e;
}
/* 004826a0 */
s32 __fastcall GumpEvent_IsButton1Down(u8 *e) { return (I32(e, 0) & 0x16) ? *(u16 *)(e + 0xc) == 1 : 0; }
/* 00481850 */
void __cdecl GumpEventQueue_StaticInit(void) {
  for (int i = 0; i < 40; i++) X_EvInit((u8 *)&RING[i]);
}
/* 00481a00 */
void __thiscall GumpEventQueue_Push(u8 *d, GEv e) {
  s32 w = WR;
  RING[w] = e;
  w++;
  WR = w;
  if (w % 40 == RD) { FatalError((const char *)0x004a7c2c, SRC_DISP, 0xc2); w = WR; }
  WR = w;
  if (w == 40) WR = 0;
  X_EvDtor((u8 *)&e);
}
/* 00481a80: the next event to 4b1ee8 */
s32 __fastcall GumpEventQueue_Pop(u8 *d) {
  s32 r = RD;
  if (WR == r) return 0;
  *(GEv *)CUR = RING[r];
  r++;
  RD = r == 40 ? 0 : r;
  return 1;
}
/* 00481ad0 */
void __thiscall GumpEvent_Send(u8 *d, GEv e) {
  if (e.w[4] && e.w[5]) X_QPush(d, e);
  else FatalError((const char *)0x004a7c50, SRC_DISP, 0xed);
  X_EvDtor((u8 *)&e);
}

/* ---- the dispatcher and the gump stack */
/* 004818f0 */
u8 *__fastcall Dispatcher_ctor(u8 *d) {
  if (EVQ) FatalError((const char *)0x004a7b7c, SRC_DISP, 0x65);
  for (int i = 0; i < 5; i++) ((u32 *)STACK)[i] = 0;
  u8 *p = op_new(1);
  GLOBAL(0x004a7b68, u8 *P32) = p ? Obj4706f0_ctor(p) : 0;
  HELD[0] = 0;
  EVQ = d;
  return d;
}
/* 00481970 */
void __thiscall BaseGumpStack_Push(u8 *d, u8 *g) {
  s32 t = TOP;
  if (t < 4) { TOP = ++t; STACK[t] = g; }
  else FatalError((const char *)0x004a7bdc, SRC_DISP, 0xa3);
}
/* 004819b0: (deletes the top gump) */
void __fastcall BaseGumpStack_Pop(u8 *d) {
  s32 t = TOP;
  if (t < 0) { FatalError((const char *)0x004a7c04, SRC_DISP, 0xb5); return; }
  u8 *g = STACK[t];
  if (g) ((void(__thiscall *)(u8 *, u32))VT(g, 0))(g, 1);
  t = TOP - 1;
  TOP = t;
  STACK[t + 1] = 0;
}
/* 00481ec0: the input to events: the pointer device, the keyboard (the
   modifier keys left out; the held key's repeats; with shift, ctrl or
   alt the key + 0x200 / 0x400 / 0x800), the pointer, a broadcast when
   the pointer object asks, then a tick */
void __fastcall Dispatcher_NextEvent(u8 *d) {
  u8 e[0x20];
  s32 posted = 0;
  if ((u8)Mouse_Present()) {
    u8 *m = Mouse_State();
    for (int i = 0; i < 6; i++) e[i] = m[i];
    u8 *pt = POINTER;
    ((void(__thiscall *)(u8 *, u32, u32, u32, u32))VT(pt, 0x14))(pt, 0, *(u32 *)e, *(u32 *)(e + 2), *(u32 *)(e + 4));
  }
  if (*Input_Read470750(e)) {
    Input_TranslateQueued(d, (u8 *)0x004b19a8);
    X_QPush(d, *(GEv *)CUR);
    posted = 1;
  }
  KEY[0] = 0;
  Keyboard_Poll();
  for (u32 i = 0;; i++) {
    if (KEYQ_N <= i) break;
    KEY[0] = KEYQ[i * 3]; KEY[1] = KEYQ[i * 3 + 1]; KEY[2] = KEYQ[i * 3 + 2];
    u32 k = KEY[0];
    if (k == 0x2a || k == 0x36 || k == 0x1d || k == 0x55 || k == 0x38 || k == 0x54) continue;
    if (KEY[2] == 1 && HELD[0] == 0) { HELD[0] = KEY[0]; HELD[1] = KEY[1]; HELD[2] = KEY[2]; }
    else if (KEY[2] == 2 && HELD[0] == KEY[0]) { HELD[0] = 0; KEY[1] = HELD[1]; }
    if (KEY[1] & 0x10) KEY[0] += 0x200;
    else if (KEY[1] & 0xc) KEY[0] += 0x400;
    else if (KEY[1] & 3) KEY[0] += 0x800;
    X_QPush(d, *(GEv *)X_EvSet(e, 0x80, KEY[2], KEY[1], KEY[0], 0, 0, 0));
    posted = 1;
    X_EvDtor(e);
  }
  if ((u8)Input_PollPointer(d, (u8 *)0x004b19a8)) { X_QPush(d, *(GEv *)CUR); posted = 1; }
  if (!posted) { Input_TranslateQueued(d, (u8 *)0x004b19a8); X_QPush(d, *(GEv *)CUR); }
  if (POINTER[8]) {
    Input_TranslateQueued(d, (u8 *)0x004b19a8);
    u32 t = CUR[0];
    CUR[0] = 0x800;
    CUR[3] = t;
    X_QPush(d, *(GEv *)CUR);
  }
  X_QPush(d, *(GEv *)X_EvSet(e, 0x400, 0, 0, 0, 0, 0, 0));
  X_EvDtor(e);
}
/* 004821a0: each queued event to its gump: 100 to the target, 200 down the
   target's tree, 400 down the top gump's, the rest to the capturing gump
   (its parent's position taken off) or down the top gump's tree */
void __fastcall Dispatcher_ProcessEvents(u8 *d) {
  if (TOP == -1 || !STACK[TOP]) FatalError((const char *)0x004a7d1c, SRC_DISP, 0x22e);
  X_NextEvent(d);
  u32 *ev = CUR;
  while (X_QPop(d)) {
    if (ev[0] & 0x100) {
      if (!ev[5]) FatalError((const char *)0x004a7cdc, ev[1], ev[2], ev[3]);
      X_Receive((u8 *)ev[5], ev, RFLAGS);
    } else if (ev[0] & 0x200) {
      if (!ev[5]) FatalError((const char *)0x004a7c9c, ev[1], ev[2], ev[3]);
      X_Dispatch((u8 *)ev[5], ev, RFLAGS);
    } else if (!(ev[0] & 0x400) && CAPTURE) {
      if (!(ev[0] & 0x780) && P(CAPTURE, 0x10)) {
        ev[1] -= (u32)X_Left(P(CAPTURE, 0x10));
        ev[2] -= (u32)X_Top(P(CAPTURE, 0x10));
      }
      X_Receive(CAPTURE, ev, RFLAGS);
    } else {
      X_Dispatch(TOP == -1 ? 0 : STACK[TOP], ev, RFLAGS);
    }
  }
}
/* 00482350 */
void __thiscall Dispatcher_SetCapture(u8 *d, u8 *g) { CAPTURE = g; }
/* 00482360 */
void __fastcall Dispatcher_ReleaseCapture(u8 *d) { CAPTURE = 0; }

/* ---- the modal loop: a full-screen gump on the stack holds the modal
   gump and takes its answer (+44 where, +48 done) */
/* 00482370 */
u8 *__thiscall TightGump_ctor(u8 *t, s32 *answer) {
  X_GumpCtor(t, 0, 0, 0x100);
  *(u32 *)t = 0x0049d618;
  P(t, 0x44) = (u8 *)answer;
  u8 *scr = GLOBAL(0x0049f97c, u8 *P32);
  I32(t, 0x2c) = I32(scr, 0xc);
  I32(t, 0x30) = I32(scr, 0x10);
  I32(t, 0x24) = 0;
  I32(t, 0x28) = 0;
  I32(t, 0x48) = 0;
  return t;
}
/* 004823c0 */
u8 *__thiscall TightGump_Destroy(u8 *t, u32 flags) {
  X_GumpDtor(t);
  if (flags & 1) op_delete(t);
  return t;
}
/* 004823e0: the broadcast handler */
void __thiscall TightGump_OnBroadcast(u8 *t, u32 *ev) {
  *(s32 *)P(t, 0x44) = (s32)ev[3];
  I32(t, 0x48) = 1;
}
/* 00482400: (state: +0 the capture, +4 the current event) */
u8 *__thiscall Dispatcher_TightDispatch(u8 *st, u8 *g, s32 *answer) {
  X_EvInit(st + 4);
  if (!g) FatalError((const char *)0x004a7d58, SRC_DISP, 0x2be);
  u8 *m = op_new(0x4c);
  u8 *t = m ? X_TightCtor(m, answer) : 0;
  X_StackPush(EVQ, t);
  P(g, 0x10) = t;
  X_ListAppend(t + 0x14, g);
  P(st, 0) = CAPTURE;
  CAPTURE = 0;
  *(GEv *)(st + 4) = *(GEv *)CUR;
  X_DrawTree(g, 0);
  return st;
}
/* 004824a0 */
void __fastcall Dispatcher_EndTightDispatch(u8 *st) {
  X_StackPop(EVQ);
  CAPTURE = P(st, 0);
  *(GEv *)CUR = *(GEv *)(st + 4);
  X_EvDtor(st + 4);
}
/* 004824e0 */
void __fastcall Dispatcher_WaitTightDone(u8 *st) {
  for (;;) {
    u8 *volatile top = TOP == -1 ? 0 : STACK[TOP];
    if (*(volatile s32 *)(top + 0x48)) break;
    X_Process(EVQ);
    u8 *o = GLOBAL(0x004a7dfc, u8 *P32);
    ((void(__fastcall *)(u8 *))VT(o, 0))(o);
  }
}
/* 00482530: runs the gump modally (on its own event ring) for its answer */
s32 __cdecl Movie_GetBranchAnswer(u8 *g) {
  GEv q[40];
  s32 answer;
  u8 st[0x24];
  for (int i = 0; i < 40; i++) X_EvInit((u8 *)&q[i]);
  if (!g) FatalError((const char *)0x004a7dcc, SRC_DISP, 0x2f9);
  if (P(g, 0x10)) FatalError((const char *)0x004a7d8c, SRC_DISP, 0x2fe);
  for (int i = 0; i < 40; i++) q[i] = RING[i];
  s32 r = RD, w = WR;
  RD = 0;
  WR = 0;
  X_TightBegin(st, g, &answer);
  X_TightWait(st);
  for (int i = 0; i < 40; i++) RING[i] = q[i];
  RD = r;
  WR = w;
  X_TightEnd(st);
  for (int i = 39; i >= 0; i--) X_EvDtor((u8 *)&q[i]);
  return answer;
}

/* ---- the intrusive doubly linked list (head +4, tail +8; a node's next
   at +4, prev at +8, its vtable at +0) that the gump lists use */
/* 0049a780: node appended at the tail */
void __thiscall PtrList_Append(u8 *l, u8 *n) {
  *(u32 *)(n + 4) = 0;
  *(u32 *)(n + 8) = *(u32 *)(l + 8);
  u8 *tail = *(u8 *P32 *)(l + 8);
  if (tail) { *(u8 *P32 *)(tail + 4) = n; *(u8 *P32 *)(l + 8) = n; return; }
  *(u8 *P32 *)(l + 4) = n;
  *(u8 *P32 *)(l + 8) = n;
}
/* 0049a7b0: node unlinked (null: nothing) */
void __thiscall PtrList_Remove(u8 *l, u8 *n) {
  if (!n) return;
  u8 *prev = *(u8 *P32 *)(n + 8);
  if (prev) *(u32 *)(prev + 4) = *(u32 *)(n + 4);
  else *(u32 *)(l + 4) = *(u32 *)(n + 4);
  u8 *next = *(u8 *P32 *)(n + 4);
  if (next) { *(u8 *P32 *)(next + 8) = prev; return; }
  if (prev) { *(u32 *)(prev + 4) = 0; *(u8 *P32 *)(l + 8) = prev; return; }
  *(u32 *)(l + 4) = 0;
  *(u8 *P32 *)(l + 8) = prev;
}
/* 0049a810: every node deleted (its vtable slot 0 with 1), the list
   emptied; each node's next is read before its deletion */
void __fastcall PtrList_DeleteAll(u8 *l) {
  if (*(u32 *)(l + 4)) {
    u8 *n;
    do {
      n = *(u8 *P32 *)(l + 4);
      u8 *next = *(u8 *P32 *)(n + 4);
      if (n) NAT(**(void(__thiscall *P32 *P32 *)(u8 *, u32))n)(n, 1);
      *(u8 *P32 *)(l + 4) = next;
    } while (*(u32 *)(l + 4));
  }
  *(u32 *)(l + 8) = 0;
  *(u32 *)(l + 4) = 0;
}

const Hook ptrlist_hooks[] = {
  {0x0049a780, (void *)PtrList_Append, "PtrList_Append"},
  {0x0049a7b0, (void *)PtrList_Remove, "PtrList_Remove"},
  {0x0049a810, (void *)PtrList_DeleteAll, "PtrList_DeleteAll"},
  {0}
};
const Hook gumpcore_hooks[] = {
  {0x00481040, (void *)GumpList_ctor, "GumpList_ctor"},
  {0x00481060, (void *)GumpListBase_DeletingDtor, "GumpListBase_DeletingDtor"},
  {0x00481090, (void *)GumpList_DeletingDtor, "GumpList_DeletingDtor"},
  {0x004810b0, (void *)GumpList_dtor, "GumpList_dtor"},
  {0x004810d0, (void *)GumpList_Append, "GumpList_Append"},
  {0x004810e0, (void *)GumpList_Remove, "GumpList_Remove"},
  {0x00481140, (void *)GumpList_FindById, "GumpList_FindById"},
  {0x004811b0, (void *)Gump_ctor, "Gump_ctor"},
  {0x00481210, (void *)GumpBase_DeletingDtor, "GumpBase_DeletingDtor"},
  {0x00481230, (void *)Gump_Draw, "Gump_Draw"},
  {0x00481240, (void *)Gump_Destroy, "Gump_Destroy"},
  {0x00481260, (void *)Gump_dtor, "Gump_dtor"},
  {0x004812a0, (void *)Gump_ScreenLeft, "Gump_ScreenLeft"},
  {0x004812c0, (void *)Gump_ScreenTop, "Gump_ScreenTop"},
  {0x004812e0, (void *)Gump_DrawTree, "Gump_DrawTree"},
  {0x004813c0, (void *)Gump_ContainsPoint, "Gump_ContainsPoint"},
  {0x00481400, (void *)Gump_ReceiveEvent, "Gump_ReceiveEvent"},
  {0x00481490, (void *)Gump_DispatchToTree, "Gump_DispatchToTree"},
  {0x00481540, (void *)Gump_AddKeyFilter, "Gump_AddKeyFilter"},
  {0x00481630, (void *)Gump_AcceptsKey, "Gump_AcceptsKey"},
  {0x00481680, (void *)Gump_FindById, "Gump_FindById"},
  {0x004816a0, (void *)Gump_HandleEvent, "Gump_HandleEvent"},
  {0x00481850, (void *)GumpEventQueue_StaticInit, "GumpEventQueue_StaticInit"},
  {0x004818f0, (void *)Dispatcher_ctor, "Dispatcher_ctor"},
  {0x00481970, (void *)BaseGumpStack_Push, "BaseGumpStack_Push"},
  {0x004819b0, (void *)BaseGumpStack_Pop, "BaseGumpStack_Pop"},
  {0x00481a00, (void *)GumpEventQueue_Push, "GumpEventQueue_Push"},
  {0x00481a80, (void *)GumpEventQueue_Pop, "GumpEventQueue_Pop"},
  {0x00481ad0, (void *)GumpEvent_Send, "GumpEvent_Send"},
  {0x00481ec0, (void *)Dispatcher_NextEvent, "Dispatcher_NextEvent"},
  {0x004821a0, (void *)Dispatcher_ProcessEvents, "Dispatcher_ProcessEvents"},
  {0x00482350, (void *)Dispatcher_SetCapture, "Dispatcher_SetCapture"},
  {0x00482360, (void *)Dispatcher_ReleaseCapture, "Dispatcher_ReleaseCapture"},
  {0x00482370, (void *)TightGump_ctor, "TightGump_ctor"},
  {0x004823c0, (void *)TightGump_Destroy, "TightGump_Destroy"},
  {0x004823e0, (void *)TightGump_OnBroadcast, "TightGump_OnBroadcast"},
  {0x00482400, (void *)Dispatcher_TightDispatch, "Dispatcher_TightDispatch"},
  {0x004824a0, (void *)Dispatcher_EndTightDispatch, "Dispatcher_EndTightDispatch"},
  {0x004824e0, (void *)Dispatcher_WaitTightDone, "Dispatcher_WaitTightDone"},
  {0x00482530, (void *)Movie_GetBranchAnswer, "Movie_GetBranchAnswer"},
  {0x00482630, (void *)GumpEvent_Init, "GumpEvent_Init"},
  {0x00482650, (void *)GumpEvent_Set, "GumpEvent_Set"},
  {0x004826a0, (void *)GumpEvent_IsButton1Down, "GumpEvent_IsButton1Down"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
enum { GC_NG = 8, GC_GSZ = 0x60 };
static u32 g_gc_seed, g_gc_fold, g_gc_npool, g_gc_qpops;
static u8 g_gc_g[GC_NG][GC_GSZ], g_gc_pool[8][0x60], g_gc_st[0x40], g_gc_disp[0x20], g_gc_ptr[0x20], g_gc_tick[8];
static u32 g_gc_ev[8], g_gc_keys[4][6], g_gc_vt[16], g_gc_pvt[8], g_gc_tvt[2];
static s32 g_gc_answer;
static u8 g_gc_save[0xa60], g_gc_save2[0x40];
static u32 g_gc_save3[3];
static u32 gc_rand(void) { g_gc_seed = g_gc_seed * 1103515245u + 12345u; return g_gc_seed >> 8; }
static s32 gc_r(s32 lo, s32 hi) { return lo + (s32)(gc_rand() % (u32)(hi - lo + 1)); }
static u32 gc_word(void) { return ((gc_rand() << 8) ^ gc_rand()) | 0x10000000u; }
static u32 gc_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gc_mix(u32 v) { g_gc_fold = g_gc_fold * 31 + v; }
static u8 *gc_gump(void) { return g_gc_g[gc_r(0, GC_NG - 1)]; }
static u8 *gc_gump0(void) { return gc_rand() % 5 ? gc_gump() : 0; }
static u32 gc_type(void) {
  static const u32 t[] = {1, 2, 4, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x780, 3, 0x180, 0x1000, 0x1080, 1, 0x80, 0x10};
  return gc_rand() % 9 ? t[gc_rand() % (sizeof t / sizeof t[0])] : gc_word();
}
static void gc_event(u32 *e) {
  e[0] = gc_type(); e[1] = (u32)gc_r(-20, 340); e[2] = (u32)gc_r(-20, 220); e[3] = gc_rand() & 1 ? (u32)gc_r(0, 6) : gc_rand() & 1 ? gc_word() : (gc_word() & 0xffff0000u) | (u32)gc_r(0, 2);
  e[4] = gc_rand() & 3 ? gc_word() : 0; e[5] = gc_rand() & 3 ? (u32)gc_gump() : 0; e[6] = gc_word(); e[7] = gc_word();
}
static s32 gc_fatal(u32 ecx, const u32 *a) {
  gc_mix(a[0] + 3 * a[1] + 5 * a[2]);
  if (a[0] == 0x004a7cdc || a[0] == 0x004a7c9c) gc_mix(a[3]);
  return (s32)gc_word();
}
static s32 gc_alloc(u32 ecx, const u32 *a) { gc_mix(a[0]); return a[0] != 0x4c || gc_rand() % 9 ? (s32)g_gc_pool[g_gc_npool++ % 8] : 0; }
static s32 gc_fold1(u32 ecx, const u32 *a) { gc_mix(gc_canon(a[0])); return (s32)gc_word(); }
static s32 gc_fold0t(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx)); return (s32)gc_word(); }
static s32 gc_fold1t(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * gc_canon(a[0])); return (s32)gc_word(); }
static s32 gc_fold2t(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * gc_canon(a[0]) + 5 * a[1]); return (s32)gc_word(); }
static s32 gc_this(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * a[0] + 5 * a[1] + 7 * a[2]); return (s32)ecx; }
static s32 gc_this0(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx)); return (s32)ecx; }
static s32 gc_this1(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * gc_canon(a[0])); return (s32)ecx; }
static s32 gc_bool(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx)); return gc_rand() & 1 ? (s32)gc_word() : (s32)(gc_word() & ~0xffu); }
static s32 gc_bool32(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * gc_canon(a[0])); return gc_rand() & 1 ? (s32)gc_word() : 0; }
static s32 gc_mouse(u32 ecx, const u32 *a) {   /* the mouse state: 6 bytes */
  for (int i = 0; i < 6; i++) g_gc_pool[7][i] = (u8)gc_rand();
  return (s32)g_gc_pool[7];
}
static s32 gc_read(u32 ecx, const u32 *a) { gc_mix(gc_canon(a[0])); *(u32 *)g_gc_pool[6] = gc_rand() & 1 ? 0 : gc_word(); return (s32)g_gc_pool[6]; }
static s32 gc_keys(u32 ecx, const u32 *a) {   /* Keyboard_Poll: a queue of keys */
  static const u32 k[] = {0x2a, 0x36, 0x1d, 0x55, 0x38, 0x54, 0x10, 0x1c, 0x01};
  u32 n = (u32)gc_r(0, 6);
  KEYQ_N = n;
  for (u32 i = 0; i < n; i++) {
    KEYQ[i * 3] = gc_rand() & 1 ? k[gc_rand() % 9] : (u32)gc_r(0, 0x80);
    KEYQ[i * 3 + 1] = gc_rand() & 1 ? 0 : gc_rand() & 0x1f;
    KEYQ[i * 3 + 2] = (u32)gc_r(0, 3);
  }
  if (gc_rand() & 1) HELD[0] = KEYQ[0];
  return 0;
}
static s32 gc_translate(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * a[0]); gc_event(CUR); return (s32)gc_word(); }
static s32 gc_poll(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * a[0]); gc_event(CUR); return gc_rand() & 1 ? (s32)gc_word() : (s32)(gc_word() & ~0xffu); }
static s32 gc_qpush(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * a[6]); return (s32)gc_word(); }
static s32 gc_qpop(u32 ecx, const u32 *a) {
  gc_mix(gc_canon(ecx));
  if (g_gc_qpops++ >= 6 || !(gc_rand() % 5)) return 0;
  gc_event(CUR);
  if (gc_rand() & 1) CAPTURE = gc_gump0();
  return 1;
}
static s32 gc_process(u32 ecx, const u32 *a) {   /* ProcessEvents: the modal gump may finish */
  gc_mix(gc_canon(ecx));
  if (TOP >= 0 && STACK[TOP] && !(gc_rand() % 3)) I32(STACK[TOP], 0x48) = (s32)gc_word();
  if (g_gc_qpops++ > 8 && TOP >= 0 && STACK[TOP]) I32(STACK[TOP], 0x48) = 1;
  return 0;
}
static s32 gc_wait(u32 ecx, const u32 *a) {   /* the modal wait: events come and go */
  gc_mix(gc_canon(ecx));
  for (int i = 0; i < 40; i++) if (gc_rand() & 1) RING[i].w[gc_rand() & 7] = gc_word();
  RD = gc_r(0, 39); WR = gc_r(0, 39);
  return 0;
}
static s32 gc_tbegin(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * a[0]); *(s32 *)a[1] = (s32)gc_word(); return (s32)ecx; }
static s32 gc_vfn(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * gc_canon(a[0])); return (s32)gc_word(); }
static s32 gc_vfn2(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * a[0] + 5 * a[1]); return (s32)gc_word(); }
static s32 gc_vptr(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + a[0] + 3 * a[1] + 5 * a[2] + 7 * (a[3] & 0xffff)); return 0; }

static void gc_link(u8 *l, u8 *g) {
  u8 *t = P(l, 8);
  P(g, 4) = 0; P(g, 8) = t;
  if (t) P(t, 4) = g; else P(l, 4) = g;
  P(l, 8) = g;
}
static void gc_setup(void) {
  for (int i = 0; i < GC_NG; i++) {
    u8 *g = g_gc_g[i];
    for (int o = 0; o < GC_GSZ; o += 4) I32(g, o) = (s32)gc_word();
    *(u32 *P32 *)g = g_gc_vt;
    P(g, 4) = 0; P(g, 8) = 0; P(g, 0x10) = 0; P(g, 0x18) = 0; P(g, 0x1c) = 0;
    I32(g, 0xc) = gc_r(0, 9);
    I32(g, 0x20) = gc_rand() & 1 ? (s32)gc_type() : gc_rand() & 1 ? (s32)gc_word() : 0x1000 | (s32)(gc_rand() & 0x7f0);
    I32(g, 0x24) = gc_r(-10, 200); I32(g, 0x28) = gc_r(-10, 150);
    I32(g, 0x2c) = I32(g, 0x24) + gc_r(-5, 160); I32(g, 0x30) = I32(g, 0x28) + gc_r(-5, 100);
    P(g, 0x34) = gc_rand() & 1 ? (u8 *)g_gc_keys[gc_r(0, 3)] : 0;
    I32(g, 0x38) = !(gc_rand() % 5); I32(g, 0x3c) = !(gc_rand() % 6); I32(g, 0x40) = gc_rand() & 1;
    P(g, 0x44) = (u8 *)&g_gc_answer; I32(g, 0x48) = gc_rand() % 4 ? 0 : (s32)gc_word();
  }
  for (int i = 1; i < GC_NG; i++)
    if (gc_rand() % 4) { int j = gc_r(0, i - 1); P(g_gc_g[i], 0x10) = g_gc_g[j]; gc_link(g_gc_g[j] + 0x14, g_gc_g[i]); }
  for (int k = 0; k < 4; k++) {
    int n = gc_r(0, 5);
    for (int i = 0; i < 6; i++) g_gc_keys[k][i] = i < n ? (u32)gc_r(0, 6) : 0;
    for (int i = 0; i < n; i++) if (!g_gc_keys[k][i]) g_gc_keys[k][i] = 7;
    if (!(gc_rand() % 5)) g_gc_keys[k][0] = gc_rand() & 1 ? 0xffffffffu : 0xfffffffeu;
  }
  for (int k = 0; k < 8; k++) for (int i = 0; i < 0x60; i += 4) *(u32 *)(g_gc_pool[k] + i) = gc_word();
  for (u32 i = 0; i < sizeof g_gc_st; i += 4) *(u32 *)(g_gc_st + i) = gc_word();
  for (u32 i = 0x4b19a8; i < 0x4b2400; i += 4) *(u32 *)i = gc_rand() & 1 ? (u32)gc_r(0, 0x40) : gc_word();
  for (int i = 0; i < 40; i++) RING[i].w[0] = gc_type();
  POINTER = g_gc_ptr; *(u32 *P32 *)g_gc_ptr = g_gc_pvt; g_gc_ptr[8] = (u8)(gc_rand() % 3 ? 0 : gc_r(1, 255));
  GLOBAL(0x004a7dfc, u8 *P32) = g_gc_tick; *(u32 *P32 *)g_gc_tick = g_gc_tvt;
  EVQ = gc_rand() % 4 ? g_gc_disp : 0;
  TOP = gc_r(-1, 5);
  for (int i = 0; i < 6; i++) STACK[i] = gc_gump0();
  RD = gc_r(0, 39); WR = gc_rand() & 3 ? gc_r(0, 39) : (gc_rand() & 1 ? RD : (RD + 39) % 40);
  CAPTURE = gc_rand() & 1 ? gc_gump0() : 0;
  RFLAGS = (u32)gc_r(0, 7); DRAW_ON = gc_rand() & 1;
  KEYQ_N = 0;
  GLOBAL(0x004a7b68, u32) = gc_word();
  gc_event(g_gc_ev);
  g_gc_answer = (s32)gc_word();
  g_gc_npool = 0; g_gc_qpops = 0;
}
static u32 gc_state(void) {
  u32 h = 0;
  for (int i = 0; i < GC_NG; i++) for (int o = 0; o < GC_GSZ; o += 4) h = h * 31 + (u32)I32(g_gc_g[i], o);
  for (int k = 0; k < 8; k++) for (int i = 0; i < 0x60; i += 4) h = h * 31 + *(u32 *)(g_gc_pool[k] + i);
  for (u32 i = 0; i < sizeof g_gc_st; i += 4) h = h * 31 + *(u32 *)(g_gc_st + i);
  for (u32 i = 0x4b19a4; i < 0x4b2400; i += 4) h = h * 31 + *(u32 *)i;
  for (u32 i = 0x4a7b48; i < 0x4a7b80; i += 4) h = h * 31 + *(u32 *)i;
  for (int i = 0; i < 8; i++) h = h * 31 + g_gc_ev[i];
  return h * 31 + (u32)g_gc_answer + KEYQ_N;
}
static int gc_void(u32 x) {
  static const u32 v[] = {0x4810b0, 0x4810d0, 0x481230, 0x481260, 0x4812e0, 0x481400, 0x481490, 0x481850, 0x481970, 0x4819b0,
                          0x481a00, 0x481ad0, 0x481ec0, 0x4821a0, 0x482350, 0x482360, 0x4823e0, 0x4824a0, 0x4824e0};
  for (u32 i = 0; i < sizeof v / sizeof v[0]; i++) if (v[i] == x) return 1;
  return 0;
}
/* a fastcall with the stack below filled first (NextEvent passes bytes it never set) */
static u32 gc_call_filled(void *fn, u8 *arg) {
  u32 r;
  __asm__ volatile("leal -4(%%esp), %%edx\n\tleal -0x1000(%%esp), %%ecx\n1:\n\tmovl $0xcccccccc, (%%edx)\n\tsubl $4, %%edx\n\tcmpl %%ecx, %%edx\n\tjae 1b\n\t"
                   "movl %%esi, %%ecx\n\tcalll *%%ebx" : "=a"(r) : "b"(fn), "S"(arg) : "ecx", "edx", "memory", "cc");
  return r;
}
static int t_gumpcore(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gc_fatal}, {0x00491080, 1, 0, 1, 0, 0, gc_alloc}, {0x00490810, 1, 0, 1, 0, 0, gc_fold1},
    {0x0049a780, 1, 1, 0, 0, 0, gc_fold1t}, {0x0049a7b0, 1, 1, 0, 0, 0, gc_fold1t}, {0x0049a810, 0, 1, 0, 0, 0, gc_fold0t},
    {0x004706f0, 0, 1, 0, 0, 0, gc_fold0t}, {0x004709d0, 0, 0, 1, 0, 0, gc_bool}, {0x004833f0, 0, 0, 1, 0, 0, gc_mouse},
    {0x00470750, 1, 0, 1, 0, 0, gc_read}, {0x00481b30, 1, 1, 0, 0, 0, gc_translate}, {0x00481c00, 1, 1, 0, 0, 0, gc_poll},
    {0x00482920, 0, 0, 1, 0, 0, gc_keys},
    {0x00481040, 0, 1, 0, 0, 0, gc_this0}, {0x004810b0, 0, 1, 0, 0, 0, gc_fold0t}, {0x004810d0, 1, 1, 0, 0, 0, gc_fold1t},
    {0x004810e0, 1, 1, 0, 0, 0, gc_fold1t}, {0x00481140, 1, 1, 0, 0, 0, gc_fold1t}, {0x004811b0, 3, 1, 0, 0, 0, gc_this},
    {0x00481260, 0, 1, 0, 0, 0, gc_fold0t}, {0x004812a0, 0, 1, 0, 0, 0, gc_fold0t}, {0x004812c0, 0, 1, 0, 0, 0, gc_fold0t},
    {0x004812e0, 1, 1, 0, 0, 0, gc_fold1t}, {0x004813c0, 1, 1, 0, 0, 0, gc_bool32}, {0x00481400, 2, 1, 0, 0, 0, gc_fold2t},
    {0x00481490, 2, 1, 0, 0, 0, gc_fold2t}, {0x00481630, 1, 1, 0, 0, 0, gc_bool32}, {0x00481970, 1, 1, 0, 0, 0, gc_fold1t},
    {0x004819b0, 0, 1, 0, 0, 0, gc_fold0t}, {0x00481a00, 8, 1, 0, 0, 0, gc_qpush}, {0x00481a80, 0, 1, 0, 0, 0, gc_qpop},
    {0x00481ec0, 0, 1, 0, 0, 0, gc_fold0t}, {0x004821a0, 0, 1, 0, 0, 0, gc_process}, {0x00482370, 1, 1, 0, 0, 0, gc_this1},
    {0x00482400, 2, 1, 0, 0, 0, gc_tbegin}, {0x004824a0, 0, 1, 0, 0, 0, gc_fold0t}, {0x004824e0, 0, 1, 0, 0, 0, gc_wait},
    {0x00482630, 0, 1, 0, 0, 0, gc_this0}, {0x00482650, 7, 1, 0, 0, 0, gc_this},
    /* the vtable slots, then the pointer's and the ticker's */
    {0, 1, 1, 0, 0, 0, gc_vfn}, {0, 2, 1, 0, 0, 0, gc_vfn2}, {0, 1, 1, 0, 0, 0, gc_vfn}, {0, 1, 1, 0, 0, 0, gc_vfn},
    {0, 1, 1, 0, 0, 0, gc_vfn}, {0, 1, 1, 0, 0, 0, gc_vfn}, {0, 1, 1, 0, 0, 0, gc_vfn}, {0, 1, 1, 0, 0, 0, gc_vfn},
    {0, 1, 1, 0, 0, 0, gc_vfn}, {0, 1, 1, 0, 0, 0, gc_vfn}, {0, 1, 1, 0, 0, 0, gc_vfn}, {0, 1, 1, 0, 0, 0, gc_vfn},
    {0, 1, 1, 0, 0, 0, gc_vfn}, {0, 1, 1, 0, 0, 0, gc_vfn}, {0, 4, 1, 0, 0, 0, gc_vptr}, {0, 0, 1, 0, 0, 0, gc_fold0t},
  };
  enum { ND = sizeof defs / sizeof defs[0], NV = ND - 16, NH = sizeof gumpcore_hooks / sizeof gumpcore_hooks[0] - 1 };
  static TraceDef wd[ND];
  for (int i = 0; i < 14; i++) g_gc_vt[i] = (u32)g_trace_thunks[NV + i];
  g_gc_pvt[5] = (u32)g_trace_thunks[NV + 14];
  g_gc_tvt[0] = (u32)g_trace_thunks[NV + 15];
  for (u32 i = 0; i < sizeof g_gc_save; i += 4) *(u32 *)(g_gc_save + i) = *(u32 *)(0x4b19a0 + i);
  for (u32 i = 0; i < sizeof g_gc_save2; i += 4) *(u32 *)(g_gc_save2 + i) = *(u32 *)(0x4a7b48 + i);
  g_gc_save3[0] = KEYQ_N; g_gc_save3[1] = GLOBAL(0x004a7dfc, u32);
  int bad = 0;
  for (int it = 0; it < 17600; it++) {
    const Hook *hk = &gumpcore_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gc_seed = seed; g_gc_fold = 0;
      gc_setup();
      u8 *g = gc_gump(), *g2 = gc_gump0();
      u32 a0 = (u32)gc_r(0, 9), a1 = (u32)gc_r(0, 3);
      u32 *ev = g_gc_ev;
      GEv e; for (int i = 0; i < 8; i++) e.w[i] = gc_word();
      if (!(gc_rand() & 3)) e.w[4] = 0;
      if (!(gc_rand() & 3)) e.w[5] = 0;
      u32 k[5]; for (int i = 0; i < 5; i++) k[i] = gc_rand() % 4 ? (u32)gc_r(1, 7) : 0;
      if ((x == 0x004813c0 || x == 0x00481400) && gc_rand() % 3) {
        ev[1] = (u32)I32(g, gc_rand() & 1 ? 0x24 : 0x2c) + (u32)gc_r(-1, 1);
        ev[2] = (u32)I32(g, gc_rand() & 1 ? 0x28 : 0x30) + (u32)gc_r(-1, 1);
      }
      if (x == 0x004824e0 && TOP == -1) TOP = 0;
      if (x == 0x004824e0 && !STACK[TOP]) STACK[TOP] = g;
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00481040: case 0x004810b0: r = ((u32(__fastcall *)(u8 *))fn)(g + 0x14); break;
        case 0x00481060: case 0x00481090: r = ((u32(__thiscall *)(u8 *, u32))fn)(g + 0x14, a1); break;
        case 0x004810d0: case 0x004810e0: r = ((u32(__thiscall *)(u8 *, u8 *))fn)(g + 0x14, gc_rand() & 1 ? g2 : P(g, 0x18)); break;
        case 0x00481140: r = ((u32(__thiscall *)(u8 *, u32))fn)(g + 0x14, a0); break;
        case 0x004811b0: r = ((u32(__thiscall *)(u8 *, u32, u8 *, u32))fn)(g, a0, g2, gc_word()); break;
        case 0x00481210: case 0x00481240: case 0x004823c0: case 0x00481680: case 0x004812e0:
          r = ((u32(__thiscall *)(u8 *, u32))fn)(g, x == 0x00481680 ? a0 : a1); break;
        case 0x00481230: r = ((u32(__thiscall *)(u8 *, u32, u32))fn)(g, a0, a1); break;
        case 0x00481260: case 0x004812a0: case 0x004812c0: r = ((u32(__fastcall *)(u8 *))fn)(g); break;
        case 0x004813c0: case 0x00481630: case 0x004816a0: case 0x004823e0: r = ((u32(__thiscall *)(u8 *, u32 *))fn)(g, ev); break;
        case 0x00481400: case 0x00481490: r = ((u32(__thiscall *)(u8 *, u32 *, u32))fn)(g, ev, (u32)gc_r(0, 7)); break;
        case 0x00481540: r = ((u32(__cdecl *)(u8 *, u32, u32, u32, u32, u32, u32))fn)(g, k[0], k[1], k[2], k[3], k[4], 0); break;
        case 0x00481850: ((void(__cdecl *)(void))fn)(); break;
        case 0x00482350: case 0x00481970: r = ((u32(__thiscall *)(u8 *, u8 *))fn)(g_gc_disp, g2); break;
        case 0x00481a00: case 0x00481ad0: ((void(__thiscall *)(u8 *, GEv))fn)(g_gc_disp, e); break;
        case 0x00481ec0: r = gc_call_filled(fn, g_gc_disp); break;
        case 0x004818f0: case 0x004819b0: case 0x00481a80: case 0x004821a0: case 0x00482360:
          r = ((u32(__fastcall *)(u8 *))fn)(g_gc_disp); break;
        case 0x00482370: r = ((u32(__thiscall *)(u8 *, s32 *))fn)(g, &g_gc_answer); break;
        case 0x00482400: r = ((u32(__thiscall *)(u8 *, u8 *, s32 *))fn)(g_gc_st, g, &g_gc_answer); break;
        case 0x004824a0: case 0x004824e0: r = ((u32(__fastcall *)(u8 *))fn)(g_gc_st); break;
        case 0x00482530: r = ((u32(__cdecl *)(u8 *))fn)(g); break;
        case 0x00482630: case 0x004826a0: r = ((u32(__fastcall *)(u8 *))fn)((u8 *)ev); break;
        case 0x00482650: r = ((u32(__thiscall *)(u8 *, u32, u32, u32, u32, u32, u32, u32))fn)((u8 *)ev, a0, a1, gc_word(), 4, 5, 6, 7); break;
        default: log_fmt("  gump core: no call for %x\n", x); bad++; break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gc_state(); rv[s] = r; fo[s] = g_gc_fold;
    }
    if (gc_void(x)) rv[0] = rv[1] = 0;
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (u32 i = 0; i < sizeof g_gc_save; i += 4) *(u32 *)(0x4b19a0 + i) = *(u32 *)(g_gc_save + i);
  for (u32 i = 0; i < sizeof g_gc_save2; i += 4) *(u32 *)(0x4a7b48 + i) = *(u32 *)(g_gc_save2 + i);
  KEYQ_N = g_gc_save3[0]; GLOBAL(0x004a7dfc, u32) = g_gc_save3[1];
  return bad;
}
/* the list functions on random lists of nodes in a buffer (both sides
   from the same bytes): appends, removes of members, of null and of a
   detached node, and the delete-all (slot 0 a trace thunk) */
static u8 g_pl[2][0x400];
static s32 pl_del(u32 ecx, const u32 *a) { *(u32 *)(ecx + 12) ^= 0x5a5a; return 0; }
static int t_ptrlist(void) {
  static const TraceDef defs[] = {{0, 1, 1, 0, 0, 0, pl_del}};
  int bad = 0;
  for (int it = 0; it < 300; it++) {
    u32 seed = rng_next(), h[2];
    for (int s = 0; s < 2; s++) {
      u32 r = seed;
#define PR() (r = r * 1103515245u + 12345u, r >> 16)
      u8 *b = g_pl[0];   /* (both sides in one buffer: the trace logs node addresses) */
      for (u32 i = 0; i < sizeof g_pl[0]; i++) b[i] = (u8)(i * 7);
      u8 *l = b;   /* the list: 16 bytes at 0; nodes of 16 at 16.. */
      *(u32 *)(l + 4) = 0; *(u32 *)(l + 8) = 0;
      trace_begin(defs, 1);
      for (int k = 1; k < 40; k++) *(void *P32 *)(b + 16 * k) = &g_trace_thunks[0];   /* (a vtable: its slot 0 the thunk) */
      u8 in[40] = {0};   /* (members: a node appended twice would make a cycle) */
      int steps = 1 + PR() % 40;
      for (int k = 0; k < steps; k++) {
        u32 op = PR() % 8;
        u32 ni = 1 + PR() % 39;
        u8 *n = b + 16 * ni;
        if (op < 4) { if (!in[ni]) { in[ni] = 1; ((void(__thiscall *)(u8 *, u8 *))(s ? (void *)PtrList_Append : (void *)0x0049a780))(l, n); } }
        else if (op < 7) {
          u8 *m = *(u8 *P32 *)(l + 4);   /* a member (null when it is empty) */
          for (u32 j = PR() % 4; j && m && *(u8 *P32 *)(m + 4); j--) m = *(u8 *P32 *)(m + 4);
          if (op == 6 && !(PR() & 3)) m = 0;
          if (m) in[(m - b) / 16] = 0;
          ((void(__thiscall *)(u8 *, u8 *))(s ? (void *)PtrList_Remove : (void *)0x0049a7b0))(l, m);
        } else if (!(PR() & 3)) { for (int j = 0; j < 40; j++) in[j] = 0; ((void(__fastcall *)(u8 *))(s ? (void *)PtrList_DeleteAll : (void *)0x0049a810))(l); }
      }
      if (PR() & 1) ((void(__fastcall *)(u8 *))(s ? (void *)PtrList_DeleteAll : (void *)0x0049a810))(l);
      trace_end();
      h[s] = trace_hash();
      if (!s) for (u32 i = 0; i < sizeof g_pl[0]; i++) g_pl[1][i] = g_pl[0][i];
#undef PR
    }
    int d = h[0] != h[1];
    for (u32 i = 0; i < sizeof g_pl[0] && !d; i++) d = g_pl[0][i] != g_pl[1][i];
    if (d && bad < 6) log_fmt("  ptr list seed %x: calls %x/%x\n", seed, h[0], h[1]);
    bad += d;
  }
  return bad;
}
const Test gumpcore_tests[] = {{"gump core", t_gumpcore}, {"ptr list", t_ptrlist}, {0}};
#else
const Test gumpcore_tests[] = {{0}};
#endif
