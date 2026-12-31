/* AI capital-ship control: answers the player's radio, calls for help,
   turns on whoever keeps hitting it, keeps clear of other capital ships,
   follows its mission order and sounds the proximity alarm near the
   player. Ported from the assembly.

   CapitalControl (0x6d0 bytes, a ShipControl): +4 ship, +8 factory, +0xc
   comm, +0x5e0 variant count, +0x60c message, +0x640 active maneuver,
   +0x654 target, +0x658 last attacker (+0x6b4 hits), +0x65c FlyTo, +0x660
   Id0C, +0x670 decision routines, +0x698 attack / +0x69c leader / +0x6a0
   guard objects, +0x6a4 order point, +0x6b0 order, +0x6b8 input, +0x6bc /
   +0x6c0 alarm playing / channel, +0x6c4 last said (+0x6c8 line), +0x6cc
   clock. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define B(a) GLOBAL(a, u8)
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define crt_printf ORIG(0x00491000, int(__cdecl *)(const char *, ...))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define g_ErrorMsg ((char *)0x004aa2a8)
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_dtor ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define ObjectList_Count ORIG(0x004868a0, s32(__fastcall *)(u8 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define g_Objects ((u8 *)0x004b2540)
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Maneuver_ctor_ ORIG(0x0043b290, u8 *(__thiscall *)(u8 *, u8 *))
#define ShipControl_dtor_ ORIG(0x00460910, void(__fastcall *)(u8 *))
#define ShipInput_Clear_ ORIG(0x00410440, void(__fastcall *)(u8 *))
#define Iff_Find ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_ReadByte ORIG(0x00483e30, u8(__fastcall *)(u8 *))
#define Comms_Deliver ORIG(0x00431f00, u8(__cdecl *)(u8 *))
#define Comms_Queue ORIG(0x00431c70, void(__cdecl *)(u8 *, u8 *, s32))
#define Mission_RunSceneEnd ORIG(0x00452e50, u8(__fastcall *)(u8 *))
#define Mission_RunSceneEndProgram ORIG(0x00452e80, u8(__fastcall *)(u8 *))
#define g_Sounds ((u8 *)0x004a9580)
#define SoundBank_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, u32, s32, s32, s32))
#define Sound_StopChannel ORIG(0x004390c0, void(__thiscall *)(u8 *, u32, s32))
#define Sound_IsPlaying ORIG(0x004391b0, u8(__thiscall *)(u8 *, u32))
#define Sound_SetChannelVolume ORIG(0x004392d0, void(__thiscall *)(u8 *, s32, s32))
#define CC_dtor ORIG(0x0042ada0, void(__fastcall *)(u8 *))
#define CC_Say ORIG(0x0042a820, void(__thiscall *)(u8 *, u8 *, s32, u8))
#define CC_HandleMessage ORIG(0x0042a620, void(__fastcall *)(u8 *))
#define CC_CallForHelp ORIG(0x0042a790, void(__fastcall *)(u8 *))
#define CC_ScanNearby ORIG(0x0042b230, u8(__fastcall *)(u8 *))
#define CC_ReactToAttacker ORIG(0x0042acd0, u8(__fastcall *)(u8 *))
#define CC_ResetState ORIG(0x0042aa20, void(__fastcall *)(u8 *))
#define CC_GetDecisionFunc ORIG(0x0042af80, void *(__thiscall *)(u8 *, s32))
#define CC_Attack ORIG(0x0042b120, u8(__fastcall *)(u8 *))
#define CC_StayNearGuard ORIG(0x0042b170, u8(__fastcall *)(u8 *))
#define CC_MoveAwayFrom ORIG(0x0042b390, u8(__thiscall *)(u8 *, u8 *))
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define KIND_CAPITAL 0xbeef0003u
#define VT_CAPCONTROL 0x0049c1a8
#define SHIP(c) PTR(c, 4)
#define SND_ALARM 0xdeaf0011u

static void begin(u8 *m, u8 *o, s32 t) { ((void(__thiscall *)(u8 *, u8 *, s32))VT(m)[1])(m, o, t); }
static void update(u8 *m) { ((void(__thiscall *)(u8 *))VT(m)[2])(m); }
static void del(u8 *x) { ((void(__thiscall *)(u8 *, u32))VT(x)[0])(x, 1); }
static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
static s32 since_said(u8 *c) { return (I32(c, 0x6cc) >> 8) - I32(c, 0x6c4); }
/* hull left as a percentage << 8 (capital damage +0x24 of +0x20) */
static s32 hull_pct(u8 *s) { u8 *d = PTR(s, 0xa4); return (s32)((u32)((s32)((u32)I32(d, 0x24) << 8) / I32(d, 0x20)) * 100u); }
static void fly_to(u8 *c, const s32 *p, s32 t) {
  cp3((s32 *)(PTR(c, 0x65c) + 0xc), p);
  begin(PTR(c, 0x65c), 0, t);
}

