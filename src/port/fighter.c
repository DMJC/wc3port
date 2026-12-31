/* AI fighter control: picks targets, reacts to attackers and missile locks,
   scores the maneuvers in its list and runs the winner, flies wingman
   orders. Ported from the assembly.

   FighterControl (0x7d4 bytes, a ShipControl): +4 ship, +8 factory,
   +0xc comm, +0x633 / +0x635 / +0x636 pilot traits, +0x634 skill, +0x640
   active maneuver, +0x644 aim point, +0x650.. +0x67c its own maneuvers
   (0x650 FlyTo, 0x654 Break, 0x658 Id0C, 0x65c id 8, 0x66c WingForm,
   0x674 id 0x17, 0x67c AiMissiles), +0x68c blink timers (+0x694 clock),
   +0x6b0 guard object (+0x6d4 leash), +0x6dc leader, +0x70c returning,
   +0x710 / +0x711 in formation / formation, +0x714 friendly-fire count,
   +0x718 decision routines (0-terminated), +0x740 maneuver count, +0x744
   the maneuver list ({maneuver, s8 bias} x 20), +0x7ac target, +0x7b4
   last attacker (+0x7b8 hits), +0x7c4 missile-warning timer, +0x7c8 input. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define S8(p, o) (*(s8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define g_ErrorMsg ((char *)0x004aa2a8)
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_dtor ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define ObjectList_Count ORIG(0x004868a0, s32(__fastcall *)(u8 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define g_Objects ((u8 *)0x004b2540)
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Maneuver_ctor_ ORIG(0x0043b290, u8 *(__thiscall *)(u8 *, u8 *))
#define ShipControl_ctor_ ORIG(0x004624a0, u8 *(__fastcall *)(u8 *))
#define ShipControl_dtor_ ORIG(0x00460910, void(__fastcall *)(u8 *))
#define ShipInput_ctor_ ORIG(0x004103c0, void(__fastcall *)(u8 *))
#define ShipInput_Clear_ ORIG(0x00410440, void(__fastcall *)(u8 *))
#define ShipControlFactory_dtor_ ORIG(0x004607d0, void(__fastcall *)(u8 *))
#define Mission_GetWingmanSlot ORIG(0x0044f1b0, u8(__thiscall *)(u8 *, u8 *))
#define Pilot_ApplySkill ORIG(0x004339d0, void(__fastcall *)(u8 *))
#define Iff_Find ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_ReadByte ORIG(0x00483e30, u8(__fastcall *)(u8 *))
#define FC_ComputeTargetGeometry ORIG(0x00439830, void(__fastcall *)(u8 *))
#define FC_OnNewTarget ORIG(0x004399e0, void(__fastcall *)(u8 *))
#define FC_AvoidObject ORIG(0x00425040, u8(__thiscall *)(u8 *, u8 *))
#define FC_Say ORIG(0x00444470, void(__thiscall *)(u8 *, u8 *, s32, s32))
#define FC_DoWingmanAction ORIG(0x00443bd0, void(__fastcall *)(u8 *))
#define FC_HandleMessage ORIG(0x004440c0, void(__fastcall *)(u8 *))
#define FC_UpdateWingmanChatter ORIG(0x00443d60, void(__fastcall *)(u8 *))
#define FC_FlyFormation ORIG(0x00444540, void(__fastcall *)(u8 *))
#define FC_Think ORIG(0x00462510, void(__fastcall *)(u8 *))
#define FC_ScanNearby ORIG(0x00462900, u8(__fastcall *)(u8 *))
#define FC_HandleMissileWarning ORIG(0x00462700, u8(__fastcall *)(u8 *))
#define FC_ReactToAttacker ORIG(0x00462b30, u8(__fastcall *)(u8 *))
#define FC_ChooseManeuver ORIG(0x00462840, u8(__fastcall *)(u8 *))
#define FC_GetDecisionFunc ORIG(0x00463640, void *(__thiscall *)(u8 *, s32))
#define FC_CreateManeuver ORIG(0x00463690, u8 *(__thiscall *)(u8 *, u8))
#define FC_ResetState ORIG(0x004636e0, void(__fastcall *)(u8 *))
#define FC_Init ORIG(0x00463700, void(__thiscall *)(u8 *, u8 *, u8 *))
#define FC_dtor ORIG(0x004639e0, void(__fastcall *)(u8 *))
#define FCF_dtor ORIG(0x00462370, void(__fastcall *)(u8 *))
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define KIND_CAPITAL 0xbeef0003u
#define VT_FCFACTORY 0x0049d3a8
#define VT_FIGHTERCONTROL 0x0049d3b8
#define SHIP(c) PTR(c, 4)

/* a maneuver's Begin(target, time) and Update */
static void begin(u8 *m, u8 *o, s32 t) { ((void(__thiscall *)(u8 *, u8 *, s32))VT(m)[1])(m, o, t); }
static void update(u8 *m) { ((void(__thiscall *)(u8 *))VT(m)[2])(m); }
static void del(u8 *x) { ((void(__thiscall *)(u8 *, u32))VT(x)[0])(x, 1); }
/* drop the active maneuver (the original's id test, 0xc but not 7, always passes) */
static void drop_active(u8 *c) { u8 *m = PTR(c, 0x640); if (m) PTR(PTR(m, 0x1c), 0x640) = 0; }
static void new_target(u8 *c, u8 *o) {
  ObjRef_Set(c + 0x7ac, o);
  U8(c, 0x7c0) = 0;
  FC_ComputeTargetGeometry(c);
  FC_OnNewTarget(c);
}

/* ---- the factory */
void __fastcall FighterControlFactory_dtor(u8 *f) { *(u32 *)f = VT_FCFACTORY; ShipControlFactory_dtor_(f); }   /* 00462370 */
u8 *__thiscall FighterControlFactory_DeletingDtor(u8 *f, u8 flags) {                                /* 00462380 */
  FCF_dtor(f);
  if (flags & 1) op_delete(f);
  return f;
}
void __thiscall FighterControlFactory_InitFields(u8 *f, u8 *iff) { (void)iff; ORIG(0x004623b0, void(__fastcall *)(u8 *))(f); }  /* 004623c0 */
u32 __cdecl FighterControlFactory_Kind(void) { return 3; }                                           /* 004623d0 */
/* 004623e0: as in the original, the input is stored through the control
   and the ship through the input unchecked */
u8 *__thiscall FighterControlFactory_Create(u8 *f, u8 *ship) {
  u8 *c = op_new(0x7d4);
  if (c) {
    ShipControl_ctor_(c);
    ORIG(0x004624d0, u8 *(__fastcall *)(u8 *))(c + 0x68c);
    I32(c, 0x6b0) = 0; I32(c, 0x6b4) = 0; I32(c, 0x6dc) = 0; I32(c, 0x6e0) = 0;
    I32(c, 0x7a8) = 0; I32(c, 0x7ac) = 0; I32(c, 0x7b0) = 0; I32(c, 0x7b4) = 0;
    *(u32 *)c = VT_FIGHTERCONTROL;
    FC_Init(c, f, ship);
  }
  ORIG(0x004623a0, void(__thiscall *)(u8 *, u8 *))(f, c);
  u8 *in = op_new(0x24);
  if (in) ShipInput_ctor_(in);
  PTR(c, 0x7c8) = in;
  *(u8 *P32 *)PTR(c, 0x7c8) = ship;
  return c;
}
/* the blink timers at +0x68c: 3 = blink mask; +4 is bumped from whatever it held */
u8 *__fastcall FighterControl_BlinkInit(u8 *p) {                                                    /* 004624d0 */
  I32(p, 4) += 0x19;
  U8(p, 0xc) = 3;
  I32(p, 8) = I32(p, 4);
  U8(p, 3) = 0; U8(p, 2) = 0; U8(p, 1) = 0; U8(p, 0) = 0;
  return p;
}
u8 *__thiscall FighterControl_DeletingDtor(u8 *c, u8 flags) {                                       /* 004624f0 */
  FC_dtor(c);
  if (flags & 1) op_delete(c);
  return c;
}

