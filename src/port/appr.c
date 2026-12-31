/* Drawing a mesh appearance instance (WC3W.EXE PolyApprInst_Draw) and the
   helpers it calls: matrix setup, angle lookup, LOD choice, vertex cache
   reset, render-list insert. Ported from the assembly.

   PolyApprInst_Draw(inst): skip if disabled; view-space centre of the
   owner; inside the bounding radius draw only if the appearance allows it;
   otherwise reject beyond the haze, behind the near distance, or outside
   the frustum by angle (centre angle - angular radius); from 0x100 depth a
   projected radius under 0x1a pixels is dropped and under 0x267 drawn as a
   dot item; else pick the LOD by depth, build the object-to-view matrix
   and the object-space camera, clear the vertex cache, and for each face
   of the LOD list: visible? -> transform, shade, Create -> render list.

   PolyApprInst: +4 Appr *, +8 owner, +0xc drawn, +0xd enabled, +0x10
   shade, +0x18 faces, +0x1c dot item (+0x20 depth, +0x2c x, +0x30 y),
   +0x38 u16 lod, +0x3c object-to-view 3x4. Appr: +4 radius, +8 draw when
   inside, +0xa s16 vertex count, +0x2c u16 *face offsets[8], +0x4c s16
   counts[8], +0x5c lod distances[8]. Owner: +0x1c flags (0xde: no forced
   texture), +0x28 position, +0x34 orientation. */
#include "../port.h"
#include "../gfx.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define S16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))

#define VIEW_CX GLOBAL(0x004b3550, s16)
#define VIEW_CY GLOBAL(0x004b3552, s16)
#define VIEW_SX GLOBAL(0x004b3554, s32)
#define VIEW_SY GLOBAL(0x004b3558, s32)
#define VIEW_POS (&GLOBAL(0x004b355c, s32))
#define VIEW_ORIENT (&GLOBAL(0x004b3568, s32))
#define VIEW_FRUSTUM_X GLOBAL(0x004b3598, s32)
#define VIEW_FRUSTUM_Y GLOBAL(0x004b359c, s32)
#define VIEW_NEAR_DIST GLOBAL(0x004b35b4, s32)
#define g_VertexCache (&GLOBAL(0x004b35e0, u8))
#define g_ObjToView (&GLOBAL(0x004b35e8, s32))     /* 3x4 */
#define g_ObjCamPos (&GLOBAL(0x004b3618, s32))     /* camera - object, then in object space */
#define g_ObjOrient (&GLOBAL(0x004b3624, s32))
#define HAZE_FAR GLOBAL(0x004b36b0, s32)           /* g_Palette.haze_far */
#define g_RenderList GLOBAL(0x004a5a48, void *P32)
#define g_ApprFlag3c88 GLOBAL(0x004a3c88, u8)
#define g_ObjBeyondNear GLOBAL(0x004a7f98, u8)
#define g_GroupPerObject GLOBAL(0x004a7f94, u8)
#define g_ForceTexture GLOBAL(0x004a3974, u8)
#define g_FacesDrawn GLOBAL(0x004a7f90, s32)
#define g_LodMin GLOBAL(0x004a7f8c, s16)
#define RenderList_PushGroup ORIG(0x00470090, void(__thiscall *)(void *, u32, u32))

s32 __cdecl FixedDiv(s32 a, s32 b);
s32 __cdecl Int_MulDiv(s32 a, s32 b, s32 c);
s32 __cdecl Vec3_ApproxLength(s32 x, s32 y, s32 z);
s32 *__cdecl Vec3_MulMatrix(s32 *v, const s32 *m);

/* 0046e0d0: identity from the 3x4 at 0x4b1908 (rows 0x10 apart) */
s32 *__fastcall Matrix3_SetIdentity(s32 *m) {
  for (int r = 0; r < 3; r++)
    for (int c = 0; c < 3; c++) m[3 * r + c] = (&GLOBAL(0x004b1908, s32))[4 * r + c];
  return m;
}
s32 *__fastcall Matrix3_ctor(s32 *m) { return Matrix3_SetIdentity(m); }   /* 0046e0c0 */
s32 *__thiscall Matrix3_Copy(s32 *d, const s32 *s) { for (int i = 0; i < 9; i++) d[i] = s[i]; return d; }   /* 0046e130 */
/* 0046f44b: out (3x4, column j of row-major 4) = a rows . b rows >> 8;
   column 3 = t . b rows. Returns the last element. */
s32 __cdecl Matrix3_MulToMatrix34(s32 *out, const s32 *a, const s32 *b, const s32 *t) {
  s32 v = 0;
  for (int i = 0; i < 4; i++) {
    const s32 *r = i < 3 ? a + 3 * i : t;
    for (int j = 0; j < 3; j++) {
      s64 s = (s64)r[0] * b[3 * j] + (s64)r[1] * b[3 * j + 1] + (s64)r[2] * b[3 * j + 2];
      out[4 * j + i] = v = (s32)(s >> 8);
    }
  }
  return v;
}
s32 __thiscall Matrix3_MulToMatrix34Thunk(s32 *out, const s32 *a, const s32 *b, const s32 *t) { return Matrix3_MulToMatrix34(out, a, b, t); }   /* 0046e040 */

/* 0046f2cb: angle (degrees << 6) whose tangent is x (16.16), by binary
   search of the u16 tangent table at 0x46ee57; |x| >= 1.0 gives 360 (sic) */
s32 __cdecl AtanLookup(s32 x) {
  s32 s = x >> 31, a = (x ^ s) - s;
  u32 m = 0x168;
  if (a < 0x10000) {
    u16 key = (u16)a;
    s32 lo = 0, hi = (s32)m - 1;
    const u8 *tab = (const u8 *)0x0046ee57;
    while (lo < hi) {
      m = (u32)(hi + lo) >> 1;
      u16 t = (u16)(tab[2 * m] | tab[2 * m + 1] << 8);
      if (t == key) break;
      if (t > key) hi = (s32)m - 1;
      else lo = (s32)m + 1;
    }
  }
  if (s) m = -m;
  return (s32)(m << 6);
}
/* 0046fb40: *out = atan(*a / *b) (24.8 degrees); +-90 when *b has no
   integer part but *a has; *b == 0 also +-90 by the sign of *a */
