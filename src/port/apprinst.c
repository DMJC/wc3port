/* The other appearance kinds: Flat (a billboard: turned to face the
   camera), Shield, Aftb (afterburner: a given LOD, no culling) and Dflt (a
   background sprite: one quad at a direction, turned by the owner's roll),
   with their appearance methods (Load, CreateInstance, AnimateTextures)
   and instance methods (ctor, DeletingDtor, Animate). Ported from the
   assembly. Layouts as in appr.c (PolyApprInst / Appr); Appr +0x7c frame
   delay, +0x94 texture set, +0xb0 last frame, +0xb4 frame count (0: no
   animation), +0xb8 delay left; instance +0xa4 s16 frames shown. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define S16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))

#define VIEW_W GLOBAL(0x004b354c, s16)
#define VIEW_H GLOBAL(0x004b354e, s16)
#define VIEW_CX GLOBAL(0x004b3550, s16)
#define VIEW_CY GLOBAL(0x004b3552, s16)
#define VIEW_SX GLOBAL(0x004b3554, s32)
#define VIEW_SY GLOBAL(0x004b3558, s32)
#define VIEW_POS (&GLOBAL(0x004b355c, s32))
#define VIEW_ORIENT (&GLOBAL(0x004b3568, s32))
#define VIEW_FRUSTUM_X GLOBAL(0x004b3598, s32)
#define VIEW_FRUSTUM_Y GLOBAL(0x004b359c, s32)
#define VIEW_NEAR_DIST GLOBAL(0x004b35b4, s32)
#define g_Lights ((u8 *)0x004b35c0)
#define g_VertexCache ((u8 *)0x004b35e0)
#define g_ObjToView (&GLOBAL(0x004b35e8, s32))
#define g_ObjCamPos (&GLOBAL(0x004b3618, s32))
#define g_ObjOrient (&GLOBAL(0x004b3624, s32))
#define HAZE_FAR GLOBAL(0x004b36b0, s32)
#define g_RenderList GLOBAL(0x004a5a48, u8 *P32)
#define g_ApprFlag3c88 GLOBAL(0x004a3c88, u8)
#define g_ObjBeyondNear GLOBAL(0x004a7f98, u8)
#define g_GroupPerObject GLOBAL(0x004a7f94, u8)
#define g_ShowAllKinds GLOBAL(0x004a3970, u8)
#define g_ForceTexture GLOBAL(0x004a3974, u8)
#define g_FacesDrawn GLOBAL(0x004a7f90, s32)
#define g_SortDepth GLOBAL(0x004a7f9c, s32)
#define g_LowRes GLOBAL(0x004a2d1c, u8)
#define g_FrameCount GLOBAL(0x004a26f0, s32)
#define g_FrameTime GLOBAL(0x004ab280, s32)

#define Matrix3_ctor ORIG(0x0046e0c0, s32 *(__fastcall *)(s32 *))
#define Matrix3_Copy ORIG(0x0046e130, s32 *(__thiscall *)(s32 *, const s32 *))
#define Vec3_MulMatrix ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const s32 *))
#define ApproxLen ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define AtanRatio ORIG(0x0046fb40, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Int_MulDiv ORIG(0x0046eade, s32(__cdecl *)(s32, s32, s32))
#define SelectLod ORIG(0x00487ac0, u32(__thiscall *)(void *, s32))
#define MulToM34 ORIG(0x0046e040, s32(__thiscall *)(s32 *, const s32 *, const s32 *, const s32 *))
#define VC_Clear ORIG(0x00488b10, void(__thiscall *)(void *, s32))
#define Lights_ToObjectSpace ORIG(0x004887b0, void(__thiscall *)(void *, const s32 *, const s32 *))
#define RL_PushGroup ORIG(0x00470090, void(__thiscall *)(void *, u32, u32))
#define RL_Add ORIG(0x0046fe80, void(__thiscall *)(void *, void *))
#define Iff_FindChunk ORIG(0x00483830, s32(__thiscall *)(void *, u32, u32))
#define Iff_ReadInt ORIG(0x00483e70, s32(__fastcall *)(void *))
#define PolyAppr_Load ORIG(0x004657b0, s32(__thiscall *)(void *, void *, u32))
#define PolyAppr_dtor ORIG(0x00464050, void(__fastcall *)(void *))
#define PolyApprInst_ctor ORIG(0x004884d0, void(__thiscall *)(void *, void *, void *))
#define PolyApprInst_dtor ORIG(0x00488550, void(__fastcall *)(void *))
#define TextureSet_Advance ORIG(0x00487a20, void(__fastcall *)(void *))
#define op_new ORIG(0x00491080, void *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define AngleCos ORIG(0x0046f940, s32 *(__cdecl *)(s32 *, const s32 *))
#define AngleSin ORIG(0x0046f970, s32 *(__cdecl *)(s32 *, const s32 *))
#define AngleAcos ORIG(0x0046fa00, s32 *(__cdecl *)(s32 *, const s32 *))
#define DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Vec2_Normalize ORIG(0x0046dfa0, s32 *(__fastcall *)(s32 *))
#define Vec3_Pitch ORIG(0x0046d7c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_Heading ORIG(0x0046d8a0, s32 *(__thiscall *)(const s32 *, s32 *))
#define RotatePRY ORIG(0x0046e750, s32 *(__thiscall *)(s32 *, const s32 *, const s32 *, const s32 *))

typedef u8(__fastcall *FaceBool)(void *);
typedef s32(__fastcall *FaceInt)(void *);
typedef void(__fastcall *FaceVoid)(void *);
typedef void(__thiscall *FaceShade)(void *, s32);
typedef u8 *(__fastcall *FaceCreate)(void *);

static s32 clamp32000(s32 v) { return v > 32000 ? 32000 : v < -32000 ? -32000 : v; }

/* the object-to-view setup shared by every mesh draw (lights included) */
static void setup_object(u8 *inst, u8 *appr, s32 *orient, const s32 *pos) {
  s32 *m = (s32 *)(inst + 0x3c);
  MulToM34(m, orient, VIEW_ORIENT, g_ObjCamPos);
  for (int i = 0; i < 12; i++) g_ObjToView[i] = m[i];
  Matrix3_Copy(g_ObjOrient, orient);
  Vec3_MulMatrix(g_ObjCamPos, orient);
  VC_Clear(g_VertexCache, S16(appr, 0xa));
  Lights_ToObjectSpace(g_Lights, orient, pos);
}

