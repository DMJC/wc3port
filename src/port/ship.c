/* Ships: ShipType (loads the system factories and afterburner/cloak
   data and builds a ship with its five systems), Ship (init, the per-frame
   update with dying, cloak, afterburner and player effects, the collision
   and hit handler, destruction), the ship controls' base and the capital
   control factory. Ported from the assembly.

   ShipType: +0x38 control, +0x3c dynamics, +0x40 weapons, +0x44 shields,
   +0x48 damage factories; +0x4c has afterburner flames, +0x4d slides,
   +0x50 flame count, +0x54 afterburner time, +0x58 flame offsets (12
   each), +0x5c flame object name, +0x68 fuel, +0x6c burn rate, +0x70..
   +0x80 cloak data. Ship (0xec, a Mobile): +0x7d dying, +0x7e hit by (1
   gun, 2 missile), +0x7f/+0x83 hit, +0x80 flash, +0x81 fly-by sound,
   +0x82 alarm, +0x84 collided, +0x86 hit by a type 0x10 missile, +0x87
   counts as a capital kill, +0x88 attacker, +0x8c collided with, +0x90
   dying timer, +0x94 control, +0x98 dynamics, +0x9c weapons, +0xa0
   shields, +0xa4 damage, +0xa8 has flames, +0xac afterburner time, +0xb0
   flame frame, +0xb4 flames, +0xb8 count, +0xbc offsets, +0xc0 fuel,
   +0xc4 cloak capable, +0xc5 cloaked, +0xc6 changing, +0xc8 cloak step,
   +0xcc step timer, +0xd0 kind (0xbeef0001 player, 2 AI fighter, 3
   capital), +0xd8 power scale, +0xdc power setting, +0xe0/+0xe4 shake
   amount and time. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define SHL(x, n) ((s32)((u32)(x) << (n)))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FD ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define Rand ORIG(0x00480d7e, s32(__cdecl *)(void))
#define Random_Range ORIG(0x0046fc30, s32(__cdecl *)(s32))
#define Random_Chance ORIG(0x0046fc70, u8(__cdecl *)(s32))
#define Object_Spawn ORIG(0x00434ec0, u8 *(__cdecl *)(const char *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const u8 *))
#define Matrix3_Rotate ORIG(0x0046e750, void(__thiscall *)(u8 *, const s32 *, const s32 *, const s32 *))
#define Matrix3_Yaw ORIG(0x0046e6c0, void(__thiscall *)(u8 *, const s32 *))
#define Matrix3_Pitch ORIG(0x0046e720, void(__thiscall *)(u8 *, const s32 *))
#define Matrix3_Orthonormalize ORIG(0x0046e7f0, void(__fastcall *)(u8 *))
#define Matrix3_ctor ORIG(0x0046e0c0, void(__fastcall *)(u8 *))
#define ObjectList_Add ORIG(0x004867b0, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_dtor ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define SoundBank_Play ORIG(0x00438f60, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define SoundBank_Play3D ORIG(0x00438d20, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define SoundBank_IsPlaying ORIG(0x004391b0, u8(__thiscall *)(u8 *, u32))
#define SoundBank_Stop ORIG(0x004390c0, void(__thiscall *)(u8 *, u32, s32))
#define SoundBank_Release ORIG(0x00439140, void(__thiscall *)(u8 *, u32))
#define Vec3_Normalize ORIG(0x0046dc80, void(__fastcall *)(s32 *))
#define Vec3_Negate ORIG(0x0046dce0, void(__fastcall *)(s32 *))
#define Vec3_Length ORIG(0x0046d4c0, void(__thiscall *)(const s32 *, s32 *))
#define Vec3_DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Vec3_RejectFrom ORIG(0x0046d740, s32 *(__thiscall *)(const s32 *, s32 *, const s32 *))
#define Vec3_ProjectOnto ORIG(0x0046d6a0, s32 *(__thiscall *)(const s32 *, s32 *, const s32 *))
#define Vec3_MulMatrixT ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const u8 *))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Angle_Acos ORIG(0x0046fa00, s32 *(__cdecl *)(s32 *, const s32 *))
#define Object_Update ORIG(0x0048c920, u8(__fastcall *)(u8 *))
#define Object_SetType ORIG(0x0048c8e0, void(__thiscall *)(u8 *, u8 *))
#define Resource_ctor ORIG(0x00486f10, void(__fastcall *)(u8 *))
#define Object_ctor ORIG(0x0048c880, void(__fastcall *)(u8 *))
#define Mobile_ctor ORIG(0x0045dd10, void(__fastcall *)(u8 *))
#define Mobile_dtor ORIG(0x0045dd60, void(__fastcall *)(u8 *))
#define ObjectType_dtor ORIG(0x0046c910, void(__fastcall *)(u8 *))
#define ObjectType_InitInstance ORIG(0x0046c970, void(__thiscall *)(u8 *, u8 *))
#define ObjectType_LoadBase ORIG(0x0046c9e0, void(__thiscall *)(u8 *, u8 *))
#define Mission_GetWingmanSlot ORIG(0x0044f1b0, u8(__thiscall *)(u8 *, u8 *))
#define PartList_FindByObject ORIG(0x0044f150, u8 *(__thiscall *)(u8 *, u8 *))
#define FighterControl_Say ORIG(0x00444470, void(__thiscall *)(u8 *, u8 *, s32, s32))
#define CapitalControl_Say ORIG(0x0042a820, void(__thiscall *)(u8 *, u8 *, s32, s32))
#define CameraManager_StartVictimCam ORIG(0x0045b4d0, void(__thiscall *)(u8 *, u8 *, u8 *))
#define CameraManager_SetMode ORIG(0x0045b590, void(__thiscall *)(u8 *, s32))
#define Palette_Flash ORIG(0x004891a0, void(__thiscall *)(u8 *, const s32 *, s32, s32, s32))
#define Palette_Restore ORIG(0x00489320, void(__thiscall *)(u8 *, const s32 *))
#define Palette_Fade ORIG(0x00489350, void(__thiscall *)(u8 *, const s32 *))
#define Terrain_HeightAt ORIG(0x0045bf10, void(__thiscall *)(u8 *, s32 *, const s32 *, s32 *, s32))
#define Pilot_IsUnavailable ORIG(0x004079a0, u8(__cdecl *)(s32))
#define PlayerInput_Clear ORIG(0x00410440, void(__fastcall *)(u8 *))
#define Iff_EnterForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_Leave ORIG(0x00483950, void(__fastcall *)(u8 *))
#define Iff_ReadInt ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define Iff_ReadString ORIG(0x00489900, void(__thiscall *)(u8 *, u8 *))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define Preload ORIG(0x00456100, void(__thiscall *)(u8 *, const u8 *))
#define Ship_ClearSystems_ ORIG(0x0046ac90, void(__fastcall *)(u8 *))
#define Ship_Init_ ORIG(0x0046ad80, void(__thiscall *)(u8 *, u8 *))
#define Ship_GetInput_ ORIG(0x0046c1d0, u8 *(__fastcall *)(u8 *))
#define Ship_dtor_ ORIG(0x0046c0b0, void(__fastcall *)(u8 *))
#define ShipType_InitShip_ ORIG(0x004693c0, void(__thiscall *)(u8 *, u8 *))
#define ShipType_ClearData_ ORIG(0x00469480, void(__fastcall *)(u8 *))
#define ShipControl_SetKindBase_ ORIG(0x00460890, void(__fastcall *)(u8 *))
#define ShipControl_dtor_ ORIG(0x00460910, void(__fastcall *)(u8 *))
#define CapCtlFactory_dtor_ ORIG(0x0042a4d0, void(__fastcall *)(u8 *))
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_Terrain GLOBAL(0x004a2708, u8 *P32)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_Objects ((u8 *)0x004b2540)
#define g_SoundBank ((u8 *)0x004a9580)
#define g_Palette ((u8 *)0x004b3648)
#define g_Cameras ((u8 *)0x004b1830)
#define g_Preloads ((u8 *)0x004ab360)
#define g_Pan GLOBAL(0x004a3a84, s32)
#define g_HitPos ((s32 *)0x004b18c8)
#define g_Regs ((s32 *)0x004ab840)   /* gameflow registers */
#define B(a) GLOBAL(a, u8)
#define VT_SHIPTYPE 0x0049cff8
#define VT_SHIP 0x0049d568
#define VT_RESOBJ 0x0049b460
#define VT_MOBILE 0x0049b430
#define VT_SHIPCONTROL 0x0049c170
#define VT_COMM 0x0049c180
#define VT_COMMBASE 0x0049c7c0
#define VT_CAPCTLFACTORY 0x0049c198
#define VT_CAPCONTROL 0x0049c1a8
#define KIND_PLAYER 0xbeef0001u
#define KIND_FIGHTER 0xbeef0002u
#define KIND_CAPITAL 0xbeef0003u
#define IS_FIGHTER_CLASS(o) ((U8(o, 0x1c) & 0x7f) == 0x5e)
static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
int _fltused;   /* the MSVC marker for floating-point use (no CRT here) */
typedef u32(__thiscall *VF0)(u8 *);
typedef u32(__thiscall *VF1)(u8 *, u32);
#define V0(o, i) ((VF0)VT(o)[i])(o)
#define V1(o, i, a) ((VF1)VT(o)[i])(o, (u32)(a))