s32 *__cdecl Angle_AtanRatio(s32 *out, const s32 *a, const s32 *b) {
  s32 ah = *a >> 16, bh = *b >> 16;
  s32 r = (*(const s16 *)((const u8 *)a + 2) >= 0 ? 0x5a : -0x5a) << 8;
  if (ah == -1) ah = 0;
  if (bh == -1) bh = 0;
  if (ah && !bh) { *out = r; return out; }
  if (*b) r = AtanLookup(FixedDiv(*a, *b));
  *out = r;
  return out;
}

/* 0046fe80: append to the render list and widen the current group's depth
   range (unsigned; a new maximum skips the minimum test) */
void __thiscall RenderList_Add(void *rl, void *item) {
  if (!item) return;
  u32 n = (u32)I32(rl, 0xc);
  if ((u32)I32(rl, 8) <= n) return;
  ((void *P32 *)PTR(rl, 4))[n] = item;
  I32(rl, 0xc) = (s32)(n + 1);
  u8 *g = PTR(rl, 0x1c);
  I32(g, 0)++;
  u32 d = (u32)I32(item, 4);
  if ((u32)I32(g, 0x18) < d) { I32(g, 0x18) = (s32)d; return; }
  if (d < (u32)I32(g, 0x14)) I32(g, 0x14) = (s32)d;
}

/* 00487ac0: the finest LOD whose distance is within d; never below
   g_LodMin (byte) */
u32 __thiscall Appearance_SelectLod(void *appr, s32 d) {
  s32 dd = (s32)((u32)d << 8);
  for (s32 i = 7; i > 0; i--) {
    s32 l = I32(appr, 0x5c + 4 * i);
    if (!l) continue;
    if ((s32)((u32)l << 8) <= dd) return (u32)i;
    if (g_LodMin >= i) return (u8)g_LodMin;
  }
  return (u8)g_LodMin;
}

/* 00488b10: zero n 0x1c-byte entries (n < 0: all of them) */
void __thiscall VertexCache_Clear(void *vc, s32 n) {
  u32 cnt = n < 0 ? (u32)I32(vc, 0) : (u32)n;
  u32 *e = (u32 *)PTR(vc, 4);
  for (u32 k = (cnt * 0x1c) >> 2; k; k--) *e++ = 0;
}

static s32 clamp32000(s32 v) { return v > 32000 ? 32000 : v < -32000 ? -32000 : v; }
typedef u8(__fastcall *FaceBool)(void *);
typedef void(__fastcall *FaceVoid)(void *);
typedef void(__thiscall *FaceShade)(void *, s32);
typedef void *(__fastcall *FaceCreate)(void *);

/* 00487c50 */
void __fastcall PolyApprInst_Draw(void *inst) {
  if (!U8(inst, 0xd)) return;
  s32 orient[9];
  Matrix3_ctor(orient);
  U8(inst, 0xc) = 0;
  g_ApprFlag3c88 = 0;
  u8 *own = PTR(inst, 8);
  s32 pos[3] = {I32(own, 0x28), I32(own, 0x2c), I32(own, 0x30)};
  Matrix3_Copy(orient, (s32 *)(own + 0x34));
  int force_ok = U8(own, 0x1c) != 0xde;
  s32 rel[3] = {pos[0] - VIEW_POS[0], pos[1] - VIEW_POS[1], pos[2] - VIEW_POS[2]};
  g_ObjCamPos[0] = rel[0]; g_ObjCamPos[1] = rel[1]; g_ObjCamPos[2] = rel[2];
  s32 v[3] = {rel[0], rel[1], rel[2]};
  Vec3_MulMatrix(v, VIEW_ORIENT);
  s32 len = Vec3_ApproxLength(v[0], v[1], v[2]);
  s32 y = v[1];
  u8 *appr = PTR(inst, 4);
  s32 radius = I32(appr, 4);
  s32 alen = len < 0 ? -len : len;
  if (radius > alen) {
    if (!U8(appr, 8)) return;
    g_ObjBeyondNear = 0;
  } else {
    if (y > radius + (s32)((u32)HAZE_FAR << 8)) return;
    if (VIEW_NEAR_DIST - radius > y) return;
    s32 yc = y < 0x80 ? 0x80 : y;
    s32 ang_r, ang;
    Angle_AtanRatio(&ang_r, &radius, &len);
    Angle_AtanRatio(&ang, &v[2], &yc);
    if (ang_r + VIEW_FRUSTUM_X < (ang < 0 ? -ang : ang)) return;
    s32 t;
    ang = *Angle_AtanRatio(&t, &v[0], &yc);
    if (ang_r + VIEW_FRUSTUM_Y < (ang < 0 ? -ang : ang)) return;
    if (y > 0x100) {
      s32 px = Int_MulDiv(radius, VIEW_SX, y);
      if (px <= 0x19) return;
      if (px <= 0x266) {   /* a dot */
        I32(inst, 0x20) = y;
        I32(inst, 0x2c) = (s16)clamp32000(VIEW_CX + (Int_MulDiv(v[0], VIEW_SX, y) >> 8));
        I32(inst, 0x30) = (s16)clamp32000(VIEW_CY - (Int_MulDiv(v[2], VIEW_SY, y) >> 8));
        RenderList_PushGroup(g_RenderList, (u32)Vec3_ApproxLength(v[0], v[1], v[2]), 1);
        RenderList_Add(g_RenderList, (u8 *)inst + 0x1c);
        U8(inst, 0xc) = 1;
        return;
      }
    }
    g_ObjBeyondNear = 1;
    if (!(radius + VIEW_NEAR_DIST < y)) g_ObjBeyondNear = 0;
  }
  u32 lod = Appearance_SelectLod(appr, y >> 8) & 0xff;
  U16(inst, 0x38) = (u16)lod;
  u8 *faces = PTR(inst, 0x18);
  const u16 *list = (const u16 *)PTR(appr, 0x2c + 4 * lod);
  s32 n = S16(appr, 0x4c + 2 * lod);
  if (!list) return;
  s32 *m = (s32 *)((u8 *)inst + 0x3c);
  Matrix3_MulToMatrix34Thunk(m, orient, VIEW_ORIENT, g_ObjCamPos);
  for (int i = 0; i < 12; i++) g_ObjToView[i] = m[i];
  Matrix3_Copy(g_ObjOrient, orient);
  Vec3_MulMatrix(g_ObjCamPos, orient);
  VertexCache_Clear(g_VertexCache, S16(appr, 0xa));
  if (g_GroupPerObject) RenderList_PushGroup(g_RenderList, (u32)Vec3_ApproxLength(v[0], v[1], v[2]), 1);
  for (s32 k = n; k > 0; k--, list++) {
    u8 *f = faces + *list;
    void *P32 *vt = *(void *P32 *P32 *)f;
    if (!((FaceBool)vt[0x14 / 4])(f)) continue;
    ((FaceVoid)vt[0x8 / 4])(f);
    ((FaceShade)vt[0x34 / 4])(f, I32(inst, 0x10));
    u8 *item = ((FaceCreate)vt[0x18 / 4])(f);
    if (!item) continue;
    if (g_ForceTexture && force_ok) U8(item, 8) = 1;
    RenderList_Add(g_RenderList, item);
    g_FacesDrawn++;
  }
  U8(inst, 0xc) = 1;
}