u8 *__thiscall CapitalControl_DeletingDtor(u8 *c, u8 flags) {                                       /* 0042a600 */
  CC_dtor(c);
  if (flags & 1) op_delete(c);
  return c;
}
/* 0042a620: the player's radio: status, the end-of-scene call, ... */
void __fastcall CapitalControl_HandleMessage(u8 *c) {
  u8 *msg = 0;
  if (U8(c, 0x74) && Comms_Deliver(c + 0xc)) msg = c + 0x60c;
  if (!msg) return;
  u8 *from = PTR(PTR(msg, 8), 0x5a8);
  if (!from || g_Player != from) return;
  s32 reply = -1;
  switch (I32(msg, 0xc)) {
    case 0x64: {
      reply = 5;
      s32 v = hull_pct(SHIP(c));
      if (v <= 0x1900) reply = 2;
      else if (v <= 0x3200) reply = 3;
      else if (v <= 0x4b00) reply = 4;
      break;
    }
    case 0x66:     /* request landing: ends the scene when allowed */
      reply = 0;
      if (Mission_RunSceneEnd(g_Mission)) {
        reply = 0x14;
        B(0x004a41a0) = 1; B(0x004a41a4) = 1;
        if (GLOBAL(0x004ab87c, s32) == 1) reply = 0x17;
        if (Mission_RunSceneEndProgram(g_Mission)) reply = 0x15;
      }
      break;
    case 0x7f: break;
    case 0x80: reply = 0x1a; break;
    default: FatalError((const char *)0x004a2e54);
  }
  if (reply != -1) CC_Say(c, from, reply, 1);
}
/* 0042a790: a friendly capital ship under enemy fire calls the player */
void __fastcall CapitalControl_CallForHelp(u8 *c) {
  if (!g_Player) return;
  u8 *pl = g_Player, *s = SHIP(c);
  if (I32(s, 0x70) != 1 || since_said(c) <= 0x10) return;
  s32 v = hull_pct(s);
  u8 *a = PTR(s, 0x88);
  if (v < 0x3c00) return;
  if (a && I32(a, 0x70) == -1 && U8(s, 0x7e)) CC_Say(c, pl, 6, 1);
}
/* 0042a820: queue a radio line, at most every 4 ticks unless forced */
void __thiscall CapitalControl_Say(u8 *c, u8 *to, s32 id, u8 force) {
  if (!force && since_said(c) <= 4) return;
  if (id == 0xa && I32(c, 0x5e0)) id = crt_rand() % I32(c, 0x5e0) + 0x39;
  if (id == -1) return;
  if (U8(c, 0x74)) Comms_Queue(c + 0xc, to, id);
  I32(c, 0x6c8) = id;
  I32(c, 0x6c4) = I32(c, 0x6cc) >> 8;
}
static u8 *make(u8 *c, u32 size, u32 vt, u8 id) {
  u8 *m = op_new(size);
  if (!m) return 0;
  Maneuver_ctor_(m, c);
  *(u32 *)m = vt;
  U8(m, 0x28) = id;
  return m;
}
/* 0042a8a0: FlyTo and Id0C, then the GOAL chunk's decision routines */
void __thiscall CapitalControl_LoadGoals(u8 *c, u8 *iff) {
  PTR(c, 0x65c) = make(c, 0x2c, 0x0049c1c8, 5);
  PTR(c, 0x660) = make(c, 0x40, 0x0049c1b8, 0xc);
  if (!Iff_Find(iff, 0x4c414f47, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a2eac, iff); FatalError(g_ErrorMsg); }
  s32 n = I32(iff, 0x90), k = 0;
  if (n + 1 > 10) { crt_sprintf(g_ErrorMsg, (const char *)0x004a2e7c, iff); FatalError(g_ErrorMsg); }
  void *P32 *d = (void *P32 *)(c + 0x670);
  for (; n > 0; n--) {
    u8 id = Iff_ReadByte(iff);
    if (id != 1) { *d++ = CC_GetDecisionFunc(c, id); k++; }
  }
  ((void *P32 *)(c + 0x670))[k] = 0;
  I32(iff, 0x60) = ((I32(iff, 0x90) + 1) & ~1) + I32(iff, 0x94) + 8;
}
void __fastcall CapitalControl_ResetState(u8 *c) { I32(c, 0x63c) = 4; I32(c, 0x6b8) = 0; U8(c, 0x650) = 0; }   /* 0042aa20 */
void __thiscall CapitalControl_Init(u8 *c, u8 *f, u8 *ship) {                                       /* 0042aa40 */
  CC_ResetState(c);
  PTR(c, 4) = ship; PTR(c, 8) = f;
  U8(c, 0x6bc) = 0; I32(c, 0x6cc) = 0; I32(c, 0x6c4) = 0; I32(c, 0x6c8) = 0;
  I32(c, 0x65c) = 0; I32(c, 0x660) = 0; I32(c, 0x640) = 0;
  ObjRef_Set(c + 0x6a0, 0);
  ObjRef_Set(c + 0x698, 0);
  ObjRef_Set(c + 0x69c, 0);
  I32(c, 0x6b0) = -1;
}
/* 0042aac0: one step; also sounds the proximity alarm, louder as the
   player comes within 0x2710 units */