/* ---- ShipType */
void __fastcall ShipType_dtor(u8 *t) {                                                            /* 00469330 */
  *(u32 *)t = VT_SHIPTYPE;
  for (int o = 0x38; o <= 0x48; o += 4) if (PTR(t, o)) V1(PTR(t, o), 0, 1);
  for (int o = 0x38; o <= 0x48; o += 4) PTR(t, o) = 0;
  op_delete(PTR(t, 0x58));
  PTR(t, 0x58) = 0;
  ObjectType_dtor(t);
}
/* 004693c0: the afterburner flames are spawned here (the array unchecked) */
void __thiscall ShipType_InitShip(u8 *t, u8 *s) {
  ObjectType_InitInstance(t, s);
  U8(s, 0xa8) = U8(t, 0x4c);
  I32(s, 0xac) = 0; I32(s, 0xb0) = 0;
  I32(s, 0xb8) = I32(t, 0x50);
  PTR(s, 0xbc) = PTR(t, 0x58);
  if (U8(t, 0x4c)) {
    PTR(s, 0xb4) = op_new(SHL(I32(t, 0x50), 2));
    for (s32 i = 0; i < I32(t, 0x50); i++) ((u8 *P32 *)PTR(s, 0xb4))[i] = Object_Spawn((const char *)t + 0x5c);
  }
  U8(s, 0xc4) = I32(t, 0x70) != 0;
  U8(s, 0xc5) = 0; U8(s, 0xc6) = 0; I32(s, 0xc8) = 0; I32(s, 0xcc) = 0;
}
void __fastcall ShipType_ClearData(u8 *t) {                                                       /* 00469480 */
  for (int o = 0x38; o <= 0x48; o += 4) I32(t, o) = 0;
  U8(t, 0x4c) = 0; U8(t, 0x4d) = 0;
  I32(t, 0x54) = 0; I32(t, 0x50) = 0; I32(t, 0x58) = 0;
  for (int o = 0x70; o <= 0x80; o += 4) I32(t, o) = 0;
}
#define T4(a, b, c, d) ((u32)(a) | (u32)(b) << 8 | (u32)(c) << 16 | (u32)(d) << 24)
#define TAG_FGTR T4('F', 'G', 'T', 'R')
#define TAG_CPTL T4('C', 'P', 'T', 'L')
#define TAG_DATA T4('D', 'A', 'T', 'A')
/* a system factory: new, the base vtable and ctor, the class vtable and its loader */
static u8 *factory(u32 size, u32 basevt, u32 basector, u32 vt, u32 load, u8 *f) {
  u8 *o = op_new(size);
  if (!o) return 0;
  *(u32 *)o = basevt;
  ((void(__fastcall *)(u8 *))basector)(o);
  *(u32 *)o = vt;
  ((void(__thiscall *)(u8 *, u8 *))load)(o, f);
  return o;
}
/* 004694c0: the FORM's system chunks pick each factory class */
void __thiscall ShipType_Load(u8 *t, u8 *f) {
  B(0x004a2c90) = 0;
  ShipType_ClearData_(t);
  ObjectType_LoadBase(t, f);
  if (Iff_EnterForm(f, T4('D', 'Y', 'N', 'M'), 0)) {
    if (Iff_FindChunk(f, TAG_FGTR, 0)) PTR(t, 0x3c) = factory(0x20, 0x49c050, 0x426a70, 0x49c080, 0x427110, f);
    else if (Iff_FindChunk(f, TAG_CPTL, 0)) PTR(t, 0x3c) = factory(0x20, 0x49c050, 0x426a70, 0x49d158, 0x4597f0, f);
    Iff_Leave(f);
  }
  if (Iff_EnterForm(f, T4('W', 'E', 'A', 'P'), 0)) {
    if (Iff_EnterForm(f, TAG_FGTR, 0)) { PTR(t, 0x40) = factory(0x44, 0x49cea0, 0x44b7e0, 0x49b510, 0x40b870, f); Iff_Leave(f); }
    else if (Iff_EnterForm(f, TAG_CPTL, 0)) { PTR(t, 0x40) = factory(0x34, 0x49cea0, 0x44b7e0, 0x49cd38, 0x441e10, f); Iff_Leave(f); }
    Iff_Leave(f);
  }
  if (Iff_EnterForm(f, T4('S', 'H', 'L', 'D'), 0)) {
    if (Iff_FindChunk(f, TAG_DATA, 0)) {
      u8 name[12] = {0};   /* the original's buffer has no terminator past the eight bytes read */
      File_Read(f, name, 8);
      Preload(g_Preloads, name);
    }
    if (Iff_FindChunk(f, TAG_FGTR, 0)) PTR(t, 0x44) = factory(0x28, 0x49d108, 0x458160, 0x49d118, 0x458230, f);
    else if (Iff_FindChunk(f, TAG_CPTL, 0)) PTR(t, 0x44) = factory(0x28, 0x49d108, 0x458160, 0x49bcb0, 0x41dc00, f);
    Iff_Leave(f);
  }
  if (Iff_EnterForm(f, T4('C', 'T', 'R', 'L'), 0)) {
    if (Iff_FindChunk(f, TAG_FGTR, 0)) PTR(t, 0x38) = factory(4, 0x49d2b0, 0x460810, 0x49d3a8, 0x4623c0, f);
    else if (Iff_FindChunk(f, TAG_CPTL, 0)) PTR(t, 0x38) = factory(4, 0x49d2b0, 0x460810, 0x49c198, 0x42a520, f);
    else if (Iff_FindChunk(f, T4('P', 'L', 'Y', 'R'), 0)) PTR(t, 0x38) = factory(4, 0x49d2b0, 0x460810, 0x49c160, 0x429220, f);
    Iff_Leave(f);
  }
  if (Iff_EnterForm(f, T4('D', 'A', 'M', 'G'), 0)) {
    if (Iff_FindChunk(f, TAG_FGTR, 0)) PTR(t, 0x48) = factory(0x34, 0x49d1e8, 0x45b6f0, 0x49d1f8, 0x45b800, f);
    else if (Iff_FindChunk(f, TAG_CPTL, 0)) PTR(t, 0x48) = factory(0xc, 0x49d1e8, 0x45b6f0, 0x49be18, 0x424620, f);
    Iff_Leave(f);
  }
  if (Iff_EnterForm(f, T4('A', 'F', 'T', 'B'), 0)) {
    if (Iff_FindChunk(f, TAG_DATA, 0)) {
      U8(t, 0x4c) = 1;
      I32(t, 0x68) = 0x2ee; I32(t, 0x6c) = 5;
      I32(t, 0x50) = Iff_ReadInt(f);
      I32(t, 0x54) = Iff_ReadInt(f);
      Iff_ReadString(t + 0x5c, f);
      s32 n = I32(t, 0x50);
      u8 *a = op_new((u32)(n * 12));
      if (a) { for (s32 k = 0; k < n; k++) ORIG(0x00406030, void(__fastcall *)(u8 *))(a + 12 * k); }
      PTR(t, 0x58) = a;
      for (s32 i = 0; i < I32(t, 0x50); i++) {
        I32(PTR(t, 0x58), 12 * i) = Iff_ReadInt(f);
        I32(PTR(t, 0x58), 12 * i + 4) = Iff_ReadInt(f);
        I32(PTR(t, 0x58), 12 * i + 8) = Iff_ReadInt(f);
      }
    }
    Iff_Leave(f);
    Preload(g_Preloads, t + 0x5c);
  }
  if (Iff_EnterForm(f, T4('S', 'L', 'I', 'D'), 0)) { U8(t, 0x4d) = 1; Iff_Leave(f); }
  if (Iff_EnterForm(f, T4('C', 'L', 'O', 'K'), 0)) {
    if (Iff_FindChunk(f, TAG_DATA, 0)) for (int o = 0x70; o <= 0x80; o += 4) I32(t, o) = Iff_ReadInt(f);
    Iff_Leave(f);
    return;
  }
  for (int o = 0x70; o <= 0x80; o += 4) I32(t, o) = 0;
}
u32 __cdecl ShipType_ClassId(void) { return 0x28; }                                                /* 00469a30 */
/* 00469a40: the control factory's kind picks the ship kind and where the
   systems read their input; the player's ship takes back the shields,
   armour, damage and missiles carried over from the last mission */
u8 *__thiscall ShipType_Create(u8 *t) {
  u8 *s = op_new(0xec);
  if (s) {
    Resource_ctor(s);
    Matrix3_ctor(s + 0x34);
    *(u32 *)s = VT_RESOBJ;
    Object_ctor(s);
    PTR(s, 0x74) = 0;
    *(u32 *)s = VT_MOBILE;
    Mobile_ctor(s);
    PTR(s, 0x88) = 0; PTR(s, 0x8c) = 0;
    *(u32 *)s = VT_SHIP;
    Ship_Init_(s, t);
  }
  ShipType_InitShip_(t, s);
  PTR(s, 0x94) = (u8 *)V1(PTR(t, 0x38), 1, s);
  PTR(s, 0x98) = (u8 *)V1(PTR(t, 0x3c), 1, s);
  PTR(s, 0x9c) = (u8 *)V1(PTR(t, 0x40), 1, s);
  PTR(s, 0xa0) = (u8 *)V1(PTR(t, 0x44), 1, s);
  PTR(s, 0xa4) = (u8 *)V1(PTR(t, 0x48), 1, s);
  s32 kind = (s32)V0(PTR(t, 0x38), 2);
  int io;
  if (kind == 2) { I32(s, 0xd0) = (s32)KIND_PLAYER; io = 0x650; }
  else if ((s32)V0(PTR(t, 0x38), 2) == 3) { I32(s, 0xd0) = (s32)KIND_FIGHTER; io = 0x7c8; }
  else { I32(s, 0xd0) = (s32)KIND_CAPITAL; io = 0x6b8; }
  for (int o = 0x98; o <= 0xa4; o += 4) I32(PTR(s, o), 0xc) = I32(PTR(s, 0x94), io);
  if (io == 0x7c8) {
    PTR(PTR(s, 0x94), 0x680) = PTR(s, 0x9c);
    PTR(PTR(s, 0x94), 0x684) = PTR(s, 0xa4);
    PTR(PTR(s, 0x94), 0x688) = PTR(s, 0x98);
    return s;
  }
  if (io == 0x6b8) { U8(s, 0x1c) |= 0x80; return s; }
  I32(s, 0xc0) = SHL(GLOBAL(0x004a2c9c, s32), 8);
  if (B(0x004a4b54)) {
    for (int k = 0; k < 4; k++) I32(PTR(s, 0xa0), 0x40 + 4 * k) = GLOBAL(0x004b1808 + 4 * k, s32);
    B(0x004a4b54) = 0;
  }
  if (B(0x004a080c)) {
    I32(PTR(s, 0x9c), 0x5c) = GLOBAL(0x004a9b9c, s32);
    B(0x004a080c) = 0;
    u8 *d = PTR(s, 0xa4);
    I32(d, 0x40) = GLOBAL(0x004b1858, s32);
    I32(d, 0x44) = GLOBAL(0x004b1854, s32);
    for (int k = 0; k < 4; k++) {
      s32 n = I32(PTR(d, 8), 0x10 + 4 * k);
      for (s32 j = 0; j < n; j++) {
        u8 v = B(0x004b1848 + 3 * k + j);
        PTR(d, 0x18 + 4 * k)[j] = v;
        I32(d, 0x28 + 4 * k) += v;
      }
    }
  }
  return s;
}
u8 *__thiscall Ship_DeletingDtor(u8 *s, u8 flags) {                                               /* 00469d70 */
  Ship_dtor_(s);
  if (flags & 1) op_delete(s);
  return s;
}

/* ---- Ship */
void __fastcall Ship_ClearSystems(u8 *s) {                                                        /* 0046ac90 */
  for (int o = 0x94; o <= 0xa4; o += 4) I32(s, o) = 0;
  U8(s, 0xa8) = 0; I32(s, 0xb4) = 0;
  for (int o = 0x7c; o <= 0x87; o++) U8(s, o) = 0;
  I32(s, 0x90) = 0x300;
  ObjRef_Set(s + 0x88, 0);
  ObjRef_Set(s + 0x8c, 0);
  I32(s, 0xd8) = 0; I32(s, 0xdc) = 0;
  U8(s, 0xc4) = 0; U8(s, 0xc5) = 0; U8(s, 0xc6) = 0;
  I32(s, 0xc8) = 0; I32(s, 0xcc) = 0;
  I32(s, 0xe4) = 0; I32(s, 0xe0) = 0; U8(s, 0xe8) = 0;
  ObjRef_Set(s + 0x74, 0);
  B(0x004b18d4) = 0;
}
/* 0046ad80: reads the kind before ShipType_Create sets it, as in the original */
void __thiscall Ship_Init(u8 *s, u8 *t) {
  Ship_ClearSystems_(s);
  Object_SetType(s, t);
  I32(s, 0xc0) = SHL(I32(PTR(s, 0x24), 0x68), 8);
  U8(s, 0x1c) |= 0x10 | 2 | 8 | 4 | 0x40;
  I32(s, 0xd8) = 0x100; I32(s, 0xdc) = 0;
  if ((u32)I32(s, 0xd0) == KIND_CAPITAL) U8(s, 0x1c) |= 0x80;
  ObjRef_Set(s + 0x74, s);
}
u32 __fastcall Ship_TargetClass(u8 *s) { return U8(s, 0x7d) < 1 ? 0x28 : 0; }                    /* 0046c0a0 */
void __fastcall Ship_dtor(u8 *s) {                                                                /* 0046c0b0 */
  *(u32 *)s = VT_SHIP;
  if (PTR(s, 0x9c)) V1(PTR(s, 0x9c), 0, 1);
  if (PTR(s, 0x94)) V1(PTR(s, 0x94), 3, 1);
  if (PTR(s, 0xa0)) V1(PTR(s, 0xa0), 0, 1);
  if (PTR(s, 0x98)) V1(PTR(s, 0x98), 0, 1);
  if (PTR(s, 0xa4)) V1(PTR(s, 0xa4), 0, 1);
  for (int o = 0x94; o <= 0xa4; o += 4) PTR(s, o) = 0;
  for (s32 i = 0; i < I32(s, 0xb8); i++) {
    u8 *o = ((u8 *P32 *)PTR(s, 0xb4))[i];
    if (o) V1(o, 0, 1);
    ((u8 *P32 *)PTR(s, 0xb4))[i] = 0;
  }
  op_delete(PTR(s, 0xb4));
  PTR(s, 0xb4) = 0;
  ObjRef_dtor(s + 0x8c);
  ObjRef_dtor(s + 0x88);
  Mobile_dtor(s);
}
s32 __thiscall Ship_ImpactDamage(u8 *s, u8 *o) { (void)s; (void)o; return 0xc8; }                 /* 0046c1a0 */
/* 0046c1b0: passes through to the dynamics' slot 5 */
u32 __thiscall Ship_DynamicsCall(u8 *s, u32 a, u32 b, u32 c) {
  u8 *d = PTR(s, 0x98);
  return ((u32(__thiscall *)(u8 *, u32, u32, u32))VT(d)[5])(d, a, b, c);
}
u8 *__fastcall Ship_GetInput(u8 *s) {                                                             /* 0046c1d0 */
  u32 k = (u32)I32(s, 0xd0);
  if (k == KIND_FIGHTER) return PTR(PTR(s, 0x94), 0x7c8);
  if (k == KIND_CAPITAL) return PTR(PTR(s, 0x94), 0x6b8);
  return PTR(PTR(s, 0x94), 0x650);
}
u32 __thiscall Ship_SetCommand(u8 *s, u32 a, u32 b, u32 c, u32 d) {                               /* 0046c210 */
  u8 *ct = PTR(s, 0x94);
  return ((u32(__thiscall *)(u8 *, u32, u32, u32, u32))VT(ct)[1])(ct, a, b, c, d);
}