/* 0043e620: as PolyApprInst_Draw, but the exact Vec3_Length for the
   inside test and angles, the shade override only when set, no forced
   texture, and before drawing: g 4a3c88 set when the camera is inside a
   face's volume (vtable +0x44 with the view position) */
#define Vec3_Length ORIG(0x0046d4c0, void(__thiscall *)(const s32 *, s32 *))
#define g_SuprFaceFlag GLOBAL(0x004a57e8, u8)
typedef u8(__thiscall *FaceInside)(void *, s32, s32, s32);
void __fastcall SuprApprInst_Draw(void *inst) {
  if (!U8(inst, 0xd)) return;
  s32 orient[9];
  Matrix3_ctor(orient);
  U8(inst, 0xc) = 0;
  g_ApprFlag3c88 = 0;
  u8 *own = PTR(inst, 8);
  s32 pos[3] = {I32(own, 0x28), I32(own, 0x2c), I32(own, 0x30)};
  Matrix3_Copy(orient, (s32 *)(own + 0x34));
  s32 rel[3] = {pos[0] - VIEW_POS[0], pos[1] - VIEW_POS[1], pos[2] - VIEW_POS[2]};
  g_ObjCamPos[0] = rel[0]; g_ObjCamPos[1] = rel[1]; g_ObjCamPos[2] = rel[2];
  s32 v[3] = {rel[0], rel[1], rel[2]};
  Vec3_MulMatrix(v, VIEW_ORIENT);
  s32 len;
  Vec3_Length(v, &len);
  s32 y = v[1];
  u8 *appr = PTR(inst, 4);
  s32 radius = I32(appr, 4);
  s32 alen = len < 0 ? -len : len;
  if (alen < radius) {
    if (!U8(appr, 8)) return;
    g_ObjBeyondNear = 0;
  } else {
    if (y > radius + (s32)((u32)HAZE_FAR << 8)) return;
    if (VIEW_NEAR_DIST - radius > y) return;
    s32 yc = y < 0x80 ? 0x80 : y;
    s32 ang_r, ang;
    Angle_AtanRatio(&ang_r, &radius, &len);
    Angle_AtanRatio(&ang, &v[2], &yc);
    if (ang_r + VIEW_FRUSTUM_X < (ang < 0 ? -ang : ang)) return;
    s32 t;
    ang = *Angle_AtanRatio(&t, &v[0], &yc);
    if (ang_r + VIEW_FRUSTUM_Y < (ang < 0 ? -ang : ang)) return;
    if (y > 0x100) {
      s32 px = Int_MulDiv(radius, VIEW_SX, y);
      if (px <= 0x19) return;
      if (px <= 0x266) {   /* a dot */
        I32(inst, 0x20) = y;
        I32(inst, 0x2c) = (s16)clamp32000(VIEW_CX + (Int_MulDiv(v[0], VIEW_SX, y) >> 8));
        I32(inst, 0x30) = (s16)clamp32000(VIEW_CY - (Int_MulDiv(v[2], VIEW_SY, y) >> 8));
        RenderList_PushGroup(g_RenderList, (u32)Vec3_ApproxLength(v[0], v[1], v[2]), 1);
        RenderList_Add(g_RenderList, (u8 *)inst + 0x1c);
        U8(inst, 0xc) = 1;
        return;
      }
    }
    g_ObjBeyondNear = 1;
    if (!(radius + VIEW_NEAR_DIST < y)) g_ObjBeyondNear = 0;
  }
  u32 lod = Appearance_SelectLod(appr, y >> 8) & 0xff;
  u8 *faces = PTR(inst, 0x18);
  U16(inst, 0x38) = (u16)lod;
  const u16 *list = (const u16 *)PTR(appr, 0x2c + 4 * lod);
  s32 n = S16(appr, 0x4c + 2 * lod);
  if (!list) return;
  s32 *m = (s32 *)((u8 *)inst + 0x3c);
  Matrix3_MulToMatrix34Thunk(m, orient, VIEW_ORIENT, g_ObjCamPos);
  for (int i = 0; i < 12; i++) g_ObjToView[i] = m[i];
  Matrix3_Copy(g_ObjOrient, orient);
  Vec3_MulMatrix(g_ObjCamPos, orient);
  VertexCache_Clear(g_VertexCache, S16(PTR(inst, 4), 0xa));
  for (s32 i = 0; i < n; i++) {
    u8 *f = faces + list[i];
    if (((FaceInside)(*(void *P32 *P32 *)f)[0x44 / 4])(f, VIEW_POS[0], VIEW_POS[1], VIEW_POS[2])) { g_ApprFlag3c88 = 1; break; }
  }
  list = (const u16 *)PTR(PTR(inst, 4), 0x2c + 4 * lod);
  if (g_GroupPerObject) RenderList_PushGroup(g_RenderList, (u32)Vec3_ApproxLength(v[0], v[1], v[2]), 1);
  for (s32 k = n; k > 0; k--, list++) {
    u8 *f = faces + *list;
    void *P32 *vt = *(void *P32 *P32 *)f;
    if (I32(inst, 0x10)) ((FaceShade)vt[0x34 / 4])(f, I32(inst, 0x10));
    if (!((FaceBool)(*(void *P32 *P32 *)f)[0x14 / 4])(f)) continue;
    ((FaceVoid)(*(void *P32 *P32 *)f)[0x8 / 4])(f);
    u8 *item = ((FaceCreate)(*(void *P32 *P32 *)f)[0x18 / 4])(f);
    if (!item) continue;
    RenderList_Add(g_RenderList, item);
    g_FacesDrawn++;
  }
  U8(inst, 0xc) = 1;
}
/* 00431500: a SUPR face's sub-instance (drawn from the face's transform,
   so the object matrices are already set): own vertex cache (appearance
   +0xb4, 0x100 entries), no culling or dot. The LOD distance is read from
   an uninitialised stack slot (sic: [esp+0x18] with two arguments still
   pushed, not the rotated camera depth); the entry stub below copies that
   slot (entry esp - 0x34) to g_SuprFaceStackWord first. */