/* ---- one AI step */
void __fastcall FighterControl_Think(u8 *c) {                                                       /* 00462510 */
  u8 r = FC_ScanNearby(c);
  if (I32(c, 0x70c)) {
    /* heading home: keep the homing maneuver (id 0x17) running */
    if (r) return;
    u8 *m = PTR(c, 0x640);
    if (m && U8(m, 0x28) == 0x17) { update(m); return; }
    if (m) PTR(PTR(m, 0x1c), 0x640) = 0;
    begin(PTR(c, 0x674), 0, 0x200);
    return;
  }
  if (!r) {
    if (FC_HandleMissileWarning(c)) return;
    r = FC_ReactToAttacker(c);
  }
  if (r) return;
  if (PTR(c, 0x7ac)) {
    u8 *am = PTR(c, 0x67c);
    ((void(__thiscall *)(u8 *, u8 *))VT(am)[3])(am, PTR(c, 0x7ac));
  }
  if (PTR(c, 0x640)) { update(PTR(c, 0x640)); return; }
  void *P32 *p = (void *P32 *)(c + 0x718);
  if (!*p) {
    crt_sprintf(g_ErrorMsg, (const char *)0x004a52ac, SHIP(c) + 4);
    FatalError(g_ErrorMsg);
    if (!*p) return;
  }
  do {
    if (((u8(__thiscall *)(u8 *))*p)(c)) return;
    p++;
  } while (*p);
}
/* a decision routine: fly back to the guard object when beyond the leash */
u8 __fastcall FighterControl_StayNearGuard(u8 *c) {                                                 /* 00462640 */
  if (PTR(c, 0x640)) return 0;
  u8 *g = PTR(c, 0x6b0);
  if (!g) return 0;
  s32 p[3];
  for (int k = 0; k < 3; k++) p[k] = I32(g, 0x28 + 4 * k);
  s32 d = Vec3_ApproxLength(p[0] - I32(SHIP(c), 0x28), p[1] - I32(SHIP(c), 0x2c), p[2] - I32(SHIP(c), 0x30)) >> 8;
  if (I32(c, 0x6d4) >= d) return 0;
  u8 *fly = PTR(c, 0x650);
  for (int k = 0; k < 3; k++) I32(fly, 0xc + 4 * k) = p[k];
  begin(PTR(c, 0x650), 0, 0x600);
  return 1;
}
/* fire decoys while a missile is locked on; an ace also breaks */
u8 __fastcall FighterControl_HandleMissileWarning(u8 *c) {                                          /* 00462700 */
  u8 r = 0;
  u8 *s = SHIP(c);
  s16 hi = (s16)(I32(c, 0x7c4) >> 16);
  if (U8(s, 0x82)) {
    if (hi >= 0) { I32(c, 0x7c4) -= g_FrameTime; return 0; }
    U8(PTR(c, 0x7c8), 5) |= 1;
    I32(c, 0x7c4) = (s32)((u32)(4 - (s32)U8(c, 0x635)) << 8);
    if (!U8(SHIP(c), 0x87)) return 0;
    if (PTR(c, 0x7ac)) {
      drop_active(c);
      if (!PTR(c, 0x640)) { begin(PTR(c, 0x654), PTR(c, 0x7ac), 0x200); r = 1; }
    }
    I32(c, 0x7c4) = 0x100;
    return r;
  }
  if (hi < 0) {
    I32(c, 0x7c4) = crt_rand() % (0x201 - ((s32)U8(c, 0x635) << 8)) + 0x80;
    if (U8(SHIP(c), 0x87)) I32(c, 0x7c4) = 0x80;
  }
  return 0;
}
/* score the list against the target (with a little noise) and begin the best */
u8 __fastcall FighterControl_ChooseManeuver(u8 *c) {                                                /* 00462840 */
  u8 *best = 0;
  s32 top = -1000;
  u8 *e = c + 0x744;
  for (s32 i = 0; i < I32(c, 0x740); i++, e += 5) {
    u8 *m = PTR(e, 0);
    if (!m) continue;
    s32 sc = ((s32(__thiscall *)(u8 *, u8 *))VT(m)[3])(m, PTR(c, 0x7ac));
    if (!sc) continue;
    s32 v = (crt_rand() & 3) + S8(e, 4) + sc - 2;
    if (top < v) { top = v; best = PTR(e, 0); }
  }
  if (!best) return 0;
  begin(best, PTR(c, 0x7ac), 0x200);
  return 1;
}
/* drop a dead or cloaked target; dodge anything about to hit us; with no
   target, take the last enemy within 0x13880 */
u8 __fastcall FighterControl_ScanNearby(u8 *c) {                                                    /* 00462900 */
  u8 *cur = 0, *pick = 0, lost = 0, res = 0;
  s32 n = ObjectList_Count(g_Objects);
  u8 *t = PTR(c, 0x7ac);
  if (!t || U8(t, 0xc5) || U8(t, 0x7d)) {
    lost = 1;
    new_target(c, 0);
  }
  if (U8(SHIP(c), 0x84)) {
    U8(SHIP(c), 0x84) = 0;
    return FC_AvoidObject(c, PTR(SHIP(c), 0x8c));
  }
  for (s32 i = 0; i < n; i++) {
    u8 *P32 it = cur, *o = cur ? PTR(cur, 0x10) : 0;
    if (!o) o = ObjectList_Next(g_Objects, &it);
    cur = o;
    if (!o) break;
    if (!((u32(__thiscall *)(u8 *))VT(o)[3])(o)) continue;
    if (((u32(__thiscall *)(u8 *))VT(o)[7])(o) != 0x28) continue;
    u8 *s = SHIP(c);
    if (o == s || U8(o, 0xc5)) continue;
    s32 d = Vec3_ApproxLength(I32(s, 0x28) - I32(o, 0x28), I32(s, 0x2c) - I32(o, 0x2c), I32(s, 0x30) - I32(o, 0x30)) >> 8;
    if (lost && d < 0x13880 && I32(o, 0x70) + I32(SHIP(c), 0x70) == 0 && I32(o, 0x70)) { d = 0x13880; pick = o; }
    if (d > 0x4b0) continue;
    s32 rv[3], len;
    for (int k = 0; k < 3; k++) rv[k] = I32(SHIP(c), 0x58 + 4 * k) - I32(o, 0x58 + 4 * k);
    s32 gap = *Vec3_Length(rv, &len) >> 8;
    gap += gap >> 1;
    u8 *m = PTR(c, 0x640);
    if (m && U8(m, 0x28) == 0xd && PTR(c, 0x7ac) == o) gap = 0x1f4;
    if (gap < 0x12c) gap = 0x12c;
    if (d - gap < 0) { res = FC_AvoidObject(c, o); break; }
  }
  if (lost && pick) new_target(c, pick);
  return res;
}
/* hit: turn on the attacker once it has hit us often enough (wingmen tell
   the leader instead); the player's friendly fire draws complaints; a
   heavy hit (+0x85) makes the ship break away */
u8 __fastcall FighterControl_ReactToAttacker(u8 *c) {                                               /* 00462b30 */
  u8 r = 0;
  u8 *s = SHIP(c), *a = 0;
  if (U8(s, 0x7e)) {
    r = 1;
    a = PTR(s, 0x88);
    if (a && I32(a, 0x70) != I32(s, 0x70) && ((u32)I32(a, 0xd0) != KIND_CAPITAL || PTR(c, 0x7ac) == a)) {
      u8 form = U8(c, 0x711);
      if (form && U8(c, 0x633) == 2) goto brk;
      s32 thr = 2 << (U8(c, 0x636) & 31);
      u8 *t = PTR(c, 0x7ac);
      if (t && !form && (u32)I32(t, 0xd0) == KIND_CAPITAL) thr <<= 2;
      if (a == t) goto brk;
      if (a == PTR(c, 0x7b4)) {
        if (thr > ++I32(c, 0x7b8)) goto brk;
        new_target(c, PTR(c, 0x7b4));
        U8(c, 0x713) = 1;
        if (U8(c, 0x711)) {
          if (PTR(c, 0x6dc) == g_Player) {
            FC_Say(c, g_Player, 0x12, 0);
            I32(c, 0x6ec) = 2;
            new_target(c, 0);
            FC_DoWingmanAction(c);
          }
        } else if (!PTR(c, 0x640)) FC_ChooseManeuver(c);
        r = 1;
        ObjRef_Set(c + 0x7b4, 0);
        I32(c, 0x7b8) = 0;
      } else {
        ObjRef_Set(c + 0x7b4, a);
        I32(c, 0x7b8) = 1;
      }
    } else if (a == g_Player) {
      if ((I32(c, 0x694) >> 8) - I32(c, 0x708) > (s32)U8(c, 0x714) * 6) U8(c, 0x714) = 0;
      if (U8(s, 0x7e) == 2) U8(c, 0x714) += 6;
      else U8(c, 0x714)++;
      u32 v = U8(c, 0x714), k = U8(c, 0x633);
      if ((s32)(2u << (k & 31)) >= (s32)v) FC_Say(c, a, 0xe, 0);
      else if ((s32)(4u << (k & 31)) >= (s32)v) FC_Say(c, a, 7, 1);
      I32(c, 0x708) = I32(c, 0x694) >> 8;
    }
  brk:
    if (PTR(c, 0x640) && !U8(c, 0x711)) drop_active(c);
    if (!PTR(c, 0x640)) { begin(PTR(c, 0x654), a, 0x200); r = 1; }
  }
  u8 h = U8(SHIP(c), 0x85);
  if (!h) return r;
  if ((s32)(2u << (U8(c, 0x636) & 31)) >= (s32)h) { U8(SHIP(c), 0x85) = h + 1; return r; }
  drop_active(c);
  if (!PTR(c, 0x640)) { r = 1; begin(PTR(c, 0x658), 0, 0x200); }
  U8(SHIP(c), 0x85) = 0;
  return r;
}
/* ---- set-up */
static u8 *make(u8 *c, u32 size, u32 vt, u8 id) {
  u8 *m = op_new(size);
  if (!m) return 0;
  Maneuver_ctor_(m, c);
  *(u32 *)m = vt;
  U8(m, 0x28) = id;
  return m;
}
static u8 *add(u8 *c, u8 *e, u8 *m) { PTR(e, 0) = m; U8(e, 4) = 0; I32(c, 0x740)++; return e + 5; }
static void skip_chunk(u8 *iff) { I32(iff, 0x60) = ((I32(iff, 0x90) + 1) & ~1) + I32(iff, 0x94) + 8; }
/* 00462e30: the control's own maneuvers, then the scored list: six fixed,
   cloak if fitted, the MVRS chunk's (id, bias) pairs, the BASS chunk's
   base-ship one; the GOAL chunk names the decision routines */