enum { K_FLAT, K_SHIELD };
/* 00406760 (Flat) / 004435c0 (Shield): PolyApprInst_Draw's culling, but no
   "draw when inside" test, the lights moved into object space, and the
   shade override applied before the visibility test */
static void mesh_draw(u8 *inst, int kind) {
  u8 *own = PTR(inst, 8);
  if (kind == K_FLAT) Matrix3_Copy((s32 *)(own + 0x34), VIEW_ORIENT);   /* face the camera */
  if (!U8(inst, 0xd)) return;
  s32 orient[9];
  Matrix3_ctor(orient);
  U8(inst, 0xc) = 0;
  g_ApprFlag3c88 = 0;
  own = PTR(inst, 8);
  s32 pos[3] = {I32(own, 0x28), I32(own, 0x2c), I32(own, 0x30)};
  Matrix3_Copy(orient, (s32 *)(own + 0x34));
  s32 rel[3] = {pos[0] - VIEW_POS[0], pos[1] - VIEW_POS[1], pos[2] - VIEW_POS[2]};
  g_ObjCamPos[0] = rel[0]; g_ObjCamPos[1] = rel[1]; g_ObjCamPos[2] = rel[2];
  s32 v[3] = {rel[0], rel[1], rel[2]};
  Vec3_MulMatrix(v, VIEW_ORIENT);
  s32 len = ApproxLen(v[0], v[1], v[2]);
  s32 y = v[1];
  u8 *appr = PTR(inst, 4);
  s32 radius = I32(appr, 4);
  s32 alen = len < 0 ? -len : len;
  if (alen < radius) g_ObjBeyondNear = 0;
  else {
    if (y > radius + (s32)((u32)HAZE_FAR << 8)) return;
    if (VIEW_NEAR_DIST - radius > y) return;
    s32 yc = y < 0x80 ? 0x80 : y, ang_r, ang, t;
    AtanRatio(&ang_r, &radius, &len);
    AtanRatio(&ang, &v[2], &yc);
    if (ang_r + VIEW_FRUSTUM_X < (ang < 0 ? -ang : ang)) return;
    ang = *AtanRatio(&t, &v[0], &yc);
    if (ang_r + VIEW_FRUSTUM_Y < (ang < 0 ? -ang : ang)) return;
    if (y > 0x100) {
      s32 px = Int_MulDiv(radius, VIEW_SX, y);
      if (px <= 0x19) return;
      if (px <= 0x266) {   /* a dot */
        I32(inst, 0x20) = y;
        I32(inst, 0x2c) = (s16)clamp32000(VIEW_CX + (Int_MulDiv(v[0], VIEW_SX, y) >> 8));
        I32(inst, 0x30) = (s16)clamp32000(VIEW_CY - (Int_MulDiv(v[2], VIEW_SY, y) >> 8));
        RL_PushGroup(g_RenderList, (u32)ApproxLen(v[0], v[1], v[2]), 1);
        RL_Add(g_RenderList, inst + 0x1c);
        U8(inst, 0xc) = 1;
        return;
      }
    }
    g_ObjBeyondNear = 1;
    if (!(y > VIEW_NEAR_DIST + radius)) g_ObjBeyondNear = 0;
  }
  u32 lod = SelectLod(appr, y >> 8) & 0xff;
  U16(inst, 0x38) = (u16)lod;
  u8 *faces = PTR(inst, 0x18);
  const u16 *list = (const u16 *)PTR(appr, 0x2c + 4 * lod);
  s32 n = S16(appr, 0x4c + 2 * lod);
  if (!list) return;
  setup_object(inst, appr, orient, pos);
  if (g_GroupPerObject) RL_PushGroup(g_RenderList, (u32)ApproxLen(v[0], v[1], v[2]), 1);
  for (; n > 0; n--, list++) {
    u8 *f = faces + *list;
    if (I32(inst, 0x10)) ((FaceShade)VT(f)[0x34 / 4])(f, I32(inst, 0x10));
    void *P32 *vt = VT(f);
    if (!((FaceBool)vt[0x14 / 4])(f)) continue;
    ((FaceVoid)vt[0x8 / 4])(f);
    u8 *item;
    if (kind == K_FLAT) {
      item = ((FaceCreate)vt[0x18 / 4])(f);
      if (!item) continue;
      U8(item, 8) = 1;
    } else if (g_ShowAllKinds || g_ForceTexture) {   /* only kinds under 6 then */
      if (((FaceInt)vt[0x10 / 4])(f) >= 6) continue;
      item = ((FaceCreate)vt[0x18 / 4])(f);
      if (!item) continue;
    } else {
      item = ((FaceCreate)vt[0x18 / 4])(f);
      if (!item) continue;
    }
    RL_Add(g_RenderList, item);
    g_FacesDrawn++;
  }
  U8(inst, 0xc) = 1;
}
void __fastcall FlatApprInst_Draw(u8 *inst) { mesh_draw(inst, K_FLAT); }
void __fastcall ShieldApprInst_Draw(u8 *inst) { mesh_draw(inst, K_SHIELD); }

