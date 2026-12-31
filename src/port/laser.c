/* Laser beams: LaserAppr (Load, CreateInstance) and LaserApprInst (ctor,
   dtor, Draw, ProjectPoint). Ported from the assembly.

   LaserAppr: +4 width (<< 8), +8 u16 colour, +0xa, +0xc length, +0x10
   near length factor, +0x14 far depth (0: never far), +0x18 u8 fade shift,
   +0x1c / +0x5c the two quad faces' prototypes, +0x28 / +0x68 set to 1,
   +0x58 / +0x98 their colours (0x4b369c palette base + colour << 8).
   LaserApprInst: +4 appr, +8 owner (+0x28 position, +0x40 direction),
   +0x14 + 8 i six screen points (x, y) with "behind" flags at +0x50 + i:
   0 tail (position + direction * length), 1 / 2 near end + x / z width,
   3 / 4 near end - x / z width, 5 the position; +0x44 / +0x48 the two
   faces (quads through the tail, the position and a pair of width points),
   +0x4c the fade step. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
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
#define g_PalBase GLOBAL(0x004b369c, s32)
#define g_VertexCacheEntries GLOBAL(0x004b35e4, u8 *P32)
#define g_RenderList GLOBAL(0x004a5a48, u8 *P32)
#define g_FacesDrawn GLOBAL(0x004a7f90, s32)
#define g_SortDepth GLOBAL(0x004a7f9c, s32)
#define g_LaserInfo ((u8 *)0x004ab3c8)

#define FixedMul_ ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define Int_MulDiv ORIG(0x0046eade, s32(__cdecl *)(s32, s32, s32))
#define Vec3_MulMatrix ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const s32 *))
#define RL_PushGroup ORIG(0x00470090, void(__thiscall *)(void *, u32, u32))
#define RL_Add ORIG(0x0046fe80, void(__thiscall *)(void *, void *))
#define Iff_FindChunk ORIG(0x00483830, s32(__thiscall *)(void *, u32, u32))
#define Iff_Read ORIG(0x00483c50, s32(__thiscall *)(void *, void *, u32))
#define ApprInst_Init ORIG(0x0048d350, void(__thiscall *)(void *, void *, void *))
#define ApprInst_dtor ORIG(0x0048d340, void(__fastcall *)(void *))
#define QuadFace_ctor ORIG(0x0048a310, void *(__thiscall *)(void *, u32, void *, void *, void *, void *))
#define op_new ORIG(0x00491080, void *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
typedef u8 *(__fastcall *FaceCreate)(void *);

/* 004290b0 */
s32 *__cdecl Int_MulDivTo(s32 *out, const s32 *a, const s32 *b, const s32 *c) { *out = Int_MulDiv(*a, *b, *c); return out; }
/* 004290e0 */
s32 *__thiscall Vec3_SubInPlace(s32 *v, const s32 *s) { v[0] -= s[0]; v[1] -= s[1]; v[2] -= s[2]; return v; }

static s32 *pt(u8 *inst, int i) { return (s32 *)(inst + 0x14 + 8 * i); }
/* world point -> screen point i (unclamped); within 0xa00 in front:
   (0x7000, 0x7000) and the behind flag */
static void project(u8 *inst, int i, const s32 *w) {
  s32 q[3] = {w[0], w[1], w[2]};
  U8(inst, 0x50 + i) = 0;
  Vec3_SubInPlace(q, VIEW_POS);
  Vec3_MulMatrix(q, VIEW_ORIENT);
  s32 *p = pt(inst, i);
  if (q[1] <= 0xa00) { U8(inst, 0x50 + i) = 1; p[0] = p[1] = 0x7000; return; }
  p[0] = (Int_MulDiv(q[0], VIEW_SX, q[1]) >> 8) + VIEW_CX;
  p[1] = VIEW_CY - (Int_MulDiv(q[2], VIEW_SY, q[1]) >> 8);
}
/* 00429100: as project, for point idx; returns its x slot (behind) or
   the y written */