u8 __fastcall CapitalControl_Update(u8 *c) {
  ShipInput_Clear_(PTR(c, 0x6b8));
  I32(c, 0x6cc) += g_FrameTime;
  CC_HandleMessage(c);
  CC_CallForHelp(c);
  CC_ScanNearby(c);
  if (CC_ReactToAttacker(c)) return 1;
  if (PTR(c, 0x640)) { update(PTR(c, 0x640)); return 1; }
  void *P32 *p = (void *P32 *)(c + 0x670);
  int run = 1;
  if (!*p) {
    crt_sprintf(g_ErrorMsg, (const char *)0x004a2ed0, SHIP(c) + 4);
    FatalError(g_ErrorMsg);
    run = *p != 0;
  }
  if (run) do {
    if (((u8(__thiscall *)(u8 *))*p)(c)) break;
    p++;
  } while (*p);
  s32 d[3], tmp;
  for (int k = 0; k < 3; k++) d[k] = I32(SHIP(c), 0x28 + 4 * k) - GLOBAL(0x004b355c + 4 * k, s32);
  s32 dist = *Vec3_Length(d, &tmp) >> 8, v = 0;
  if (dist <= 0x2710) v = 0x2710 - dist;
  if (v) {
    v = v * 10 / 0x2710;
    if (B(0x004a2c94)) v -= 3;
    if (v < 0) v = 0;
  }
  if (v && B(0x004a3a90) && B(0x004a2dfc)) {
    if (U8(c, 0x6bc) && Sound_IsPlaying(g_Sounds, SND_ALARM)) {
      if (U8(c, 0x6bc) && v != GLOBAL(0x004ab3e0, s32)) {
        Sound_SetChannelVolume(g_Sounds, I32(c, 0x6c0), v);
        GLOBAL(0x004ab3e0, s32) = v;
      }
      return 1;
    }
    I32(c, 0x6c0) = SoundBank_Play(g_Sounds, SND_ALARM, 0x8000, v, -1);
    GLOBAL(0x004ab3e0, s32) = v;
    U8(c, 0x6bc) = 1;
    return 1;
  }
  if (U8(c, 0x6bc)) Sound_StopChannel(g_Sounds, SND_ALARM, I32(c, 0x6c0));
  U8(c, 0x6bc) = 0;
  return 1;
}
/* 0042acd0: turn on a fighter after its fourth hit (not capital ships) */
u8 __fastcall CapitalControl_ReactToAttacker(u8 *c) {
  u8 *s = SHIP(c);
  if (!U8(s, 0x7e)) return 0;
  u8 *a = PTR(s, 0x88);
  if (!a || I32(a, 0x70) == I32(s, 0x70) || (u32)I32(a, 0xd0) == KIND_CAPITAL || PTR(c, 0x654) == a) return 1;
  if (a == PTR(c, 0x658)) {
    if (++I32(c, 0x6b4) < 4) return 1;
    if (!PTR(c, 0x640)) begin(PTR(c, 0x660), a, 0x200);
    ObjRef_Set(c + 0x658, 0);
    I32(c, 0x6b4) = 0;
    return 1;
  }
  ObjRef_Set(c + 0x658, a);
  I32(c, 0x6b4) = 1;
  return 1;
}
void __fastcall CapitalControl_dtor(u8 *c) {                                                        /* 0042ada0 */
  *(u32 *)c = VT_CAPCONTROL;
  if (PTR(c, 0x6b8)) op_delete(PTR(c, 0x6b8));
  PTR(c, 0x6b8) = 0;
  if (PTR(c, 0x65c)) del(PTR(c, 0x65c));
  PTR(c, 0x65c) = 0;
  if (PTR(c, 0x660)) del(PTR(c, 0x660));
  PTR(c, 0x660) = 0;
  if (U8(c, 0x6bc)) Sound_StopChannel(g_Sounds, SND_ALARM, -1);
  U8(c, 0x6bc) = 0;
  static const u16 refs[5] = {0x6a0, 0x69c, 0x698, 0x658, 0x654};
  for (int i = 0; i < 5; i++) ObjRef_dtor(c + refs[i]);
  ShipControl_dtor_(c);
}
/* 0042ae60: store a mission order (0xfeed00ac says line b) */
u32 __thiscall CapitalControl_SetCommand(u8 *c, u32 cmd, u8 *o, s32 *a, s32 *b) {
  switch (cmd) {
    case 0xfeed00a4: case 0xfeed00a5: case 0xfeed00a6: case 0xfeed00a7:
      cp3((s32 *)(c + 0x6a4), a); I32(c, 0x6b0) = (s32)cmd; return 0;
    case 0xfeed00a8: I32(c, 0x6b0) = (s32)cmd; ObjRef_Set(c + 0x698, o); return 0;
    case 0xfeed00a9: I32(c, 0x6b0) = (s32)cmd; ObjRef_Set(c + 0x6a0, o); return 0;
    case 0xfeed00ac: if (U8(c, 0x74)) Comms_Queue(c + 0xc, o, (s32)b); return 0;
    case 0xfeed00ad: I32(c, 0x6b0) = (s32)cmd; return 0;
    case 0xfeed00b3: ObjRef_Set(c + 0x69c, o); return 0;
  }
  crt_sprintf(g_ErrorMsg, (const char *)0x004a2ef4, cmd);
  FatalError(g_ErrorMsg);
  return 0;
}
void *__thiscall CapitalControl_GetDecisionFunc(u8 *c, s32 id) {                                    /* 0042af80 */
  (void)c;
  if (id == 2) return (void *)0x0042afd0;   /* FollowMission */
  if (id == 3) return (void *)0x0042b110;   /* returns 1 */
  if (id == 4) return (void *)0x0042b120;   /* Attack */
  crt_sprintf(g_ErrorMsg, (const char *)0x004a2f38);
  FatalError(g_ErrorMsg);
  return 0;
}
/* 0042afd0: decision routine 2, carry out the standing order */
u8 __fastcall CapitalControl_FollowMission(u8 *c) {
  s32 v = I32(c, 0x6b0);
  if (v == (s32)0xfeed00a8) {
    if (PTR(c, 0x654) != PTR(c, 0x698)) ObjRef_Set(c + 0x654, PTR(c, 0x698));
    return CC_Attack(c);
  }
  if (v >= (s32)0xfeed00a4 && v <= (s32)0xfeed00a7) { fly_to(c, (s32 *)(c + 0x6a4), 0x200); return 1; }
  if (v == (s32)0xfeed00ad) return PTR(c, 0x654) ? CC_Attack(c) : 0;
  if (v == (s32)0xfeed00a9 || v == (s32)0xfeed00aa) {
    if (CC_StayNearGuard(c)) return 0;
    if (PTR(c, 0x654)) CC_Attack(c);
    return 0;
  }
  if (v == (s32)0xfeed00bf || v == -1) return 1;
  crt_printf((const char *)0x004a2f58, v);
  return 1;
}
/* 0042b120: decision routine 4, close on the target */
u8 __fastcall CapitalControl_Attack(u8 *c) {
  u8 *t = PTR(c, 0x654);
  if (!t) return 1;
  if (PTR(c, 0x640)) { update(PTR(c, 0x640)); return 1; }
  begin(PTR(c, 0x65c), t, 0x200);
  return 1;
}
/* 0042b170: fly back to the guard object when beyond 0x2710 units */
u8 __fastcall CapitalControl_StayNearGuard(u8 *c) {
  if (PTR(c, 0x640)) return 0;
  u8 *g = PTR(c, 0x6a0);
  if (!g) return 0;
  s32 p[3];
  cp3(p, (s32 *)(g + 0x28));
  s32 d = Vec3_ApproxLength(p[0] - I32(SHIP(c), 0x28), p[1] - I32(SHIP(c), 0x2c), p[2] - I32(SHIP(c), 0x30)) & ~0xff;
  if (d <= 0x271000) return 0;
  fly_to(c, p, 0x600);
  return 1;
}
/* 0042b230: drop a missing or cloaked target (taking the last enemy
   capital ship within 0x7530 instead); move away from an enemy capital
   ship inside twice its radius */