/* 00436f60: LOD lod as it is, no culling; every face lit (+0x20) and shaded */
void __thiscall AftbApprInst_DrawLod(u8 *inst, s32 lod) {
  if (!U8(inst, 0xd)) return;
  s32 orient[9];
  Matrix3_ctor(orient);
  u8 *own = PTR(inst, 8);
  U8(inst, 0xc) = 0;
  s32 pos[3] = {I32(own, 0x28), I32(own, 0x2c), I32(own, 0x30)};
  Matrix3_Copy(orient, (s32 *)(own + 0x34));
  s32 rel[3] = {pos[0] - VIEW_POS[0], pos[1] - VIEW_POS[1], pos[2] - VIEW_POS[2]};
  g_ObjCamPos[0] = rel[0]; g_ObjCamPos[1] = rel[1]; g_ObjCamPos[2] = rel[2];
  s32 v[3] = {rel[0], rel[1], rel[2]};
  Vec3_MulMatrix(v, VIEW_ORIENT);   /* (unused) */
  u8 *faces = PTR(inst, 0x18), *appr = PTR(inst, 4);
  const u16 *list = (const u16 *)PTR(appr, 0x2c + 4 * lod);
  s32 n = S16(appr, 0x4c + 2 * lod);
  if (!list) return;
  setup_object(inst, appr, orient, pos);
  g_ObjBeyondNear = 1;
  for (; n > 0; n--, list++) {
    u8 *f = faces + *list;
    void *P32 *vt = VT(f);
    if (!((FaceBool)vt[0x14 / 4])(f)) continue;
    ((FaceVoid)vt[0x8 / 4])(f);
    ((FaceVoid)vt[0x20 / 4])(f);
    ((FaceShade)vt[0x34 / 4])(f, I32(inst, 0x10));
    u8 *item = ((FaceCreate)vt[0x18 / 4])(f);
    if (!item) continue;
    RL_Add(g_RenderList, item);
    g_FacesDrawn++;
  }
  U8(inst, 0xc) = 1;
}

/* 00436a40: the owner's position is a direction (camera-relative, no
   translation); the first face of LOD 0 becomes a square of side
   owner +0x7c >> 8 pixels at the projected point, turned by the owner's
   roll against the view; drawn at depth 0x3ffff8df */
void __fastcall DfltApprInst_Draw(u8 *inst) {
  u8 *own = PTR(inst, 8);
  s32 size = I32(own, 0x7c) >> 8;
  s32 pos[3] = {I32(own, 0x28), I32(own, 0x2c), I32(own, 0x30)};
  s32 v[3] = {pos[0], pos[1], pos[2]};
  Vec3_MulMatrix(v, VIEW_ORIENT);
  if (v[1] <= 0x19) return;
  s32 sx = (Int_MulDiv(v[0], VIEW_SX, v[1]) >> 8) + VIEW_CX;
  sx = sx > 0x7d00 ? 0x7d00 : sx < -0x7d00 ? -0x7d00 : sx;
  s32 sy = VIEW_CY - (Int_MulDiv(v[2], VIEW_SY, v[1]) >> 8);
  sy = sy > 0x7d00 ? 0x7d00 : sy < -0x7d00 ? -0x7d00 : sy;
  if (size + sx <= 0 || sx - size >= VIEW_W || size + sy <= 0 || sy - size >= VIEW_H) return;
  s32 m[9], t, pitch, roll, yaw, u[3], d[2];
  Matrix3_ctor(m);
  pitch = *Vec3_Pitch(pos, &t);
  roll = 0;
  yaw = -*Vec3_Heading(pos, &t);
  RotatePRY(m, &pitch, &roll, &yaw);
  u[0] = -VIEW_ORIENT[6]; u[1] = -VIEW_ORIENT[7]; u[2] = -VIEW_ORIENT[8];
  Vec3_MulMatrix(u, (s32 *)(own + 0x34));
  d[0] = *DotTo(&t, u, m);
  d[1] = *DotTo(&t, u, m + 6);
  Vec2_Normalize(d);
  s32 a = *AngleAcos(&t, &d[1]);
  if (d[0] < 0) a = -a;
  a = 0xb400 - a;
  if (a >= 0x16800) a -= 0x16800;
  if (a < 0) a += 0x16800;
  if (a >= 0xb400) a -= 0x16800;
  s32 c = *AngleCos(&t, &a);
  s32 s = *AngleSin(&t, &a);
  size >>= 1;
  s32 dc = (c * size) >> 8, ds = (s * size) >> 8;
  if (g_LowRes) { dc >>= g_LowRes; ds >>= g_LowRes; }
  u8 *appr = PTR(inst, 4);
  u8 *f = PTR(inst, 0x18) + *(const u16 *)PTR(appr, 0x2c);
  I32(PTR(f, 0x8), 0) = sx - dc - ds;   I32(PTR(f, 0x8), 4) = sy - ds + dc;
  I32(PTR(f, 0xc), 0) = sx - ds + dc;   I32(PTR(f, 0xc), 4) = sy + ds + dc;
  I32(PTR(f, 0x10), 0) = sx + ds + dc;  I32(PTR(f, 0x10), 4) = sy + ds - dc;
  I32(PTR(f, 0x14), 0) = sx + ds - dc;  I32(PTR(f, 0x14), 4) = sy - dc - ds;
  g_SortDepth = 0;
  u8 *item = ((FaceCreate)VT(f)[0x18 / 4])(f);
  I32(item, 4) = 0x3ffff8df;   /* (no null check, as the original) */
  RL_Add(g_RenderList, item);
  g_FacesDrawn++;
}