u32 __thiscall LaserApprInst_ProjectPoint(u8 *inst, s32 x, s32 y, s32 z, s32 idx) {
  U8(inst, 0x50 + idx) = 0;
  s32 q[3] = {x - VIEW_POS[0], y - VIEW_POS[1], z - VIEW_POS[2]};
  Vec3_MulMatrix(q, VIEW_ORIENT);
  s32 *p = (s32 *)(inst + 8 * idx + 0x14);
  if (q[1] <= 0xa00) { U8(inst, 0x50 + idx) = 1; p[0] = p[1] = 0x7000; return (u32)(inst + 8 * idx); }
  p[0] = (Int_MulDiv(q[0], VIEW_SX, q[1]) >> 8) + VIEW_CX;
  return (u32)(p[1] = VIEW_CY - (Int_MulDiv(q[2], VIEW_SY, q[1]) >> 8));
}
#define ProjectPoint ORIG(0x00429100, u32(__thiscall *)(u8 *, s32, s32, s32, s32))
static int on_screen(const s32 *p) { return p[0] < VIEW_W && p[0] > 0 && p[1] < VIEW_H && p[1] > 0; }
/* a face's vertex k: screen point i (2D) */
static void vert2d(u8 *face, int k, u8 *inst, int i) {
  u8 *v = PTR(face, 8 + 4 * k);
  I32(v, 0) = pt(inst, i)[0]; I32(v, 4) = pt(inst, i)[1]; U8(v, 0x17) = 0;
}
/* vertex k in 3D: camera-relative in view space, clip flags on */
static void vert3d(u8 *face, int k, const s32 *w) {
  u8 *v = PTR(face, 8 + 4 * k);
  s32 *c = (s32 *)(v + 8);
  c[0] = w[0] - VIEW_POS[0]; c[1] = w[1] - VIEW_POS[1]; c[2] = w[2] - VIEW_POS[2];
  Vec3_MulMatrix(c, VIEW_ORIENT);
  U8(v, 0x17) = 1; U8(v, 0x16) = 1; U8(v, 0x15) = 1;
}
static void add_face(u8 *face) {
  u8 *item = ((FaceCreate)VT(face)[0x18 / 4])(face);
  if (!item) return;
  RL_Add(g_RenderList, item);
  g_FacesDrawn++;
}
/* 004282f0 */
void __fastcall LaserApprInst_Draw(u8 *inst) {
  u8 *appr = PTR(inst, 4), *own = PTR(inst, 8);
  const s32 *d = (const s32 *)(own + 0x40), *pos = (const s32 *)(own + 0x28);
  s32 len = I32(appr, 0xc) << 8, t[3];
  for (int k = 0; k < 3; k++) t[k] = FixedMul_(d[k], len) + pos[k];
  project(inst, 0, t);
  project(inst, 5, pos);
  if (!on_screen(pt(inst, 0)) && !on_screen(pt(inst, 5))) return;
  s32 r[3] = {pos[0] - VIEW_POS[0], pos[1] - VIEW_POS[1], pos[2] - VIEW_POS[2]};
  Vec3_MulMatrix(r, VIEW_ORIENT);
  s32 depth = r[1] >> 8;
  u8 *fa = PTR(inst, 0x44), *fb = PTR(inst, 0x48);
  if (depth >= I32(appr, 0x14) && I32(appr, 0x14)) {   /* far: a line */
    vert2d(fa, 0, inst, 5); vert2d(fa, 1, inst, 5); vert2d(fa, 2, inst, 0); vert2d(fa, 3, inst, 0);
    I32(appr, 0x58) = I32(appr, 0x98) = g_PalBase + 0xc00;
    g_SortDepth = depth << 8;
    add_face(fa);
    return;
  }
  s32 w = I32(appr, 4), kk = I32(appr, 0xc) * I32(appr, 0x10), n[3], xw[3], zw[3];
  for (int k = 0; k < 3; k++) n[k] = t[k] - FixedMul_(d[k], kk);
  for (int k = 0; k < 3; k++) xw[k] = FixedMul_(VIEW_ORIENT[k], w);
  for (int k = 0; k < 3; k++) zw[k] = FixedMul_(VIEW_ORIENT[6 + k], w);
  s32 c1[3], c2[3], c3[3], c4[3];
  for (int k = 0; k < 3; k++) { c1[k] = n[k] + xw[k]; c2[k] = n[k] + zw[k]; c3[k] = n[k] - xw[k]; c4[k] = n[k] - zw[k]; }
  project(inst, 1, c1);
  project(inst, 2, c2);
  ProjectPoint(inst, c3[0], c3[1], c3[2], 3);
  ProjectPoint(inst, c4[0], c4[1], c4[2], 4);
  /* face A: position, +x, tail, -x */
  vert2d(fa, 0, inst, 5); vert2d(fa, 1, inst, 1); vert2d(fa, 2, inst, 0); vert2d(fa, 3, inst, 3);
  s32 na = U8(inst, 0x55) + U8(inst, 0x51) + U8(inst, 0x50) + U8(inst, 0x53);
  if (na) { vert3d(fa, 0, pos); vert3d(fa, 1, c1); vert3d(fa, 2, t); vert3d(fa, 3, c3); }
  if (depth < 0) depth = 0;
  s32 fade = 4 - (depth >> (U8(appr, 0x18) & 31));   /* sar by cl */
  I32(inst, 0x4c) = fade < 0 ? 0 : fade;
  s32 e = U16(appr, 8) + I32(inst, 0x4c);
  I32(appr, 0x58) = e < 0 ? 0 : (e << 8) + g_PalBase;
  I32(appr, 0x98) = I32(appr, 0x58);
  if (na != 4) {
    g_SortDepth = depth << 8;
    RL_PushGroup(g_RenderList, (u32)(depth << 8), 1);
    add_face(fa);
  }
  /* face B: position, +z, tail, -z */
  vert2d(fb, 0, inst, 5); vert2d(fb, 1, inst, 2); vert2d(fb, 2, inst, 0); vert2d(fb, 3, inst, 4);
  s32 nb = U8(inst, 0x54) + U8(inst, 0x50) + U8(inst, 0x52) + U8(inst, 0x55);
  if (nb) { vert3d(fb, 0, pos); vert3d(fb, 1, c2); vert3d(fb, 2, t); vert3d(fb, 3, c4); }
  if (nb != 4) {
    g_SortDepth = depth << 8;
    add_face(fb);
  }
}