s32 g_SuprFaceStackWord;
void __fastcall SuprFaceApprInst_DrawBody(void *inst);
__attribute__((naked)) void __fastcall SuprFaceApprInst_Draw(void *inst) {
#if defined(__x86_64__)   /* (the game's stack is below 4 GB; the word left there is whatever the caller left) */
  __asm__ volatile("movl -0x34(%rsp), %eax\n\tmovl %eax, " SYM(g_SuprFaceStackWord) "(%rip)\n\tjmp " FASTSYM(SuprFaceApprInst_DrawBody, 4));
#else
  __asm__ volatile("movl -0x34(%esp), %eax\n\tmovl %eax, " SYM(g_SuprFaceStackWord) "\n\tjmp " FASTSYM(SuprFaceApprInst_DrawBody, 4));
#endif
}
void __fastcall SuprFaceApprInst_DrawBody(void *inst) {
  if (!U8(inst, 0xd)) return;
  s32 orient[9];
  Matrix3_ctor(orient);
  U8(inst, 0xc) = 0;
  Matrix3_Copy(orient, (s32 *)(PTR(inst, 8) + 0x34));
  s32 v[3] = {g_ObjCamPos[0], g_ObjCamPos[1], g_ObjCamPos[2]};
  Vec3_MulMatrix(v, VIEW_ORIENT);   /* result unused (sic) */
  u32 lod = Appearance_SelectLod(PTR(inst, 4), g_SuprFaceStackWord >> 8) & 0xff;
  U16(inst, 0x38) = (u16)lod;
  u8 *faces = PTR(inst, 0x18), *appr = PTR(inst, 4);
  s32 n = S16(appr, 0x4c + 2 * (s16)lod);
  const u16 *list = (const u16 *)PTR(appr, 0x2c + 4 * (s16)lod);
  if (!list) return;
  VertexCache_Clear(appr + 0xb4, 0x100);
  g_ObjBeyondNear = 0;
  for (s32 k = n; k > 0; k--, list++) {
    u8 *f = faces + *list;
    if (!((FaceBool)(*(void *P32 *P32 *)f)[0x14 / 4])(f)) continue;
    g_SuprFaceFlag = 1;
    ((FaceVoid)(*(void *P32 *P32 *)f)[0x8 / 4])(f);
    u8 *item = ((FaceCreate)(*(void *P32 *P32 *)f)[0x18 / 4])(f);
    if (!item) continue;
    RenderList_Add(g_RenderList, item);
    g_FacesDrawn++;
  }
  U8(inst, 0xc) = 1;
}