/* ---- appearance methods. The loaders read "AINF" (frame count, delay)
   before the mesh; animated meshes start every face's +0x2a at 0xff */
static void faces_ff(u8 *appr) {
  for (u32 i = 0; (s32)i < (s32)U16(appr, 0x96); i++) U16(PTR(appr, 0xa0), i * 0xe0 + 0x2a) = 0xff;
}
static void read_ainf(u8 *appr, void *iff) {
  if (Iff_FindChunk(iff, 0x464e4941, 0)) { I32(appr, 0xb4) = Iff_ReadInt(iff); I32(appr, 0xb8) = Iff_ReadInt(iff); }
  else { I32(appr, 0xb4) = 0; I32(appr, 0xb8) = 0; }
}
/* 00406580: returns 0 */
s32 __thiscall FlatAppr_Load(u8 *appr, void *iff) {
  read_ainf(appr, iff);
  PolyAppr_Load(appr, iff, 0);
  I32(appr, 0x7c) = I32(appr, 0xb8);
  if (I32(appr, 0xb4)) faces_ff(appr);
  I32(appr, 0xb8) = 0;
  return 0;
}
/* 004368d0: no delay copy; returns the face count after the loop, else
   PolyAppr_Load's value */
s32 __thiscall DfltAppr_Load(u8 *appr, void *iff) {
  read_ainf(appr, iff);
  s32 r = PolyAppr_Load(appr, iff, 0);
  if (I32(appr, 0xb4) && U16(appr, 0x96)) { faces_ff(appr); r = U16(appr, 0x96); }
  return r;
}
/* 00436df0: no face reset; returns the delay */
s32 __thiscall AftbAppr_Load(u8 *appr, void *iff) {
  read_ainf(appr, iff);
  PolyAppr_Load(appr, iff, 0);
  s32 r = I32(appr, 0xb8);
  I32(appr, 0x7c) = r;
  I32(appr, 0xb8) = 0;
  return r;
}
/* 004433d0: without AINF the delay left keeps its value (sic) */
s32 __thiscall ShieldAppr_Load(u8 *appr, void *iff) {
  if (Iff_FindChunk(iff, 0x464e4941, 0)) { I32(appr, 0xb4) = Iff_ReadInt(iff); I32(appr, 0xb8) = Iff_ReadInt(iff); }
  else { I32(appr, 0xb4) = 0; I32(appr, 0x7c) = 0; }
  PolyAppr_Load(appr, iff, 0);
  I32(appr, 0x7c) = I32(appr, 0xb8);
  if (I32(appr, 0xb4)) faces_ff(appr);
  I32(appr, 0xb8) = 0;
  return 0;
}
/* CreateInstance: a 0xa8-byte instance */
#define CTOR(addr) ORIG(addr, u8 *(__thiscall *)(void *, void *, void *))
u8 *__thiscall FlatAppr_CreateInstance(u8 *appr, void *own) {   /* 00406630 */
  u8 *m = op_new(0xa8), *r = 0;
  if (m) r = CTOR(0x00406740)(m, appr, own);
  I32(appr, 0xb8) = 0;
  return r;
}
u8 *__thiscall DfltAppr_CreateInstance(u8 *appr, void *own) {   /* 00436960 */
  u8 *m = op_new(0xa8);
  return m ? CTOR(0x00436a20)(m, appr, own) : 0;
}
u8 *__thiscall AftbAppr_CreateInstance(u8 *appr, void *own) {   /* 00436ef0 */
  u8 *m = op_new(0xa8);
  return m ? CTOR(0x00436f40)(m, appr, own) : 0;
}
u8 *__thiscall ShieldAppr_CreateInstance(u8 *appr, void *own) {   /* 00443480 */
  u8 *m = op_new(0xa8), *r = 0;
  if (m) r = CTOR(0x004435a0)(m, appr, own);
  if (I32(appr, 0xb4)) faces_ff(appr);
  I32(appr, 0xb8) = 0;
  return r;
}
/* the frame delay: count down by the frame time once per frame; at 0
   advance the texture set and restart it */
static s32 anim_step(u8 *appr) {
  if (!I32(appr, 0xb4) || I32(appr, 0xb0) == g_FrameCount) return 0;
  I32(appr, 0xb0) = g_FrameCount;
  s32 t = I32(appr, 0xb8) - g_FrameTime;
  if (t > 0) { I32(appr, 0xb8) = t; return 0; }
  TextureSet_Advance(appr + 0x94);
  I32(appr, 0xb8) = I32(appr, 0x7c);
  return 1;
}
/* 00406680: delay forced to 0x10; 3 when advanced (or already this
   frame), 1 while waiting, 0 without animation */