void __thiscall FighterControl_LoadIntel(u8 *c, u8 *iff) {
  static const struct { u16 at, size; u32 vt; u8 id; } own[] = {
    {0x650, 0x2c, 0x0049c1c8, 5}, {0x654, 0x38, 0x0049d428, 7}, {0x660, 0x2c, 0x0049d478, 0x13}, {0x664, 0x2c, 0x0049d3d8, 0x14},
    {0x668, 0x3c, 0x0049d468, 0x15}, {0x66c, 0x4c, 0x0049c9c0, 0x16}, {0x670, 0x30, 0x0049d458, 0}, {0x674, 0x2c, 0x0049d438, 0x17},
    {0x678, 0x3c, 0x0049d3c8, 0x20}, {0x67c, 0x50, 0x0049d3f8, 6}};
  for (int i = 0; i < 10; i++) {
    u8 *m = make(c, own[i].size, own[i].vt, own[i].id);
    if (m && own[i].id == 0x16) PTR(m, 0x40) = 0;
    if (m && own[i].id == 6) U8(m, 0x2c) = 0;
    PTR(c, own[i].at) = m;
  }
  u8 *e = c + 0x744;
  I32(c, 0x740) = 0;
  e = add(c, e, make(c, 0x2c, 0x0049d4a8, 0xb));
  e = add(c, e, make(c, 0x2c, 0x0049d448, 1));
  e = add(c, e, PTR(c, 0x65c) = make(c, 0x2c, 0x0049d418, 8));
  e = add(c, e, PTR(c, 0x658) = make(c, 0x40, 0x0049c1b8, 0xc));
  e = add(c, e, make(c, 0x3c, 0x0049d488, 0xd));
  e = add(c, e, make(c, 0x3c, 0x0049d3e8, 0xe));
  if (U8(SHIP(c), 0xc4)) e = add(c, e, make(c, 0x2c, 0x0049d408, 0x18));
  if (Iff_Find(iff, 0x5352564d, 0)) {   /* MVRS */
    s32 n = I32(iff, 0x90) / 2;
    if (I32(c, 0x740) + n >= 0x14) { crt_sprintf(g_ErrorMsg, (const char *)0x004a534c, iff); FatalError(g_ErrorMsg); }
    for (s32 i = 0; i < n && I32(c, 0x740) < 0x14; i++) {
      PTR(e, 0) = FC_CreateManeuver(c, Iff_ReadByte(iff));
      U8(e, 4) = Iff_ReadByte(iff);
      if (PTR(e, 0)) { e += 5; I32(c, 0x740)++; }
    }
    skip_chunk(iff);
  }
  if (!Iff_Find(iff, 0x4c414f47, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a532c, iff); FatalError(g_ErrorMsg); }   /* GOAL */
  s32 n = I32(iff, 0x90), k = 0;
  if (n + 1 > 10) { crt_sprintf(g_ErrorMsg, (const char *)0x004a52fc, iff); FatalError(g_ErrorMsg); }
  void *P32 *d = (void *P32 *)(c + 0x718);
  for (; n > 0; n--) {
    u8 id = Iff_ReadByte(iff);
    if (id == 1) U8(c, 0x7c2) = 1;
    else { *d++ = FC_GetDecisionFunc(c, id); k++; }
  }
  ((void *P32 *)(c + 0x718))[k] = 0;
  skip_chunk(iff);
  if (Iff_Find(iff, 0x53534142, 0)) {   /* BASS */
    if (Iff_ReadByte(iff) == 1) U8(SHIP(c), 0x87) = 1;
    else { crt_sprintf(g_ErrorMsg, (const char *)0x004a52d4, iff); FatalError(g_ErrorMsg); }
    skip_chunk(iff);
    add(c, e, make(c, 0x40, 0x0049d498, 0x11));
  }
}
void *__thiscall FighterControl_GetDecisionFunc(u8 *c, s32 id) {                                    /* 00463640 */
  (void)c;
  if (id == 2) return (void *)0x0040fa70;   /* FollowMission */
  if (id == 3) return (void *)0x0040fc70;   /* returns 1 */
  if (id == 4) return (void *)0x00462840;   /* ChooseManeuver */
  crt_sprintf(g_ErrorMsg, (const char *)0x004a537c);
  FatalError(g_ErrorMsg);
  return 0;
}
/* only id 0 (vtable 0x49d458) can be named in an MVRS chunk */
u8 *__thiscall FighterControl_CreateManeuver(u8 *c, u8 id) {                                        /* 00463690 */
  if (id) return 0;
  return make(c, 0x30, 0x0049d458, 0);
}
void __fastcall FighterControl_ResetState(u8 *c) { I32(c, 0x63c) = 3; I32(c, 0x7c8) = 0; }           /* 004636e0 */
void __thiscall FighterControl_Init(u8 *c, u8 *f, u8 *ship) {                                       /* 00463700 */
  FC_ResetState(c);
  PTR(c, 4) = ship; PTR(c, 8) = f;
  I32(c, 0x680) = 0; I32(c, 0x684) = 0; I32(c, 0x6d0) = -1; I32(c, 0x688) = 0;
  ObjRef_Set(c + 0x6b0, 0);
  I32(c, 0x6f4) = 0; I32(c, 0x6f8) = 0; I32(c, 0x640) = 0; I32(c, 0x650) = 0;
  I32(c, 0x6d4) = 0x2710; I32(c, 0x6f0) = 0x12c00;
  ObjRef_Set(c + 0x6b4, 0);
  ObjRef_Set(c + 0x6dc, 0);
  ObjRef_Set(c + 0x6e0, 0);
  U8(c, 0x713) = 0;
  I32(c, 0x718) = 0; I32(c, 0x6ac) = 0; I32(c, 0x70c) = 0; I32(c, 0x6a0) = 0; I32(c, 0x704) = 0; I32(c, 0x708) = 0;
  I32(c, 0x694) = 0; I32(c, 0x6a4) = 0; U8(c, 0x714) = 0; I32(c, 0x740) = 0; I32(c, 0x744) = 0; U8(c, 0x7cc) = 0;
  I32(c, 0x6ec) = 0; U8(c, 0x712) = 0; U8(c, 0x7c2) = 0; U8(c, 0x711) = 0; U8(c, 0x710) = 0;
  I32(c, 0x6fc) = -1; I32(c, 0x700) = -1; I32(c, 0x6d8) = 0x1800;
  ObjRef_Set(c + 0x7ac, 0);
  ObjRef_Set(c + 0x7b4, 0);
  U8(c, 0x7c0) = 0; I32(c, 0x7b8) = 0; I32(c, 0x7bc) = 0; I32(c, 0x7c4) = -0x100;
  U8(c, 0x715) = 1; U8(c, 0x716) = 1;
  ORIG(0x00463630, void(__fastcall *)(u8 *))(c);
}
/* returns 0 once the ship should be removed */
u8 __fastcall FighterControl_Update(u8 *c) {                                                        /* 00463890 */
  FC_ComputeTargetGeometry(c);
  if (U8(c, 0x715)) {
    /* first step: missile load by trait, the leader for wingmen, skill */
    u8 *w = PTR(SHIP(c), 0x9c);
    if (U8(c, 0x635) == 2) I32(w, 0x58) = I32(PTR(w, 8), 0x24);
    else I32(w, 0x58) = crt_rand() % (I32(PTR(w, 8), 0x24) + 1);
    if (Mission_GetWingmanSlot(g_Mission + 0x3b, SHIP(c))) {
      u8 *tmp = g_Player;
      ObjRef_Set(c + 0x6dc, g_Player);
      ObjRef_dtor((u8 *)&tmp);
    }
    if (I32(SHIP(c), 0x70) == -1) Pilot_ApplySkill(c + 0xc);
    U8(c, 0x715) = 0;
  }
  s32 clk = I32(c, 0x694) + g_FrameTime;
  I32(c, 0x694) = clk;
  if (U8(c, 0x68c)) U8(c, 0x68d) = U8(c, 0x68c) = (U8(c, 0x698) & (clk >> 8)) == 0;
  if (U8(c, 0x68e)) U8(c, 0x68f) = U8(c, 0x68e) = (U8(c, 0x698) & ((I32(c, 0x694) & ~0x80) >> 7)) == 0;
  ShipInput_Clear_(PTR(c, 0x7c8));
  FC_HandleMessage(c);
  FC_UpdateWingmanChatter(c);
  if (U8(c, 0x711)) FC_FlyFormation(c);
  else FC_Think(c);
  return U8(c, 0x716);
}
void __fastcall FighterControl_dtor(u8 *c) {                                                        /* 004639e0 */
  *(u32 *)c = VT_FIGHTERCONTROL;
  for (u32 at = 0x650; at <= 0x67c; at += 4) {
    if (at == 0x658 || at == 0x65c) continue;   /* in the list, deleted below */
    if (PTR(c, at)) del(PTR(c, at));
    PTR(c, at) = 0;
  }
  if (PTR(c, 0x7c8)) op_delete(PTR(c, 0x7c8));
  PTR(c, 0x7c8) = 0;
  u8 *e = c + 0x744;
  for (s32 i = 0; i < I32(c, 0x740); i++, e += 5) if (PTR(e, 0)) del(PTR(e, 0));
  static const u16 refs[8] = {0x7b4, 0x7b0, 0x7ac, 0x7a8, 0x6e0, 0x6dc, 0x6b4, 0x6b0};
  for (int i = 0; i < 8; i++) ObjRef_dtor(c + refs[i]);
  ShipControl_dtor_(c);
}
/* ---- target geometry, shared with the maneuvers through globals */
#define g_AiShipPos ((s32 *)0x004b1878)
#define g_AiShipFwd ((s32 *)0x004b1888)
#define g_AiRelVec ((s32 *)0x004b1898)
#define Gun_LeadPoint ORIG(0x00439a60, s32 *(__cdecl *)(s32 *, u8 *, u8 *, s32))
#define Vec2_HeadingDelta ORIG(0x00468c40, s32(__cdecl *)(const s32 *, const s32 *))
#define Vec3_DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
void __fastcall FighterControl_ComputeTargetGeometry(u8 *c) {                                       /* 00439830 */
  for (int k = 0; k < 3; k++) g_AiShipPos[k] = I32(SHIP(c), 0x28 + 4 * k);
  for (int k = 0; k < 3; k++) g_AiShipFwd[k] = I32(SHIP(c), 0x40 + 4 * k);
  u8 *t = PTR(c, 0x7ac);
  if (!t) return;
  s32 tmp[3];
  for (int k = 0; k < 3; k++) g_AiRelVec[k] = I32(t, 0x28 + 4 * k) - g_AiShipPos[k];
  GLOBAL(0x004b18c0, s32) = *Vec3_Length(g_AiRelVec, tmp) >> 8;   /* range */
  s32 lead = (s32)U8(c, 0x635) * 3;
  t = PTR(c, 0x7ac);
  if ((u32)I32(t, 0xd0) != KIND_CAPITAL) {
    s32 *p = Gun_LeadPoint(tmp, t, SHIP(c), lead);
    for (int k = 0; k < 3; k++) I32(c, 0x644 + 4 * k) = p[k];
  } else for (int k = 0; k < 3; k++) I32(c, 0x644 + 4 * k) = I32(t, 0x28 + 4 * k);
  GLOBAL(0x004b18b0, s32) = Vec2_HeadingDelta(g_AiShipFwd, g_AiRelVec);                     /* off our nose */
  GLOBAL(0x004b18b4, s32) = Vec2_HeadingDelta(g_AiShipFwd, (s32 *)(PTR(c, 0x7ac) + 0x40));  /* relative heading */
  GLOBAL(0x004b18bc, s32) = *Vec3_Length((s32 *)(PTR(c, 0x7ac) + 0x58), tmp) >> 8;          /* its speed */
  s32 back[3] = {-g_AiRelVec[0], -g_AiRelVec[1], -g_AiRelVec[2]};
  s32 a = Vec2_HeadingDelta((s32 *)(PTR(c, 0x7ac) + 0x40), back);                           /* we are off its nose */
  GLOBAL(0x004b18a4, s32) = a < 0 ? -a : a;
}
/* reload the missile count (by trait) and note a capital ship's radius */
void __fastcall FighterControl_OnNewTarget(u8 *c) {                                                 /* 004399e0 */
  u8 *t = PTR(c, 0x7ac);
  if (!t) return;
  U8(c, 0x6e8) = 1;
  u8 *w;
  if ((u32)I32(t, 0xd0) == KIND_CAPITAL) {
    I32(c, 0x6e4) = I32(PTR(PTR(t, 0x24), 0x28), 0x10) >> 8;
    w = PTR(SHIP(c), 0x9c);
    I32(w, 0x58) = I32(PTR(w, 8), 0x24);
    return;
  }
  I32(c, 0x6e4) = 0;
  w = PTR(SHIP(c), 0x9c);
  if (U8(c, 0x635) == 2) I32(w, 0x58) = I32(PTR(w, 8), 0x24);
  else I32(w, 0x58) = crt_rand() % (I32(PTR(w, 8), 0x24) + 1);
}
/* about to collide: clear a capital ship (unless already), break off a
   fighter (an ace who has it ahead keeps attacking: id 0xc) */