u8 __fastcall CapitalControl_ScanNearby(u8 *c) {
  u8 *cur = 0, *pick = 0, res = 0;
  s32 n = ObjectList_Count(g_Objects);
  u8 *t = PTR(c, 0x654);
  u8 lost = !t || U8(t, 0xc5);
  for (s32 i = 0; i < n; i++) {
    u8 *P32 it = cur, *o = cur ? PTR(cur, 0x10) : 0;
    if (!o) o = ObjectList_Next(g_Objects, &it);
    cur = o;
    if (!o) break;
    if (!((u32(__thiscall *)(u8 *))VT(o)[3])(o)) continue;
    if (((u32(__thiscall *)(u8 *))VT(o)[7])(o) != 0x28) continue;
    u8 *s = SHIP(c);
    if (s == o || (u32)I32(o, 0xd0) != KIND_CAPITAL) continue;
    s32 d = Vec3_ApproxLength(I32(s, 0x28) - I32(o, 0x28), I32(s, 0x2c) - I32(o, 0x2c), I32(s, 0x30) - I32(o, 0x30)) >> 8;
    if (lost && d < 0x7530 && I32(o, 0x70) + I32(SHIP(c), 0x70) == 0 && I32(o, 0x70) && !U8(o, 0xc5)) { d = 0x7530; pick = o; }
    if (((I32(PTR(PTR(o, 0x24), 0x28), 0x10) & ~0x80) >> 7) < d) continue;
    if (I32(SHIP(c), 0x70) == I32(o, 0x70)) continue;
    res = CC_MoveAwayFrom(c, o);
    break;
  }
  if (lost && pick) ObjRef_Set(c + 0x654, pick);
  return res;
}
/* 0042b390: fly to the point mirroring the object through the ship */
u8 __thiscall CapitalControl_MoveAwayFrom(u8 *c, u8 *o) {
  s32 p[3];
  for (int k = 0; k < 3; k++) p[k] = FM(I32(o, 0x28 + 4 * k) - I32(SHIP(c), 0x28 + 4 * k), -0x100);
  for (int k = 0; k < 3; k++) p[k] += I32(SHIP(c), 0x28 + 4 * k);
  u8 *m = PTR(c, 0x640);
  if (m && U8(m, 0x28) != 5) PTR(PTR(m, 0x1c), 0x640) = 0;
  fly_to(c, p, 0x200);
  return 1;
}