/* 00428050: "INFO" (0x18 bytes) when present; returns 1 */
s32 __thiscall LaserAppr_Load(u8 *appr, u8 *iff) {
  if (Iff_FindChunk(iff, 0x4f464e49, 0) && I32(iff, 0x90) == 0x18) {
    Iff_Read(iff, g_LaserInfo, 0x18);
    U16(appr, 8) = U16(g_LaserInfo, 0); U16(appr, 0xa) = U16(g_LaserInfo, 2);
    I32(appr, 0xc) = I32(g_LaserInfo, 4);
    I32(appr, 4) = I32(g_LaserInfo, 8) << 8;
    I32(appr, 0x10) = I32(g_LaserInfo, 0xc); I32(appr, 0x14) = I32(g_LaserInfo, 0x10); I32(appr, 0x18) = I32(g_LaserInfo, 0x14);
  }
  I32(appr, 0x58) = (U16(appr, 8) << 8) + g_PalBase;
  I32(appr, 0x98) = I32(appr, 0x58);
  U8(appr, 0x28) = 1; U8(appr, 0x68) = 1;
  return 1;
}
/* 00428100 */
u8 *__thiscall LaserAppr_CreateInstance(u8 *appr, void *own) {
  u8 *m = op_new(0x58);
  return m ? ORIG(0x004281c0, u8 *(__thiscall *)(void *, void *, void *))(m, appr, own) : 0;
}
/* 004281c0: two quad faces over vertex cache entries 0, 1 / 2, 4 / 3 and
   5 (the cache itself is the first argument); a failed allocation still
   calls the face ctor (sic) */