u8 __thiscall FighterControl_AvoidObject(u8 *c, u8 *o) {                                            /* 00425040 */
  if (!o) return 0;
  u8 *m = PTR(c, 0x640);
  if ((u32)I32(o, 0xd0) == KIND_CAPITAL) {
    if (m) {
      if (U8(m, 0x28) == 0x20) return 0;
      PTR(PTR(m, 0x1c), 0x640) = 0;
    }
    begin(PTR(c, 0x678), o, 0x200);
    return 1;
  }
  if (m) {
    u8 id = U8(m, 0x28);
    if (id == 7) {
      if (U8(c, 0x634) != 2) return 0;
      s32 d[3], dot;
      for (int k = 0; k < 3; k++) d[k] = I32(o, 0x28 + 4 * k) - I32(SHIP(c), 0x28 + 4 * k);
      Vec3_DotTo(&dot, d, (s32 *)(SHIP(c) + 0x40));
      if (dot >= 0) return 0;
      PTR(PTR(PTR(c, 0x640), 0x1c), 0x640) = 0;
      begin(PTR(c, 0x658), o, 0x200);
      return 1;
    }
    if (id == 0xc) return 0;
    PTR(PTR(m, 0x1c), 0x640) = 0;
  }
  begin(PTR(c, 0x654), o, 0x200);
  return 1;
}
/* ---- mission orders */
#define FC_StayNearGuard ORIG(0x00462640, u8(__fastcall *)(u8 *))
static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
/* 0040f7e0: order kinds 0xfeed00a1.. (the mission VM's): store the order's object and points */
u32 __thiscall FighterControl_SetCommand(u8 *c, u32 cmd, u8 *o, s32 *a, s32 *b) {
  switch (cmd) {
    case 0xfeed00a1: I32(c, 0x6d0) = (s32)cmd; U8(c, 0x711) = 1; return 0;                             /* fly formation */
    case 0xfeed00a2: cp3((s32 *)(c + 0x6b8), b); I32(c, 0x6d0) = (s32)cmd; cp3((s32 *)(c + 0x6c4), a); return 0;
    case 0xfeed00a5: case 0xfeed00a6: cp3((s32 *)(c + 0x6c4), b); cp3((s32 *)(c + 0x6b8), a); I32(c, 0x6d0) = (s32)cmd; return 0;
    case 0xfeed00a8:                                                                                    /* attack */
      if (U8(c, 0x713) && PTR(c, 0x7ac)) return 0;
      ObjRef_Set(c + 0x6b4, o); I32(c, 0x6d0) = (s32)cmd; return 0;
    case 0xfeed00a9: I32(c, 0x6d0) = (s32)cmd; ObjRef_Set(c + 0x6b0, o); ObjRef_Set(c + 0x6b4, o); return 0;   /* guard */
    case 0xfeed00aa: case 0xfeed00bf: ObjRef_Set(c + 0x6b0, 0); I32(c, 0x6d0) = (s32)cmd; return 0;
    case 0xfeed00ab: I32(c, 0x6d0) = (s32)0xfeed00ad; cp3((s32 *)(c + 0x6b8), a); ObjRef_Set(c + 0x6b0, 0); return 0;
    case 0xfeed00ac: FC_Say(c, o, (s32)b, 1); return 0;                                                 /* say message b */
    case 0xfeed00ad: I32(c, 0x6d0) = (s32)cmd; cp3((s32 *)(c + 0x6b8), a); ObjRef_Set(c + 0x6b0, 0); return 0;
    case 0xfeed00b3: ObjRef_Set(c + 0x6dc, o); I32(c, 0x6ec) = 1; return 0;                             /* leader */
    case 0xfeed00b4: cp3((s32 *)(c + 0x6f0), a); return 0;
    case 0xfeed00b5: ObjRef_Set(c + 0x6e0, o); return 0;
  }
  FatalError((const char *)0x004a0f68);
  return 0;
}
/* 0040fa70: decision routine 2, carry out the standing order */
u8 __fastcall FighterControl_FollowMission(u8 *c) {
  s32 v = I32(c, 0x6d0);
  if (v == (s32)0xfeed00bf || v == -1) {
    if (FC_StayNearGuard(c)) return 0;
    begin(PTR(c, 0x65c), 0, 0x200);
    return 0;
  }
  switch ((u32)v) {
    case 0xfeed00a1: begin(PTR(c, 0x660), 0, 0x200); return 0;
    case 0xfeed00a2: begin(PTR(c, 0x664), 0, 0x200); return 0;
    case 0xfeed00a5: case 0xfeed00a6: {
      u8 *fly = PTR(c, 0x650);
      cp3((s32 *)(fly + 0xc), (s32 *)(c + 0x6b8));
      begin(PTR(c, 0x650), 0, 0x200);
      return 0;
    }
    case 0xfeed00a8: {
      u8 *t = PTR(c, 0x6b4);
      if (!t) return 0;
      if (!U8(c, 0x713) && PTR(c, 0x7ac) != t && !U8(t, 0xc5) && !U8(t, 0x7d)) new_target(c, t);
      return FC_ChooseManeuver(c);
    }
    case 0xfeed00a9: case 0xfeed00aa:
      if (FC_StayNearGuard(c)) return 0;
      if (PTR(c, 0x7ac)) FC_ChooseManeuver(c);
      return 0;
    case 0xfeed00ab: return 0;
    case 0xfeed00ad: return PTR(c, 0x7ac) ? FC_ChooseManeuver(c) : 0;
  }
  FatalError((const char *)0x004a0fa8);
  return 0;
}
/* ---- wingmen */
/* 00443bd0: carry out the player's last order (+0x6ec): 0 break and attack,
   1 form up, 2 attack (the player's target), 3 go home, 4 hold */