/* ---- the ship controls' base and the capital control factory */
#define Comm_ctor ORIG(0x00432ba0, void(__fastcall *)(u8 *))
u8 *__thiscall ShipControl_DeletingDtor(u8 *c, u8 flags) {                                        /* 004292e0 */
  ShipControl_dtor_(c);
  if (flags & 1) op_delete(c);
  return c;
}
void __fastcall ShipControl_SetKindBase(u8 *c) { I32(c, 0x63c) = 1; }                             /* 00460890 */
void __thiscall ShipControl_Init(u8 *c, u8 *f) { ShipControl_SetKindBase_(c); PTR(c, 8) = f; }    /* 004608a0 */
/* 004608d0: only the 0xfeed00ac command (relay to the comm queue) is handled */
u32 __thiscall ShipControl_SetCommand(u8 *c, u32 cmd, u32 a, u32 b, u32 d) {
  (void)b;
  if (cmd != 0xfeed00ac) return 0;
  if (U8(c, 0x74)) ORIG(0x00431c70, void(__cdecl *)(u8 *, u32, u32))(c + 0xc, a, d);
  return 1;
}
void __fastcall ShipControl_dtor(u8 *c) {                                                         /* 00460910 */
  *(u32 *)c = VT_SHIPCONTROL;
  *(u32 *)(c + 0xc) = VT_COMMBASE;
  ORIG(0x004332b0, void(__fastcall *)(u8 *))(c + 0xc);
  ORIG(0x00431d90, void(__cdecl *)(u8 *))(c + 0xc);
}
u8 *__fastcall ShipControl_ctor(u8 *c) {                                                          /* 004624a0 */
  Comm_ctor(c + 0xc);
  *(u32 *)(c + 0xc) = VT_COMM;
  *(u32 *)c = VT_SHIPCONTROL;
  ShipControl_SetKindBase_(c);
  return c;
}
void __fastcall CapitalControlFactory_dtor(u8 *f) {                                               /* 0042a4d0 */
  *(u32 *)f = VT_CAPCTLFACTORY;
  ORIG(0x004607d0, void(__fastcall *)(u8 *))(f);
}
u8 *__thiscall CapitalControlFactory_DeletingDtor(u8 *f, u8 flags) {                              /* 0042a4e0 */
  CapCtlFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
void __thiscall CapitalControlFactory_Load(u8 *f, u8 *iff) { (void)iff; ORIG(0x0042a510, void(__fastcall *)(u8 *))(f); }  /* 0042a520 */
u32 __cdecl CapitalControlFactory_Kind(void) { return 4; }                                         /* 0042a530 */
/* 0042a540: the comm queue's context (+0x6b8) is allocated here and given the ship (unchecked) */
u8 *__thiscall CapitalControlFactory_Create(u8 *f, u8 *ship) {
  u8 *c = op_new(0x6d0);
  if (c) {
    Comm_ctor(c + 0xc);
    *(u32 *)(c + 0xc) = VT_COMM;
    *(u32 *)c = VT_SHIPCONTROL;
    ShipControl_SetKindBase_(c);
    I32(c, 0x654) = 0; I32(c, 0x658) = 0;
    I32(c, 0x698) = 0; I32(c, 0x69c) = 0; I32(c, 0x6a0) = 0;
    *(u32 *)c = VT_CAPCONTROL;
    ORIG(0x0042aa40, void(__thiscall *)(u8 *, u8 *, u8 *))(c, f, ship);
  }
  ORIG(0x0042a500, void(__thiscall *)(u8 *, u8 *))(f, c);
  u8 *x = op_new(0x24);
  if (x) { ORIG(0x004103c0, void(__fastcall *)(u8 *))(x); PTR(c, 0x6b8) = x; }
  else PTR(c, 0x6b8) = 0;
  PTR(PTR(c, 0x6b8), 0) = ship;
  return c;
}

/* an ejected pilot: placed at the ship, thrown along its forward axis at
   the pilot type's speed (+0x7c) */
static u8 *eject(u8 *s, const char *name) {
  u8 *p = Object_Spawn(name);
  ObjRef_Set(p + 0x74, s);
  Matrix3_Copy(p + 0x34, s + 0x34);
  cp3((s32 *)(p + 0x28), (s32 *)(s + 0x28));
  cp3((s32 *)(p + 0x58), (s32 *)(s + 0x4c));
  for (int k = 0; k < 3; k++) I32(p, 0x58 + 4 * k) = FM(I32(p, 0x58 + 4 * k), I32(p, 0x7c));
  return p;
}
static s32 scale_pct(s32 d, s32 pct) { return (FM(SHL(d, 8), pct) / 100) >> 8; }
static void say(u8 *s, s32 n, int capital) {
  if (capital) CapitalControl_Say(PTR(s, 0x94), g_Player, n, 1);
  else FighterControl_Say(PTR(s, 0x94), g_Player, n, 1);
}
/* 00469dc0: a collision or hit on the ship. The other object's damage is
   scaled by the collision depth for capital-ship contacts (and fighters
   bounce or stop); shields take the hit by direction, then the damage
   system; a kill ejects pilots, starts the victim camera and counts the
   kill. Missile hits pass a stale direction to the shields in the
   original; the port uses the ship's offset from the missile. */
u8 __thiscall ShipType_OnHit(u8 *t, u8 *s, u8 *o, s32 *contact) {
  (void)t; (void)contact;
  s32 dmg = 0, scale = 0, depth = 0, len = 0, hdist[3];
  s32 tmp[3], nrm[3], vel[3], r[3], pr[3], dir[3] = {0, 0, 0}, dn[3], up[3], dot, a, absa;
  u8 ok = 0;
  if (g_Terrain && g_Terrain == o) {
    s32 h;
    Terrain_HeightAt(g_Terrain, &h, (s32 *)(s + 0x28), tmp, 1);
    I32(s, 0x30) = h;
    I32(s, 0x30) += 0x1400;
    dmg = 0x32;
  }
  if (IS_FIGHTER_CLASS(o) && !B(0x004a57d8)) return 0;
  if (I32(s, 0x70) == I32(o, 0x70) && PTR(o, 0x74)) U8(PTR(o, 0x74), 0x85) = 1;
  if (IS_FIGHTER_CLASS(s) && IS_FIGHTER_CLASS(o)) {
    if (Mission_GetWingmanSlot(g_Mission + 0x3b, s) && !U8(PTR(s, 0x20), 0xc)) return 0;
    if (Mission_GetWingmanSlot(g_Mission + 0x3b, o) && U8(PTR(o, 0x94), 0x711)) return 0;
  }
  GLOBAL(0x004a57d0, s32) = 0; GLOBAL(0x004a57d4, s32) = 0; B(0x004a57fc) = 0;
  if (g_Terrain != o) dmg = (s32)V1(o, 9, s);
  if (B(0x0049f71c) && g_Player == s) dmg = 0;
  if (!B(0x004a2ca0)) {
    if (I32(s, 0x70) == 1) dmg >>= 1;
    else if (I32(o, 0x70) == 1) dmg += dmg;
  }
  if ((s32)V0(PTR(s, 0xa4), 4) > 500000) return dmg > 500000;
  typedef u8(__thiscall *Collide)(u8 *, u8 *, s32 *, s32 *, s32 *);
  if (U8(s, 0x1c) == 0xde) {
    if (!g_Terrain) {
      if (IS_FIGHTER_CLASS(o)) {
        u8 *ap = PTR(s, 0x20);
        scale = 0x6400;
        if (!((Collide)VT(ap)[8])(ap, o, &scale, tmp, nrm)) return 0;
        dmg = scale_pct(dmg, scale);
        goto hit_capital;
      }
      if (PTR(o, 0x74) == g_Player) {
        u8 a1 = (u8)V1(PTR(s, 0x9c), 4, o);
        u8 a2 = (u8)V1(PTR(s, 0x9c), 5, o);
        if (a1 || a2) return 0;
        u8 *ap = PTR(s, 0x20);
        scale = 0x6400;
        if (!((Collide)VT(ap)[8])(ap, o, &scale, nrm, hdist)) return 0;
        if (V0(o, 7) == 0x32) scale = 0x6400;
        dmg = scale_pct(dmg, scale);
        u8 *fx = Object_Spawn((const char *)0x004a582c);
        cp3((s32 *)(fx + 0x28), g_HitPos);
        s32 *v = ((s32 *(__thiscall *)(u8 *, s32 *))VT(s)[8])(s, tmp);
        cp3((s32 *)(fx + 0x58), v);
        Matrix3_Copy(fx + 0x34, s + 0x34);
        ObjectList_Add(g_Objects, fx);
      } else {
        scale = 0x6400;
        dmg = scale_pct(dmg, 0x6400);
      }
    } else if (IS_FIGHTER_CLASS(o)) goto hit_capital;
    B(0x004a57fc) = 1;
  }
hit_capital:
  if (U8(o, 0x1c) == 0xde && IS_FIGHTER_CLASS(s)) {
    if (g_Terrain) ok = 1;
    else {
      U8(s, 0x84) = 1;
      ObjRef_Set(s + 0x8c, o);
      u8 *ap = PTR(o, 0x20);
      scale = 0;
      ok = ((Collide)VT(ap)[8])(ap, s, &scale, nrm, &depth);
      if (ok) {
        s32 *v = ((s32 *(__thiscall *)(u8 *, s32 *))VT(s)[8])(s, tmp);
        cp3(vel, v);
        Vec3_Length(vel, &len);
        if (len > 0) {
          cp3(r, nrm);
          Vec3_Negate(r);
          Vec3_MulMatrixT(r, o + 0x34);
          dot = *Vec3_DotTo(tmp, r, vel);
          if (dot > FM(len, 0xb5)) {
            /* head on: a fighter stops dead and is pushed out */
            if ((u32)I32(s, 0xd0) != KIND_CAPITAL) {
              u8 *dy = PTR(s, 0x98);
              u8 *in = Ship_GetInput_(s);
              I32(in, 8) = 0;
              U8(in, 5) &= 0xef;
              I32(dy, 0x20) = 0; I32(dy, 0x1c) = 0; I32(dy, 0x18) = 0;
              I32(dy, 0x3c) = 0; I32(dy, 0x40) = 0; I32(dy, 0x44) = 0;
              I32(dy, 0x64) = 0;
              for (int k = 0; k < 3; k++) r[k] = FM(r[k], depth);
              for (int k = 0; k < 3; k++) I32(s, 0x28 + 4 * k) += r[k];
            }
          } else {
            /* glancing: turned along the surface */
            cp3(r, Vec3_RejectFrom(vel, tmp, nrm));
            cp3(pr, Vec3_ProjectOnto(vel, tmp, nrm));
            Vec3_Negate(pr);
            s32 nd[3] = {pr[0] + r[0], pr[1] + r[1], pr[2] + r[2]};
            Vec3_Normalize(nd);
            if (nd[0] || nd[1] || nd[2]) {
              cp3((s32 *)(s + 0x40), nd);
              Matrix3_Orthonormalize(s + 0x34);
              Vec3_Length(vel, tmp);
              FM(nd[0], tmp[0]); FM(nd[1], tmp[0]); FM(nd[2], tmp[0]);   /* unused, as in the original */
            }
          }
        }
      }
      if (g_Player == s) {
        s32 dd[3];
        for (int k = 0; k < 3; k++) dd[k] = I32(s, 0x28 + 4 * k) - I32(o, 0x28 + 4 * k);
        cp3(tmp, dd);
        Vec3_Length(tmp, dd);
        u8 *part = PartList_FindByObject(g_Mission + 0x3b, o);
        if (part && (U8(part, 0x50) & 0x40)) {
          if (dd[0] < 0x3e800 && B(0x004a57e8)) { B(0x004a2d9c) = 1; ObjRef_Set((u8 *)0x004ab3b8, o); }
          else { B(0x004a2d9c) = 0; ObjRef_Set((u8 *)0x004ab3b8, 0); }
          if (dd[0] < 0x57800) B(0x004a41d4) = 1;
        }
      }
    }
    if (!ok) return 0;
    if (!g_Terrain) dmg = scale_pct(dmg, scale);
  }
  u32 cls = V0(o, 7);
  if (cls == 10) {
    U8(s, 0x7e) = 1;
    u8 *ow = PTR(o, 0x74);
    if (ow) {
      for (int k = 0; k < 3; k++) dir[k] = I32(s, 0x28 + 4 * k) - I32(ow, 0x28 + 4 * k);
      ObjRef_Set(s + 0x88, ow);
    } else {
      for (int k = 0; k < 3; k++) dir[k] = SHL(I32(s, 0x40 + 4 * k), 7) + I32(s, 0x28 + 4 * k);
      ObjRef_Set(s + 0x88, 0);
    }
  } else if (V0(o, 7) == 0x32) {
    U8(s, 0x7e) = 2;
    if (I32(o, 0xa4) == 0x10) U8(s, 0x86) = 1;
    ObjRef_Set(s + 0x88, PTR(o, 0x74) ? PTR(o, 0x74) : 0);
    for (int k = 0; k < 3; k++) dir[k] = I32(s, 0x28 + 4 * k) - I32(o, 0x28 + 4 * k);   /* stale in the original */
  } else {
    for (int k = 0; k < 3; k++) dir[k] = I32(s, 0x28 + 4 * k) - I32(o, 0x28 + 4 * k);
  }
  s32 got = ((s32(__thiscall *)(u8 *, s32 *, s32))VT(PTR(s, 0xa0))[2])(PTR(s, 0xa0), dir, dmg);
  cp3(dn, dir);
  cp3(up, (s32 *)(s + 0x40));
  Vec3_Normalize(dn);
  Vec3_DotTo(&dot, up, dn);
  Angle_Acos(&a, &dot);
  if (dn[0] < 0) a = -a;
  absa = a < 0 ? -a : a;
  /* the damage class: 1 for the front and left, 0 for the rear and right */
  s32 c = absa < 0x3700 ? 1 : absa > 0x7d00 ? 0 : a < 0 ? 1 : 0;
  if (!got) return 0;
  if (g_Player == s && B(0x004a57e0)) { I32(s, 0xe4) = 0x80; I32(s, 0xe0) = got >> 2; }
  U8(s, 0x7f) = 1;
  U8(s, 0x83) = 1;
  if (Random_Chance(2)) I32(s, 0xe0) = 1;
  if (!(u8)((u32(__thiscall *)(u8 *, s32, s32))VT(PTR(s, 0xa4))[2])(PTR(s, 0xa4), c, got)) return 0;
  if (g_Player == s) { B(0x004a2d90) = 1; return 0; }
  u32 slot = Mission_GetWingmanSlot(g_Mission + 0x3b, s);
  if (slot) {
    /* a wingman: ejects unless the pilot is unavailable (the original reads
       the low byte of the hit angle when there is no first wingman) */
    u8 gone = (u8)absa;
    if (I32(g_Mission, 0x4dc) != -1) gone = Pilot_IsUnavailable(I32(g_Mission, 0x4dc));
    I32(s, 0x90) = 0x300;
    U8(s, 0x7d) = 1;
    CameraManager_StartVictimCam(g_Cameras, s, o);
    if (!gone && !B(0x004a41a8)) {
      g_Regs[0x10] = 1;
      say(s, 9, 0);
      ObjectList_Add(g_Objects, eject(s, (const char *)0x004a5820));
    } else {
      if (slot == 1) { if (I32(g_Mission, 0x4dc) != -1) B(0x004a57f0) = 1; }
      else if (slot == 2) { if (I32(g_Mission, 0x4e0) != -1) B(0x004a57f4) = 1; }
      else if (slot == 3) { if (I32(g_Mission, 0x4e4) != -1) B(0x004a57f8) = 1; }
      g_Regs[0x10] = 2;
      U8(s, 0x7d) = 1;
      I32(s, 0x90) = 0x300;
      say(s, 10, 0);
    }
    if (PTR(o, 0x74) == g_Player && !IS_FIGHTER_CLASS(o)) g_Regs[0xf] = 1;
    return 0;
  }
  s32 side = I32(s, 0x70);
  if (side == 1) {
    if ((u32)I32(s, 0xd0) == KIND_FIGHTER) {
      I32(s, 0x90) = 0;
      U8(s, 0x7d) = 1;
      if (Random_Chance(0x1e)) {
        say(s, 9, 0);
        ObjectList_Add(g_Objects, eject(s, (const char *)0x004a5820));
      } else say(s, 10, 0);
    } else {
      U8(s, 0x7d) = 1;
      I32(s, 0x90) = 0x300;
      say(s, 10, 1);
    }
    if (PTR(o, 0x74) == g_Player && !IS_FIGHTER_CLASS(o) && !g_Regs[0x25]) g_Regs[0x3e] = 1;
    return 0;
  }
  if (side != -1) return 0;
  if ((u32)I32(s, 0xd0) == KIND_FIGHTER) {
    CameraManager_StartVictimCam(g_Cameras, s, o);
    U8(s, 0x7d) = 1;
    I32(s, 0x90) = 0;
    if (Random_Chance(0x1e) && !g_Regs[0x25]) ObjectList_Add(g_Objects, eject(s, (const char *)0x004a5814));
    else { I32(s, 0x90) = 0x300; say(s, 10, 0); }
  } else {
    if (g_Terrain) return 1;
    CameraManager_StartVictimCam(g_Cameras, s, o);
    U8(s, 0x7d) = 1;
    I32(s, 0x90) = 0x300;
    say(s, 10, 1);
  }
  u8 *ow = PTR(o, 0x74);
  if (g_Player != ow) {
    if (Mission_GetWingmanSlot(g_Mission + 0x3b, ow)) {
      B(0x004a2d88) = 1;
      if (U8(s, 0x87)) g_Regs[0x23]++; else g_Regs[0x21]++;
    } else if (I32(o, 0x70) == 1 && U8(PTR(o, 0x74), 0x1c) == 0xde)
      CapitalControl_Say(PTR(PTR(o, 0x74), 0x94), g_Player, 0xd, 1);
    return 0;
  }
  if (!IS_FIGHTER_CLASS(o)) { if (U8(s, 0x1c) == 0xde) B(0x004a2d78) = 1; else B(0x004a2d74) = 1; }
  if (U8(s, 0x87)) g_Regs[0x22]++; else g_Regs[0x20]++;
  return 0;
}

static u8 *place_at_ship(u8 *s, u8 *fx) {
  cp3((s32 *)(fx + 0x28), (s32 *)(s + 0x28));
  Matrix3_Copy(fx + 0x34, s + 0x34);
  cp3((s32 *)(fx + 0x58), (s32 *)(s + 0x58));
  I32(fx, 0x88) = 0;
  V0(fx, 2);
  cp3((s32 *)(fx + 0x28), (s32 *)(s + 0x28));
  ObjRef_Set(fx + 0x74, s);
  ObjectList_Add(g_Objects, fx);
  return fx;
}
static void play3d(u8 *s, u32 id) { SoundBank_Play3D(g_SoundBank, id, I32(s, 0x28), I32(s, 0x2c), I32(s, 0x30)); }
/* the dying ship: explosions while the timer runs, drifting (fighters
   tumble and smoke), then removed; returns 0 once removed */
static u8 ship_dying(u8 *s) {
  I32(s, 0x18) = 0;
  if (I32(s, 0x90) == 0x300 && U8(s, 0x1c) != 0xde) {
    if (Rand() > 0x249f0) {
      u8 *fx = Object_Spawn((const char *)0x004a4570);
      if (fx) place_at_ship(s, fx);
      play3d(s, 0xdeaf0016);
    }
  } else if (I32(s, 0x90) > 0 && U8(s, 0x1c) == 0xde) {
    /* a capital ship: up to three explosions, one of each */
    u8 *fx;
    if (Rand() > 0x249f0 && !B(0x004a5804)) { fx = Object_Spawn((const char *)0x004a4570); B(0x004a5804) = 1; }
    else if (Rand() > 0x249f0 && !B(0x004a5808)) { fx = Object_Spawn((const char *)0x004a4568); B(0x004a5808) = 1; }
    else if (Rand() > 0x3d090 && !B(0x004a580c)) { fx = Object_Spawn((const char *)0x004a4558); B(0x004a580c) = 1; }
    else fx = 0;
    s32 off[3];
    off[0] = Random_Range(0x6400);
    off[1] = Random_Range(0x6400);
    off[2] = Random_Range(0x6400);
    Vec3_Normalize(off);
    s32 rad = I32(PTR(PTR(s, 0x24), 0x28), 0x10);
    for (int k = 0; k < 3; k++) off[k] = FM(off[k], rad);
    if (fx) {
      /* the offset position is overwritten by place_at_ship, as in the original */
      for (int k = 0; k < 3; k++) I32(fx, 0x28 + 4 * k) = I32(s, 0x28 + 4 * k) + off[k];
      Matrix3_Copy(fx + 0x34, s + 0x34);
      cp3((s32 *)(fx + 0x58), (s32 *)(s + 0x58));
      I32(fx, 0x88) = 0;
      V0(fx, 2);
      cp3((s32 *)(fx + 0x28), (s32 *)(s + 0x28));
      ObjRef_Set(fx + 0x74, s);
      ObjectList_Add(g_Objects, fx);
      play3d(s, 0xdeaf0016);
    }
  }
  I32(s, 0x90) -= g_FrameTime;
  if (I32(s, 0x90) > 0) {
    s32 d0 = FM(I32(s, 0x58), g_FrameTime), d1 = FM(I32(s, 0x5c), g_FrameTime), d2 = FM(I32(s, 0x60), g_FrameTime);
    I32(s, 0x28) += d0; I32(s, 0x2c) += d1; I32(s, 0x30) += d2;
    if (U8(s, 0x1c) == 0xde) return 1;
    if (Random_Chance(10) && Rand() > 0x249f0) {
      u8 *fx = Object_Spawn((const char *)0x004a4568);
      cp3((s32 *)(fx + 0x28), (s32 *)(s + 0x28));
      Matrix3_Copy(fx + 0x34, s + 0x34);
      I32(fx, 0x58) = 0; I32(fx, 0x5c) = 0; I32(fx, 0x60) = 0;
      I32(fx, 0x18) = 0;
      ObjectList_Add(g_Objects, fx);
    }
    s32 yaw = 0xa00, pitch = 0xa00, roll = 0;
    Matrix3_Rotate(s + 0x34, &yaw, &pitch, &roll);
    return 1;
  }
  if (U8(s, 0x1c) == 0xde) { B(0x004a2dac) = 4; B(0x004a5804) = 0; B(0x004a5808) = 0; B(0x004a580c) = 0; }
  ((void(__thiscall *)(u8 *, u8 *, s32))VT(PTR(s, 0x24))[3])(PTR(s, 0x24), s, 0);
  return 0;
}
/* the cloak: the cloak key starts a change; each step (type +0x80 frames)
   moves the appearance's cloak level; the player's palette follows */
static void ship_cloak(u8 *s) {
  u8 *in = PTR(PTR(s, 0x98), 0xc), *t;
  s32 v;
  if (g_Player == s) {
    if ((U8(in, 5) & 0x80) && B(0x004a5800)) U8(in, 5) &= 0x7f;
    if (!(U8(in, 5) & 0x80)) goto steps;
    if (U8(s, 0xc5)) B(0x004a5800) = 1;
  }
  if (U8(in, 5) & 0x80) {
    U8(s, 0xc6) = 1;
    if (!U8(s, 0xc5)) {
      I32(s, 0xc8) = 1;
      I32(s, 0xcc) = 0;
      play3d(s, I32(s, 0x70) == -1 ? 0xdeaf000e : 0xdeaf0010);
    } else {
      I32(s, 0xcc) = 0;
      play3d(s, I32(s, 0x70) == -1 ? 0xdeaf000d : 0xdeaf000f);
    }
  }
steps:
  if (U8(s, 0xc5)) {
    if (U8(s, 0xc6)) {
      I32(s, 0xcc) -= g_FrameTime;
      if (I32(s, 0xcc) <= 0) {
        t = PTR(s, 0x24);
        I32(s, 0xcc) = I32(t, 0x80);
        v = I32(s, 0xc8);
        if (v < 0 && I32(t, 0x74) <= v) I32(s, 0xc8) = I32(t, 0x70);
        else if (v != 0) I32(s, 0xc8) = v < 0 ? v + 1 : v - 1;
        else {
          /* decloaked */
          U8(s, 0xc5) = 0; U8(s, 0xc6) = 0;
          if (g_Player == s) { s32 x = 0x100; Palette_Restore(g_Palette, &x); }
          if (PTR(s, 0x20)) { I32(PTR(s, 0x20), 0x10) = I32(s, 0xc8); V0(PTR(s, 0x20), 9); }
        }
      }
    }
  }
  if (!U8(s, 0xc5) && U8(s, 0xc6)) {
    I32(s, 0xcc) -= g_FrameTime;
    if (I32(s, 0xcc) <= 0) {
      t = PTR(s, 0x24);
      v = I32(s, 0xc8);
      I32(s, 0xcc) = I32(t, 0x80);
      if (I32(t, 0x70) <= v) I32(s, 0xc8) = I32(t, 0x74);
      else if (v < 0 && I32(t, 0x78) <= v) {
        /* cloaked */
        U8(s, 0xc5) = 1; U8(s, 0xc6) = 0;
        if (g_Player == s) { s32 x = 0x100; Palette_Fade(g_Palette, &x); }
      } else {
        I32(s, 0xc8) = ++v;
        if (g_Player == s) {
          s32 x = 0;
          if (v > 0) x = (SHL(I32(t, 0x70) - v, 8) * 15) >> 8;
          Palette_Fade(g_Palette, &x);
        }
      }
    }
  }
  if (PTR(s, 0x20) && U8(s, 0xc6)) { I32(PTR(s, 0x20), 0x10) = I32(s, 0xc8); V0(PTR(s, 0x20), 9); }
}
/* the afterburner, for ships with flames: they follow the hardpoints;
   burning ramps the flame up and uses fuel, letting go ramps it down */
static void ship_afterburner(u8 *s) {
  if (!U8(s, 0xa8)) return;
  {
    for (s32 i = 0; i < I32(s, 0xb8); i++) {
      u8 *fl = ((u8 *P32 *)PTR(s, 0xb4))[i];
      s32 off[3];
      cp3((s32 *)(fl + 0x28), (s32 *)(s + 0x28));
      cp3(off, (s32 *)(PTR(s, 0xbc) + 12 * i));
      Vec3_MulMatrixT(off, s + 0x34);
      fl = ((u8 *P32 *)PTR(s, 0xb4))[i];
      for (int k = 0; k < 3; k++) I32(fl, 0x28 + 4 * k) += off[k];
      Matrix3_Copy(((u8 *P32 *)PTR(s, 0xb4))[i] + 0x34, s + 0x34);
      V0(((u8 *P32 *)PTR(s, 0xb4))[i], 2);
    }
  }
  u8 burn = 0;
  s32 full = SHL(I32(PTR(s, 0x24), 0x54), 8), step = full >> 3;
  if (U8(s, 0x1c) != 0xde) burn = (U8(PTR(PTR(s, 0x98), 0xc), 5) & 0x10) >> 4;
  s32 pan = g_Pan;
  if (B(0x004a2c94)) pan -= 2;
  if (burn) {
    if (I32(s, 0xac) != full) {
      if (!SoundBank_IsPlaying(g_SoundBank, 0xdeaf0012) && g_Player == s && B(0x004a2dfc))
        SoundBank_Play(g_SoundBank, 0xdeaf0012, 0x8000, pan, -1);
      I32(s, 0xac) += g_FrameTime;
      I32(s, 0xb0) = FD(I32(s, 0xac), step) >> 8;
      if (I32(s, 0xac) > full) { I32(s, 0xb0) = 6; I32(s, 0xac) = full; }
    } else {
      I32(s, 0xb0) = 7;
      if (g_Player == s && B(0x004a2dfc) && !SoundBank_IsPlaying(g_SoundBank, 0xdeaf0030)) {
        SoundBank_Stop(g_SoundBank, 0xdeaf0012, -1);
        SoundBank_Play(g_SoundBank, 0xdeaf0030, 0x8000, pan, -1);
      }
    }
  } else if (I32(s, 0xac) != 0) {
    if (g_Player == s) { SoundBank_Release(g_SoundBank, 0xdeaf0012); SoundBank_Release(g_SoundBank, 0xdeaf0030); }
    I32(s, 0xac) -= g_FrameTime;
    I32(s, 0xb0) = FD(I32(s, 0xac), step) >> 8;
    if (I32(s, 0xac) < 0) { I32(s, 0xac) = 0; I32(s, 0xb0) = 0; }
  } else I32(s, 0xb0) = 0;
  if (burn) {
    I32(s, 0xc0) -= I32(PTR(s, 0x24), 0x6c) * g_FrameTime;
    if (I32(s, 0xc0) < 0) I32(s, 0xc0) = 0;
  }
}
/* the player's frame: alarms, hit flashes and camera, the screen shake,
   and the death sequence */
static void ship_player(u8 *s) {
  if (GLOBAL(0x004a9b80, s32) == 0x2c && (B(0x004b21d4) || B(0x004b21b8))) B(0x004a2d90) = 1;
  if (U8(s, 0x82)) {
    if (!SoundBank_IsPlaying(g_SoundBank, 0xdeaf0009)) SoundBank_Play(g_SoundBank, 0xdeaf0009, 0x8000, g_Pan, -1);
  } else SoundBank_Stop(g_SoundBank, 0xdeaf0009, -1);
  s32 x;
  if (U8(s, 0x80)) { U8(s, 0x80) = 0; x = 0x100; Palette_Restore(g_Palette, &x); }
  if (U8(s, 0x7e)) {
    if (B(0x004a2d90)) { x = 0x100; Palette_Restore(g_Palette, &x); }
    else if (B(0x004a57dc)) {
      U8(s, 0x80) = 1;
      x = 0x40;
      if (U8(s, 0x7f)) { Palette_Flash(g_Palette, &x, 0x3f, 0, 0); U8(s, 0x7f) = 0; }
      else Palette_Flash(g_Palette, &x, 0, 0, 0x3f);
    }
    if (!B(0x004a2d90) && B(0x004a57e4) && U16(0x004b183c, 0) && U16(0x004b183c, 0) != 6 && !U8(s, 0xe8))
      CameraManager_SetMode(g_Cameras, U16(0x004a4c4c, 0) ? 6 : 0);
  } else if (B(0x004a2dac)) {
    /* the white-out after a capital ship's death */
    s32 *lvl = &GLOBAL(0x004a57ec, s32);
    if ((s32)B(0x004a2dac) > *lvl) ++*lvl;
    else { --*lvl; --B(0x004a2dac); }
    double f = (double)*lvl * *(const double *)0x0049d598 * *(const double *)0x0049d5a0;
    x = (s32)f;
    Palette_Flash(g_Palette, &x, 0x3f, 0x3f, 0x3f);
    if (!*lvl) U8(s, 0x80) = 1;
  }
  if (I32(s, 0xe4) > 0) {
    x = FM(SHL(I32(s, 0xe0), 8), I32(s, 0xe4));
    Matrix3_Yaw(s + 0x34, &x);
    Matrix3_Pitch(s + 0x34, &x);
    I32(s, 0xe0) = -I32(s, 0xe0);
    I32(s, 0xe4) -= g_FrameTime;
  }
  if (!B(0x004a2d90)) return;
  B(0x004a3524) = 1;
  I32(s, 0x18) = 0;
  s32 *timer = &GLOBAL(0x004ab3b4, s32);
  *timer -= g_FrameTime;
  if (!B(0x004a2da0)) V0(PTR(s, 0x98), 6);
  if (*timer <= 0x200) {
    if (!B(0x004a5810)) {
      x = 0x100;
      B(0x004a5810) = 1;
      Palette_Restore(g_Palette, &x);
      B(0x004a2d94) = 1;
      if (!B(0x004a2da0)) {
        /* blown up */
        ((void(__thiscall *)(u8 *, u8 *, s32))VT(PTR(s, 0x24))[3])(PTR(s, 0x24), s, 0);
        play3d(s, 0xdeaf0014);
        *timer = 0x600;
        CameraManager_StartVictimCam(g_Cameras, s, 0);
      } else {
        /* ejected */
        *timer = 0x300;
        u8 *p = eject(s, (const char *)0x004a5820);
        for (int k = 0; k < 3; k++) I32(p, 0x58 + 4 * k) += I32(s, 0x58 + 4 * k);
        ObjectList_Add(g_Objects, p);
        CameraManager_StartVictimCam(g_Cameras, p, 0);
      }
    }
  } else if (!B(0x004a2d94)) {
    CameraManager_SetMode(g_Cameras, 0);
    B(0x004a5810) = 0;
  }
  if (B(0x004a2d94) && *timer <= 0) { B(0x004a5810) = 0; B(0x004a2d94) = 0; B(0x004a2d98) = 1; }
}
/* 0046ae10 */
u8 __fastcall Ship_Update(u8 *s) {
  u8 alive = Object_Update(s);
  if (U8(s, 0x7d) && !B(0x004a3524)) return ship_dying(s);
  if (alive) {
    if (!B(0x004a3524)) alive = (u8)V0(PTR(s, 0x94), 0);
    else if (g_Player == s) { PlayerInput_Clear(PTR(PTR(s, 0x9c), 0xc)); B(0x004a2d8c) = 0; }
    else if (Mission_GetWingmanSlot(g_Mission + 0x3b, s)) { U8(PTR(s, 0x94), 0x711) = 1; U8(PTR(s, 0x94), 0x710) = 1; }
    if (U8(s, 0xc5) && (u32)I32(s, 0xd0) != KIND_CAPITAL) {
      /* no guns, missiles or ... while cloaked */
      U8(PTR(PTR(s, 0x9c), 0xc), 4) &= 0xfe;
      U8(PTR(PTR(s, 0x9c), 0xc), 4) &= 0xfb;
      U8(PTR(PTR(s, 0x9c), 0xc), 5) &= 0xfe;
    }
    V0(PTR(s, 0x98), 1);
    V0(PTR(s, 0x9c), 1);
    V0(PTR(s, 0xa0), 1);
    V0(PTR(s, 0xa4), 1);
    /* two missions where a dead player's wingman says so once */
    char m1[12], m2[12];
    crt_strncpy(m1, (const char *)0x004a5854, 8); m1[8] = 0;
    crt_strncpy(m2, (const char *)0x004a5848, 8); m2[8] = 0;
    u8 *m = g_Mission;
    if (((I32(m, 0) == *(s32 *)m1 && I32(m, 4) == *(s32 *)(m1 + 4)) || (I32(m, 0) == *(s32 *)m2 && I32(m, 4) == *(s32 *)(m2 + 4)))
        && g_Player != s && B(0x004a2d90) && !B(0x004b18d4)) {
      FighterControl_Say(PTR(s, 0x94), g_Player, 0x15, 1);
      B(0x004b18d4) = 1;
    }
  }
  if (U8(s, 0xc4)) ship_cloak(s);
  ship_afterburner(s);
  u32 kind = (u32)I32(s, 0xd0);
  if ((kind == KIND_FIGHTER || kind == KIND_PLAYER) && PTR(PTR(s, 0x9c), 0x88)) {
    for (s32 i = 0; i < I32(PTR(PTR(s, 0x9c), 8), 0x40); i++) {
      u8 *g = ((u8 *P32 *)PTR(PTR(s, 0x9c), 0x88))[i];
      V0(g, 2);
    }
  }
  if ((u32)I32(s, 0xd0) != KIND_PLAYER) {
    /* the fly-by sound near the player */
    u8 *pl = g_Player;
    s32 d = pl ? Vec3_ApproxLength(I32(s, 0x28) - I32(pl, 0x28), I32(s, 0x2c) - I32(pl, 0x2c), I32(s, 0x30) - I32(pl, 0x30)) : 0x5dc00;
    if (d <= 0x1f400) {
      u8 *a = PTR(s, 0x98), *b = PTR(pl, 0x98);
      s32 rv = Vec3_ApproxLength(I32(b, 0x18) - I32(a, 0x18), I32(b, 0x1c) - I32(a, 0x1c), I32(b, 0x20) - I32(a, 0x20));
      if (rv >= 0x6400 && !U8(s, 0x81)) { play3d(s, 0xdeaf0023); U8(s, 0x81) = 1; }
    } else U8(s, 0x81) = 0;
  } else ship_player(s);
  kind = (u32)I32(s, 0xd0);
  if ((kind == KIND_PLAYER || kind == KIND_FIGHTER) && U8(s, 0x83) && U8(PTR(s, 0x20), 0xc)) {
    /* damage sparks from the hardpoints */
    for (s32 i = 0; i < I32(s, 0xb8); i++) {
      if (!Random_Chance(5) || Rand() <= 0x186a0) continue;
      u8 *fx = Object_Spawn(Random_Chance(0x32) ? (const char *)0x004a5840 : (const char *)0x004a5834);
      s32 off[3];
      cp3((s32 *)(fx + 0x28), (s32 *)(s + 0x28));
      cp3(off, (s32 *)(PTR(s, 0xbc) + 12 * i));
      Vec3_MulMatrixT(off, s + 0x34);
      for (int k = 0; k < 3; k++) I32(fx, 0x28 + 4 * k) += off[k];
      Matrix3_Copy(fx + 0x34, s + 0x34);
      I32(fx, 0x58) = 0; I32(fx, 0x5c) = 0; I32(fx, 0x60) = 0;
      I32(fx, 0x18) = 0;
      if (I32(s, 0x70) == -1 && I32(s, 0xe0)) { I32(fx, 0x18) = 1; U8(s, 0x7d) = 1; }
      ObjectList_Add(g_Objects, fx);
    }
  }
  if ((u32)I32(s, 0xd0) == KIND_FIGHTER) {
    /* the power setting scales every system's rate */
    s32 p = PTR(PTR(s, 0xa4), 0x20)[1];
    if (I32(s, 0xdc) != p) {
      I32(s, 0xdc) = p;
      I32(s, 0xd8) = SHL(p, 8) / -100 + 0x100;
      u8 *x = PTR(s, 0x98); I32(x, 0x14) = FM(I32(x, 0x10), I32(s, 0xd8));
      x = PTR(s, 0x9c); I32(x, 0x48) = FM(I32(x, 0x44), I32(s, 0xd8));
      x = PTR(s, 0xa0); I32(x, 0x14) = FM(I32(x, 0x10), I32(s, 0xd8));
      x = PTR(s, 0xa4); I32(x, 0x14) = FM(I32(x, 0x10), I32(s, 0xd8));
    }
  }
  U8(s, 0x7e) = 0;
  return alive;
}

const Hook ship_hooks[] = {
  {0x00469330, (void *)ShipType_dtor, "ShipType_dtor"}, {0x004693c0, (void *)ShipType_InitShip, "ShipType_InitShip"},
  {0x00469480, (void *)ShipType_ClearData, "ShipType_ClearData"}, {0x004694c0, (void *)ShipType_Load, "ShipType_Load"},
  {0x00469a30, (void *)ShipType_ClassId, "ShipType_ClassId"}, {0x00469a40, (void *)ShipType_Create, "ShipType_Create"},
  {0x00469d70, (void *)Ship_DeletingDtor, "Ship_DeletingDtor"}, {0x00469dc0, (void *)ShipType_OnHit, "ShipType_OnHit"},
  {0x0046ac90, (void *)Ship_ClearSystems, "Ship_ClearSystems"}, {0x0046ad80, (void *)Ship_Init, "Ship_Init"},
  {0x0046ae10, (void *)Ship_Update, "Ship_Update"}, {0x0046c0a0, (void *)Ship_TargetClass, "Ship_TargetClass"},
  {0x0046c0b0, (void *)Ship_dtor, "Ship_dtor"}, {0x0046c1a0, (void *)Ship_ImpactDamage, "Ship_ImpactDamage"},
  {0x0046c1b0, (void *)Ship_DynamicsCall, "Ship_DynamicsCall"}, {0x0046c1d0, (void *)Ship_GetInput, "Ship_GetInput"},
  {0x0046c210, (void *)Ship_SetCommand, "Ship_SetCommand"},
  {0x004292e0, (void *)ShipControl_DeletingDtor, "ShipControl_DeletingDtor"}, {0x00460890, (void *)ShipControl_SetKindBase, "ShipControl_SetKindBase"},
  {0x004608a0, (void *)ShipControl_Init, "ShipControl_Init"}, {0x004608d0, (void *)ShipControl_SetCommand, "ShipControl_SetCommand"},
  {0x00460910, (void *)ShipControl_dtor, "ShipControl_dtor"}, {0x004624a0, (void *)ShipControl_ctor, "ShipControl_ctor"},
  {0x0042a4d0, (void *)CapitalControlFactory_dtor, "CapitalControlFactory_dtor"}, {0x0042a4e0, (void *)CapitalControlFactory_DeletingDtor, "CapitalControlFactory_DeletingDtor"},
  {0x0042a520, (void *)CapitalControlFactory_Load, "CapitalControlFactory_Load"}, {0x0042a530, (void *)CapitalControlFactory_Kind, "CapitalControlFactory_Kind"},
  {0x0042a540, (void *)CapitalControlFactory_Create, "CapitalControlFactory_Create"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: against the original with recorded callees; the vector,
   matrix and fixed-point math runs for real */
typedef struct {
  u8 pad[0x20], ship[0x100], other[0x100], owner[0x100], type[0x100], ttype[0x40], app[0x20], oapp[0x20];
  u8 ctrl[0x800], dyn[0x80], weap[0x100], shld[0x60], dmg[0x60], inp[0x10], dsys[4][4], dfac[0x40];
  u8 *P32 guns[4]; u8 gun[4][0x10]; u8 wfac[0x60]; u8 *P32 flames[4]; u8 flame[4][0x60]; u8 offs[4 * 12];
  u8 fx[3][0x100], part[0x60], mission[0x500], terrain[0x10], fac[5][0x10], iff[0xa0], heap[0x900];
} SSide;
static SSide g_ss[2];
static int g_ssd, g_scls;
static u32 g_slog[2][256], g_sln[2], g_sheap[2], g_sstream[128], g_spos[2], g_sfx[2], g_sstk;
static void slog(u32 v) { if (g_sln[g_ssd] < 256) g_slog[g_ssd][g_sln[g_ssd]] = v; g_sln[g_ssd]++; }
static u32 soff(const void *p) {
  const u8 *b = (const u8 *)&g_ss[g_ssd];
  if ((const u8 *)p >= b && (const u8 *)p < b + sizeof(SSide)) return 0x80000000u | (u32)((const u8 *)p - b);
  if ((u32)p - g_sstk + 0x10000 < 0x20000) return 5;   /* a stack local */
  return (u32)p;
}
static u32 snext(void) { return g_sstream[g_spos[g_ssd]++ & 127]; }
static void slog3(const s32 *v) { slog((u32)v[0]); slog((u32)v[1]); slog((u32)v[2]); }
static int g_sfail;
static u8 *__cdecl sr_new(u32 n) {
  slog(0x800); slog(n);
  if (g_sfail && !(snext() & 15)) return 0;
  u32 at = (g_sheap[g_ssd] + 3) & ~3u;
  if (at + n > sizeof g_ss[0].heap) return 0;
  g_sheap[g_ssd] = at + n;
  return g_ss[g_ssd].heap + at;
}
static void __cdecl sr_delete(void *p) { slog(0x801); slog(soff(p)); }
static s32 __cdecl sr_rand(void) { slog(0x802); return (s32)(snext() % 0x50000); }
static s32 __cdecl sr_range(s32 n) { slog(0x803); slog((u32)n); return (s32)(snext() % (u32)(2 * n + 1)) - n; }
static u8 __cdecl sr_chance(s32 n) { slog(0x804); slog((u32)n); return (u8)!(snext() % 3); }
static u8 *__cdecl sr_spawn(const char *n) {
  slog(0x805); slog(soff(n));
  u8 *fx = g_ss[g_ssd].fx[g_sfx[g_ssd]++ % 3];
  return fx;
}
static void __thiscall sr_add(u8 *l, u8 *o) { slog(0x806); slog(soff(l)); slog(soff(o)); slog3((s32 *)(o + 0x28)); slog3((s32 *)(o + 0x58)); }
static void __thiscall sr_refset(u8 *r, u8 *o) { slog(0x807); slog(soff(r)); slog(soff(o)); *(u8 *P32 *)r = o; }
static void __fastcall sr_refdtor(u8 *r) { slog(0x808); slog(soff(r)); }
static void __thiscall sr_play3d(u8 *b, u32 id, s32 x, s32 y, s32 z) { slog(0x809); slog(soff(b)); slog(id); slog((u32)x); slog((u32)y); slog((u32)z); }
static void __thiscall sr_play(u8 *b, u32 id, s32 x, s32 y, s32 z) { slog(0x80a); slog(soff(b)); slog(id); slog((u32)x); slog((u32)y); slog((u32)z); }
static u8 __thiscall sr_isplaying(u8 *b, u32 id) { slog(0x80b); slog(id); (void)b; return (u8)(snext() & 1); }
static void __thiscall sr_stop(u8 *b, u32 id, s32 x) { slog(0x80c); slog(id); slog((u32)x); (void)b; }
static void __thiscall sr_release(u8 *b, u32 id) { slog(0x80d); slog(id); (void)b; }
static u8 __fastcall sr_objupdate(u8 *o) { slog(0x80e); slog(soff(o)); return (u8)(snext() & 1); }
static void __thiscall sr_settype(u8 *o, u8 *t) { slog(0x80f); slog(soff(o)); slog(soff(t)); PTR(o, 0x24) = t; }
static u8 __thiscall sr_wingslot(u8 *l, u8 *o) { slog(0x810); slog(soff(l)); slog(soff(o)); u32 r = snext() % 8; return (u8)(r < 5 ? 0 : r - 4); }
static u8 *__thiscall sr_findpart(u8 *l, u8 *o) { slog(0x811); slog(soff(l)); slog(soff(o)); return snext() & 1 ? g_ss[g_ssd].part : 0; }
static void __thiscall sr_fsay(u8 *c, u8 *p, s32 n, s32 f) { slog(0x812); slog(soff(c)); slog(soff(p)); slog((u32)n); slog((u32)f); }
static void __thiscall sr_csay(u8 *c, u8 *p, s32 n, s32 f) { slog(0x813); slog(soff(c)); slog(soff(p)); slog((u32)n); slog((u32)f); }
static void __thiscall sr_victim(u8 *c, u8 *a, u8 *b) { slog(0x814); slog(soff(c)); slog(soff(a)); slog(soff(b)); }
static void __thiscall sr_camera(u8 *c, s32 m) { slog(0x815); slog(soff(c)); slog((u32)m); }
static void __thiscall sr_flash(u8 *p, const s32 *x, s32 r, s32 g, s32 b) { slog(0x816); slog(soff(p)); slog((u32)*x); slog((u32)r); slog((u32)g); slog((u32)b); }
static void __thiscall sr_restore(u8 *p, const s32 *x) { slog(0x817); slog(soff(p)); slog((u32)*x); }
static void __thiscall sr_fade(u8 *p, const s32 *x) { slog(0x818); slog(soff(p)); slog((u32)*x); }
static void __thiscall sr_height(u8 *t, s32 *h, const s32 *pos, s32 *o, s32 f) { slog(0x819); slog(soff(t)); slog(soff(pos)); slog((u32)f); *h = (s32)snext() % 0x10000; (void)o; }
static u8 __cdecl sr_pilot(s32 id) { slog(0x81a); slog((u32)id); return (u8)(snext() & 1); }
static void __fastcall sr_inclear(u8 *i) { slog(0x81b); slog(soff(i)); }
static s32 __thiscall sr_enter(u8 *f, u32 tag, s32 z) { slog(0x81c); slog(soff(f)); slog(tag); slog((u32)z); return (s32)(snext() & 1); }
static s32 __thiscall sr_find(u8 *f, u32 tag, s32 z) { slog(0x81d); slog(soff(f)); slog(tag); slog((u32)z); return (s32)(snext() & 1); }
static void __fastcall sr_leave(u8 *f) { slog(0x81e); slog(soff(f)); }
static s32 __fastcall sr_readint(u8 *f) { slog(0x81f); slog(soff(f)); return (s32)(snext() % 4); }
static void __thiscall sr_readstr(u8 *d, u8 *f) { slog(0x820); slog(soff(d)); slog(soff(f)); for (int i = 0; i < 7; i++) d[i] = (u8)('A' + i); d[7] = 0; }
static u32 __thiscall sr_read(u8 *f, u8 *b, u32 n) { slog(0x821); slog(soff(f)); slog(soff(b)); slog(n); for (u32 i = 0; i < n; i++) b[i] = (u8)('a' + i); return n; }
static void __thiscall sr_preload(u8 *l, const u8 *n) { slog(0x822); slog(soff(l)); slog(soff(n)); }
static void __cdecl sr_comm(u8 *q, u32 a, u32 b) { slog(0x823); slog(soff(q)); slog(a); slog(b); }
static void __thiscall sr_capinit(u8 *c, u8 *f, u8 *s) { slog(0x824); slog(soff(c)); slog(soff(f)); slog(soff(s)); }
static void __cdecl sr_cdecl1(u8 *a) { slog(0x825); slog(soff(a)); }
#define SR0(nm, id) static void __fastcall nm(u8 *a) { slog(id); slog(soff(a)); }
#define SR1(nm, id) static void __thiscall nm(u8 *a, u8 *b) { slog(id); slog(soff(a)); slog(soff(b)); }
SR0(sr_c426a70, 0x830) SR0(sr_c44b7e0, 0x831) SR0(sr_c458160, 0x832) SR0(sr_c460810, 0x833) SR0(sr_c45b6f0, 0x834) SR0(sr_c406030, 0x835)
SR1(sr_l427110, 0x840) SR1(sr_l4597f0, 0x841) SR1(sr_l40b870, 0x842) SR1(sr_l441e10, 0x843) SR1(sr_l458230, 0x844) SR1(sr_l41dc00, 0x845)
SR1(sr_l4623c0, 0x846) SR1(sr_l42a520, 0x847) SR1(sr_l429220, 0x848) SR1(sr_l45b800, 0x849) SR1(sr_l424620, 0x84a)
SR0(sr_resctor, 0x850) SR0(sr_objctor, 0x851) SR0(sr_mobctor, 0x852) SR0(sr_mobdtor, 0x853) SR0(sr_otdtor, 0x854)
SR1(sr_otinit, 0x855) SR1(sr_otload, 0x856) SR0(sr_commctor, 0x857) SR0(sr_ctx, 0x858) SR0(sr_fdtor, 0x859) SR0(sr_commdtor, 0x85a)
/* the fake vtables: each slot logs its object and returns from the stream */
static u32 __thiscall sv_del(u8 *o, u32 f) { slog(0x900); slog(soff(o)); slog(f); return 0; }
static u32 __thiscall sv_upd(u8 *o) { slog(0x901); slog(soff(o)); return snext() & 1; }
static u32 __thiscall sv_slot2(u8 *o) { slog(0x902); slog(soff(o)); return 0; }
static u32 __thiscall sv_class(u8 *o) { slog(0x903); slog(soff(o)); return (u32)I32(o, 0xf8); }
static s32 *__thiscall sv_vel(u8 *o, s32 *out) { slog(0x904); slog(soff(o)); cp3(out, (s32 *)(o + 0x58)); return out; }
static u32 __thiscall sv_hitdmg(u8 *o, u8 *s) { slog(0x905); slog(soff(o)); slog(soff(s)); return (u32)I32(o, 0xfc); }
static u32 __thiscall sv_cmd(u8 *o, u32 a, u32 b, u32 c, u32 d) { slog(0x906); slog(soff(o)); slog(a); slog(b); slog(c); slog(d); return snext(); }
static u32 __thiscall sv_dyncall(u8 *o, u32 a, u32 b, u32 c) { slog(0x907); slog(soff(o)); slog(a); slog(b); slog(c); return snext(); }
static u32 __thiscall sv_wq(u8 *o, u8 *x) { slog(0x908); slog(soff(o)); slog(soff(x)); return !(snext() % 4); }
static s32 __thiscall sv_shit(u8 *o, s32 *dir, s32 d) {
  slog(0x909); slog(soff(o)); slog(soff(dir)); slog((u32)d);
  if (g_scls != 0x32) slog3(dir);   /* the original's missile direction is stale */
  u32 r = snext() % 4;
  return r == 0 ? 0 : r == 1 ? d : (s32)(snext() % 0x200);
}
static u32 __thiscall sv_dhit(u8 *o, s32 c, s32 d) { slog(0x90a); slog(soff(o)); if (g_scls != 0x32) slog((u32)c); slog((u32)d); return snext() & 1; }
static u32 __thiscall sv_maxhp(u8 *o) { slog(0x90b); slog(soff(o)); return snext() % 8 ? 0x1000 : 600000; }
static u32 __thiscall sv_fcreate(u8 *f, u8 *s) { slog(0x90c); slog(soff(f)); slog(soff(s)); return I32(f, 4); }
static u32 __thiscall sv_fkind(u8 *f) { slog(0x90d); slog(soff(f)); return (u32)I32(f, 8); }
static void __thiscall sv_destroy(u8 *t, u8 *s, s32 z) { slog(0x90e); slog(soff(t)); slog(soff(s)); slog((u32)z); }
static u8 __thiscall sv_collide(u8 *a, u8 *o, s32 *sc, s32 *n, s32 *d) {
  slog(0x90f); slog(soff(a)); slog(soff(o)); slog(soff(sc)); slog((u32)*sc);
  *sc = (s32)(snext() % 0x8000);
  for (int k = 0; k < 3; k++) n[k] = (s32)(snext() % 0x201) - 0x100;
  *d = (s32)(snext() % 0x400);
  return (u8)(snext() % 4 != 0);
}
static void __thiscall sv_appupd(u8 *a) { slog(0x910); slog(soff(a)); slog((u32)I32(a, 0x10)); }
static void *g_vt_ctrl[4] = {(void *)sv_upd, (void *)sv_cmd, (void *)sv_slot2, (void *)sv_del};
static void *g_vt_dyn[7] = {(void *)sv_del, (void *)sv_upd, 0, 0, 0, (void *)sv_dyncall, (void *)sv_upd};
static void *g_vt_weap[6] = {(void *)sv_del, (void *)sv_upd, 0, 0, (void *)sv_wq, (void *)sv_wq};
static void *g_vt_shld[3] = {(void *)sv_del, (void *)sv_upd, (void *)sv_shit};
static void *g_vt_dmg[5] = {(void *)sv_del, (void *)sv_upd, (void *)sv_dhit, 0, (void *)sv_maxhp};
static void *g_vt_fac[3] = {(void *)sv_del, (void *)sv_fcreate, (void *)sv_fkind};
static void *g_vt_obj[10] = {(void *)sv_del, 0, (void *)sv_slot2, 0, 0, 0, 0, (void *)sv_class, (void *)sv_vel, (void *)sv_hitdmg};
static void *g_vt_type[4] = {0, 0, 0, (void *)sv_destroy};
static void *g_vt_app[10] = {0, 0, 0, 0, 0, 0, 0, 0, (void *)sv_collide, (void *)sv_appupd};
static s32 srnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void s_identity(u8 *m) { for (int i = 0; i < 9; i++) I32(m, 4 * i) = i % 4 == 0 ? 0x100 : 0; }
static void s_build(SSide *S, int op) {
  rng_fill(S, sizeof(SSide));
  u8 *s = S->ship, *o = S->other, *ow = S->owner;
  u8 *objs[3] = {s, o, ow};
  for (int i = 0; i < 3; i++) {
    u8 *x = objs[i];
    *(void *P32 *P32 *)x = g_vt_obj;
    for (int k = 0; k < 3; k++) { I32(x, 0x28 + 4 * k) = srnd(-0x40000, 0x40000); I32(x, 0x58 + 4 * k) = srnd(-0x800, 0x800); }
    s_identity(x + 0x34);
    if (srnd(0, 1)) { s32 a = srnd(0, 0x167ff), b = srnd(0, 0x167ff); Matrix3_Rotate(x + 0x34, &a, &b, &a); }
    static const u8 fl[6] = {0x5e, 0xde, 0x5e | 0x80, 0x10, 0xde, 0x5e};
    U8(x, 0x1c) = fl[srnd(0, 5)];
    I32(x, 0x70) = srnd(-1, 2) == 2 ? 0 : srnd(0, 1) ? 1 : -1;
    PTR(x, 0x20) = i == 1 ? S->oapp : S->app;
    PTR(x, 0x24) = S->type;
    PTR(x, 0x94) = S->ctrl; PTR(x, 0x98) = S->dyn; PTR(x, 0x9c) = S->weap; PTR(x, 0xa0) = S->shld; PTR(x, 0xa4) = S->dmg;
    static const u32 kinds[3] = {KIND_PLAYER, KIND_FIGHTER, KIND_CAPITAL};
    I32(x, 0xd0) = (s32)kinds[srnd(0, 2)];
    I32(x, 0xf8) = srnd(0, 3) == 0 ? 0x32 : srnd(0, 2) ? 10 : 7;
    I32(x, 0xfc) = srnd(0, 0x300);
    if (i == 1) I32(x, 0xa4) = srnd(0, 1) ? 0x10 : 3;   /* the missile type, where a ship has its damage */
  }
  PTR(o, 0x74) = (srnd(0, 3) || I32(o, 0x70) == 1) ? ow : 0;
  PTR(s, 0x74) = s;
  for (int o2 = 0x7c; o2 <= 0x87; o2++) U8(s, o2) = (u8)(srnd(0, 2) == 0);
  I32(s, 0x90) = srnd(0, 3) == 0 ? 0x300 : srnd(-0x10, 0x400);
  U8(s, 0xa8) = (u8)srnd(0, 1); I32(s, 0xb8) = srnd(0, 3); PTR(s, 0xb4) = (u8 *)S->flames; PTR(s, 0xbc) = S->offs;
  for (int i = 0; i < 4; i++) { S->flames[i] = S->flame[i]; *(void *P32 *P32 *)S->flame[i] = g_vt_obj; }
  for (int i = 0; i < 12; i++) I32(S->offs, 4 * i) = srnd(-0x400, 0x400);
  s32 full = SHL(I32(S->type, 0x54) = srnd(1, 8), 8);
  I32(s, 0xac) = srnd(0, 3) == 0 ? full : srnd(0, 3) == 0 ? 0 : srnd(-4, full + 4);
  I32(s, 0xc0) = srnd(0, 0x200);
  U8(s, 0xc4) = (u8)srnd(0, 1); U8(s, 0xc5) = (u8)srnd(0, 1); U8(s, 0xc6) = (u8)srnd(0, 1);
  I32(s, 0xc8) = srnd(-6, 6); I32(s, 0xcc) = srnd(-2, 0x20);
  I32(s, 0xdc) = srnd(0, 100); I32(s, 0xe0) = srnd(-0x40, 0x40); I32(s, 0xe4) = srnd(-4, 0x80);
  u8 *t = S->type;
  PTR(t, 0x28) = S->ttype; I32(S->ttype, 0x10) = srnd(0x100, 0x4000);
  *(void *P32 *P32 *)t = g_vt_type;
  I32(t, 0x68) = srnd(0, 0x400); I32(t, 0x6c) = srnd(0, 8);
  I32(t, 0x70) = srnd(0, 2) ? srnd(1, 6) : 0; I32(t, 0x74) = srnd(-6, 6); I32(t, 0x78) = srnd(-6, 6); I32(t, 0x7c) = srnd(0, 9); I32(t, 0x80) = srnd(1, 0x10);
  I32(t, 0x50) = srnd(0, 3); U8(t, 0x4c) = (u8)srnd(0, 1);
  for (int i = 0; i < 5; i++) {
    *(void *P32 *P32 *)S->fac[i] = g_vt_fac;
    static const int so[5] = {0, 1, 2, 3, 4};
    u8 *sys[5] = {S->ctrl, S->dyn, S->weap, S->shld, S->dmg};
    PTR(S->fac[i], 4) = sys[so[i]];
    I32(S->fac[i], 8) = srnd(1, 4);
    PTR(t, 0x38 + 4 * i) = srnd(0, 5) ? S->fac[i] : 0;
  }
  if (op == 6) for (int i = 0; i < 5; i++) PTR(t, 0x38 + 4 * i) = S->fac[i];
  *(void *P32 *P32 *)S->ctrl = g_vt_ctrl; *(void *P32 *P32 *)S->dyn = g_vt_dyn; *(void *P32 *P32 *)S->weap = g_vt_weap;
  *(void *P32 *P32 *)S->shld = g_vt_shld; *(void *P32 *P32 *)S->dmg = g_vt_dmg;
  PTR(S->ctrl, 0x650) = S->inp; PTR(S->ctrl, 0x6b8) = S->inp; PTR(S->ctrl, 0x7c8) = S->inp;
  PTR(S->dyn, 0xc) = S->inp; PTR(S->weap, 0xc) = S->inp;
  PTR(S->weap, 8) = S->wfac; I32(S->wfac, 0x40) = srnd(0, 4);
  PTR(S->weap, 0x88) = srnd(0, 2) ? (u8 *)S->guns : 0;
  for (int i = 0; i < 4; i++) { S->guns[i] = S->gun[i]; *(void *P32 *P32 *)S->gun[i] = g_vt_obj; }
  PTR(S->dmg, 8) = S->dfac;
  for (int k = 0; k < 4; k++) { PTR(S->dmg, 0x18 + 4 * k) = S->dsys[k]; I32(S->dfac, 0x10 + 4 * k) = srnd(1, 3); }
  S->dsys[2][1] = (u8)srnd(0, 100);
  if (srnd(0, 1)) I32(s, 0xdc) = S->dsys[2][1];
  *(void *P32 *P32 *)S->app = g_vt_app; *(void *P32 *P32 *)S->oapp = g_vt_app;
  for (int i = 0; i < 3; i++) { *(void *P32 *P32 *)S->fx[i] = g_vt_obj; I32(S->fx[i], 0x7c) = srnd(0, 0x200); }
  u8 *m = S->mission;
  int nm = srnd(0, 3);
  if (nm < 2) for (int i = 0; i < 8; i++) m[i] = ((const u8 *)(nm ? 0x004a5848 : 0x004a5854))[i];
  for (int i = 0; i < 3; i++) I32(m, 0x4dc + 4 * i) = srnd(0, 1) ? -1 : srnd(0, 9);
}
#define SNOP 37
static u32 s_op(int op, int s, SSide *S, u32 a) {
#define S1(ad, Ty, fn, ...) (s ? (u32)fn(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define SV(ad, Ty, fn, ...) do { if (s) fn(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  typedef u8 *(__thiscall *DD)(u8 *, u8);
  typedef void(__fastcall *F1)(u8 *);
  typedef void(__thiscall *F2)(u8 *, u8 *);
  typedef u32(__cdecl *K)(void);
  u8 *sh = S->ship, *t = S->type;
  switch (op) {
    case 0: SV(0x00469330, F1, ShipType_dtor, t); return 0;
    case 1: SV(0x004693c0, F2, ShipType_InitShip, t, sh); return 0;
    case 2: SV(0x00469480, F1, ShipType_ClearData, t); return 0;
    case 3: case 4: SV(0x004694c0, F2, ShipType_Load, t, S->iff); return 0;
    case 5: return S1(0x00469a30, K, ShipType_ClassId);
    case 6: return soff((void *)S1(0x00469a40, u8 *(__thiscall *)(u8 *), ShipType_Create, t));
    case 7: return soff((void *)S1(0x00469d70, DD, Ship_DeletingDtor, sh, (u8)a));
    case 8: case 9: case 10: case 11: return 0xff & S1(0x00469dc0, u8(__thiscall *)(u8 *, u8 *, u8 *, s32 *), ShipType_OnHit, t, sh, S->other, 0);
    case 12: SV(0x0046ac90, F1, Ship_ClearSystems, sh); return 0;
    case 13: SV(0x0046ad80, F2, Ship_Init, sh, t); return 0;
    case 14: case 15: case 16: case 17: case 18: return 0xff & S1(0x0046ae10, u8(__fastcall *)(u8 *), Ship_Update, sh);
    case 19: return S1(0x0046c0a0, u32(__fastcall *)(u8 *), Ship_TargetClass, sh);
    case 20: SV(0x0046c0b0, F1, Ship_dtor, sh); return 0;
    case 21: return S1(0x0046c1a0, s32(__thiscall *)(u8 *, u8 *), Ship_ImpactDamage, sh, S->other);
    case 22: return S1(0x0046c1b0, u32(__thiscall *)(u8 *, u32, u32, u32), Ship_DynamicsCall, sh, a, a >> 3, a >> 7);
    case 23: return soff((void *)S1(0x0046c1d0, u8 *(__fastcall *)(u8 *), Ship_GetInput, sh));
    case 24: return S1(0x0046c210, u32(__thiscall *)(u8 *, u32, u32, u32, u32), Ship_SetCommand, sh, a, a >> 3, a >> 7, a >> 11);
    case 25: return soff((void *)S1(0x004292e0, DD, ShipControl_DeletingDtor, S->ctrl, (u8)a));
    case 26: SV(0x00460890, F1, ShipControl_SetKindBase, S->ctrl); return 0;
    case 27: SV(0x004608a0, F2, ShipControl_Init, S->ctrl, S->fac[0]); return 0;
    case 28: return S1(0x004608d0, u32(__thiscall *)(u8 *, u32, u32, u32, u32), ShipControl_SetCommand, S->ctrl, (a & 1) ? 0xfeed00ac : a, a >> 3, a >> 7, a >> 11);
    case 29: SV(0x00460910, F1, ShipControl_dtor, S->ctrl); return 0;
    case 30: return soff((void *)S1(0x004624a0, u8 *(__fastcall *)(u8 *), ShipControl_ctor, S->ctrl));
    case 31: SV(0x0042a4d0, F1, CapitalControlFactory_dtor, S->fac[0]); return 0;
    case 32: return soff((void *)S1(0x0042a4e0, DD, CapitalControlFactory_DeletingDtor, S->fac[0], (u8)a));
    case 33: return 0;   /* CapitalControlFactory_Load: its address is redirected as a loader for ShipType_Load */
    case 34: return S1(0x0042a530, K, CapitalControlFactory_Kind);
    case 35: return soff((void *)S1(0x0042a540, u8 *(__thiscall *)(u8 *, u8 *), CapitalControlFactory_Create, S->fac[0], sh));
    case 36: return 0;
  }
  return 0;
}

static const struct { u32 at, len; } g_sreg[] = {
  {0x004a2c90, 0x170}, {0x004a57d0, 0x44}, {0x004ab840, 0x100}, {0x004b1808, 0x54}, {0x004b18c8, 0x10},
  {0x004a3524, 1}, {0x004a41a8, 1}, {0x004a41d4, 1}, {0x004a4b54, 1}, {0x004a080c, 1}, {0x004a9b9c, 4}, {0x004ab3b4, 4},
  {0x0049f71c, 1}, {0x004a9b80, 4}, {0x004b21d4, 1}, {0x004b21b8, 1}, {0x004b183c, 2}, {0x004a4c4c, 2}, {0x004a3a84, 4}};
enum { NSREG = sizeof g_sreg / sizeof g_sreg[0] };
static const u32 g_sptr[] = {0x004a2708, 0x004ab3c0, 0x004a41ac, 0x004ab280, 0x004ab3b8};
enum { NSPTR = sizeof g_sptr / sizeof g_sptr[0] };
static u8 g_sgsave[0x400], g_sgval[0x400], g_sgres[2][0x400];
static int t_ship(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)sr_new}, {0x490810, (void *)sr_delete}, {0x480d7e, (void *)sr_rand}, {0x46fc30, (void *)sr_range},
    {0x46fc70, (void *)sr_chance}, {0x434ec0, (void *)sr_spawn}, {0x4867b0, (void *)sr_add}, {0x48cb40, (void *)sr_refset},
    {0x48cb20, (void *)sr_refdtor}, {0x438d20, (void *)sr_play3d}, {0x438f60, (void *)sr_play}, {0x4391b0, (void *)sr_isplaying},
    {0x4390c0, (void *)sr_stop}, {0x439140, (void *)sr_release}, {0x48c920, (void *)sr_objupdate}, {0x48c8e0, (void *)sr_settype},
    {0x44f1b0, (void *)sr_wingslot}, {0x44f150, (void *)sr_findpart}, {0x444470, (void *)sr_fsay}, {0x42a820, (void *)sr_csay},
    {0x45b4d0, (void *)sr_victim}, {0x45b590, (void *)sr_camera}, {0x4891a0, (void *)sr_flash}, {0x489320, (void *)sr_restore},
    {0x489350, (void *)sr_fade}, {0x45bf10, (void *)sr_height}, {0x4079a0, (void *)sr_pilot}, {0x410440, (void *)sr_inclear},
    {0x4835b0, (void *)sr_enter}, {0x483830, (void *)sr_find}, {0x483950, (void *)sr_leave}, {0x483e70, (void *)sr_readint},
    {0x489900, (void *)sr_readstr}, {0x483c50, (void *)sr_read}, {0x456100, (void *)sr_preload}, {0x431c70, (void *)sr_comm},
    {0x42aa40, (void *)sr_capinit}, {0x431d90, (void *)sr_cdecl1},
    {0x426a70, (void *)sr_c426a70}, {0x44b7e0, (void *)sr_c44b7e0}, {0x458160, (void *)sr_c458160}, {0x460810, (void *)sr_c460810},
    {0x45b6f0, (void *)sr_c45b6f0}, {0x406030, (void *)sr_c406030},
    {0x427110, (void *)sr_l427110}, {0x4597f0, (void *)sr_l4597f0}, {0x40b870, (void *)sr_l40b870}, {0x441e10, (void *)sr_l441e10},
    {0x458230, (void *)sr_l458230}, {0x41dc00, (void *)sr_l41dc00}, {0x4623c0, (void *)sr_l4623c0}, {0x42a520, (void *)sr_l42a520},
    {0x429220, (void *)sr_l429220}, {0x45b800, (void *)sr_l45b800}, {0x424620, (void *)sr_l424620},
    {0x486f10, (void *)sr_resctor}, {0x48c880, (void *)sr_objctor}, {0x45dd10, (void *)sr_mobctor}, {0x45dd60, (void *)sr_mobdtor},
    {0x46c910, (void *)sr_otdtor}, {0x46c970, (void *)sr_otinit}, {0x46c9e0, (void *)sr_otload}, {0x432ba0, (void *)sr_commctor},
    {0x4103c0, (void *)sr_ctx}, {0x4607d0, (void *)sr_fdtor}, {0x4332b0, (void *)sr_commdtor}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  u32 psave[NSPTR], pres[2][NSPTR];
  int anchor;
  g_sstk = (u32)&anchor;
  u32 n = 0;
  for (int i = 0; i < NSREG; i++) for (u32 j = 0; j < g_sreg[i].len; j++) g_sgsave[n++] = *(u8 *)(g_sreg[i].at + j);
  for (int i = 0; i < NSPTR; i++) psave[i] = GLOBAL(g_sptr[i], u32);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 30000; it++) {
    int op = it % SNOP;
    s_build(&g_ss[0], op);
    for (int i = 0; i < 128; i++) g_sstream[i] = rng_next();
    g_sfail = !(op == 1 || op == 3 || op == 4 || op == 6 || op == 35);   /* Load fills its flame array unchecked */
    u32 a = rng_next(), r[2], pv[NSPTR];
    for (u32 i = 0; i < n; i++) g_sgval[i] = rng_next() & 1 ? 0 : (u8)rng_next();
#define SG(ad, T, v) do { u32 o_ = 0; for (int i_ = 0; i_ < NSREG; i_++) { if (g_sreg[i_].at <= (ad) && (ad) < g_sreg[i_].at + g_sreg[i_].len) { *(T *)(g_sgval + o_ + ((ad) - g_sreg[i_].at)) = (T)(v); break; } o_ += g_sreg[i_].len; } } while (0)
    SG(0x004a57ec, s32, srnd(0, 0x40)); SG(0x004ab3b4, s32, srnd(-0x10, 0x800)); SG(0x004a2dac, u8, srnd(0, 3) ? 0 : srnd(1, 6));
    SG(0x004a9b80, s32, srnd(0, 1) ? 0x2c : 3); SG(0x004b183c, u16, srnd(0, 7)); SG(0x004a4c4c, u16, srnd(0, 1));
    SG(0x004a3524, u8, srnd(0, 3) ? 0 : 1); SG(0x004a2d90, u8, srnd(0, 2) ? 0 : 1); SG(0x004ab8d4, s32, srnd(0, 1) ? 0 : 1);
    SG(0x004a2da0, u8, srnd(0, 1)); SG(0x004a2d94, u8, srnd(0, 1)); SG(0x004a5810, u8, srnd(0, 1)); SG(0x004a57d8, u8, srnd(0, 3) ? 1 : 0);
    int tsel = (op >= 8 && op <= 11) ? srnd(0, 5) : 0, psel = srnd(0, 2);
    g_scls = I32(g_ss[0].other, 0xf8);
    const u8 *A = (const u8 *)&g_ss[0]; u8 *Bp = (u8 *)&g_ss[1];
    for (u32 i = 0; i + 4 <= sizeof(SSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v >= (u32)A && v < (u32)A + sizeof(SSide)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + i) = v;
    }
    for (int s = 0; s < 2; s++) {
      SSide *S = &g_ss[s];
      g_ssd = s; g_sln[s] = 0; g_sheap[s] = 0; g_spos[s] = 0; g_sfx[s] = 0;
      u32 o = 0;
      for (int i = 0; i < NSREG; i++) for (u32 j = 0; j < g_sreg[i].len; j++) *(u8 *)(g_sreg[i].at + j) = g_sgval[o++];
      pv[0] = tsel == 1 ? (u32)S->terrain : tsel == 2 ? (u32)S->other : 0;
      pv[1] = psel == 0 ? 0 : psel == 1 ? (u32)S->ship : (u32)S->owner;
      pv[2] = (u32)S->mission; pv[3] = (u32)(1 + a % 0x40); pv[4] = 0;
      for (int i = 0; i < NSPTR; i++) GLOBAL(g_sptr[i], u32) = pv[i];
      r[s] = s_op(op, s, S, a);
      o = 0;
      for (int i = 0; i < NSREG; i++) for (u32 j = 0; j < g_sreg[i].len; j++) g_sgres[s][o++] = *(u8 *)(g_sreg[i].at + j);
      for (int i = 0; i < NSPTR; i++) pres[s][i] = soff((void *)GLOBAL(g_sptr[i], u32));
    }
    int ld = g_sln[0] != g_sln[1];
    u32 li = 0;
    for (; !ld && li < g_sln[0] && li < 256; li++) ld = g_slog[0][li] != g_slog[1][li];
    int gd = 0;
    for (u32 i = 0; i < n; i++) if (g_sgres[0][i] != g_sgres[1][i]) { gd = (int)i + 1; break; }
    for (int i = 0; i < NSPTR; i++) if (pres[0][i] != pres[1][i]) gd = 0x1000 + i;
    int md = 0;
    for (u32 i = 0; i < sizeof(SSide); i++) {
      if (A[i] == Bp[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(SSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(Bp + j);
        if (p >= (u32)A && p < (u32)A + sizeof(SSide) && p - (u32)A == q - (u32)Bp) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int dd = ld || gd || md || r[0] != r[1];
    if (dd && bad < 10)
      log_fmt("  op %d step %d: log %d at %u (%u/%u: %x/%x) globals %x mem %x ret %x/%x\n", op, it, ld, li ? li - 1 : 0, g_sln[0], g_sln[1],
              li && li <= 256 ? g_slog[0][li - 1] : 0, li && li <= 256 ? g_slog[1][li - 1] : 0, gd, md ? md - 1 : 0, r[0], r[1]);
    if (dd && bad < 3) for (int s2 = 0; s2 < 2; s2++) {
      log_fmt("   side %d:", s2);
      for (u32 i = 0; i < g_sln[s2] && i < 40; i++) log_fmt(" %x", g_slog[s2][i]);
      log_fmt("\n");
    }
    bad += dd;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  n = 0;
  for (int i = 0; i < NSREG; i++) for (u32 j = 0; j < g_sreg[i].len; j++) *(u8 *)(g_sreg[i].at + j) = g_sgsave[n++];
  for (int i = 0; i < NSPTR; i++) GLOBAL(g_sptr[i], u32) = psave[i];
  return bad;
}
const Test ship_tests[] = {{"ships", t_ship}, {0}};
#else
const Test ship_tests[] = {{0}};
#endif