s32 __fastcall FlatAppr_AnimateTextures(u8 *appr) {
  I32(appr, 0x7c) = 0x10;
  if (I32(appr, 0xb4) && I32(appr, 0xb0) != g_FrameCount) {
    I32(appr, 0xb0) = g_FrameCount;
    I32(appr, 0xb8) -= g_FrameTime;
    if (I32(appr, 0xb8) > 0) return 1;
    TextureSet_Advance(appr + 0x94);
    I32(appr, 0xb8) = I32(appr, 0x7c);
    return 3;
  }
  return I32(appr, 0xb0) == g_FrameCount ? 3 : 0;
}
s32 __fastcall DfltAppr_AnimateTextures(u8 *appr) { return anim_step(appr); }     /* 00436990 */
s32 __fastcall AftbAppr_AnimateTextures(u8 *appr) { return anim_step(appr); }     /* 00436e60 */
s32 __fastcall ShieldAppr_AnimateTextures(u8 *appr) { return anim_step(appr); }   /* 00443510 */
/* instance Animate: count frames shown while the appearance animates;
   0 once all its frames have shown. Flat tests bit 1 of the result. */
static s32 inst_animate(u8 *inst, u32 mask) {
  u8 *appr = PTR(inst, 4);
  if (!(((u32(__fastcall *)(void *))VT(appr)[3])(appr) & mask)) return 1;
  if (!I32(appr, 0xb4)) return 1;
  S16(inst, 0xa4)++;
  return S16(inst, 0xa4) >= I32(appr, 0xb4) ? 0 : 1;
}
s32 __fastcall FlatApprInst_Animate(u8 *inst) { return inst_animate(inst, 2); }      /* 00406ba0 */
s32 __fastcall DfltApprInst_Animate(u8 *inst) { return inst_animate(inst, ~0u); }    /* 00436db0 */
s32 __fastcall AftbApprInst_Animate(u8 *inst) { return inst_animate(inst, ~0u); }    /* 00437120 */
s32 __fastcall ShieldApprInst_Animate(u8 *inst) { return inst_animate(inst, ~0u); }  /* 00443a30 */
/* ctors (PolyApprInst's, then the vtable) and deleting dtors */
static u8 *ctor(u8 *inst, void *appr, void *own, u32 vt) { PolyApprInst_ctor(inst, appr, own); I32(inst, 0) = (s32)vt; return inst; }
u8 *__thiscall FlatApprInst_ctor(u8 *i, void *a, void *o) { return ctor(i, a, o, 0x0049b3e0); }     /* 00406740 */
u8 *__thiscall DfltApprInst_ctor(u8 *i, void *a, void *o) { return ctor(i, a, o, 0x0049c8a0); }     /* 00436a20 */
u8 *__thiscall AftbApprInst_ctor(u8 *i, void *a, void *o) { return ctor(i, a, o, 0x0049c8d8); }     /* 00436f40 */
u8 *__thiscall ShieldApprInst_ctor(u8 *i, void *a, void *o) { return ctor(i, a, o, 0x0049cda8); }   /* 004435a0 */
static u8 *ddtor(u8 *inst, u32 flags) { PolyApprInst_dtor(inst); if (flags & 1) op_delete(inst); return inst; }
u8 *__thiscall FlatApprInst_DeletingDtor(u8 *i, u32 f) { return ddtor(i, f); }     /* 00406720 */
u8 *__thiscall DfltApprInst_DeletingDtor(u8 *i, u32 f) { return ddtor(i, f); }     /* 00436a00 */
u8 *__thiscall AftbApprInst_DeletingDtor(u8 *i, u32 f) { return ddtor(i, f); }     /* 00436f20 */
u8 *__thiscall ShieldApprInst_DeletingDtor(u8 *i, u32 f) { return ddtor(i, f); }   /* 00443580 */
/* 00436ec0 / 00436ed0 */
void __fastcall AftbAppr_dtor(u8 *appr) { I32(appr, 0) = 0x0049c8c8; PolyAppr_dtor(appr); }
u8 *__thiscall AftbAppr_DeletingDtor(u8 *appr, u32 flags) {
  ORIG(0x00436ec0, void(__fastcall *)(u8 *))(appr);
  if (flags & 1) op_delete(appr);
  return appr;
}
/* 00406700 / 00428150: the static type object */
void *__cdecl FlatAppr_TypeObject(void) { return (void *)0x004b18d8; }