u8 __fastcall FighterControl_DoWingmanAction(u8 *c) {
  switch (I32(c, 0x6ec)) {
    case 0: begin(PTR(c, 0x65c), 0, 0x200); break;
    case 1: U8(c, 0x713) = 0; drop_active(c); U8(c, 0x711) = 1; break;
    case 2: I32(c, 0x6d0) = (s32)0xfeed00ad; drop_active(c); begin(PTR(c, 0x670), 0, 0x200); break;
    case 3:
      drop_active(c);
      new_target(c, 0);
      U8(c, 0x711) = 0; U8(c, 0x710) = 0;
      begin(PTR(c, 0x674), 0, 0x200);
      I32(c, 0x70c) = 1; U8(c, 0x712) = 1;
      break;
    case 4: I32(c, 0x6d0) = (s32)0xfeed00ad; drop_active(c); if (U8(c, 0x711)) begin(PTR(c, 0x670), 0, 0x200); break;
    default: FatalError((const char *)0x004a3ee4);
  }
  I32(c, 0x6ec) = 0;
  return 1;
}
#define Mission_CountActiveEnemies ORIG(0x00450c20, s32(__cdecl *)(void))
#define Mission_CarrierPos ORIG(0x00450e30, s32 *(__thiscall *)(u8 *, s32 *))
#define Comms_Deliver ORIG(0x00431f00, u8(__cdecl *)(u8 *))
#define Comms_Queue ORIG(0x00431c70, void(__cdecl *)(u8 *, u8 *, s32))
#define crt_printf ORIG(0x00491000, int(__cdecl *)(const char *, ...))
#define Random_Chance ORIG(0x0046fc70, u8(__cdecl *)(s32))
#define FC_FollowMission ORIG(0x0040fa70, u8(__fastcall *)(u8 *))
#define B(a) GLOBAL(a, u8)
static s32 since_said(u8 *c) { return (I32(c, 0x694) >> 8) - I32(c, 0x704); }
/* hull left as a percentage << 8 (damage +0x40 of +0x3c) */
static s32 hull_pct(u8 *s) { u8 *d = PTR(s, 0xa4); return (s32)((u32)((s32)((u32)I32(d, 0x40) << 8) / I32(d, 0x3c)) * 100u); }
static s32 carrier_dist(u8 *c) {
  s32 tmp[3], cp[3];
  cp3(cp, Mission_CarrierPos(g_Mission, tmp));
  return Vec3_ApproxLength(I32(SHIP(c), 0x28) - cp[0], I32(SHIP(c), 0x2c) - cp[1], I32(SHIP(c), 0x30) - cp[2]);
}
/* 00443d60: a wingman's unprompted radio: low on enemies, rejoining,
   breaking off when far from home and hurt, complaining when hit */
void __fastcall FighterControl_UpdateWingmanChatter(u8 *c) {
  if (!g_Player) return;
  u8 *pl = g_Player;
  if (PTR(c, 0x6dc) == pl) {
    if (!B(0x004a2d8c) && Mission_CountActiveEnemies()) { FC_Say(c, pl, 0xc, 1); B(0x004a2d8c) = 1; }
    if (!PTR(c, 0x7ac) && !U8(c, 0x711) && !I32(c, 0x70c)) {
      I32(c, 0x6d8) -= g_FrameTime;
      if ((s16)(I32(c, 0x6d8) >> 16) < 0) {   /* idle a while: form up again */
        B(0x004a2d8c) = 0;
        I32(c, 0x6ec) = 1;
        I32(c, 0x6d8) = 0x1800;
        FC_DoWingmanAction(c);
      }
    } else I32(c, 0x6d8) = 0xc00;
    if ((s32)U8(c, 0x633) + 1 > I32(c, 0x6a0)) {
      if (B(0x004a2d88)) { FC_Say(c, pl, 0xd, 1); B(0x004a2d88) = 0; }
      if (B(0x004a2d74)) {
        if (crt_rand() % ((s32)(0xffffffffu << (U8(c, 0x633) & 31)) + 7) == 0) FC_Say(c, pl, 0xf, 1);
        B(0x004a2d74) = 0;
      }
    }
    if (U8(c, 0x711) && Mission_CountActiveEnemies() && since_said(c) > (s32)(0x10u << (U8(c, 0x633) & 31)) && (crt_rand() & 0xf) == 0)
      FC_Say(c, pl, 0xb, 0);
    if (since_said(c) > 0x10 && (crt_rand() & 3) == 0) {
      u8 *s = SHIP(c);
      s32 v = hull_pct(s);
      u8 *att = PTR(s, 0x88), *p = g_Player;
      if ((s32)(((5u << (U8(c, 0x631) & 31)) + 0x2d) << 8) <= v) {
        if (carrier_dist(c) >= 0x4e2000) {
          if ((s32)U8(c, 0x633) + 1 > I32(c, 0x6a0)) { FC_Say(c, p, 0x13, 1); I32(c, 0x6a0)++; }
          else if (PTR(c, 0x7b4)) { FC_Say(c, p, 8, 1); I32(c, 0x6ec) = 3; FC_DoWingmanAction(c); }
          else I32(c, 0x6a0)--;
        }
      } else if ((s32)(((5u << ((u8)(2 - U8(c, 0x636)) & 31)) + 0x19) << 8) <= v && att && I32(att, 0x70) == -1 && U8(s, 0x7e))
        FC_Say(c, p, 6, 1);
    }
  }
  if (I32(SHIP(c), 0x70) == -1 && PTR(c, 0x7ac) == g_Player && since_said(c) > 0x10) {
    if ((crt_rand() & 7) == 0) FC_Say(c, pl, 0x21, 0);   /* a traitor taunts */
    I32(c, 0x704) = I32(c, 0x694) >> 8;
  }
}
/* 004440c0: the player's radio orders to a wingman, and the answer */
void __fastcall FighterControl_HandleMessage(u8 *c) {
  u8 *msg = 0;
  if (U8(c, 0x74) && Comms_Deliver(c + 0xc)) msg = c + 0x60c;
  if (!msg) return;
  u8 *from = PTR(PTR(msg, 8), 0x5a8);
  if (!from || g_Player != from) return;
  I32(c, 0x6ec) = 0;
  s32 reply = -1;
  switch (I32(msg, 0xc)) {
    case 0x64: {   /* status report */
      reply = 5;
      s32 v = hull_pct(SHIP(c));
      if (v <= 0x500) reply = 2;
      else if (v <= 0x2800) reply = 3;
      else if (v <= 0x3c00) reply = 4;
      break;
    }
    case 0x67:     /* break and attack */
      if (Mission_CountActiveEnemies()) { reply = 0x12; I32(c, 0x6ec) = 2; new_target(c, 0); }
      else reply = 0;
      break;
    case 0x68:     /* form on my wing */
      if (U8(c, 0x633)) { reply = 1; I32(c, 0x6ec) = 1; } else reply = 0;
      break;
    case 0x69: {   /* attack my target */
      reply = 0;
      if (U8(c, 0x633)) {
        u8 *t = PTR(PTR(from, 0x9c), 0x68);
        if (t && I32(SHIP(c), 0x70) != I32(t, 0x70)) { reply = 1; I32(c, 0x6ec) = 4; new_target(c, t); }
      }
      break;
    }
    case 0x6a:     /* return to base, if far enough out */
      reply = 0;
      if (U8(c, 0x633) && carrier_dist(c) >= 0x4e2000) { I32(c, 0x6ec) = 3; reply = 8; }
      break;
    case 0x6b: {   /* help me out */
      reply = 0;
      u8 *a = PTR(from, 0x88);
      if (U8(c, 0x633) && a) { reply = 1; new_target(c, a); I32(c, 0x6ec) = 4; }
      break;
    }
    case 0x6c:     /* radio silence */
      if (U8(c, 0x633)) {
        if (U8(c, 0x74)) Comms_Queue(c + 0xc, from, 1);
        U8(c, 0x712) = 1;
      } else reply = 0;
      break;
    case 0x6d: U8(c, 0x712) = 0; reply = 1; break;
    case 0x6e: case 0x6f: case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
      /* taunted: turn on the player after enough of it */
      I32(c, 0x7bc)++;
      if (6 - (s32)U8(c, 0x636) - (s32)U8(c, 0x631) <= I32(c, 0x7bc)) {
        ObjRef_Set(c + 0x7ac, g_Player);
        reply = 0x21;
        U8(c, 0x7c0) = 0;
        FC_ComputeTargetGeometry(c);
        FC_OnNewTarget(c);
        U8(c, 0x713) = 1;
      }
      if (crt_rand() & 1) reply = 0x21;
      break;
    default: crt_printf((const char *)0x004a3f1c);
  }
  FC_Say(c, from, reply, 1);
  if (I32(c, 0x6ec)) FC_DoWingmanAction(c);
}
/* 00444470: queue a radio line, at most every 4 ticks unless forced;
   lines 0xa and 0x21 pick from the pilot's variants */
void __thiscall FighterControl_Say(u8 *c, u8 *to, s32 id, u8 force) {
  if (U8(c, 0x712)) return;
  if (!force && since_said(c) <= 4) return;
  if (id == 0xa) {
    if (Random_Chance(0x46) && !GLOBAL(0x004ab8d4, s32)) { I32(SHIP(c), 0x90) = 0; id = -1; }
    else if (I32(c, 0x5e0)) id = crt_rand() % I32(c, 0x5e0) + 0x39;
  }
  if (id == 0x21 && I32(c, 0x5dc)) id = crt_rand() % I32(c, 0x5dc) + 0x21;
  if (id == -1) return;
  if (U8(c, 0x74)) Comms_Queue(c + 0xc, to, id);
  I32(c, 0x6fc) = id;
  I32(c, 0x704) = I32(c, 0x694) >> 8;
}
/* 00444540: flying in formation: answer attacks, else form on the leader */
u8 __fastcall FighterControl_FlyFormation(u8 *c) {
  if (FC_ReactToAttacker(c)) return 1;
  if (PTR(c, 0x640)) { update(PTR(c, 0x640)); return 1; }
  if (U8(g_Mission, 0x19)) {
    if (U8(c, 0x710)) { begin(PTR(c, 0x66c), 0, 0x200); return 1; }
    new_target(c, PTR(c, 0x6dc));
    begin(PTR(c, 0x668), 0, 0x200);
    return 1;
  }
  FC_FollowMission(c);
  if (!PTR(c, 0x640)) I32(PTR(c, 0x7c8), 8) = 0;
  return 1;
}