u8 *__thiscall LaserApprInst_ctor(u8 *inst, u8 *appr, void *own) {
  I32(inst, 0) = 0x0049c0b0;
  ApprInst_Init(inst, appr, own);
  I32(inst, 0) = 0x0049c0d8;
  u8 *vc = g_VertexCacheEntries;
  u8 *f = op_new(0x1c);
  if (f) I32(f, 0) = 0x0049c100;
  PTR(inst, 0x44) = f;
  QuadFace_ctor(PTR(inst, 0x44), 0, vc, vc + 0x1c, vc + 0x8c, vc + 0x54);
  PTR(PTR(inst, 0x44), 4) = appr + 0x1c;
  f = op_new(0x1c);
  if (f) I32(f, 0) = 0x0049c100;
  PTR(inst, 0x48) = f;
  QuadFace_ctor(PTR(inst, 0x48), 0, vc, vc + 0x38, vc + 0x8c, vc + 0x70);
  PTR(PTR(inst, 0x48), 4) = appr + 0x5c;
  I32(inst, 0x4c) = 0;
  return inst;
}
/* 004282a0 */
void __fastcall LaserApprInst_dtor(u8 *inst) {
  I32(inst, 0) = 0x0049c0d8;
  op_delete(PTR(inst, 0x44)); PTR(inst, 0x44) = 0;
  op_delete(PTR(inst, 0x48)); PTR(inst, 0x48) = 0;
  ApprInst_dtor(inst);
}
/* 004281a0 / 00428180 */
u8 *__thiscall LaserApprInst_DeletingDtor(u8 *inst, u32 flags) {
  ORIG(0x004282a0, void(__fastcall *)(u8 *))(inst);
  if (flags & 1) op_delete(inst);
  return inst;
}
u8 *__thiscall ApprInst_DeletingDtor(u8 *inst, u32 flags) {
  ApprInst_dtor(inst);
  if (flags & 1) op_delete(inst);
  return inst;
}
/* 004282e0 / 00428160 */
s32 __fastcall LaserApprInst_Animate(u8 *inst) { (void)inst; return 1; }