const Hook apprinst_hooks[] = {
  {0x00406760, (void *)FlatApprInst_Draw, "FlatApprInst_Draw"}, {0x004435c0, (void *)ShieldApprInst_Draw, "ShieldApprInst_Draw"},
  {0x00436f60, (void *)AftbApprInst_DrawLod, "FUN_00436f60"}, {0x00436a40, (void *)DfltApprInst_Draw, "DfltApprInst_Draw"},
  {0x00406580, (void *)FlatAppr_Load, "FlatAppr_Load"}, {0x004368d0, (void *)DfltAppr_Load, "DfltAppr_Load"},
  {0x00436df0, (void *)AftbAppr_Load, "AftbAppr_Load"}, {0x004433d0, (void *)ShieldAppr_Load, "ShieldAppr_Load"},
  {0x00406630, (void *)FlatAppr_CreateInstance, "FlatAppr_CreateInstance"}, {0x00436960, (void *)DfltAppr_CreateInstance, "DfltAppr_CreateInstance"},
  {0x00436ef0, (void *)AftbAppr_CreateInstance, "AftbAppr_CreateInstance"}, {0x00443480, (void *)ShieldAppr_CreateInstance, "ShieldAppr_CreateInstance"},
  {0x00406680, (void *)FlatAppr_AnimateTextures, "FlatAppr_AnimateTextures"}, {0x00436990, (void *)DfltAppr_AnimateTextures, "DfltAppr_AnimateTextures"},
  {0x00436e60, (void *)AftbAppr_AnimateTextures, "AftbAppr_AnimateTextures"}, {0x00443510, (void *)ShieldAppr_AnimateTextures, "ShieldAppr_AnimateTextures"},
  {0x00406ba0, (void *)FlatApprInst_Animate, "FlatApprInst_Animate"}, {0x00436db0, (void *)DfltApprInst_Animate, "DfltApprInst_Animate"},
  {0x00437120, (void *)AftbApprInst_Animate, "AftbApprInst_Animate"}, {0x00443a30, (void *)ShieldApprInst_Animate, "ShieldApprInst_Animate"},
  {0x00406740, (void *)FlatApprInst_ctor, "FlatApprInst_ctor"}, {0x00436a20, (void *)DfltApprInst_ctor, "DfltApprInst_ctor"},
  {0x00436f40, (void *)AftbApprInst_ctor, "AftbApprInst_ctor"}, {0x004435a0, (void *)ShieldApprInst_ctor, "ShieldApprInst_ctor"},
  {0x00406720, (void *)FlatApprInst_DeletingDtor, "FlatApprInst_DeletingDtor"}, {0x00436a00, (void *)DfltApprInst_DeletingDtor, "DfltApprInst_DeletingDtor"},
  {0x00436f20, (void *)AftbApprInst_DeletingDtor, "AftbApprInst_DeletingDtor"}, {0x00443580, (void *)ShieldApprInst_DeletingDtor, "ShieldApprInst_DeletingDtor"},
  {0x00436ec0, (void *)AftbAppr_dtor, "AftbAppr_dtor"}, {0x00436ed0, (void *)AftbAppr_DeletingDtor, "AftbAppr_DeletingDtor"},
  {0x00406700, (void *)FlatAppr_TypeObject, "FUN_00406700"}, {0x00428150, (void *)FlatAppr_TypeObject, "FUN_00428150"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- tests (early) */
#include "trace.h"
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
#define NVIEW (0x68 / 4)
static s32 g_view_save[NVIEW];
static void view_save(int restore) {
  for (int i = 0; i < NVIEW; i++) { if (restore) (&GLOBAL(0x004b354c, s32))[i] = g_view_save[i]; else g_view_save[i] = (&GLOBAL(0x004b354c, s32))[i]; }
}
/* DfltApprInst_Draw on one object (restored between sides), the face
   Create and RenderList_Add traced */
static int t_dflt(void) {
  int bad = 0;
  static u8 item[0x20];
  static TraceDef defs[] = {{0x46fe80, 1, 1, 0}, {0, 0, 1, 0}};
  static u8 inst[0xa8], appr[0xc0], own[0x80], faces[0x40], vtx[4][0x20], cp[2][4][0x20], fo[2][0x40], io[2][0x20];
  static u8 inst0[0xa8], appr0[0xc0], own0[0x80], faces0[0x40];
  static u16 list[2];
  static void *fvt[8];
  view_save(0);
  u8 sv_lr = g_LowRes; s32 sv_sd = g_SortDepth, sv_fd = g_FacesDrawn;
  defs[1].ret = (s32)item;
  fvt[6] = g_trace_thunks[1];
  for (int it = 0; it < 20000; it++) {
    for (int k = 0; k < 0xa8; k++) inst0[k] = (u8)rng_next();
    for (int k = 0; k < 0xc0; k++) appr0[k] = (u8)rng_next();
    for (int k = 0; k < 0x80; k++) own0[k] = (u8)rng_next();
    for (int k = 0; k < 0x40; k++) faces0[k] = (u8)rng_next();
    list[0] = (u16)(fr(0, 1) * 0x10);
    I32(appr0, 0x2c) = (s32)list;
    I32(inst0, 4) = (s32)appr; I32(inst0, 8) = (s32)own; I32(inst0, 0x18) = (s32)faces;
    u8 *f0 = faces0 + list[0];
    I32(f0, 0) = (s32)fvt;
    for (int v = 0; v < 4; v++) I32(f0, 8 + 4 * v) = (s32)vtx[(v + it) & 3];
    s32 dist = fr(0x40, 0x40000);
    for (int k = 0; k < 3; k++) I32(own0, 0x28 + 4 * k) = fr(-dist, dist);
    if (fr(0, 3)) I32(own0, 0x2c) = dist;   /* mostly ahead */
    for (int k = 0; k < 9; k++) I32(own0, 0x34 + 4 * k) = fr(0, 2) ? (k % 4 == 0 ? 0x100 : 0) : fr(-0x100, 0x100);
    I32(own0, 0x7c) = fr(0, 3) ? fr(0x100, 0x8000) : (s32)rng_next();
    s16 W = (s16)fr(1, 640), H = (s16)fr(1, 480);
    s16 cx = (s16)fr(0, W), cy = (s16)fr(0, H);
    s32 scx = fr(0x80, 0x400), scy = fr(0x80, 0x400), orient[9];
    for (int k = 0; k < 9; k++) orient[k] = fr(0, 2) ? (k % 4 == 0 ? 0x100 : 0) : fr(-0x100, 0x100);
    u8 lr = (u8)(fr(0, 3) ? 0 : fr(1, 2));
    u32 h[2];
    s32 fd[2], sd[2];
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < 0xa8; k++) inst[k] = inst0[k];
      for (int k = 0; k < 0xc0; k++) appr[k] = appr0[k];
      for (int k = 0; k < 0x80; k++) own[k] = own0[k];
      for (int k = 0; k < 0x40; k++) faces[k] = faces0[k];
      for (int v = 0; v < 4; v++) for (int k = 0; k < 0x20; k++) vtx[v][k] = (u8)(0x40 + v + k);
      for (int k = 0; k < 0x20; k++) item[k] = (u8)k;
      VIEW_W = W; VIEW_H = H; VIEW_CX = cx; VIEW_CY = cy; VIEW_SX = scx; VIEW_SY = scy;
      for (int k = 0; k < 9; k++) VIEW_ORIENT[k] = orient[k];
      g_LowRes = lr; g_SortDepth = 0x1234; g_FacesDrawn = 50;
      trace_begin(defs, 2);
      if (s) DfltApprInst_Draw(inst); else ORIG(0x436a40, void(__fastcall *)(u8 *))(inst);
      trace_end();
      h[s] = trace_hash(); fd[s] = g_FacesDrawn; sd[s] = g_SortDepth;
      for (int v = 0; v < 4; v++) for (int k = 0; k < 0x20; k++) cp[s][v][k] = vtx[v][k];
      for (int k = 0; k < 0x40; k++) fo[s][k] = faces[k];
      for (int k = 0; k < 0x20; k++) io[s][k] = item[k];
    }
    int d = h[0] != h[1] || fd[0] != fd[1] || sd[0] != sd[1];
    for (int v = 0; v < 4; v++) for (int k = 0; k < 0x20; k++) d |= cp[0][v][k] != cp[1][v][k];
    for (int k = 0; k < 0x40; k++) d |= fo[0][k] != fo[1][k];
    for (int k = 0; k < 0x20; k++) d |= io[0][k] != io[1][k];
    if (d) { if (bad < 5) log_fmt("  dflt case %d: drawn %d %d\n", it, fd[0], fd[1]); bad++; }
  }
  view_save(1);
  g_LowRes = sv_lr; g_SortDepth = sv_sd; g_FacesDrawn = sv_fd;
  return bad;
}
/* the appearance / instance methods, callees traced */
static s32 g_chunk, g_ints[2], g_nint;
static s32 t_find(u32 ecx, const u32 *a) { (void)ecx; (void)a; return g_chunk; }
static s32 t_readint(u32 ecx, const u32 *a) { (void)ecx; (void)a; return g_ints[g_nint++ & 1]; }
static int t_apprm(void) {
  int bad = 0;
  static u8 inst[0xa8], appr[0xc0], fbuf[8 * 0xe0], newbuf[0xa8];
  static u8 inst0[0xa8], appr0[0xc0], fbuf0[8 * 0xe0], io[2][0xa8], ao[2][0xc0], fo[2][8 * 0xe0];
  static void *avt[8];
  static TraceDef defs[] = {{0x483830, 2, 1, 0, 0, 0, t_find}, {0x483e70, 0, 1, 0, 0, 0, t_readint}, {0x4657b0, 2, 1, 0, 0x77},
                            {0x487a20, 0, 1, 0}, {0x491080, 1, 0, 1}, {0x490810, 1, 0, 1}, {0x4884d0, 2, 1, 0},
                            {0x488550, 0, 1, 0}, {0x464050, 0, 1, 0}, {0, 0, 1, 0}};
  s32 sv_fc = g_FrameCount, sv_ft = g_FrameTime;
  avt[3] = g_trace_thunks[9];
  for (int it = 0; it < 30000; it++) {
    int which = it % 29;
    for (int k = 0; k < 0xa8; k++) inst0[k] = (u8)rng_next();
    for (int k = 0; k < 0xc0; k++) appr0[k] = (u8)rng_next();
    for (int k = 0; k < (int)sizeof fbuf0; k++) fbuf0[k] = (u8)rng_next();
    I32(appr0, 0xa0) = (s32)fbuf;
    U16(appr0, 0x96) = (u16)fr(0, 8);
    if (fr(0, 2) == 0) I32(appr0, 0xb4) = 0; else if (fr(0, 1)) I32(appr0, 0xb4) = fr(1, 5);
    I32(appr0, 0xb8) = fr(-0x40, 0x40);
    s32 fc = fr(0, 3), ft = fr(0, 0x30);
    I32(appr0, 0xb0) = fr(0, 3);
    I32(inst0, 4) = (s32)appr;
    S16(inst0, 0xa4) = (s16)fr(-2, 6);
    I32(appr0, 0) = (s32)avt;
    g_chunk = fr(0, 1); g_ints[0] = (s32)rng_next(); g_ints[1] = fr(-5, 0x40);
    defs[4].ret = fr(0, 3) ? (s32)newbuf : 0;
    defs[9].ret = fr(0, 3) ? fr(0, 3) : (s32)rng_next();
    u32 fl = (u32)fr(0, 3), h[2], rv[2];
    void *own = (void *)(u32)rng_next();
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < 0xa8; k++) inst[k] = inst0[k];
      for (int k = 0; k < 0xc0; k++) appr[k] = appr0[k];
      for (int k = 0; k < (int)sizeof fbuf0; k++) fbuf[k] = fbuf0[k];
      g_FrameCount = fc; g_FrameTime = ft; g_nint = 0;
      trace_begin(defs, 10);
#define CALL1(o, p, T, ...) rv[s] = (u32)(s ? p(__VA_ARGS__) : ORIG(o, T)(__VA_ARGS__))
      typedef s32(__thiscall *LoadF)(u8 *, void *);
      typedef u8 *(__thiscall *CrF)(u8 *, void *);
      typedef s32(__fastcall *IntF)(u8 *);
      typedef u8 *(__thiscall *CtF)(u8 *, void *, void *);
      typedef u8 *(__thiscall *DdF)(u8 *, u32);
      void *iff = (void *)0x1234;
      switch (which) {
        case 0: CALL1(0x406580, FlatAppr_Load, LoadF, appr, iff); break;
        case 1: CALL1(0x4368d0, DfltAppr_Load, LoadF, appr, iff); break;
        case 2: CALL1(0x436df0, AftbAppr_Load, LoadF, appr, iff); break;
        case 3: CALL1(0x4433d0, ShieldAppr_Load, LoadF, appr, iff); break;
        case 4: CALL1(0x406630, FlatAppr_CreateInstance, CrF, appr, own); break;
        case 5: CALL1(0x436960, DfltAppr_CreateInstance, CrF, appr, own); break;
        case 6: CALL1(0x436ef0, AftbAppr_CreateInstance, CrF, appr, own); break;
        case 7: CALL1(0x443480, ShieldAppr_CreateInstance, CrF, appr, own); break;
        case 8: case 9: CALL1(0x406680, FlatAppr_AnimateTextures, IntF, appr); break;
        case 10: CALL1(0x436990, DfltAppr_AnimateTextures, IntF, appr); break;
        case 11: CALL1(0x436e60, AftbAppr_AnimateTextures, IntF, appr); break;
        case 12: CALL1(0x443510, ShieldAppr_AnimateTextures, IntF, appr); break;
        case 13: CALL1(0x406ba0, FlatApprInst_Animate, IntF, inst); break;
        case 14: CALL1(0x436db0, DfltApprInst_Animate, IntF, inst); break;
        case 15: CALL1(0x437120, AftbApprInst_Animate, IntF, inst); break;
        case 16: CALL1(0x443a30, ShieldApprInst_Animate, IntF, inst); break;
        case 17: CALL1(0x406740, FlatApprInst_ctor, CtF, inst, appr, own); break;
        case 18: CALL1(0x436a20, DfltApprInst_ctor, CtF, inst, appr, own); break;
        case 19: CALL1(0x436f40, AftbApprInst_ctor, CtF, inst, appr, own); break;
        case 20: CALL1(0x4435a0, ShieldApprInst_ctor, CtF, inst, appr, own); break;
        case 21: CALL1(0x406720, FlatApprInst_DeletingDtor, DdF, inst, fl); break;
        case 22: CALL1(0x436a00, DfltApprInst_DeletingDtor, DdF, inst, fl); break;
        case 23: CALL1(0x436f20, AftbApprInst_DeletingDtor, DdF, inst, fl); break;
        case 24: CALL1(0x443580, ShieldApprInst_DeletingDtor, DdF, inst, fl); break;
        case 25: CALL1(0x436ed0, AftbAppr_DeletingDtor, DdF, appr, fl); break;
        case 26: if (s) AftbAppr_dtor(appr); else ORIG(0x436ec0, void(__fastcall *)(u8 *))(appr); rv[s] = 0; break;
        case 27: rv[s] = (u32)(s ? FlatAppr_TypeObject() : ORIG(0x406700, void *(__cdecl *)(void))()); break;
        default: rv[s] = (u32)(s ? FlatAppr_TypeObject() : ORIG(0x428150, void *(__cdecl *)(void))()); break;
      }
      trace_end();
      if (which == 1 && I32(appr0, 0xb4) && U16(appr0, 0x96) == 0) {}   /* (PolyAppr_Load's value then) */
      h[s] = trace_hash();
      for (int k = 0; k < 0xa8; k++) io[s][k] = inst[k];
      for (int k = 0; k < 0xc0; k++) ao[s][k] = appr[k];
      for (int k = 0; k < (int)sizeof fbuf0; k++) fo[s][k] = fbuf[k];
    }
    int d = h[0] != h[1] || rv[0] != rv[1];
    for (int k = 0; k < 0xa8; k++) d |= io[0][k] != io[1][k];
    for (int k = 0; k < 0xc0; k++) d |= ao[0][k] != ao[1][k];
    for (int k = 0; k < (int)sizeof fbuf0; k++) d |= fo[0][k] != fo[1][k];
    if (d) { if (bad < 6) log_fmt("  apprm case %d (%d): %x %x\n", it, which, rv[0], rv[1]); bad++; }
  }
  g_FrameCount = sv_fc; g_FrameTime = sv_ft;
  return bad;
}
const Test apprinst_tests[] = {{"DfltApprInst_Draw", t_dflt}, {"appearance methods", t_apprm}, {0}};
#else
const Test apprinst_tests[] = {{0}};
#endif