const Hook fighter_hooks[] = {
  {0x00462370, (void *)FighterControlFactory_dtor, "FighterControlFactory_dtor"}, {0x00462380, (void *)FighterControlFactory_DeletingDtor, "FighterControlFactory_DeletingDtor"},
  {0x004623c0, (void *)FighterControlFactory_InitFields, "FighterControlFactory_InitFields"}, {0x004623d0, (void *)FighterControlFactory_Kind, "FighterControlFactory_Kind"},
  {0x004623e0, (void *)FighterControlFactory_Create, "FighterControlFactory_Create"}, {0x004624d0, (void *)FighterControl_BlinkInit, "FighterControl_BlinkInit"},
  {0x004624f0, (void *)FighterControl_DeletingDtor, "FighterControl_DeletingDtor"}, {0x00462510, (void *)FighterControl_Think, "FighterControl_Think"},
  {0x00462640, (void *)FighterControl_StayNearGuard, "FighterControl_StayNearGuard"}, {0x00462700, (void *)FighterControl_HandleMissileWarning, "FighterControl_HandleMissileWarning"},
  {0x00462840, (void *)FighterControl_ChooseManeuver, "FighterControl_ChooseManeuver"}, {0x00462900, (void *)FighterControl_ScanNearby, "FighterControl_ScanNearby"},
  {0x00462b30, (void *)FighterControl_ReactToAttacker, "FighterControl_ReactToAttacker"}, {0x00462e30, (void *)FighterControl_LoadIntel, "FighterControl_LoadIntel"},
  {0x00463640, (void *)FighterControl_GetDecisionFunc, "FighterControl_GetDecisionFunc"}, {0x00463690, (void *)FighterControl_CreateManeuver, "FighterControl_CreateManeuver"},
  {0x004636e0, (void *)FighterControl_ResetState, "FighterControl_ResetState"}, {0x00463700, (void *)FighterControl_Init, "FighterControl_Init"},
  {0x00463890, (void *)FighterControl_Update, "FighterControl_Update"}, {0x004639e0, (void *)FighterControl_dtor, "FighterControl_dtor"},
  {0x00439830, (void *)FighterControl_ComputeTargetGeometry, "FighterControl_ComputeTargetGeometry"}, {0x004399e0, (void *)FighterControl_OnNewTarget, "FighterControl_OnNewTarget"},
  {0x00425040, (void *)FighterControl_AvoidObject, "FighterControl_AvoidObject"}, {0x0040f7e0, (void *)FighterControl_SetCommand, "FighterControl_SetCommand"},
  {0x0040fa70, (void *)FighterControl_FollowMission, "FighterControl_FollowMission"}, {0x00443bd0, (void *)FighterControl_DoWingmanAction, "FighterControl_DoWingmanAction"},
  {0x00443d60, (void *)FighterControl_UpdateWingmanChatter, "FighterControl_UpdateWingmanChatter"}, {0x004440c0, (void *)FighterControl_HandleMessage, "FighterControl_HandleMessage"},
  {0x00444470, (void *)FighterControl_Say, "FighterControl_Say"}, {0x00444540, (void *)FighterControl_FlyFormation, "FighterControl_FlyFormation"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: against the original with recorded callees; the
   geometry (lead point, headings) runs for real */
typedef struct {
  u8 pad[0x20], ctrl[0x800], ship[0x100], tgt[0x100], obj[4][0x100], man[16][0x40], weap[0x80], wtype[0x40], dmg[0x60];
  u8 type[0x40], ttype[0x20], inp[0x30], holder[0x5b0], mission[0x40], iff[0xa0], fac[0x20], vec[2][0x10], heap[0x1000];
} FSide;
static FSide g_fs[2];
static int g_fsd, g_ffail;
static u32 g_flog[2][384], g_fln[2], g_fheap[2], g_fstream[128], g_fpos[2], g_fstk;
static void flog(u32 v) { if (g_fln[g_fsd] < 384) g_flog[g_fsd][g_fln[g_fsd]] = v; g_fln[g_fsd]++; }
static u32 foff(const void *p) {
  const u8 *b = (const u8 *)&g_fs[g_fsd];
  if ((const u8 *)p >= b && (const u8 *)p < b + sizeof(FSide)) return 0x80000000u | (u32)((const u8 *)p - b);
  if ((u32)p - g_fstk + 0x10000 < 0x20000) return 5;
  return (u32)p;
}
static u32 fnext(void) { return g_fstream[g_fpos[g_fsd]++ & 127]; }
static u8 *__cdecl fr_new(u32 n) {
  flog(0x800); flog(n);
  if (g_ffail && !(fnext() & 7)) return 0;
  u32 at = (g_fheap[g_fsd] + 3) & ~3u;
  if (at + n > sizeof g_fs[0].heap) return 0;
  g_fheap[g_fsd] = at + n;
  return g_fs[g_fsd].heap + at;
}
static void __cdecl fr_delete(void *p) { flog(0x801); flog(foff(p)); }
static s32 __cdecl fr_rand(void) { flog(0x802); return (s32)(fnext() & 0x7fff); }
static void __thiscall fr_refset(u8 *r, u8 *o) { flog(0x807); flog(foff(r)); flog(foff(o)); *(u8 *P32 *)r = o; }
static void __fastcall fr_refdtor(u8 *r) { flog(0x808); flog(foff(r)); }
static s32 __fastcall fr_count(u8 *l) { flog(0x810); flog(foff(l)); return (s32)(fnext() % 7); }
static u8 *__thiscall fr_next(u8 *l, u8 **it) {
  flog(0x811); flog(foff(l)); flog(foff(*it));
  u32 r = fnext() % 7;
  FSide *S = &g_fs[g_fsd];
  return r < 4 ? S->obj[r] : r == 4 ? S->tgt : r == 5 ? S->ship : 0;
}
static u8 *__thiscall fr_manctor(u8 *m, u8 *c) { flog(0x812); flog(foff(m)); flog(foff(c)); return m; }
#define FR0(nm, id) static void __fastcall nm(u8 *a) { flog(id); flog(foff(a)); }
FR0(fr_scctor, 0x820) FR0(fr_scdtor, 0x821) FR0(fr_facdtor, 0x822) FR0(fr_inctor, 0x823) FR0(fr_inclear, 0x824) FR0(fr_skill, 0x825)
static u8 __thiscall fr_wingslot(u8 *l, u8 *o) { flog(0x830); flog(foff(l)); flog(foff(o)); return (u8)(fnext() % 4 == 0); }
static s32 *__cdecl fr_lead(s32 *out, u8 *t, u8 *sh, s32 lead) {
  flog(0x850); flog(foff(t)); flog(foff(sh)); flog((u32)lead);
  for (int k = 0; k < 3; k++) out[k] = (s32)fnext();
  return out;
}
static s32 __thiscall fr_find(u8 *f, u32 tag, s32 z) { flog(0x831); flog(foff(f)); flog(tag); flog((u32)z); I32(f, 0x90) = (s32)(fnext() % 14) - 1; return (s32)(fnext() % 4 != 0); }
static u8 __fastcall fr_readbyte(u8 *f) { flog(0x832); flog(foff(f)); u32 r = fnext() % 8; return (u8)(r < 6 ? r : fnext()); }
static int __cdecl fr_sprintf(char *d, const char *f, u32 a) { flog(0x833); flog(foff(d)); flog((u32)f); if ((u32)f != 0x004a537c) flog(foff((void *)a)); return 0; }
static void __cdecl fr_fatal(const char *m) { flog(0x834); flog(foff(m)); }
static int __cdecl fr_printf(const char *m) { flog(0x835); flog((u32)m); return 0; }
static s32 __cdecl fr_enemies(void) { flog(0x836); return (s32)(fnext() % 3); }
static s32 *__thiscall fr_carrier(u8 *mi, s32 *out) {
  flog(0x837); flog(foff(mi)); flog(foff(out));
  for (int k = 0; k < 3; k++) out[k] = (s32)(fnext() % 0x1000000) - 0x800000;
  return out;
}
static u8 __cdecl fr_deliver(u8 *cm) { flog(0x838); flog(foff(cm)); return (u8)(fnext() % 3 != 0); }
static void __cdecl fr_queue(u8 *cm, u8 *o, s32 id) { flog(0x839); flog(foff(cm)); flog(foff(o)); flog((u32)id); }
static u8 __cdecl fr_chance(s32 n) { flog(0x83a); flog((u32)n); return (u8)(fnext() & 1); }
/* the maneuver and object vtables */
static u32 __thiscall fv_del(u8 *o, u32 f) { flog(0x900); flog(foff(o)); flog(f); return 0; }
static void __thiscall fv_begin(u8 *m, u8 *o, s32 t) { flog(0x901); flog(foff(m)); flog(foff(o)); flog((u32)t); }
static void __thiscall fv_update(u8 *m) { flog(0x902); flog(foff(m)); }
static u32 __thiscall fv_score(u8 *m, u8 *o) { flog(0x903); flog(foff(m)); flog(foff(o)); u32 r = fnext() % 16; return r < 4 ? 0 : r - 4; }
static u32 __thiscall fv_alive(u8 *o) { flog(0x904); flog(foff(o)); return (fnext() % 4) != 0; }
static u32 __thiscall fv_class(u8 *o) { flog(0x905); flog(foff(o)); return fnext() % 4 ? 0x28 : 0x32; }
static u8 __thiscall fd_decide(u8 *c) { flog(0x906); flog(foff(c)); return (u8)(fnext() % 3 == 0); }
static void *g_vt_fman[4] = {(void *)fv_del, (void *)fv_begin, (void *)fv_update, (void *)fv_score};
static void *g_vt_fobj[8] = {0, 0, 0, (void *)fv_alive, 0, 0, 0, (void *)fv_class};
static s32 frnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
#define Matrix3_Rotate ORIG(0x0046e750, void(__thiscall *)(u8 *, const s32 *, const s32 *, const s32 *))
static void f_obj(FSide *S, u8 *x, u8 **pool) {
  *(void *P32 *P32 *)x = g_vt_fobj;
  for (int k = 0; k < 3; k++) I32(x, 0x28 + 4 * k) = frnd(-0x800000, 0x800000);
  if (frnd(0, 1)) for (int k = 0; k < 3; k++) I32(x, 0x28 + 4 * k) = I32(S->ship, 0x28 + 4 * k) + frnd(-0x60000, 0x60000);
  if (x != S->ship && !frnd(0, 2)) {   /* exactly at a range threshold */
    static const s32 th[3] = {0x13880, 0x4b0, 0x2710};
    for (int k = 0; k < 3; k++) I32(x, 0x28 + 4 * k) = I32(S->ship, 0x28 + 4 * k);
    I32(x, 0x28) += (th[frnd(0, 2)] + frnd(-2, 2)) << 8;
  }
  for (int i = 0; i < 9; i++) I32(x, 0x34 + 4 * i) = i % 4 == 0 ? 0x100 : 0;
  if (frnd(0, 3)) { s32 a = frnd(0, 0x167ff), b = frnd(0, 0x167ff), c = frnd(0, 0x167ff); Matrix3_Rotate(x + 0x34, &a, &b, &c); }
  for (int k = 0; k < 3; k++) I32(x, 0x58 + 4 * k) = frnd(-0x8000, 0x8000);
  I32(x, 0x70) = frnd(-1, 1);
  for (int o = 0x7c; o <= 0x87; o++) U8(x, o) = (u8)(frnd(0, 2) == 0);
  U8(x, 0x7e) = (u8)frnd(0, 2); U8(x, 0x85) = (u8)(frnd(0, 1) ? 0 : frnd(1, 12));
  PTR(x, 0x88) = pool[frnd(0, 6)]; PTR(x, 0x8c) = pool[frnd(0, 6)];
  PTR(x, 0x9c) = S->weap; PTR(x, 0xa4) = S->dmg; PTR(x, 0x24) = S->type;
  PTR(x, 0x10) = frnd(0, 2) ? 0 : pool[frnd(1, 6)];   /* the object list's next */
  U8(x, 0xc4) = (u8)frnd(0, 1); U8(x, 0xc5) = (u8)(frnd(0, 3) == 0);
  static const u32 kinds[3] = {0xbeef0001u, 0xbeef0002u, KIND_CAPITAL};
  I32(x, 0xd0) = (s32)kinds[frnd(0, 2)];
}
static void f_build(FSide *S, int op) {
  rng_fill(S, sizeof(FSide));
  u8 *pool[7] = {0, S->ship, S->tgt, S->obj[0], S->obj[1], S->obj[2], S->obj[3]};
  for (int k = 0; k < 3; k++) I32(S->ship, 0x28 + 4 * k) = frnd(-0x800000, 0x800000);
  f_obj(S, S->ship, pool); f_obj(S, S->tgt, pool);
  for (int i = 0; i < 4; i++) f_obj(S, S->obj[i], pool);
  PTR(S->weap, 8) = S->wtype; I32(S->wtype, 0x24) = frnd(0, 8); PTR(S->weap, 0x68) = pool[frnd(0, 6)];
  I32(S->dmg, 0x3c) = frnd(1, 0x1000); I32(S->dmg, 0x40) = frnd(0, I32(S->dmg, 0x3c));
  PTR(S->type, 0x28) = S->ttype; I32(S->ttype, 0x10) = frnd(0, 0x40000);
  for (int i = 0; i < 16; i++) {
    u8 *m = S->man[i];
    *(void *P32 *P32 *)m = g_vt_fman;
    PTR(m, 0x1c) = S->ctrl;
    static const u8 ids[8] = {0x17, 0xc, 7, 0xd, 0x20, 5, 0xb, 0};
    U8(m, 0x28) = ids[frnd(0, 7)];
  }
  u8 *c = S->ctrl;
  PTR(c, 4) = S->ship; PTR(c, 8) = S->fac;
  PTR(c, 0x640) = frnd(0, 1) ? S->man[frnd(0, 15)] : 0;
  for (int i = 0; i < 12; i++) PTR(c, 0x650 + 4 * i) = S->man[i];
  PTR(c, 0x6b0) = pool[frnd(0, 6)]; PTR(c, 0x6b4) = pool[frnd(0, 6)]; PTR(c, 0x6dc) = pool[frnd(0, 6)]; PTR(c, 0x6e0) = pool[frnd(0, 6)];
  PTR(c, 0x7ac) = pool[frnd(0, 6)]; PTR(c, 0x7b4) = frnd(0, 1) ? PTR(c, 0x7ac) : pool[frnd(0, 6)];
  PTR(c, 0x7c8) = S->inp;
  int nd = frnd(0, 3);
  for (int i = 0; i < nd; i++) PTR(c, 0x718 + 4 * i) = (u8 *)fd_decide;
  PTR(c, 0x718 + 4 * nd) = 0;
  I32(c, 0x740) = frnd(0, 20);
  for (int i = 0; i < 20; i++) { PTR(c, 0x744 + 5 * i) = frnd(0, 4) ? S->man[frnd(0, 15)] : 0; }
  static const u16 bo[] = {0x70c, 0x710, 0x711, 0x712, 0x713, 0x715, 0x716, 0x68c, 0x68e, 0x74};
  for (u32 i = 0; i < sizeof bo / sizeof bo[0]; i++) U8(c, bo[i]) = (u8)(frnd(0, 2) == 0);
  I32(c, 0x70c) = frnd(0, 3) == 0;
  U8(c, 0x631) = (u8)frnd(0, 3); U8(c, 0x633) = (u8)frnd(0, 2); U8(c, 0x634) = (u8)frnd(0, 3); U8(c, 0x635) = (u8)frnd(0, 3); U8(c, 0x636) = (u8)frnd(0, 3);
  I32(c, 0x694) = frnd(0, 0x100000); I32(c, 0x704) = (I32(c, 0x694) >> 8) - frnd(-4, 40); I32(c, 0x708) = (I32(c, 0x694) >> 8) - frnd(-4, 60);
  I32(c, 0x6a0) = frnd(-2, 4); I32(c, 0x6d4) = frnd(0, 1) ? 0x2710 : frnd(0, 0x10000); I32(c, 0x6d8) = frnd(-0x10, 0x1800); I32(c, 0x6ec) = frnd(0, 5);
  static const s32 cmds[6] = {(s32)0xfeed00bf, -1, (s32)0xfeed00b0, 5, 0, 0};
  I32(c, 0x6d0) = frnd(0, 2) ? (s32)(0xfeed00a1 + frnd(0, 0xd)) : cmds[frnd(0, 5)];
  I32(c, 0x7b8) = frnd(0, 10); I32(c, 0x7bc) = frnd(0, 8); I32(c, 0x7c4) = frnd(-0x40, 0x300); U8(c, 0x698) = (u8)frnd(0, 7);
  I32(c, 0x5dc) = frnd(0, 4); I32(c, 0x5e0) = frnd(0, 4);
  U8(c, 0x714) = (u8)frnd(0, 20);
  PTR(c, 0x60c + 8) = S->holder; I32(c, 0x60c + 0xc) = frnd(0, 9) ? frnd(0x64, 0x78) : (s32)rng_next();
  PTR(S->holder, 0x5a8) = frnd(0, 3) ? GLOBAL(0x004ab3c0, u8 *P32) : pool[frnd(0, 6)];
  U8(S->mission, 0x19) = (u8)frnd(0, 1);
  I32(S->iff, 0x90) = frnd(-1, 12); I32(S->iff, 0x94) = frnd(0, 0x100);
  for (int k = 0; k < 3; k++) { I32(S->vec[0], 4 * k) = frnd(-0x10000, 0x10000); I32(S->vec[1], 4 * k) = frnd(-0x10000, 0x10000); }
  (void)op;
}
#define FNOP 30
static u32 f_op(int op, int s, FSide *S, u32 a) {
#define F1(ad, Ty, fn, ...) (s ? (u32)fn(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define FV(ad, Ty, fn, ...) do { if (s) fn(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  typedef void(__fastcall *V1)(u8 *);
  typedef u8(__fastcall *B1)(u8 *);
  typedef u8 *(__thiscall *DD)(u8 *, u8);
  u8 *c = S->ctrl;
  u8 *pool[7] = {0, S->ship, S->tgt, S->obj[0], S->obj[1], S->obj[2], S->obj[3]};
  u8 *o = pool[a % 7];
  switch (op) {
    case 0: FV(0x00462370, V1, FighterControlFactory_dtor, S->fac); return 0;
    case 1: return foff((void *)F1(0x00462380, DD, FighterControlFactory_DeletingDtor, S->fac, (u8)a));
    case 2: FV(0x004623c0, void(__thiscall *)(u8 *, u8 *), FighterControlFactory_InitFields, S->fac, S->iff); return 0;
    case 3: return F1(0x004623d0, u32(__cdecl *)(void), FighterControlFactory_Kind);
    case 4: return foff((void *)F1(0x004623e0, u8 *(__thiscall *)(u8 *, u8 *), FighterControlFactory_Create, S->fac, S->ship));
    case 5: return foff((void *)F1(0x004624d0, u8 *(__fastcall *)(u8 *), FighterControl_BlinkInit, c + 0x68c));
    case 6: return foff((void *)F1(0x004624f0, DD, FighterControl_DeletingDtor, c, (u8)a));
    case 7: FV(0x00462510, V1, FighterControl_Think, c); return 0;
    case 8: return F1(0x00462640, B1, FighterControl_StayNearGuard, c) & 0xff;
    case 9: return F1(0x00462700, B1, FighterControl_HandleMissileWarning, c) & 0xff;
    case 10: return F1(0x00462840, B1, FighterControl_ChooseManeuver, c) & 0xff;
    case 11: return F1(0x00462900, B1, FighterControl_ScanNearby, c) & 0xff;
    case 12: return F1(0x00462b30, B1, FighterControl_ReactToAttacker, c) & 0xff;
    case 13: FV(0x00462e30, void(__thiscall *)(u8 *, u8 *), FighterControl_LoadIntel, c, S->iff); return 0;
    case 14: return F1(0x00463640, void *(__thiscall *)(u8 *, s32), FighterControl_GetDecisionFunc, c, (s32)(a % 6));
    case 15: return foff((void *)F1(0x00463690, u8 *(__thiscall *)(u8 *, u8), FighterControl_CreateManeuver, c, (u8)(a % 3 ? 0 : a)));
    case 16: FV(0x004636e0, V1, FighterControl_ResetState, c); return 0;
    case 17: FV(0x00463700, void(__thiscall *)(u8 *, u8 *, u8 *), FighterControl_Init, c, S->fac, S->ship); return 0;
    case 18: return F1(0x00463890, B1, FighterControl_Update, c) & 0xff;
    case 19: FV(0x004639e0, V1, FighterControl_dtor, c); return 0;
    case 20: FV(0x00439830, V1, FighterControl_ComputeTargetGeometry, c); return 0;
    case 21: FV(0x004399e0, V1, FighterControl_OnNewTarget, c); return 0;
    case 22: return F1(0x00425040, u8(__thiscall *)(u8 *, u8 *), FighterControl_AvoidObject, c, o) & 0xff;
    case 23: {
      u32 cmd = a % 5 ? 0xfeed00a1 + (a >> 8) % 0x1f : a;
      s32 *vb = cmd == 0xfeed00ac ? (s32 *)((a >> 3) % 0x40) : (s32 *)S->vec[1];
      return F1(0x0040f7e0, u32(__thiscall *)(u8 *, u32, u8 *, s32 *, s32 *), FighterControl_SetCommand, c, cmd, o, (s32 *)S->vec[0], vb);
    }
    case 24: return F1(0x0040fa70, B1, FighterControl_FollowMission, c) & 0xff;
    case 25: return F1(0x00443bd0, B1, FighterControl_DoWingmanAction, c) & 0xff;
    case 26: FV(0x00443d60, V1, FighterControl_UpdateWingmanChatter, c); return 0;
    case 27: FV(0x004440c0, V1, FighterControl_HandleMessage, c); return 0;
    case 28: {
      static const s32 ids[6] = {0xa, 0x21, -1, 6, 0x13, 0};
      s32 id = a % 3 ? ids[(a >> 4) % 6] : (s32)((a >> 4) % 0x40);
      FV(0x00444470, void(__thiscall *)(u8 *, u8 *, s32, u8), FighterControl_Say, c, o, id, (u8)((a >> 12) & 1));
      return 0;
    }
    case 29: return F1(0x00444540, B1, FighterControl_FlyFormation, c) & 0xff;
  }
  return 0;
}
static const struct { u32 at, len; } g_freg[] = {{0x004b1878, 0x50}, {0x004a2d74, 1}, {0x004a2d88, 1}, {0x004a2d8c, 1}, {0x004ab8d4, 4}};
enum { NFREG = sizeof g_freg / sizeof g_freg[0] };
static const u32 g_fptr[] = {0x004ab280, 0x004ab3c0, 0x004a41ac};
enum { NFPTR = 3 };
static int t_fighter(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)fr_new}, {0x490810, (void *)fr_delete}, {0x491050, (void *)fr_rand}, {0x48cb40, (void *)fr_refset},
    {0x48cb20, (void *)fr_refdtor}, {0x4868a0, (void *)fr_count}, {0x486a40, (void *)fr_next}, {0x43b290, (void *)fr_manctor},
    {0x4624a0, (void *)fr_scctor}, {0x460910, (void *)fr_scdtor}, {0x4607d0, (void *)fr_facdtor}, {0x4103c0, (void *)fr_inctor},
    {0x410440, (void *)fr_inclear}, {0x4339d0, (void *)fr_skill}, {0x44f1b0, (void *)fr_wingslot}, {0x483830, (void *)fr_find}, {0x439a60, (void *)fr_lead},
    {0x483e30, (void *)fr_readbyte}, {0x490820, (void *)fr_sprintf}, {0x4702b0, (void *)fr_fatal}, {0x491000, (void *)fr_printf},
    {0x450c20, (void *)fr_enemies}, {0x450e30, (void *)fr_carrier}, {0x431f00, (void *)fr_deliver}, {0x431c70, (void *)fr_queue},
    {0x46fc70, (void *)fr_chance}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  u8 gsave[0x60], gval[0x60], gres[2][0x60];
  u32 psave[NFPTR], pres[2][NFPTR];
  int anchor;
  g_fstk = (u32)&anchor;
  u32 n = 0;
  for (int i = 0; i < NFREG; i++) for (u32 j = 0; j < g_freg[i].len; j++) gsave[n++] = *(u8 *)(g_freg[i].at + j);
  for (int i = 0; i < NFPTR; i++) psave[i] = GLOBAL(g_fptr[i], u32);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 30000; it++) {
    int op = it % FNOP;
    int psel = frnd(0, 3);
    GLOBAL(0x004ab3c0, u8 *P32) = psel == 0 ? g_fs[0].ship : psel == 1 ? g_fs[0].tgt : g_fs[0].obj[0];   /* for the builder */
    f_build(&g_fs[0], op);
    for (int i = 0; i < 128; i++) g_fstream[i] = rng_next();
    g_ffail = op == 13;
    u32 a = rng_next(), r[2];
    for (u32 i = 0; i < n; i++) gval[i] = (u8)rng_next();
    gval[0x50] = (u8)frnd(0, 1); gval[0x51] = (u8)frnd(0, 1); gval[0x52] = (u8)frnd(0, 1); gval[0x53] = (u8)frnd(0, 1);
    s32 ft = frnd(1, 0x40);
    const u8 *A = (const u8 *)&g_fs[0]; u8 *Bp = (u8 *)&g_fs[1];
    for (u32 i = 0; i + 4 <= sizeof(FSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v >= (u32)A && v < (u32)A + sizeof(FSide)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + i) = v;
    }
    for (int i = 0; i < 20; i++) {   /* the maneuver list's pointers are unaligned */
      u32 at = (u32)(g_fs[0].ctrl - A) + 0x744 + 5 * i, v = *(const u32 *)(A + at);
      if (v >= (u32)A && v < (u32)A + sizeof(FSide)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + at) = v;
    }
    for (int s = 0; s < 2; s++) {
      FSide *S = &g_fs[s];
      g_fsd = s; g_fln[s] = 0; g_fheap[s] = 0; g_fpos[s] = 0;
      u32 o = 0;
      for (int i = 0; i < NFREG; i++) for (u32 j = 0; j < g_freg[i].len; j++) *(u8 *)(g_freg[i].at + j) = gval[o++];
      GLOBAL(0x004ab280, s32) = ft;
      GLOBAL(0x004ab3c0, u8 *P32) = psel == 0 ? S->ship : psel == 1 ? S->tgt : psel == 2 ? S->obj[0] : 0;
      GLOBAL(0x004a41ac, u8 *P32) = S->mission;
      r[s] = f_op(op, s, S, a);
      o = 0;
      for (int i = 0; i < NFREG; i++) for (u32 j = 0; j < g_freg[i].len; j++) gres[s][o++] = *(u8 *)(g_freg[i].at + j);
      for (int i = 0; i < NFPTR; i++) pres[s][i] = foff((void *)GLOBAL(g_fptr[i], u32));
    }
    int ld = g_fln[0] != g_fln[1];
    u32 li = 0;
    for (; !ld && li < g_fln[0] && li < 384; li++) ld = g_flog[0][li] != g_flog[1][li];
    int gd = 0;
    for (u32 i = 0; i < n; i++) if (gres[0][i] != gres[1][i]) { gd = (int)i + 1; break; }
    for (int i = 0; i < NFPTR; i++) if (pres[0][i] != pres[1][i]) gd = 0x1000 + i;
    int md = 0;
    for (u32 i = 0; i < sizeof(FSide); i++) {
      if (A[i] == Bp[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(FSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(Bp + j);
        if (p >= (u32)A && p < (u32)A + sizeof(FSide) && p - (u32)A == q - (u32)Bp) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int dd = ld || gd || md || r[0] != r[1];
    if (dd && bad < 10)
      log_fmt("  op %d step %d: log %d at %u (%u/%u: %x/%x) globals %x mem %x ret %x/%x\n", op, it, ld, li ? li - 1 : 0, g_fln[0], g_fln[1],
              li && li <= 384 ? g_flog[0][li - 1] : 0, li && li <= 384 ? g_flog[1][li - 1] : 0, gd, md ? md - 1 : 0, r[0], r[1]);
    if (dd && bad < 3) for (int s2 = 0; s2 < 2; s2++) {
      log_fmt("   side %d:", s2);
      for (u32 i = 0; i < g_fln[s2] && i < 48; i++) log_fmt(" %x", g_flog[s2][i]);
      log_fmt("\n");
    }
    bad += dd;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  n = 0;
  for (int i = 0; i < NFREG; i++) for (u32 j = 0; j < g_freg[i].len; j++) *(u8 *)(g_freg[i].at + j) = gsave[n++];
  for (int i = 0; i < NFPTR; i++) GLOBAL(g_fptr[i], u32) = psave[i];
  return bad;
}
const Test fighter_tests[] = {{"fighters", t_fighter}, {0}};
#else
const Test fighter_tests[] = {{0}};
#endif