const Hook capital_hooks[] = {
  {0x0042a600, (void *)CapitalControl_DeletingDtor, "CapitalControl_DeletingDtor"}, {0x0042a620, (void *)CapitalControl_HandleMessage, "CapitalControl_HandleMessage"},
  {0x0042a790, (void *)CapitalControl_CallForHelp, "CapitalControl_CallForHelp"}, {0x0042a820, (void *)CapitalControl_Say, "CapitalControl_Say"},
  {0x0042a8a0, (void *)CapitalControl_LoadGoals, "CapitalControl_LoadGoals"}, {0x0042aa20, (void *)CapitalControl_ResetState, "CapitalControl_ResetState"},
  {0x0042aa40, (void *)CapitalControl_Init, "CapitalControl_Init"}, {0x0042aac0, (void *)CapitalControl_Update, "CapitalControl_Update"},
  {0x0042acd0, (void *)CapitalControl_ReactToAttacker, "CapitalControl_ReactToAttacker"}, {0x0042ada0, (void *)CapitalControl_dtor, "CapitalControl_dtor"},
  {0x0042ae60, (void *)CapitalControl_SetCommand, "CapitalControl_SetCommand"}, {0x0042af80, (void *)CapitalControl_GetDecisionFunc, "CapitalControl_GetDecisionFunc"},
  {0x0042afd0, (void *)CapitalControl_FollowMission, "CapitalControl_FollowMission"}, {0x0042b120, (void *)CapitalControl_Attack, "CapitalControl_Attack"},
  {0x0042b170, (void *)CapitalControl_StayNearGuard, "CapitalControl_StayNearGuard"}, {0x0042b230, (void *)CapitalControl_ScanNearby, "CapitalControl_ScanNearby"},
  {0x0042b390, (void *)CapitalControl_MoveAwayFrom, "CapitalControl_MoveAwayFrom"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: against the original with recorded callees */
typedef struct {
  u8 pad[0x20], ctrl[0x700], ship[0x100], obj[5][0x100], man[4][0x40], dmg[0x40], type[0x40], ttype[0x20];
  u8 inp[0x30], holder[0x5b0], mission[0x40], iff[0xa0], fac[0x20], vec[2][0x10], heap[0x200];
} CSide;
static CSide g_cs[2];
static int g_csd;
static u32 g_clog[2][256], g_cln[2], g_cheap[2], g_cstream[128], g_cpos[2], g_cstk;
static void clog(u32 v) { if (g_cln[g_csd] < 256) g_clog[g_csd][g_cln[g_csd]] = v; g_cln[g_csd]++; }
static u32 coff(const void *p) {
  const u8 *b = (const u8 *)&g_cs[g_csd];
  if ((const u8 *)p >= b && (const u8 *)p < b + sizeof(CSide)) return 0x80000000u | (u32)((const u8 *)p - b);
  if ((u32)p - g_cstk + 0x10000 < 0x20000) return 5;
  return (u32)p;
}
static u32 cnext(void) { return g_cstream[g_cpos[g_csd]++ & 127]; }
static u8 *__cdecl cr_new(u32 n) {
  clog(0x800); clog(n);
  if (!(cnext() & 7)) return 0;
  u32 at = (g_cheap[g_csd] + 3) & ~3u;
  if (at + n > sizeof g_cs[0].heap) return 0;
  g_cheap[g_csd] = at + n;
  return g_cs[g_csd].heap + at;
}
static void __cdecl cr_delete(void *p) { clog(0x801); clog(coff(p)); }
static s32 __cdecl cr_rand(void) { clog(0x802); return (s32)(cnext() & 0x7fff); }
static void __thiscall cr_refset(u8 *r, u8 *o) { clog(0x807); clog(coff(r)); clog(coff(o)); *(u8 *P32 *)r = o; }
static void __fastcall cr_refdtor(u8 *r) { clog(0x808); clog(coff(r)); }
static s32 __fastcall cr_count(u8 *l) { clog(0x810); clog(coff(l)); return (s32)(cnext() % 8); }
static u8 *__thiscall cr_next(u8 *l, u8 **it) {
  clog(0x811); clog(coff(l)); clog(coff(*it));
  u32 r = cnext() % 7;
  CSide *S = &g_cs[g_csd];
  return r < 5 ? S->obj[r] : r == 5 ? S->ship : 0;
}
static u8 *__thiscall cr_manctor(u8 *m, u8 *c) { clog(0x812); clog(coff(m)); clog(coff(c)); return m; }
static void __fastcall cr_scdtor(u8 *a) { clog(0x821); clog(coff(a)); }
static void __fastcall cr_inclear(u8 *a) { clog(0x824); clog(coff(a)); }
static s32 __thiscall cr_find(u8 *f, u32 tag, s32 z) { clog(0x831); clog(coff(f)); clog(tag); clog((u32)z); I32(f, 0x90) = (s32)(cnext() % 14) - 1; return (s32)(cnext() % 4 != 0); }
static u8 __fastcall cr_readbyte(u8 *f) { clog(0x832); clog(coff(f)); u32 r = cnext() % 8; return (u8)(r < 6 ? r : cnext()); }
static int __cdecl cr_sprintf(char *d, const char *f, u32 a) { clog(0x833); clog(coff(d)); clog((u32)f); if ((u32)f != 0x004a2f38) clog(coff((void *)a)); return 0; }
static void __cdecl cr_fatal(const char *m) { clog(0x834); clog(coff(m)); }
static int __cdecl cr_printf(const char *m, u32 a) { clog(0x835); clog((u32)m); clog(a); return 0; }
static u8 __cdecl cr_deliver(u8 *cm) { clog(0x838); clog(coff(cm)); return (u8)(cnext() % 3 != 0); }
static void __cdecl cr_queue(u8 *cm, u8 *o, s32 id) { clog(0x839); clog(coff(cm)); clog(coff(o)); clog((u32)id); }
static u8 __fastcall cr_scene(u8 *m) { clog(0x83b); clog(coff(m)); return (u8)(cnext() & 1); }
static u8 __fastcall cr_sceneprog(u8 *m) { clog(0x83c); clog(coff(m)); return (u8)(cnext() & 1); }
static s32 __thiscall cr_play(u8 *b, u32 id, s32 x, s32 y, s32 z) { clog(0x840); clog(coff(b)); clog(id); clog((u32)x); clog((u32)y); clog((u32)z); return (s32)(cnext() % 16); }
static void __thiscall cr_stop(u8 *b, u32 id, s32 h) { clog(0x841); clog(coff(b)); clog(id); clog((u32)h); }
static u8 __thiscall cr_isplaying(u8 *b, u32 id) { clog(0x842); clog(coff(b)); clog(id); return (u8)(cnext() & 1); }
static void __thiscall cr_setvol(u8 *b, s32 h, s32 v) { clog(0x843); clog(coff(b)); clog((u32)h); clog((u32)v); }
static u32 __thiscall cv_del(u8 *o, u32 f) { clog(0x900); clog(coff(o)); clog(f); return 0; }
static void __thiscall cv_begin(u8 *m, u8 *o, s32 t) { clog(0x901); clog(coff(m)); clog(coff(o)); clog((u32)t); }
static void __thiscall cv_update(u8 *m) { clog(0x902); clog(coff(m)); }
static u32 __thiscall cv_alive(u8 *o) { clog(0x904); clog(coff(o)); return (cnext() % 4) != 0; }
static u32 __thiscall cv_class(u8 *o) { clog(0x905); clog(coff(o)); return cnext() % 4 ? 0x28 : 0x32; }
static u8 __thiscall cd_decide(u8 *c) { clog(0x906); clog(coff(c)); return (u8)(cnext() % 3 == 0); }
static void *g_vt_cman[3] = {(void *)cv_del, (void *)cv_begin, (void *)cv_update};
static void *g_vt_cobj[8] = {0, 0, 0, (void *)cv_alive, 0, 0, 0, (void *)cv_class};
static s32 crnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void c_obj(CSide *S, u8 *x, u8 **pool) {
  *(void *P32 *P32 *)x = g_vt_cobj;
  for (int k = 0; k < 3; k++) I32(x, 0x28 + 4 * k) = crnd(-0x4000000, 0x4000000);
  if (crnd(0, 1)) for (int k = 0; k < 3; k++) I32(x, 0x28 + 4 * k) = I32(S->ship, 0x28 + 4 * k) + crnd(-0x1000000, 0x1000000);
  if (x != S->ship && !crnd(0, 2)) {   /* exactly at a range threshold */
    static const s32 th[3] = {0x7530, 0x2710, 0x4e20};
    for (int k = 0; k < 3; k++) I32(x, 0x28 + 4 * k) = I32(S->ship, 0x28 + 4 * k);
    I32(x, 0x28) += (th[crnd(0, 2)] + crnd(-2, 2)) << 8;
  }
  I32(x, 0x70) = crnd(-1, 1);
  U8(x, 0x7e) = (u8)crnd(0, 2); U8(x, 0xc5) = (u8)(crnd(0, 3) == 0);
  PTR(x, 0x88) = pool[crnd(0, 6)];
  PTR(x, 0xa4) = S->dmg; PTR(x, 0x24) = S->type;
  PTR(x, 0x10) = crnd(0, 2) ? 0 : pool[crnd(1, 6)];   /* the object list's next */
  static const u32 kinds[3] = {0xbeef0001u, 0xbeef0002u, KIND_CAPITAL};
  I32(x, 0xd0) = (s32)kinds[crnd(0, 3) ? 2 : crnd(0, 1)];
}
static void c_build(CSide *S) {
  rng_fill(S, sizeof(CSide));
  u8 *pool[7] = {0, S->ship, S->obj[0], S->obj[1], S->obj[2], S->obj[3], S->obj[4]};
  for (int k = 0; k < 3; k++) I32(S->ship, 0x28 + 4 * k) = crnd(-0x4000000, 0x4000000);
  c_obj(S, S->ship, pool);
  for (int i = 0; i < 5; i++) c_obj(S, S->obj[i], pool);
  I32(S->dmg, 0x20) = crnd(0, 1) ? 0x100 : crnd(1, 0x10000); I32(S->dmg, 0x24) = crnd(0, I32(S->dmg, 0x20));
  PTR(S->type, 0x28) = S->ttype; I32(S->ttype, 0x10) = crnd(0, 0x4000000);
  for (int i = 0; i < 4; i++) {
    *(void *P32 *P32 *)S->man[i] = g_vt_cman;
    PTR(S->man[i], 0x1c) = S->ctrl;
    U8(S->man[i], 0x28) = (u8)(crnd(0, 1) ? 5 : crnd(0, 0x20));
  }
  u8 *c = S->ctrl;
  PTR(c, 4) = S->ship; PTR(c, 8) = S->fac;
  PTR(c, 0x640) = crnd(0, 1) ? S->man[crnd(0, 3)] : 0;
  PTR(c, 0x65c) = S->man[0]; PTR(c, 0x660) = S->man[1];
  PTR(c, 0x654) = pool[crnd(0, 6)]; PTR(c, 0x658) = crnd(0, 1) ? pool[crnd(0, 6)] : PTR(S->ship, 0x88);
  PTR(c, 0x698) = pool[crnd(0, 6)]; PTR(c, 0x69c) = pool[crnd(0, 6)]; PTR(c, 0x6a0) = pool[crnd(0, 6)];
  PTR(c, 0x6b8) = S->inp;
  int nd = crnd(0, 3);
  for (int i = 0; i < nd; i++) PTR(c, 0x670 + 4 * i) = (u8 *)cd_decide;
  PTR(c, 0x670 + 4 * nd) = 0;
  U8(c, 0x74) = (u8)crnd(0, 1); U8(c, 0x6bc) = (u8)crnd(0, 1);
  static const s32 since_t[4] = {4, 5, 0x10, 0x11};
  I32(c, 0x6cc) = crnd(0, 0x100000); I32(c, 0x6c4) = (I32(c, 0x6cc) >> 8) - (crnd(0, 1) ? since_t[crnd(0, 3)] : crnd(-4, 40));
  I32(c, 0x6b4) = crnd(0, 5); I32(c, 0x5e0) = crnd(0, 4); I32(c, 0x6c0) = crnd(0, 16);
  static const s32 cmds[4] = {(s32)0xfeed00bf, -1, (s32)0xfeed00b0, 7};
  I32(c, 0x6b0) = crnd(0, 2) ? (s32)(0xfeed00a1 + crnd(0, 0xd)) : cmds[crnd(0, 3)];
  static const s32 codes[4] = {0x64, 0x66, 0x7f, 0x80};
  PTR(c, 0x60c + 8) = S->holder; I32(c, 0x60c + 0xc) = crnd(0, 1) ? codes[crnd(0, 3)] : crnd(0, 9) ? crnd(0x63, 0x81) : (s32)rng_next();
  PTR(S->holder, 0x5a8) = crnd(0, 3) ? GLOBAL(0x004ab3c0, u8 *P32) : pool[crnd(0, 6)];
  I32(S->iff, 0x90) = crnd(-1, 12); I32(S->iff, 0x94) = crnd(0, 0x100);
  for (int k = 0; k < 3; k++) { I32(S->vec[0], 4 * k) = crnd(-0x10000, 0x10000); I32(S->vec[1], 4 * k) = crnd(-0x10000, 0x10000); }
}
#define CNOP 17
static u32 c_op(int op, int s, CSide *S, u32 a) {
#define C1(ad, Ty, fn, ...) (s ? (u32)fn(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define CV(ad, Ty, fn, ...) do { if (s) fn(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  typedef void(__fastcall *V1)(u8 *);
  typedef u8(__fastcall *B1)(u8 *);
  u8 *c = S->ctrl;
  u8 *pool[7] = {0, S->ship, S->obj[0], S->obj[1], S->obj[2], S->obj[3], S->obj[4]};
  u8 *o = pool[a % 7];
  switch (op) {
    case 0: return coff((void *)C1(0x0042a600, u8 *(__thiscall *)(u8 *, u8), CapitalControl_DeletingDtor, c, (u8)a));
    case 1: CV(0x0042a620, V1, CapitalControl_HandleMessage, c); return 0;
    case 2: CV(0x0042a790, V1, CapitalControl_CallForHelp, c); return 0;
    case 3: {
      static const s32 ids[4] = {0xa, -1, 6, 0x14};
      s32 id = a % 3 ? ids[(a >> 4) % 4] : (s32)((a >> 4) % 0x40);
      CV(0x0042a820, void(__thiscall *)(u8 *, u8 *, s32, u8), CapitalControl_Say, c, o, id, (u8)((a >> 12) & 1));
      return 0;
    }
    case 4: CV(0x0042a8a0, void(__thiscall *)(u8 *, u8 *), CapitalControl_LoadGoals, c, S->iff); return 0;
    case 5: CV(0x0042aa20, V1, CapitalControl_ResetState, c); return 0;
    case 6: CV(0x0042aa40, void(__thiscall *)(u8 *, u8 *, u8 *), CapitalControl_Init, c, S->fac, S->ship); return 0;
    case 7: return C1(0x0042aac0, B1, CapitalControl_Update, c) & 0xff;
    case 8: return C1(0x0042acd0, B1, CapitalControl_ReactToAttacker, c) & 0xff;
    case 9: CV(0x0042ada0, V1, CapitalControl_dtor, c); return 0;
    case 10: {
      u32 cmd = a % 5 ? 0xfeed00a1 + (a >> 8) % 0x1f : a;
      s32 *vb = cmd == 0xfeed00ac ? (s32 *)((a >> 3) % 0x40) : (s32 *)S->vec[1];
      return C1(0x0042ae60, u32(__thiscall *)(u8 *, u32, u8 *, s32 *, s32 *), CapitalControl_SetCommand, c, cmd, o, (s32 *)S->vec[0], vb);
    }
    case 11: return C1(0x0042af80, void *(__thiscall *)(u8 *, s32), CapitalControl_GetDecisionFunc, c, (s32)(a % 6));
    case 12: return C1(0x0042afd0, B1, CapitalControl_FollowMission, c) & 0xff;
    case 13: return C1(0x0042b120, B1, CapitalControl_Attack, c) & 0xff;
    case 14: return C1(0x0042b170, B1, CapitalControl_StayNearGuard, c) & 0xff;
    case 15: return C1(0x0042b230, B1, CapitalControl_ScanNearby, c) & 0xff;
    case 16: return C1(0x0042b390, u8(__thiscall *)(u8 *, u8 *), CapitalControl_MoveAwayFrom, c, o ? o : S->obj[0]) & 0xff;
  }
  return 0;
}
static const struct { u32 at, len; } g_creg[] = {{0x004b355c, 12}, {0x004a2c94, 1}, {0x004a3a90, 1}, {0x004a2dfc, 1}, {0x004ab3e0, 4},
                                                 {0x004ab87c, 4}, {0x004a41a0, 1}, {0x004a41a4, 1}};
enum { NCREG = sizeof g_creg / sizeof g_creg[0] };
static const u32 g_cptr[] = {0x004ab280, 0x004ab3c0, 0x004a41ac};
enum { NCPTR = 3 };
static int t_capital(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)cr_new}, {0x490810, (void *)cr_delete}, {0x491050, (void *)cr_rand}, {0x48cb40, (void *)cr_refset},
    {0x48cb20, (void *)cr_refdtor}, {0x4868a0, (void *)cr_count}, {0x486a40, (void *)cr_next}, {0x43b290, (void *)cr_manctor},
    {0x460910, (void *)cr_scdtor}, {0x410440, (void *)cr_inclear}, {0x483830, (void *)cr_find}, {0x483e30, (void *)cr_readbyte},
    {0x490820, (void *)cr_sprintf}, {0x4702b0, (void *)cr_fatal}, {0x491000, (void *)cr_printf}, {0x431f00, (void *)cr_deliver},
    {0x431c70, (void *)cr_queue}, {0x452e50, (void *)cr_scene}, {0x452e80, (void *)cr_sceneprog}, {0x438f60, (void *)cr_play},
    {0x4390c0, (void *)cr_stop}, {0x4391b0, (void *)cr_isplaying}, {0x4392d0, (void *)cr_setvol}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  u8 gsave[0x40], gval[0x40], gres[2][0x40];
  u32 psave[NCPTR], pres[2][NCPTR];
  int anchor;
  g_cstk = (u32)&anchor;
  u32 n = 0;
  for (int i = 0; i < NCREG; i++) for (u32 j = 0; j < g_creg[i].len; j++) gsave[n++] = *(u8 *)(g_creg[i].at + j);
  for (int i = 0; i < NCPTR; i++) psave[i] = GLOBAL(g_cptr[i], u32);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 20000; it++) {
    int op = it % CNOP;
    int psel = crnd(0, 3);
    GLOBAL(0x004ab3c0, u8 *P32) = psel == 0 ? g_cs[0].ship : g_cs[0].obj[psel];
    c_build(&g_cs[0]);
    for (int i = 0; i < 128; i++) g_cstream[i] = rng_next();
    u32 a = rng_next(), r[2];
    for (u32 i = 0; i < n; i++) gval[i] = (u8)rng_next();
    s32 *cam = (s32 *)gval;
    for (int k = 0; k < 3; k++) cam[k] = I32(g_cs[0].ship, 0x28 + 4 * k) + crnd(-0x300000, 0x300000);
    if (crnd(0, 1)) { for (int k = 0; k < 3; k++) cam[k] = I32(g_cs[0].ship, 0x28 + 4 * k); cam[1] += (0x2710 + crnd(-2, 2)) << 8; }
    for (u32 i = 12; i < 15; i++) gval[i] = (u8)crnd(0, 1);
    *(s32 *)(gval + 15) = crnd(0, 12); *(s32 *)(gval + 19) = crnd(0, 2);
    s32 ft = crnd(1, 0x40);
    const u8 *A = (const u8 *)&g_cs[0]; u8 *Bp = (u8 *)&g_cs[1];
    for (u32 i = 0; i + 4 <= sizeof(CSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v >= (u32)A && v < (u32)A + sizeof(CSide)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + i) = v;
    }
    for (int s = 0; s < 2; s++) {
      CSide *S = &g_cs[s];
      g_csd = s; g_cln[s] = 0; g_cheap[s] = 0; g_cpos[s] = 0;
      u32 o = 0;
      for (int i = 0; i < NCREG; i++) for (u32 j = 0; j < g_creg[i].len; j++) *(u8 *)(g_creg[i].at + j) = gval[o++];
      GLOBAL(0x004ab280, s32) = ft;
      GLOBAL(0x004ab3c0, u8 *P32) = psel == 0 ? S->ship : psel == 3 ? 0 : S->obj[psel];
      GLOBAL(0x004a41ac, u8 *P32) = S->mission;
      r[s] = c_op(op, s, S, a);
      o = 0;
      for (int i = 0; i < NCREG; i++) for (u32 j = 0; j < g_creg[i].len; j++) gres[s][o++] = *(u8 *)(g_creg[i].at + j);
      for (int i = 0; i < NCPTR; i++) pres[s][i] = coff((void *)GLOBAL(g_cptr[i], u32));
    }
    int ld = g_cln[0] != g_cln[1];
    u32 li = 0;
    for (; !ld && li < g_cln[0] && li < 256; li++) ld = g_clog[0][li] != g_clog[1][li];
    int gd = 0;
    for (u32 i = 0; i < n; i++) if (gres[0][i] != gres[1][i]) { gd = (int)i + 1; break; }
    for (int i = 0; i < NCPTR; i++) if (pres[0][i] != pres[1][i]) gd = 0x1000 + i;
    int md = 0;
    for (u32 i = 0; i < sizeof(CSide); i++) {
      if (A[i] == Bp[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(CSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(Bp + j);
        if (p >= (u32)A && p < (u32)A + sizeof(CSide) && p - (u32)A == q - (u32)Bp) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int dd = ld || gd || md || r[0] != r[1];
    if (dd && bad < 10)
      log_fmt("  op %d step %d: log %d at %u (%u/%u: %x/%x) globals %x mem %x ret %x/%x\n", op, it, ld, li ? li - 1 : 0, g_cln[0], g_cln[1],
              li && li <= 256 ? g_clog[0][li - 1] : 0, li && li <= 256 ? g_clog[1][li - 1] : 0, gd, md ? md - 1 : 0, r[0], r[1]);
    if (dd && bad < 3) for (int s2 = 0; s2 < 2; s2++) {
      log_fmt("   side %d:", s2);
      for (u32 i = 0; i < g_cln[s2] && i < 48; i++) log_fmt(" %x", g_clog[s2][i]);
      log_fmt("\n");
    }
    bad += dd;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  n = 0;
  for (int i = 0; i < NCREG; i++) for (u32 j = 0; j < g_creg[i].len; j++) *(u8 *)(g_creg[i].at + j) = gsave[n++];
  for (int i = 0; i < NCPTR; i++) GLOBAL(g_cptr[i], u32) = psave[i];
  return bad;
}
const Test capital_tests[] = {{"capitals", t_capital}, {0}};
#else
const Test capital_tests[] = {{0}};
#endif