const Hook appr_hooks[] = {
  {0x0043e620, (void *)SuprApprInst_Draw, "SuprApprInst_Draw"}, {0x00431500, (void *)SuprFaceApprInst_Draw, "SuprFaceApprInst_Draw"},
  {0x0046e0d0, (void *)Matrix3_SetIdentity, "Matrix3_SetIdentity"}, {0x0046e0c0, (void *)Matrix3_ctor, "Matrix3_ctor"},
  {0x0046e130, (void *)Matrix3_Copy, "Matrix3_Copy"}, {0x0046f44b, (void *)Matrix3_MulToMatrix34, "Matrix3_MulToMatrix34"},
  {0x0046e040, (void *)Matrix3_MulToMatrix34Thunk, "Matrix3_MulToMatrix34Thunk"}, {0x0046f2cb, (void *)AtanLookup, "AtanLookup"},
  {0x0046fb40, (void *)Angle_AtanRatio, "Angle_AtanRatio"}, {0x0046fe80, (void *)RenderList_Add, "RenderList_Add"},
  {0x00487ac0, (void *)Appearance_SelectLod, "Appearance_SelectLod"}, {0x00488b10, (void *)VertexCache_Clear, "VertexCache_Clear"},
  {0x00487c50, (void *)PolyApprInst_Draw, "PolyApprInst_Draw"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests (early: the original code runs through ORIG) */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static int t_mat(void) {
  int bad = 0; s32 a[9], b[9], t[3], o1[12], o2[12], m1[9], m2[9];
  for (int it = 0; it < 20000; it++) {
    for (int i = 0; i < 9; i++) { a[i] = (s32)rng_next() >> fr(0, 20); b[i] = (s32)rng_next() >> fr(0, 20); }
    for (int i = 0; i < 3; i++) t[i] = (s32)rng_next() >> fr(0, 20);
    for (int i = 0; i < 12; i++) o1[i] = o2[i] = (s32)rng_next();
    s32 r1 = Matrix3_MulToMatrix34Thunk(o1, a, b, t), r2 = ORIG(0x46e040, s32(__thiscall *)(s32 *, const s32 *, const s32 *, const s32 *))(o2, a, b, t);
    for (int i = 0; i < 12; i++) bad += o1[i] != o2[i];
    bad += r1 != r2;
    for (int i = 0; i < 9; i++) m1[i] = m2[i] = (s32)rng_next();
    bad += Matrix3_ctor(m1) != m1 || ORIG(0x46e0c0, s32 *(__fastcall *)(s32 *))(m2) != m2;
    for (int i = 0; i < 9; i++) bad += m1[i] != m2[i];
    bad += Matrix3_Copy(m1, a) != m1 || ORIG(0x46e130, s32 *(__thiscall *)(s32 *, const s32 *))(m2, a) != m2;
    for (int i = 0; i < 9; i++) bad += m1[i] != m2[i];
  }
  return bad;
}
static int t_atan(void) {
  int bad = 0;
  for (int it = 0; it < 40000; it++) {
    s32 x = (s32)rng_next() >> fr(0, 31);
    if (fr(0, 3) == 0) x = fr(-0x10010, 0x10010);
    bad += AtanLookup(x) != ORIG(0x46f2cb, s32(__cdecl *)(s32))(x);
    s32 a = (s32)rng_next() >> fr(0, 31), b = (s32)rng_next() >> fr(0, 31), o1 = 7, o2 = 7;
    if (fr(0, 7) == 0) b = fr(-2, 1);
    if (fr(0, 7) == 0) a = fr(-2, 1);
    s32 *p1 = Angle_AtanRatio(&o1, &a, &b), *p2 = ORIG(0x46fb40, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))(&o2, &a, &b);
    bad += o1 != o2 || p1 != &o1 || p2 != &o2;
  }
  return bad;
}
static int t_lodvc(void) {
  int bad = 0; static u8 appr[0x80]; static u32 b1[0x1c * 20], b2[0x1c * 20]; u8 vc1[8], vc2[8];
  s16 lm = g_LodMin;
  for (int it = 0; it < 20000; it++) {
    for (int i = 0; i < 0x80; i++) appr[i] = (u8)rng_next();
    for (int i = 0; i < 8; i++) { int k = fr(0, 3); I32(appr, 0x5c + 4 * i) = k == 0 ? 0 : k == 1 ? (s32)rng_next() : fr(0, 0x4000); }
    s32 d = fr(0, 1) ? fr(-10, 0x4000) : (s32)rng_next();
    g_LodMin = (s16)(fr(0, 3) ? fr(0, 8) : (s32)rng_next());
    u32 r1 = Appearance_SelectLod(appr, d), r2 = ORIG(0x487ac0, u32(__thiscall *)(void *, s32))(appr, d);
    bad += (r1 & 0xff) != (r2 & 0xff) || (r1 & 0xffff00) != (r2 & 0xffff00);
    for (u32 i = 0; i < sizeof b1 / 4; i++) b1[i] = b2[i] = rng_next();
    s32 n = fr(-3, 20); I32(vc1, 0) = I32(vc2, 0) = fr(0, 20);
    I32(vc1, 4) = (s32)b1; I32(vc2, 4) = (s32)b2;
    VertexCache_Clear(vc1, n); ORIG(0x488b10, void(__thiscall *)(void *, s32))(vc2, n);
    for (u32 i = 0; i < sizeof b1 / 4; i++) bad += b1[i] != b2[i];
  }
  g_LodMin = lm;
  return bad;
}

static int t_draw_any(int which);
/* call fn(inst) (fastcall) with g in the callee's [entry esp - 0x34] */
__attribute__((naked)) static void __cdecl call_with_stackword(void *fn, void *inst, s32 g) {
  __asm__ volatile("movl 4(%esp), %eax\n\tmovl 8(%esp), %ecx\n\tmovl 12(%esp), %edx\n\tmovl %edx, -0x38(%esp)\n\tcall *%eax\n\tret");
}
static int t_draw(void) { return t_draw_any(0); }
static int t_draw_supr(void) { return t_draw_any(1); }
static int t_draw_sface(void) { return t_draw_any(2); }
static int t_draw_flat(void) { return t_draw_any(3); }
static int t_draw_shield(void) { return t_draw_any(4); }
static int t_draw_aftb(void) { return t_draw_any(5); }
void __fastcall FlatApprInst_Draw(u8 *inst);
void __fastcall ShieldApprInst_Draw(u8 *inst);
void __thiscall AftbApprInst_DrawLod(u8 *inst, s32 lod);
/* PolyApprInst_Draw: fake instance / appearance / owner / faces (stub
   methods logging their calls), fake render list, PushGroup recorded */
#define NFACE 12
static u32 g_alog[64], g_alog_n;
static void alog(u32 v) { if (g_alog_n < 64) g_alog[g_alog_n] = v; g_alog_n++; }
static u8 g_afaces[NFACE][0x10], g_aitems[NFACE][0x10];
static u8 __fastcall af_visible(u8 *f) { alog(0x1000 | f[4]); return f[5] & 1; }
static void __fastcall af_xform(u8 *f) { alog(0x2000 | f[4]); }
static void __thiscall af_shade(u8 *f, s32 s) { alog(0x3000 | f[4]); alog((u32)s); }
static void *__fastcall af_create(u8 *f) { alog(0x4000 | f[4]); return f[5] & 6 ? g_aitems[f[4]] : 0; }
static u8 __thiscall af_inside(u8 *f, s32 x, s32 y, s32 z) { alog(0x6000 | f[4]); alog((u32)x); alog((u32)y); alog((u32)z); return (f[5] & 0x38) == 0x38; }
static void __thiscall rec_pushgroup(void *rl, u32 key, u32 sortable) { (void)rl; alog(0x5000); alog(key); alog(sortable & 0xff); }
static s32 __fastcall af_kind(u8 *f) { alog(0x7000 | f[4]); return f[6] & 7; }
static void __fastcall af_light(u8 *f) { alog(0x8000 | f[4]); }
static void __thiscall rec_lights(void *L, const s32 *orient, const s32 *pos) {
  (void)L; alog(0x9000); for (int i = 0; i < 9; i++) alog((u32)orient[i]); alog((u32)pos[0]); alog((u32)pos[1]); alog((u32)pos[2]);
}
static void *g_afvt[20];
typedef struct { u8 inst[0x6c], appr[0xc0], fvc[0x100 * 0x1c], own[0x58], rl[0x20], grp[0x20], faces[NFACE][0x10], items[NFACE][0x10];
                 void *P32 rli[16]; u32 vcbuf[0x1c * 16 / 4]; s32 glob[0x68 / 4]; u8 flags[6]; s32 drawn; u32 log[64], logn; } ADraw;
static ADraw g_ad[2];
static u16 g_alists[8][8];
static void ad_capture(ADraw *d) {
  for (int i = 0; i < NFACE; i++) for (int k = 0; k < 0x10; k++) { d->faces[i][k] = g_afaces[i][k]; d->items[i][k] = g_aitems[i][k]; }
  for (int i = 0; i < 0x68 / 4; i++) d->glob[i] = (&GLOBAL(0x004b35e0, s32))[i];
  d->flags[0] = g_ApprFlag3c88; d->flags[1] = g_ObjBeyondNear; d->flags[2] = g_SuprFaceFlag; d->drawn = g_FacesDrawn;
  d->flags[3] = GLOBAL(0x004a3970, u8);
  for (int i = 0; i < 64; i++) d->log[i] = g_alog[i];
  d->logn = g_alog_n;
}
static int t_draw_any(int which) {
  static s32 sv_view[0x68 / 4], sv_glob[0x68 / 4];
  for (int i = 0; i < 0x68 / 4; i++) { sv_view[i] = (&GLOBAL(0x004b3550, s32))[i]; sv_glob[i] = (&GLOBAL(0x004b35e0, s32))[i]; }
  s32 sv_haze = HAZE_FAR; void *sv_rl = g_RenderList;
  u8 sv_sf = g_SuprFaceFlag;
  u8 sv_f[5] = {g_ApprFlag3c88, g_ObjBeyondNear, g_GroupPerObject, g_ForceTexture, 0}; s32 sv_fd = g_FacesDrawn; s16 sv_lm = g_LodMin;
  static u8 save[5];
  for (int i = 0; i < 20; i++) g_afvt[i] = (void *)af_xform;
  g_afvt[0x44 / 4] = (void *)af_inside;
  g_afvt[0x14 / 4] = (void *)af_visible; g_afvt[0x8 / 4] = (void *)af_xform; g_afvt[0x34 / 4] = (void *)af_shade; g_afvt[0x18 / 4] = (void *)af_create;
  g_afvt[0x10 / 4] = (void *)af_kind; g_afvt[0x20 / 4] = (void *)af_light;
  port_redirect(0x470090, (void *)rec_pushgroup, save);
  static u8 save_l[5];
  u8 sv_all = GLOBAL(0x004a3970, u8);
  port_redirect(0x4887b0, (void *)rec_lights, save_l);
  static u32 paths[4], fails[4];
  int bad = 0;
  static u8 fvc0[0x100 * 0x1c], inst0[0x6c], appr0[0xc0], own0[0x58], rl0[0x20], grp0[0x20], faces0[NFACE][0x10], items0[NFACE][0x10];
  static void *rli0[16]; static u32 vcb0[0x1c * 16 / 4]; static s32 view0[0x68 / 4], glob0[0x68 / 4];
  for (int it = 0; it < 30000; it++) {
    /* inputs */
    for (int i = 0; i < 0x6c; i++) inst0[i] = (u8)rng_next();
    for (int i = 0; i < 0xc0; i++) appr0[i] = (u8)rng_next();
    for (int i = 0; i < 0x100 * 0x1c; i += 4) I32(fvc0, i) = (s32)rng_next();
    for (int i = 0; i < 0x58; i++) own0[i] = (u8)rng_next();
    U8(inst0, 0xd) = (u8)(fr(0, 15) ? 1 : 0);
    if (fr(0, 3) == 0) I32(inst0, 0x10) = 0;   /* no shade override */
    s32 radius = fr(0x40, fr(0, 1) ? 0x4000 : 0x1fffff);
    I32(appr0, 4) = radius;
    U8(appr0, 8) = (u8)fr(0, 1);
    S16(appr0, 0xa) = (s16)fr(-1, 16);
    for (int l = 0; l < 8; l++) {
      I32(appr0, 0x2c + 4 * l) = fr(0, 7) ? (s32)g_alists[l] : 0;
      S16(appr0, 0x4c + 2 * l) = (s16)fr(-1, 8);
      for (int k = 0; k < 8; k++) g_alists[l][k] = (u16)(fr(0, NFACE - 1) * 0x10);
      int z = fr(0, 2); I32(appr0, 0x5c + 4 * l) = z == 0 ? 0 : z == 1 ? fr(1, 0x4000) : (s32)rng_next();
    }
    U8(own0, 0x1c) = (u8)(fr(0, 2) ? 0xde : fr(0, 255));
    for (int i = 0; i < 9; i++) I32(own0, 0x34 + 4 * i) = fr(-0x100, 0x100);
    for (int i = 0; i < 0x68 / 4; i++) view0[i] = sv_view[i];
    S16(view0, 0) = (s16)fr(0, 640); S16(view0, 2) = (s16)fr(0, 480);
    I32(view0, 4) = fr(0x80, 0x1000); I32(view0, 8) = fr(0x80, 0x1000);
    for (int i = 0; i < 9; i++) I32(view0, 0x18 + 4 * i) = fr(0, 1) ? (i % 4 == 0 ? 0x100 : 0) : fr(-0x100, 0x100);
    I32(view0, 0x48) = fr(0x400, 0x3c00); I32(view0, 0x4c) = fr(0x400, 0x3c00);
    I32(view0, 0x64) = fr(0, 3) ? fr(0, 0x2000) : fr(-0x10000, 0x100000);
    s32 k = fr(0, 3) ? fr(1, 400) : fr(1, 4);
    for (int i = 0; i < 3; i++) {
      s32 vp = (s32)rng_next() >> 8;
      I32(view0, 0xc + 4 * i) = vp;
      I32(own0, 0x28 + 4 * i) = vp + fr(-radius, radius) * (i == 1 ? fr(-1, k) : fr(-k / 2 - 1, k / 2 + 1)) / 2;
    }
    s32 haze = fr(0, 3) ? fr(0, 0x8000) : fr(0, 0x7fffff);
    { /* boundaries: depth == radius + near distance, projected radius 0x19 / 0x266 exactly */
      s32 vv[3]; for (int i = 0; i < 3; i++) vv[i] = I32(own0, 0x28 + 4 * i) - I32(view0, 0xc + 4 * i);
      Vec3_MulMatrix(vv, (s32 *)((u8 *)view0 + 0x18));
      s32 yy = vv[1]; int b2 = fr(0, 7);
      if (b2 == 0) I32(view0, 0x64) = yy - radius;
      else if (b2 == 3) { s32 ln; Vec3_Length(vv, &ln); if (ln) { radius = ln < 0 ? -ln : ln; I32(appr0, 4) = radius + fr(-1, 0); } }   /* distance == radius */
      else if (b2 <= 2 && yy > 0x100 && yy / radius < 0x300000) { s32 px = b2 == 1 ? 0x266 : 0x19, q = Int_MulDiv(px, yy, radius);
        for (s32 sx = q; sx <= q + 1; sx++) if (sx > 0 && sx < 0x40000 && Int_MulDiv(radius, sx, yy) == px) { I32(view0, 4) = sx; break; } }
    }
    for (int i = 0; i < NFACE; i++) {
      for (int b = 0; b < 0x10; b++) { faces0[i][b] = (u8)rng_next(); items0[i][b] = (u8)rng_next(); }
      I32(faces0[i], 0) = (s32)g_afvt; faces0[i][4] = (u8)i;
      faces0[i][6] = (u8)fr(3, 8);   /* kind (Shield draws under 6 when a flag is set) */
    }
    I32(inst0, 0x18) = (s32)&g_afaces[0][0];
    for (int i = 0; i < 0x20; i++) { rl0[i] = (u8)rng_next(); grp0[i] = (u8)rng_next(); }
    I32(rl0, 8) = fr(0, 16); I32(rl0, 0xc) = fr(0, 16);
    for (int i = 0; i < 16; i++) rli0[i] = (void *)rng_next();
    for (u32 i = 0; i < sizeof vcb0 / 4; i++) vcb0[i] = rng_next();
    for (int i = 0; i < 0x68 / 4; i++) glob0[i] = (s32)rng_next();
    glob0[0] = fr(0, 16);
    u8 gpo = (u8)fr(0, 1), ft = (u8)fr(0, 1), all = (u8)(fr(0, 2) == 0); s16 lm = (s16)fr(0, 7);
    s32 lod = fr(0, 7);
    s32 stackword = fr(0, 1) ? (s32)rng_next() : fr(0, 0x500000);
    for (int sd = 0; sd < 2; sd++) {
      ADraw *d = &g_ad[sd];
      for (int i = 0; i < 0x6c; i++) d->inst[i] = inst0[i];
      for (int i = 0; i < 0xc0; i++) d->appr[i] = appr0[i];
      for (int i = 0; i < 0x100 * 0x1c; i++) d->fvc[i] = fvc0[i];
      I32(d->appr, 0xb8) = (s32)d->fvc;
      for (int i = 0; i < 0x58; i++) d->own[i] = own0[i];
      for (int i = 0; i < 0x20; i++) { d->rl[i] = rl0[i]; d->grp[i] = grp0[i]; }
      for (int i = 0; i < 16; i++) d->rli[i] = rli0[i];
      for (u32 i = 0; i < sizeof vcb0 / 4; i++) d->vcbuf[i] = vcb0[i];
      for (int i = 0; i < NFACE; i++) for (int b = 0; b < 0x10; b++) { g_afaces[i][b] = faces0[i][b]; g_aitems[i][b] = items0[i][b]; }
      I32(d->inst, 4) = (s32)d->appr; I32(d->inst, 8) = (s32)d->own;
      I32(d->rl, 4) = (s32)d->rli; I32(d->rl, 0x1c) = (s32)d->grp;
      for (int i = 0; i < 0x68 / 4; i++) { (&GLOBAL(0x004b3550, s32))[i] = view0[i]; (&GLOBAL(0x004b35e0, s32))[i] = glob0[i]; }
      I32(0x004b35e0, 4) = (s32)d->vcbuf;
      HAZE_FAR = haze; g_RenderList = d->rl; g_GroupPerObject = gpo; g_ForceTexture = ft; g_LodMin = lm; GLOBAL(0x004a3970, u8) = all;
      g_ApprFlag3c88 = 5; g_ObjBeyondNear = 7; g_SuprFaceFlag = 9; g_FacesDrawn = 100; g_alog_n = 0;
      static const u32 orig[3] = {0x487c50, 0x43e620, 0x431500};
      void (__fastcall *port[3])(void *) = {PolyApprInst_Draw, SuprApprInst_Draw, SuprFaceApprInst_Draw};
      if (which == 3) { if (sd) FlatApprInst_Draw(d->inst); else ORIG(0x406760, void(__fastcall *)(void *))(d->inst); }
      else if (which == 4) { if (sd) ShieldApprInst_Draw(d->inst); else ORIG(0x4435c0, void(__fastcall *)(void *))(d->inst); }
      else if (which == 5) { if (sd) AftbApprInst_DrawLod(d->inst, lod); else ORIG(0x436f60, void(__thiscall *)(void *, s32))(d->inst, lod); }
      else if (which == 2) call_with_stackword(sd ? (void *)SuprFaceApprInst_Draw : (void *)orig[2], d->inst, stackword);
      else if (sd == 0) ORIG(orig[which], void(__fastcall *)(void *))(d->inst); else port[which](d->inst);
      ad_capture(d);
    }
    ADraw *a = &g_ad[0], *b = &g_ad[1];
    int path = !U8(a->inst, 0xd) ? 0 : !U8(a->inst, 0xc) ? 1 : I32(a->rl, 0xc) && a->rli[I32(rl0, 0xc) < I32(rl0, 8) ? I32(rl0, 0xc) : 0] == (void *)(a->inst + 0x1c) ? 2 : 3;
    paths[path]++;
    const char *what = 0; s32 at = 0;
    for (int i = 0; i < 0x6c && !what; i++) if (i < 4 || i >= 0xc) { if (a->inst[i] != b->inst[i]) { what = "inst"; at = i; } }
    for (int i = 0; i < 0x20 && !what; i++) if (i != 4 && i != 0x1c && (i & ~3) != 4 && (i & ~3) != 0x1c && a->rl[i] != b->rl[i]) { what = "render list"; at = i; }
    for (int i = 0; i < 0x20 && !what; i++) if (a->grp[i] != b->grp[i]) { what = "group"; at = i; }
    for (int i = 0; i < 16 && !what; i++) {
      u8 *pa = a->rli[i], *pb = b->rli[i];
      s32 qa = pa == a->inst + 0x1c ? -1 : (s32)pa, qb = pb == b->inst + 0x1c ? -1 : (s32)pb;
      if (qa != qb) { what = "list item"; at = i; }
    }
    for (u32 i = 0; i < sizeof vcb0 / 4 && !what; i++) if (a->vcbuf[i] != b->vcbuf[i]) { what = "vertex cache"; at = (s32)i; }
    for (int i = 0; i < 0x68 / 4 && !what; i++) if (i != 1 && a->glob[i] != b->glob[i]) { what = "globals 4b35e0"; at = i * 4; }
    for (int i = 0; i < NFACE && !what; i++) for (int k2 = 0; k2 < 0x10; k2++) if (a->items[i][k2] != b->items[i][k2]) { what = "item"; at = i; }
    if (!what && (a->flags[0] != b->flags[0] || a->flags[1] != b->flags[1] || a->flags[2] != b->flags[2] || a->flags[3] != b->flags[3] || a->drawn != b->drawn)) what = "flags";
    for (int i = 0; i < 0x58 && !what; i++) if (a->own[i] != b->own[i]) { what = "owner"; at = i; }
    for (int i = 0; i < 0x100 * 0x1c && !what; i++) if (a->fvc[i] != b->fvc[i]) { what = "face vertex cache"; at = i; }
    for (int i = 0; i < 0xc0 && !what; i++) if ((i & ~3) != 0xb8 && a->appr[i] != b->appr[i]) { what = "appr"; at = i; }
    if (!what && a->logn != b->logn) what = "call count";
    for (u32 i = 0; i < a->logn && i < 64 && !what; i++) if (a->log[i] != b->log[i]) { what = "call log"; at = (s32)i; }
    if (what) {
      if (fails[path]++ < 4) log_fmt("  draw path %d step %d: %s at %x (calls %u/%u)\n", path, it, what, at, a->logn, b->logn);
      bad++;
    }
  }
  port_redirect(0x470090, 0, save);
  port_redirect(0x4887b0, 0, save_l);
  GLOBAL(0x004a3970, u8) = sv_all;
  for (int i = 0; i < 0x68 / 4; i++) { (&GLOBAL(0x004b3550, s32))[i] = sv_view[i]; (&GLOBAL(0x004b35e0, s32))[i] = sv_glob[i]; }
  HAZE_FAR = sv_haze; g_RenderList = sv_rl; g_ApprFlag3c88 = sv_f[0]; g_ObjBeyondNear = sv_f[1]; g_GroupPerObject = sv_f[2]; g_ForceTexture = sv_f[3];
  g_FacesDrawn = sv_fd; g_LodMin = sv_lm; g_SuprFaceFlag = sv_sf;
  static const char *pn[] = {"disabled", "culled", "dot", "faces"};
  for (int i = 0; i < 4; i++) { log_fmt("  draw %s: %u calls%s\n", pn[i], paths[i], fails[i] ? " DIFFER" : ""); paths[i] = fails[i] = 0; }
  return bad;
}
const Test appr_tests[] = {{"matrix helpers", t_mat}, {"AtanLookup / Angle_AtanRatio", t_atan}, {"SelectLod / VertexCache_Clear", t_lodvc},
                           {"PolyApprInst_Draw", t_draw}, {"SuprApprInst_Draw", t_draw_supr}, {"SuprFaceApprInst_Draw", t_draw_sface},
                           {"FlatApprInst_Draw", t_draw_flat}, {"ShieldApprInst_Draw", t_draw_shield}, {"AftbApprInst draw", t_draw_aftb}, {0}};
#else
const Test appr_tests[] = {{0}};
#endif