const Hook laser_hooks[] = {
  {0x004282f0, (void *)LaserApprInst_Draw, "LaserApprInst_Draw"}, {0x00429100, (void *)LaserApprInst_ProjectPoint, "LaserApprInst_ProjectPoint"},
  {0x004290b0, (void *)Int_MulDivTo, "Int_MulDivTo"}, {0x004290e0, (void *)Vec3_SubInPlace, "Vec3_SubInPlace"},
  {0x00428050, (void *)LaserAppr_Load, "LaserAppr_Load"}, {0x00428100, (void *)LaserAppr_CreateInstance, "LaserAppr_CreateInstance"},
  {0x004281c0, (void *)LaserApprInst_ctor, "LaserApprInst_ctor"}, {0x004282a0, (void *)LaserApprInst_dtor, "LaserApprInst_dtor"},
  {0x004281a0, (void *)LaserApprInst_DeletingDtor, "LaserApprInst_DeletingDtor"}, {0x00428180, (void *)ApprInst_DeletingDtor, "ApprInst_DeletingDtor"},
  {0x004282e0, (void *)LaserApprInst_Animate, "LaserApprInst_Animate"}, {0x00428160, (void *)LaserApprInst_Animate, "ApprInst_Animate"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- tests (early) */
#include "trace.h"
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
#define NV (0x2c / 4)
static int t_laser(void) {
  int bad = 0;
  static u8 inst[0x58], appr[0xa0], own[0x50], fa[0x1c], fb[0x1c], vx[8][0x20], items[2][0x10];
  static u8 inst0[0x58], appr0[0xa0], own0[0x50], fa0[0x1c], fb0[0x1c];
  static u8 io[2][0x58], ao[2][0xa0], vo[2][8][0x20];
  static void *vta[8], *vtb[8];
  static TraceDef defs[] = {{0x46fe80, 1, 1, 0}, {0x470090, 2, 1, 0}, {0, 0, 1, 0}, {0, 0, 1, 0}};
  static s32 sv[NV];
  for (int k = 0; k < NV; k++) sv[k] = (&GLOBAL(0x004b354c, s32))[k];
  s32 sv_pb = g_PalBase, sv_sd = g_SortDepth, sv_fd = g_FacesDrawn;
  vta[6] = g_trace_thunks[2]; vtb[6] = g_trace_thunks[3];
  for (int it = 0; it < 20000; it++) {
    for (int k = 0; k < 0x58; k++) inst0[k] = (u8)rng_next();
    for (int k = 0; k < 0xa0; k++) appr0[k] = (u8)rng_next();
    for (int k = 0; k < 0x50; k++) own0[k] = (u8)rng_next();
    for (int k = 0; k < 0x1c; k++) { fa0[k] = (u8)rng_next(); fb0[k] = (u8)rng_next(); }
    I32(fa0, 0) = (s32)vta; I32(fb0, 0) = (s32)vtb;
    for (int v = 0; v < 4; v++) { I32(fa0, 8 + 4 * v) = (s32)vx[v]; I32(fb0, 8 + 4 * v) = (s32)vx[4 + v]; }
    I32(inst0, 4) = (s32)appr; I32(inst0, 8) = (s32)own; I32(inst0, 0x44) = (s32)fa; I32(inst0, 0x48) = (s32)fb;
    s32 sc = fr(0, 2) ? 0x800 : 0x40000;
    for (int k = 0; k < 3; k++) I32(own0, 0x28 + 4 * k) = fr(-sc, sc);
    if (fr(0, 2)) I32(own0, 0x2c) = fr(0, sc * 4);   /* mostly ahead */
    for (int k = 0; k < 3; k++) I32(own0, 0x40 + 4 * k) = fr(-0x100, 0x100);
    I32(appr0, 0xc) = fr(0, 0x400); I32(appr0, 0x10) = fr(-0x100, 0x100); I32(appr0, 4) = fr(0, 0x2000);
    I32(appr0, 0x14) = fr(0, 2) ? fr(1, 0x200) : fr(0, 1) ? 0 : fr(-0x40, 0x40);
    if (fr(0, 3) == 0) U16(appr0, 8) = 0;
    U8(appr0, 0x18) = (u8)(fr(0, 3) ? fr(0, 9) : rng_next());
    s16 W = (s16)fr(1, 640), H = (s16)fr(1, 480), cx = (s16)fr(0, W), cy = (s16)fr(0, H);
    s32 sx = fr(0x80, 0x400), sy = fr(0x80, 0x400), vp[3], vo3[9], pb = (s32)rng_next();
    for (int k = 0; k < 3; k++) vp[k] = fr(-0x400, 0x400);
    for (int k = 0; k < 9; k++) vo3[k] = fr(0, 2) ? (k % 4 == 0 ? 0x100 : 0) : fr(-0x100, 0x100);
    defs[2].ret = fr(0, 3) ? (s32)items[0] : 0; defs[3].ret = fr(0, 3) ? (s32)items[1] : 0;
    u32 h[2]; s32 sd[2], fd[2];
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < 0x58; k++) inst[k] = inst0[k];
      for (int k = 0; k < 0xa0; k++) appr[k] = appr0[k];
      for (int k = 0; k < 0x50; k++) own[k] = own0[k];
      for (int k = 0; k < 0x1c; k++) { fa[k] = fa0[k]; fb[k] = fb0[k]; }
      for (int v = 0; v < 8; v++) for (int k = 0; k < 0x20; k++) vx[v][k] = (u8)(v * 0x20 + k);
      VIEW_W = W; VIEW_H = H; VIEW_CX = cx; VIEW_CY = cy; VIEW_SX = sx; VIEW_SY = sy;
      for (int k = 0; k < 3; k++) VIEW_POS[k] = vp[k];
      for (int k = 0; k < 9; k++) VIEW_ORIENT[k] = vo3[k];
      g_PalBase = pb; g_SortDepth = 0x55; g_FacesDrawn = 9;
      trace_begin(defs, 4);
      if (s) LaserApprInst_Draw(inst); else ORIG(0x4282f0, void(__fastcall *)(u8 *))(inst);
      trace_end();
      h[s] = trace_hash(); sd[s] = g_SortDepth; fd[s] = g_FacesDrawn;
      for (int k = 0; k < 0x58; k++) io[s][k] = inst[k];
      for (int k = 0; k < 0xa0; k++) ao[s][k] = appr[k];
      for (int v = 0; v < 8; v++) for (int k = 0; k < 0x20; k++) vo[s][v][k] = vx[v][k];
    }
    int d = h[0] != h[1] || sd[0] != sd[1] || fd[0] != fd[1];
    for (int k = 0; k < 0x58; k++) d |= io[0][k] != io[1][k];
    for (int k = 0; k < 0xa0; k++) d |= ao[0][k] != ao[1][k];
    for (int v = 0; v < 8; v++) for (int k = 0; k < 0x20; k++) d |= vo[0][v][k] != vo[1][v][k];
    if (d) { if (bad < 5) log_fmt("  laser case %d: depth %d %d drawn %d %d\n", it, sd[0], sd[1], fd[0], fd[1]); bad++; }
  }
  for (int k = 0; k < NV; k++) (&GLOBAL(0x004b354c, s32))[k] = sv[k];
  g_PalBase = sv_pb; g_SortDepth = sv_sd; g_FacesDrawn = sv_fd;
  return bad;
}
/* Load / CreateInstance / ctor / dtors with traced callees */
static s32 g_lchunk;
static s32 t_lfind(u32 ecx, const u32 *a) { (void)ecx; (void)a; return g_lchunk; }
static s32 t_lread(u32 ecx, const u32 *a) { (void)ecx; for (u32 k = 0; k < a[1] && k < 0x18; k++) ((u8 *)a[0])[k] = (u8)(k * 37 + g_lchunk); return 0; }
static int t_laserm(void) {
  int bad = 0;
  static u8 inst[0x58], appr[0xa0], iff[0xa0], newb[2][0x58], vc[0xc0];
  static u8 inst0[0xa0], appr0[0xa0], io[2][0x58], ao[2][0xa0], no[2][2][0x58], info[2][0x18];
  static TraceDef defs[] = {{0x483830, 2, 1, 0, 0, 0, t_lfind}, {0x483c50, 2, 1, 0, 0, 0, t_lread}, {0x48d350, 2, 1, 0},
                            {0x48d340, 0, 1, 0}, {0x48a310, 5, 1, 0}, {0x491080, 1, 0, 1}, {0x490810, 1, 0, 1}};
  static u8 info_save[0x18];
  for (int k = 0; k < 0x18; k++) info_save[k] = g_LaserInfo[k];
  u8 *sv_vc = g_VertexCacheEntries; s32 sv_pb = g_PalBase;
  for (int it = 0; it < 20000; it++) {
    int which = it % 7;
    for (int k = 0; k < 0x58; k++) inst0[k] = (u8)rng_next();
    for (int k = 0; k < 0xa0; k++) appr0[k] = (u8)rng_next();
    g_lchunk = fr(0, 1);
    s32 sz = fr(0, 1) ? 0x18 : fr(0, 0x30), pb = (s32)rng_next();
    u32 fl = (u32)fr(0, 3), h[2], rv[2];
    defs[5].ret = (s32)newb[0];
    void *own = (void *)(u32)rng_next();
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < 0x58; k++) inst[k] = inst0[k];
      for (int k = 0; k < 0xa0; k++) appr[k] = appr0[k];
      for (int b = 0; b < 2; b++) for (int k = 0; k < 0x58; k++) newb[b][k] = 0;
      for (int k = 0; k < 0x18; k++) g_LaserInfo[k] = 0;
      I32(iff, 0x90) = sz; g_VertexCacheEntries = vc; g_PalBase = pb;
      trace_begin(defs, 7);
      switch (which) {
        case 0: case 1: rv[s] = (u32)(s ? LaserAppr_Load(appr, iff) : ORIG(0x428050, s32(__thiscall *)(u8 *, u8 *))(appr, iff)); break;
        case 2: rv[s] = (u32)(s ? LaserAppr_CreateInstance(appr, own) : ORIG(0x428100, u8 *(__thiscall *)(u8 *, void *))(appr, own)); break;
        case 3: rv[s] = (u32)(s ? LaserApprInst_ctor(inst, appr, own) : ORIG(0x4281c0, u8 *(__thiscall *)(u8 *, u8 *, void *))(inst, appr, own)); break;
        case 4: if (s) LaserApprInst_dtor(inst); else ORIG(0x4282a0, void(__fastcall *)(u8 *))(inst); rv[s] = 0; break;
        case 5: rv[s] = (u32)(s ? LaserApprInst_DeletingDtor(inst, fl) : ORIG(0x4281a0, u8 *(__thiscall *)(u8 *, u32))(inst, fl)); break;
        default: rv[s] = (u32)(s ? ApprInst_DeletingDtor(inst, fl) : ORIG(0x428180, u8 *(__thiscall *)(u8 *, u32))(inst, fl));
                 rv[s] ^= (u32)(s ? LaserApprInst_Animate(inst) : ORIG(0x4282e0, s32(__fastcall *)(u8 *))(inst)) << 4;
                 rv[s] ^= (u32)(s ? LaserApprInst_Animate(inst) : ORIG(0x428160, s32(__fastcall *)(u8 *))(inst)) << 8; break;
      }
      trace_end();
      h[s] = trace_hash();
      for (int k = 0; k < 0x58; k++) io[s][k] = inst[k];
      for (int k = 0; k < 0xa0; k++) ao[s][k] = appr[k];
      for (int b = 0; b < 2; b++) for (int k = 0; k < 0x58; k++) no[s][b][k] = newb[b][k];
      for (int k = 0; k < 0x18; k++) info[s][k] = g_LaserInfo[k];
    }
    int d = h[0] != h[1] || rv[0] != rv[1];
    for (int k = 0; k < 0x58; k++) d |= io[0][k] != io[1][k];
    for (int k = 0; k < 0xa0; k++) d |= ao[0][k] != ao[1][k];
    for (int b = 0; b < 2; b++) for (int k = 0; k < 0x58; k++) d |= no[0][b][k] != no[1][b][k];
    for (int k = 0; k < 0x18; k++) d |= info[0][k] != info[1][k];
    if (d) { if (bad < 5) log_fmt("  laserm case %d (%d)\n", it, which); bad++; }
  }
  for (int k = 0; k < 0x18; k++) g_LaserInfo[k] = info_save[k];
  g_VertexCacheEntries = sv_vc; g_PalBase = sv_pb;
  return bad;
}
/* ProjectPoint / Int_MulDivTo / Vec3_SubInPlace directly */
static int t_lproj(void) {
  int bad = 0;
  static u8 inst[2][0x58];
  static s32 sv[NV];
  for (int k = 0; k < NV; k++) sv[k] = (&GLOBAL(0x004b354c, s32))[k];
  for (int it = 0; it < 100000; it++) {
    for (int k = 0; k < 0x58; k++) inst[0][k] = inst[1][k] = (u8)rng_next();
    VIEW_CX = (s16)fr(0, 640); VIEW_CY = (s16)fr(0, 480); VIEW_SX = fr(0x80, 0x400); VIEW_SY = fr(0x80, 0x400);
    for (int k = 0; k < 3; k++) VIEW_POS[k] = fr(-0x400, 0x400);
    for (int k = 0; k < 9; k++) VIEW_ORIENT[k] = fr(0, 2) ? (k % 4 == 0 ? 0x100 : 0) : fr(-0x100, 0x100);
    s32 x = fr(-0x8000, 0x8000), y = fr(-0x2000, 0x10000), z = fr(-0x8000, 0x8000), idx = fr(0, 5);
    u32 r0 = ORIG(0x429100, u32(__thiscall *)(u8 *, s32, s32, s32, s32))(inst[0], x, y, z, idx);
    u32 r1 = LaserApprInst_ProjectPoint(inst[1], x, y, z, idx);
    if (r0 == (u32)inst[0] + 8 * idx) r0 = (u32)inst[1] + 8 * idx;
    int d = r0 != r1;
    for (int k = 0; k < 0x58; k++) d |= inst[0][k] != inst[1][k];
    s32 a = fr(-0x8000, 0x8000), b = fr(-0x8000, 0x8000), c = fr(1, 0x10000) * (fr(0, 1) ? 1 : -1)   /* |ab/c| < 2^31: idiv faults */, o[2] = {1, 2};
    s32 *p0 = ORIG(0x4290b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *, const s32 *))(&o[0], &a, &b, &c);
    s32 *p1 = Int_MulDivTo(&o[1], &a, &b, &c);
    d |= o[0] != o[1] || p0 != &o[0] || p1 != &o[1];
    s32 v[2][3], w[3];
    for (int k = 0; k < 3; k++) { v[0][k] = v[1][k] = (s32)rng_next(); w[k] = (s32)rng_next(); }
    s32 *q0 = ORIG(0x4290e0, s32 *(__thiscall *)(s32 *, const s32 *))(v[0], w), *q1 = Vec3_SubInPlace(v[1], w);
    d |= q0 != v[0] || q1 != v[1];
    for (int k = 0; k < 3; k++) d |= v[0][k] != v[1][k];
    if (d) { if (bad < 5) log_fmt("  lproj case %d: %x %x\n", it, r0, r1); bad++; }
  }
  for (int k = 0; k < NV; k++) (&GLOBAL(0x004b354c, s32))[k] = sv[k];
  return bad;
}
const Test laser_tests[] = {{"LaserApprInst_Draw", t_laser}, {"laser methods", t_laserm}, {"laser projection", t_lproj}, {0}};
#else
const Test laser_tests[] = {{0}};
#endif
