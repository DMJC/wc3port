/* The cockpit's target display (CockpitTarget, embedded in the cockpit):
   the nav point marker, the off-screen target arrow, target / sub-target
   / incoming-missile / comm-speaker boxes, the missile lock tone and
   brackets, the gun lead indicator and the "target locked" / "missile
   lock" voice cues. Ported from the assembly.

   CockpitTarget: +0 cockpit, +4 / +8 / +0xc / +0x10 the clip rect (+4 -1:
   none), +0x14 target range, +0x18 nav point shown, +0x1c nav range, +0x20
   has the box shapes, +0x24 lock bracket shape, +0x28 box shapes, +0x2c /
   +0x2d lock / lead cue said. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define I16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))

#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define Shape_Draw ORIG(0x00471714, void(__cdecl *)(u8 *, u8 *, s32, s32, s32))
#define Shape_FrameSize ORIG(0x00475c7e, u32(__cdecl *)(u8 *, s32))
#define Surface_DrawLine ORIG(0x00470bd9, void(__cdecl *)(void *, s32, s32, s32, s32, s32, s32))
#define Vec3_MulMatrix ORIG(0x0046f683, void(__cdecl *)(s32 *, const void *))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Vec3_ShiftDownTo256 ORIG(0x0046dd90, void(__fastcall *)(s32 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(s32 *, s32 *))
#define Int_MulDiv ORIG(0x0046eade, s32(__cdecl *)(s32, s32, s32))
#define NavRoute_GetSpotPosition ORIG(0x00469270, u8(__thiscall *)(u8 *, s32 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define Sound_Play ORIG(0x00438f60, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define Sound_StopChannel ORIG(0x004390c0, void(__thiscall *)(u8 *, u32, s32))
#define Sound_IsPlaying ORIG(0x004391b0, u8(__thiscall *)(u8 *, u32))
#define FighterWeapons_InTargetCone ORIG(0x0040ce20, u8(__thiscall *)(u8 *, u8 *))
#define Comms_Queue ORIG(0x00431c70, void(__cdecl *)(u8 *, u8 *, s32))

#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
#define g_CommVideoOn GLOBAL(0x004a3358, u8 *P32 *P32)
#define g_CommSpeaker GLOBAL(0x004a3350, u8 *P32)
#define g_CockpitShapes GLOBAL(0x004a2208, u8 *P32 *P32)
#define g_SoundVolume GLOBAL(0x004a3a84, s32)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_Sound ((u8 *)0x004a9580)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_BoxX1 GLOBAL(0x004b185c, s32)
#define g_BoxX GLOBAL(0x004b1860, s32)
#define g_BoxY GLOBAL(0x004b1864, s32)
#define g_BoxHalf GLOBAL(0x004b1868, s32)
#define g_LockTone GLOBAL(0x004b186c, u8)
#define g_Objects ((u8 *)0x004b2540)
#define g_ViewNear GLOBAL(0x004b3548, s32)
#define g_ViewMaxX GLOBAL(0x004b354c, s16)
#define g_ViewMaxY GLOBAL(0x004b354e, s16)
#define g_ViewCx GLOBAL(0x004b3550, s16)
#define g_ViewCy GLOBAL(0x004b3552, s16)
#define g_ViewFx GLOBAL(0x004b3554, s32)
#define g_ViewFy GLOBAL(0x004b3558, s32)
#define g_ViewPos ((s32 *)0x004b355c)
#define g_ViewMatrix ((const void *)0x004b3568)
#define g_TargetNear GLOBAL(0x004b35b4, s32)

#define SKIP(f) (I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8)
#define CLAMP(v) ((v) > 0x7d00 ? 0x7d00 : (v) < -0x7d00 ? -0x7d00 : (v))
#define RADIUS(o) I32(PTR(VT(o, 0xc, u8 *(__fastcall *)(u8 *))(o), 0x28), 0x10)

/* 0045c700 */
void __thiscall CockpitTarget_Read(u8 *ct, u8 *f) {
  g_LockTone = 0;
  U8(ct, 0x2c) = 0; U8(ct, 0x2d) = 0;
  I32(ct, 4) = File_ReadLong(f); I32(ct, 8) = File_ReadLong(f);
  I32(ct, 0xc) = File_ReadLong(f); I32(ct, 0x10) = File_ReadLong(f);
  s32 box = File_ReadLong(f), lock = File_ReadLong(f);
  SKIP(f);
  if (box == -1) { I32(ct, 0x20) = 0; PTR(ct, 0x28) = 0; }
  else { I32(ct, 0x20) = 1; PTR(ct, 0x28) = g_CockpitShapes[box]; }
  PTR(ct, 0x24) = 0;
  if (lock != -1) PTR(ct, 0x24) = g_CockpitShapes[lock];
}

/* 0045d300: the nav point, when it projects on screen */
void __fastcall CockpitTarget_ProjectNavPoint(u8 *ct) {
  s32 v[3];
  I32(ct, 0x18) = 0;
  if (!NavRoute_GetSpotPosition(g_Mission + 0x95, v)) return;
  v[0] -= g_ViewPos[0]; v[1] -= g_ViewPos[1]; v[2] -= g_ViewPos[2];
  Vec3_MulMatrix(v, g_ViewMatrix);
  I32(ct, 0x1c) = Vec3_ApproxLength(v[0], v[1], v[2]) >> 8;
  Vec3_ShiftDownTo256(v);
  if (v[1] < 0x200) return;
  s32 sx = g_ViewCx + (Int_MulDiv(v[0], g_ViewFx, v[1]) >> 8);
  sx = CLAMP(sx);
  s32 sy = g_ViewCy - (Int_MulDiv(v[2], g_ViewFy, v[1]) >> 8);   /* (the original clamps x twice and y never) */
  if (sx < 0 || g_ViewMaxX < sx || sy < 0 || g_ViewMaxY < sy) return;
  I32(ct, 0x18) = 1;
  Shape_Draw(g_Screen, PTR(ct, 0x28), 1, sx, sy);
}

/* 0045d840: a box round a projected point, sized by the projected radius
   (clamped to 5..0x1c, doubled in SVGA): full, or corners only */
void __thiscall CockpitTarget_DrawBox(u8 *ct, s32 x, s32 y, s32 z, s32 ex, s32 ey, s32 ez, s32 colarg, s32 full) {
  (void)ey; (void)ez;
  s32 d = y;
  if (g_ViewNear > y) d = g_ViewNear;
  s32 v = g_ViewCx + (Int_MulDiv(x, g_ViewFx, d) >> 8);
  g_BoxX = CLAMP(v);
  v = g_ViewCy - (Int_MulDiv(z, g_ViewFy, d) >> 8);
  g_BoxY = CLAMP(v);
  v = g_ViewCx + (Int_MulDiv(ex, g_ViewFx, d) >> 8);
  v = CLAMP(v);
  g_BoxX1 = v;
  g_BoxHalf = v - g_BoxX;
  u8 sh = U8(PTR(ct, 0), 0) & 31;
  s32 h = 5 << sh;
  if (h <= g_BoxHalf) h = g_BoxHalf;
  g_BoxHalf = h;
  h = 0x1c << sh;
  if (h >= g_BoxHalf) h = g_BoxHalf;
  s32 x0 = g_BoxX - h, x1 = g_BoxX + h, y0 = g_BoxY - h, y1 = g_BoxY + h;
  g_BoxHalf = h;
  s32 col = (s8)colarg;
  if ((u8)full) {
    Surface_DrawLine(g_Screen, x0, y0, x1, y0, 0, col);
    Surface_DrawLine(g_Screen, x1, y0, x1, y1, 0, col);
    Surface_DrawLine(g_Screen, x1, y1, x0, y1, 0, col);
    Surface_DrawLine(g_Screen, x0, y1, x0, y0, 0, col);
    return;
  }
  s32 q = g_BoxHalf >> 1;
  Surface_DrawLine(g_Screen, x0, y0, x0 + q, y0, 0, col);
  Surface_DrawLine(g_Screen, x0, y0, x0, y0 + q, 0, col);
  Surface_DrawLine(g_Screen, x1, y0, x1 - q, y0, 0, col);
  Surface_DrawLine(g_Screen, x1, y0, x1, y0 + q, 0, col);
  Surface_DrawLine(g_Screen, x1, y1, x1 - q, y1, 0, col);
  Surface_DrawLine(g_Screen, x1, y1, x1, y1 - q, 0, col);
  Surface_DrawLine(g_Screen, x0, y1, x0 + q, y1, 0, col);
  Surface_DrawLine(g_Screen, x0, y1, x0, y1 - q, 0, col);
}

/* 0045d460: where to aim the selected gun: step the target along its
   velocity until the shot (ship speed + muzzle speed) would reach it, then
   halve the interval six times; draw the pip and set the lead flag
   (weapons +0x84) and lead vector (+0x78). */
void __fastcall CockpitTarget_DrawLead(u8 *ct) {
  u8 *c = PTR(ct, 0);
  u8 *sp = PTR(c, 0x50) + 0x28, *tg = PTR(PTR(c, 0x5c), 0x68);
  s32 r[3], s[3], vel[3], t[3], q[3], m[3], u[3], tmp;
  r[0] = I32(tg, 0x28) - I32(sp, 0); r[1] = I32(tg, 0x2c) - I32(sp, 4); r[2] = I32(tg, 0x30) - I32(sp, 8);
  s[0] = r[0]; s[1] = r[1]; s[2] = r[2];
  u8 *sv = PTR(c, 0x50) + 0x58;
  vel[0] = I32(sv, 0); vel[1] = I32(sv, 4); vel[2] = I32(sv, 8);
  s32 spd = *Vec3_Length(vel, r);
  s32 n = 6;
  u8 *ws = PTR(PTR(ct, 0), 0x5c);
  u8 *gt = PTR(PTR(ws, 0x14) + (I32(ws, 0x58) << 6), 0x1c);
  u8 out = 0;
  s32 step = spd + (s32)((u32)I32(gt, 0x4b) << 8), life = I32(gt, 0x4f) >> 8, reach = 0;
  s32 dist = *Vec3_Length(s, r);
  u8 *tp = PTR(PTR(PTR(ct, 0), 0x5c), 0x68) + 0x28;
  t[0] = I32(tp, 0); t[1] = I32(tp, 4); t[2] = I32(tp, 8);
  while (dist > reach) {
    reach += step;
    q[0] = t[0]; q[1] = t[1]; q[2] = t[2];
    u8 *tv = PTR(PTR(PTR(ct, 0), 0x5c), 0x68) + 0x58;
    u8 *pp = PTR(PTR(ct, 0), 0x50) + 0x28;
    t[0] += I32(tv, 0); t[1] += I32(tv, 4); t[2] += I32(tv, 8);
    r[0] = t[0] - I32(pp, 0); r[1] = t[1] - I32(pp, 4); r[2] = t[2] - I32(pp, 8);
    s[0] = r[0]; s[1] = r[1]; s[2] = r[2];
    dist = *Vec3_Length(s, &tmp);
    if (--life < 0) { out = 1; break; }
  }
  reach -= step;
  if (out) { I32(PTR(PTR(ct, 0), 0x5c), 0x84) = 0; return; }
  do {
    step >>= 1;
    m[0] = (q[0] + t[0]) >> 1; m[1] = (q[1] + t[1]) >> 1; m[2] = (q[2] + t[2]) >> 1;
    reach += step;
    u8 *pp = PTR(PTR(ct, 0), 0x50) + 0x28;
    r[0] = m[0] - I32(pp, 0); r[1] = m[1] - I32(pp, 4); r[2] = m[2] - I32(pp, 8);
    s[0] = r[0]; s[1] = r[1]; s[2] = r[2];
    dist = *Vec3_Length(s, &tmp);
    if (dist > reach) { q[0] = m[0]; q[1] = m[1]; q[2] = m[2]; }
    else { t[0] = m[0]; t[1] = m[1]; t[2] = m[2]; reach -= step; }
  } while (--n);
  m[0] = (q[0] + t[0]) >> 1; m[1] = (q[1] + t[1]) >> 1; m[2] = (q[2] + t[2]) >> 1;
  u8 *pp = PTR(PTR(ct, 0), 0x50) + 0x28;
  r[0] = m[0] - I32(pp, 0); r[1] = m[1] - I32(pp, 4); r[2] = m[2] - I32(pp, 8);
  u[0] = r[0]; u[1] = r[1]; u[2] = r[2];
  u8 *lv = PTR(PTR(ct, 0), 0x5c) + 0x78;
  I32(lv, 0) = r[0]; I32(lv, 4) = r[1]; I32(lv, 8) = r[2];
  Vec3_MulMatrix(u, PTR(PTR(ct, 0), 0x50) + 0x34);
  if ((s32)((u32)u[1] & 0xffffff00u) < 0x200) return;
  s32 sx = g_ViewCx + (Int_MulDiv(u[0], g_ViewFx, u[1]) >> 8);
  sx = CLAMP(sx);
  s32 sy = g_ViewCy - (Int_MulDiv(u[2], g_ViewFy, u[1]) >> 8);
  sy = CLAMP(sy);
  Shape_Draw(g_Screen, PTR(ct, 0x28), 0, sx, sy);
  I32(PTR(PTR(ct, 0), 0x5c), 0x84) = 1;
}

/* the target's position in view space */
static void ct_view(u8 *o, s32 *v) {
  v[0] = I32(o, 0x28) - g_ViewPos[0]; v[1] = I32(o, 0x2c) - g_ViewPos[1]; v[2] = I32(o, 0x30) - g_ViewPos[2];
}

/* 0045c7c0 */
void __fastcall CockpitTarget_Draw(u8 *ct) {
  u8 *scr, onscr = 1, edge;
  s32 clip[4] = {0, 0, 0, 0};
  s16 cx = 0, cy = 0;
  s32 a[3], b[3], cc[3], dd[3], e[3], tmp[3];
  if (I32(ct, 4) != -1) {
    scr = g_Screen;
    clip[0] = I32(scr, 4); clip[1] = I32(scr, 8); clip[2] = I32(scr, 0xc); clip[3] = I32(scr, 0x10);
    cx = g_ViewCx; cy = g_ViewCy;
    I32(scr, 4) = I32(ct, 4);
    I32(g_Screen, 8) = I32(ct, 8);
    I32(g_Screen, 0xc) = I32(ct, 0xc);
    I32(g_Screen, 0x10) = I32(ct, 0x10);
    g_ViewCx -= (s16)I32(g_Screen, 4);
    g_ViewCy -= (s16)I32(g_Screen, 8);
  }
  CockpitTarget_ProjectNavPoint(ct);
  u8 *ws = PTR(PTR(ct, 0), 0x5c), *raw = PTR(ws, 0x68), *tgt = 0, *sub = 0;
  if (raw && (U8(raw, 0x1c) & 0x7f) == 0x5e) tgt = raw;
  if (tgt && I32(tgt, 0xd0) == (s32)0xbeef0003) sub = PTR(ws, 0x6c);
  if (raw) {
    ct_view(raw, tmp);
    a[0] = tmp[0]; a[1] = tmp[1]; a[2] = tmp[2];
    if (sub) {
      ct_view(sub, tmp);
      b[0] = tmp[0]; b[1] = tmp[1]; b[2] = tmp[2];
      Vec3_MulMatrix(b, g_ViewMatrix);
    }
    Vec3_MulMatrix(a, g_ViewMatrix);
    I32(ct, 0x14) = Vec3_ApproxLength(a[0], a[1], a[2]) >> 8;
    cc[0] = a[0]; cc[1] = a[1]; cc[2] = a[2];
    cc[0] += RADIUS(raw);
    if (sub) {
      dd[0] = b[0]; dd[1] = b[1]; dd[2] = b[2];
      dd[0] += RADIUS(sub);
    }
    if (raw && U8(PTR(PTR(ct, 0), 0x5c), 0x72)) {
      /* the arrow to an off-screen target, on the clip rect's edge */
      edge = 0;
      s32 w = I32(g_Screen, 0xc) - I32(g_Screen, 4), hgt = I32(g_Screen, 0x10) - I32(g_Screen, 8);
      s32 hw = w >> 1, hh = hgt >> 1;
      u32 fs = Shape_FrameSize(PTR(ct, 0x28), 2);
      s32 fw = (s32)fs >> 16, fh = (s32)(fs & 0xffff);
      s32 rx = w - fw, by = hgt - fh;
      e[0] = a[0]; e[1] = a[1]; e[2] = a[2];
      Vec3_ShiftDownTo256(e);
      if (e[1] < g_TargetNear) e[1] = g_TargetNear;
      s32 v = g_ViewCx + (Int_MulDiv(e[0], g_ViewFx, e[1]) >> 8);
      g_BoxX = CLAMP(v);
      v = g_ViewCy - (Int_MulDiv(e[2], g_ViewFy, e[1]) >> 8);
      v = CLAMP(v);
      g_BoxY = v;
      if (g_BoxX >= 0 && I32(g_Screen, 0xc) - I32(g_Screen, 4) >= g_BoxX && v >= 0 && I32(g_Screen, 0x10) - I32(g_Screen, 8) >= v) goto boxes;
      onscr = 0;
      if (v < 0) {
        s32 k = (fh - hw) << 8, d = (g_BoxX - hw) * k / (v - hh);
        d = d < 0 ? d - 0x80 : d + 0x80;
        g_BoxX = (d >> 8) + hw;
        edge = 1;
        g_BoxY = fh;
      } else if (v > hgt) {
        s32 k = (by - hh) << 8, d = (g_BoxX - hw) * k / (v - hh);
        d = d < 0 ? d - 0x80 : d + 0x80;
        g_BoxX = (d >> 8) + hw;
        edge = 1;
        g_BoxY = by;
      }
      u8 left, right;
      if (edge) { left = g_BoxX < fw; right = g_BoxX > rx; }
      else { left = g_BoxX < 0; right = g_BoxX > w; }
      if (left) {
        s32 k = (fw - hw) << 8, d = (g_BoxY - hh) * k / (g_BoxX - hw);
        d = d < 0 ? d - 0x80 : d + 0x80;
        g_BoxX = fw;
        g_BoxY = (d >> 8) + hh;
      } else if (right) {
        s32 k = (rx - hw) << 8, d = (g_BoxY - hh) * k / (g_BoxX - hw);
        d = d < 0 ? d - 0x80 : d + 0x80;
        g_BoxX = rx;
        g_BoxY = (d >> 8) + hh;
      }
      Shape_Draw(g_Screen, PTR(ct, 0x28), 2, g_BoxX, g_BoxY);
    }
  }
boxes:;
  u8 *c = PTR(ct, 0);
  ws = PTR(c, 0x5c);
  u8 subon = 0, tgton = U8(ws, 0x70);
  if (sub) subon = U8(ws, 0x71);
  if (U8(PTR(c, 0x50), 0x82)) {   /* missiles locked on the player */
    u8 *P32 it = 0;
    for (;;) {
      if (it && PTR(it, 0x10)) it = PTR(it, 0x10);
      else if (!ObjectList_Next(g_Objects, &it)) break;
      if (!VT(it, 0xc, s32(__fastcall *)(u8 *))(it)) continue;
      if (VT(it, 0x1c, s32(__fastcall *)(u8 *))(it) != 0x32) continue;
      if (PTR(PTR(ct, 0), 0x50) != PTR(it, 0x8c) || !U8(it, 0x94) || !U8(it, 0x96)) continue;
      s32 g[3], h[3];
      ct_view(it, tmp);
      g[0] = tmp[0]; g[1] = tmp[1]; g[2] = tmp[2];
      Vec3_MulMatrix(g, g_ViewMatrix);
      h[0] = g[0]; h[1] = g[1]; h[2] = g[2];
      h[0] += RADIUS(it);
      CockpitTarget_DrawBox(ct, g[0], g[1], g[2], h[0], h[1], h[2], -8, 0);
    }
  }
  if (sub && subon && b[1] > g_TargetNear) CockpitTarget_DrawBox(ct, b[0], b[1], b[2], dd[0], dd[1], dd[2], 0xc, 0);
  if (raw && tgton && a[1] > g_TargetNear && onscr) {
    s32 col = tgt && I32(tgt, 0x70) > -1 ? 0x17 : 8;
    CockpitTarget_DrawBox(ct, a[0], a[1], a[2], cc[0], cc[1], cc[2], col, U8(PTR(PTR(ct, 0), 0x5c), 0x72));
    /* the nearest missile locking on: the tone and the closing brackets */
    u8 *w5 = PTR(PTR(ct, 0), 0x5c), *best = 0;
    s32 bt = 0x1869f00, n = I32(PTR(w5, 8), 8);
    u8 *mp = PTR(w5, 0x18) + 0x20;
    for (; n > 0; n--, mp += 0x30) {
      if (!U8(mp, 0)) continue;
      u8 *mo = PTR(mp, 0xc);
      if (!U8(PTR(mo, 0x24), 0x48) || !U8(mo, 0x95) || I32(mo, 0x90) >= bt) continue;
      best = mo;
      bt = I32(mo, 0x90);
    }
    if (best && U8(best, 0x95)) {
      s32 k = I32(best, 0x90);
      if (k <= 0) {
        k = 0;
        if (!g_LockTone) {
          Sound_StopChannel(g_Sound, 0xdeaf0008, -1);
          Sound_Play(g_Sound, 0xdeaf0007, 0x8000, g_SoundVolume, 0);
          g_LockTone = 1;
        }
      } else if (!Sound_IsPlaying(g_Sound, 0xdeaf0008)) {
        Sound_Play(g_Sound, 0xdeaf0008, 0x8000, g_SoundVolume, -1);
        g_LockTone = 0;
      }
      k >>= 4;
      if (k > 0x1e) k = 0x1e;
      k <<= U8(PTR(ct, 0), 0) & 31;
      Shape_Draw(g_Screen, PTR(ct, 0x24), 0, g_BoxX, g_BoxY - k - g_BoxHalf);
      Shape_Draw(g_Screen, PTR(ct, 0x24), 1, g_BoxHalf + g_BoxX + k, g_BoxY);
      Shape_Draw(g_Screen, PTR(ct, 0x24), 2, g_BoxX, g_BoxHalf + g_BoxY + k);
      Shape_Draw(g_Screen, PTR(ct, 0x24), 3, g_BoxX - k - g_BoxHalf, g_BoxY);
    } else Sound_StopChannel(g_Sound, 0xdeaf0008, -1);
    if (I32(ct, 0x20) && U8(PTR(PTR(ct, 0), 0x5c), 0x72)) CockpitTarget_DrawLead(ct);
  } else {
    I32(PTR(PTR(ct, 0), 0x5c), 0x84) = 0;
    Sound_StopChannel(g_Sound, 0xdeaf0008, -1);
  }
  /* the comm speaker */
  u8 *spk = 0;
  if (g_CommVideoOn) spk = PTR(*g_CommVideoOn, 0x5a8);
  else if (g_CommSpeaker) spk = PTR(g_CommSpeaker, 0x5a8);
  if (spk && spk != g_Player && !U8(spk, 0xc5) && FighterWeapons_InTargetCone(PTR(PTR(ct, 0), 0x5c), spk)) {
    s32 i[3], j[3];
    ct_view(spk, tmp);
    i[0] = tmp[0]; i[1] = tmp[1]; i[2] = tmp[2];
    Vec3_MulMatrix(i, g_ViewMatrix);
    j[0] = i[0]; j[1] = i[1]; j[2] = i[2];
    j[0] += RADIUS(spk);
    CockpitTarget_DrawBox(ct, i[0], i[1], i[2], j[0], j[1], j[2], 0x1f, 0);
  }
  if (I32(ct, 4) != -1) {
    I32(g_Screen, 4) = clip[0]; I32(g_Screen, 8) = clip[1]; I32(g_Screen, 0xc) = clip[2]; I32(g_Screen, 0x10) = clip[3];
    g_ViewCx = cx; g_ViewCy = cy;
  }
  /* voice cues: target locked, then the lead pip */
  u8 *ship = PTR(PTR(ct, 0), 0x50);
  if (raw && U8(PTR(PTR(ct, 0), 0x5c), 0x72)) {
    if (!U8(ct, 0x2c)) {
      u8 *e2 = PTR(ship, 0x94) + 0xc;
      if (U8(e2, 0x68)) Comms_Queue(e2, ship, 0x38);
      U8(ct, 0x2c) = 1;
    }
  } else U8(ct, 0x2c) = 0;
  if (raw && I32(PTR(PTR(ct, 0), 0x5c), 0x84)) {
    if (!U8(ct, 0x2d)) {
      u8 *e2 = PTR(ship, 0x94) + 0xc;
      if (U8(e2, 0x68)) Comms_Queue(e2, ship, 0x37);
      U8(ct, 0x2d) = 1;
    }
  } else U8(ct, 0x2d) = 0;
}

const Hook ctarget_hooks[] = {
  {0x0045c700, (void *)CockpitTarget_Read, "CockpitTarget_Read"}, {0x0045c7c0, (void *)CockpitTarget_Draw, "CockpitTarget_Draw"},
  {0x0045d300, (void *)CockpitTarget_ProjectNavPoint, "CockpitTarget_ProjectNavPoint"},
  {0x0045d460, (void *)CockpitTarget_DrawLead, "Cockpit_DrawLeadIndicator"}, {0x0045d840, (void *)CockpitTarget_DrawBox, "Cockpit_DrawTargetBox"},
  {0, 0, 0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a target display over a fake cockpit, ship, weapons and a
   pool of objects (the first three always typed: target, sub-target,
   comm speaker candidates) */
static u8 g_ct_ar[0x1700];
enum { CT_CT = 0, CT_C = 0x40, CT_SHIP = 0x100, CT_E = 0x1a0, CT_WS = 0x220, CT_W = 0x320, CT_GUN = 0x360, CT_GT = 0x4a0, CT_MIS = 0x500,
  CT_MO = 0x620, CT_MT = 0x940, CT_TYP = 0x9a0, CT_RAD = 0x9c0, CT_SCR = 0x9e0, CT_RQ = 0xa00, CT_HOLD = 0xa10, CT_MISN = 0xfc0,
  CT_SHP = 0x1000, CT_IFF = 0x11a0, CT_POOL = 0x1240 };   /* missiles 0xa0 apart; 5 pool objects 0xe0 apart (+0xd8 / +0xdc: the test's type / class) */
static void *g_ct_vt[8];
static u32 g_ct_seen, g_ct_k, g_ct_nx, g_ct_ri;
static u32 cth(u32 k) { u32 x = g_ct_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 ctr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 cts(u32 k, s32 lo, s32 hi) { return lo + (s32)(cth(k) % (u32)(hi - lo + 1)); }
static void ct_fold(u32 v) { g_ct_seen = g_ct_seen * 31 + v; }
static u8 *ctpool(int i) { return g_ct_ar + CT_POOL + 0xe0 * i; }
static s32 ct_long(u32 ecx, const u32 *a) { u32 i = g_ct_ri++; return i < 4 ? cts(10 + i, -1, 300) : cts(20 + i, 0, 3) ? cts(30 + i, 0, 0x64) : -1; }
static s32 ct_fsize(u32 ecx, const u32 *a) { return cts(40, 0, 40) << 16 | cts(41, 0, 40); }
static s32 ct_line(u32 ecx, const u32 *a) { ct_fold(a[6]); return 0; }
static s32 ct_mul(u32 ecx, const u32 *a) { s32 *v = (s32 *)a[0]; s32 t = v[0]; v[0] = v[2] ^ 0x3c3; v[1] = (v[1] >> 1) + (t >> 3); v[2] = t - v[1]; ct_fold((u32)v[1]); return 0; }
static s32 ct_len(u32 ecx, const u32 *a) { return (s32)((a[0] ^ a[1] * 3 ^ a[2] * 5) & 0x7ffffff); }
static s32 ct_shift(u32 ecx, const u32 *a) { s32 *v = (s32 *)ecx; for (int i = 0; i < 3; i++) v[i] >>= 3; return 0; }
static s32 ct_vlen(u32 ecx, const u32 *a) { s32 *v = (s32 *)ecx; *(s32 *)a[0] = (s32)(((u32)v[0] ^ (u32)v[1] ^ (u32)v[2]) & 0xfffff); return (s32)a[0]; }
static s32 ct_muldiv(u32 ecx, const u32 *a) { return (s32)(cth(50 + ((a[0] ^ a[2]) & 0x3ff)) % 0x40000) - 0x20000; }
static s32 ct_nav(u32 ecx, const u32 *a) { s32 *v = (s32 *)a[0]; for (int i = 0; i < 3; i++) v[i] = cts(60 + i, -0x40000, 0x40000); return cts(63, 0, 3) != 0; }
static s32 ct_next(u32 ecx, const u32 *a) {
  if (g_ct_nx++ >= 6 || !cts(70 + g_ct_nx, 0, 5)) return 0;
  *(u8 *P32 *)a[0] = ctpool(cts(80 + g_ct_nx, 0, 4));
  return 1;
}
static s32 ct_vtype(u32 ecx, const u32 *a) { return I32(ecx, 0xd8); }   /* the test's type pointer (0: not valid) */
static s32 ct_class(u32 ecx, const u32 *a) { return I32(ecx, 0xdc); }
static s32 ct_bit(u32 ecx, const u32 *a) { return cts(90 + g_ct_ri++, 0, 1); }
static int t_ctarget(void) {
  static TraceDef defs[] = {
    {0x483e70, 0, 1, 0, 0, 0, ct_long}, {0x471714, 5, 0, 1}, {0x475c7e, 2, 0, 1, 0, 0, ct_fsize}, {0x470bd9, 6, 0, 1, 0, 0, ct_line},
    {0x46f683, 2, 0, 1, 0, 0, ct_mul}, {0x46f320, 3, 0, 1, 0, 0, ct_len}, {0x46dd90, 0, 1, 0, 0, 0, ct_shift}, {0x46d4c0, 1, 1, 0, 0, 0, ct_vlen},
    {0x46eade, 3, 0, 1, 0, 0, ct_muldiv}, {0x469270, 1, 1, 0, 0, 0, ct_nav}, {0x486a40, 1, 1, 0, 0, 0, ct_next}, {0x438f60, 4, 1, 0},
    {0x4390c0, 2, 1, 0}, {0x4391b0, 1, 1, 0, 0, 0, ct_bit}, {0x40ce20, 1, 1, 0, 0, 0, ct_bit}, {0x431c70, 3, 0, 1},
    {0, 0, 1, 0, 0, 0, ct_vtype}, {0, 0, 1, 0, 0, 0, ct_class},   /* 16 / 17: object vt +0xc / +0x1c */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static const u32 rg[][2] = {{0x49f97c, 4}, {0x4a2208, 4}, {0x4a3350, 4}, {0x4a3358, 4}, {0x4a3a84, 4}, {0x4a41ac, 4}, {0x4ab3c0, 4},
    {0x4b185c, 0x14}, {0x4b3548, 0x70}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 0xa8 };
  static u8 save[sizeof g_ct_ar], mout[2][sizeof g_ct_ar], gsave[NG], gin[NG], gout[2][NG];
  #define CTG(body) { u32 o = 0; for (u32 r = 0; r < NR; r++) for (u32 i = 0; i < rg[r][1]; i++, o++) { u8 *g = (u8 *)rg[r][0] + i; body; } }
  #define B(o) (g_ct_ar + (o))
  CTG(gsave[o] = *g);
  int bad = 0;
  enum { NH = sizeof ctarget_hooks / sizeof ctarget_hooks[0] - 1 };
  for (int it = 0; it < 12000; it++) {
    const Hook *hk = &ctarget_hooks[it % NH];
    u32 x = hk->addr, h[2];
    rng_fill(g_ct_ar, sizeof g_ct_ar);
    for (int i = 0; i < 8; i++) g_ct_vt[i] = 0;
    g_ct_vt[3] = g_trace_thunks[16]; g_ct_vt[7] = g_trace_thunks[17];
    u8 *ct = B(CT_CT), *c = B(CT_C), *ws = B(CT_WS);
    PTR(ct, 0) = c;
    if (ctr(0, 2)) I32(ct, 4) = -1;
    else { I32(ct, 4) = ctr(0, 100); I32(ct, 8) = ctr(0, 100); I32(ct, 0xc) = I32(ct, 4) + ctr(100, 400); I32(ct, 0x10) = I32(ct, 8) + ctr(100, 300); }
    I32(ct, 0x20) = ctr(0, 1); PTR(ct, 0x24) = (u8 *)0x00ab0000; PTR(ct, 0x28) = (u8 *)0x00ab1000; U8(ct, 0x2c) = (u8)ctr(0, 1); U8(ct, 0x2d) = (u8)ctr(0, 1);
    U8(c, 0) = (u8)ctr(0, 1); PTR(c, 0x50) = B(CT_SHIP); PTR(c, 0x5c) = ws;
    u8 *sh = B(CT_SHIP);
    for (int k = 0; k < 3; k++) { I32(sh, 0x28 + 4 * k) = ctr(-0x100000, 0x100000); I32(sh, 0x58 + 4 * k) = ctr(-0x2000, 0x2000); }
    U8(sh, 0x82) = (u8)ctr(0, 1); PTR(sh, 0x94) = B(CT_E); U8(B(CT_E), 0xc + 0x68) = (u8)ctr(0, 1);
    PTR(ws, 8) = B(CT_W); I32(B(CT_W), 8) = ctr(0, 4); PTR(ws, 0x14) = B(CT_GUN); PTR(ws, 0x18) = B(CT_MIS); I32(ws, 0x58) = ctr(0, 4);
    for (int k = 0; k < 5; k++) PTR(B(CT_GUN), k * 0x40 + 0x1c) = B(CT_GT);
    I32(B(CT_GT), 0x4b) = ctr(0, 0x4000); I32(B(CT_GT), 0x4f) = ctr(-0x100, 0x2000);
    for (int k = 0; k < 5; k++) { u8 *mp = B(CT_MIS) + 0x20 + k * 0x30, *mo = B(CT_MO) + k * 0x48;
      U8(mp, 0) = (u8)ctr(0, 1); PTR(mp, 0xc) = mo; PTR(mo, 0x24) = B(CT_MT); U8(mo, 0x95) = (u8)ctr(0, 1); I32(mo, 0x90) = ctr(-0x40, 0x400); }
    U8(B(CT_MT), 0x48) = (u8)ctr(0, 2);
    for (int k = 0; k < 5; k++) {
      u8 *o = ctpool(k);
      PTR(o, 0) = (u8 *)g_ct_vt; PTR(o, 0x10) = k < 4 && ctr(0, 1) ? ctpool(k + 1) : 0; U8(o, 0x1c) = (u8)(ctr(0, 2) ? 0x5e : 0x13);
      for (int j = 0; j < 3; j++) { I32(o, 0x28 + 4 * j) = ctr(-0x100000, 0x100000); I32(o, 0x58 + 4 * j) = ctr(-0x2000, 0x2000); }
      I32(o, 0x70) = ctr(-2, 1); I32(o, 0xd0) = ctr(0, 1) ? (s32)0xbeef0003 : 5;
      PTR(o, 0x8c) = ctr(0, 2) ? B(CT_SHIP) : 0; U8(o, 0x94) = (u8)ctr(0, 3); U8(o, 0x96) = (u8)ctr(0, 3); U8(o, 0xc5) = (u8)!ctr(0, 3);
      PTR(o, 0xd8) = k < 3 || ctr(0, 2) ? B(CT_TYP) : 0; I32(o, 0xdc) = ctr(0, 2) ? 0x32 : 0x28;
    }
    PTR(B(CT_TYP), 0x28) = B(CT_RAD); I32(B(CT_RAD), 0x10) = ctr(0, 0x8000);
    s32 tk = ctr(0, 3) || x == 0x0045d460;   /* (DrawLead is only reached with a target) */
    PTR(ws, 0x68) = tk ? ctpool(ctr(0, 2)) : 0; PTR(ws, 0x6c) = ctpool(ctr(0, 2));
    U8(ws, 0x70) = (u8)ctr(0, 1); U8(ws, 0x71) = (u8)ctr(0, 1); U8(ws, 0x72) = (u8)ctr(0, 1); I32(ws, 0x84) = ctr(0, 1);
    PTR(B(CT_RQ), 0) = B(CT_HOLD); PTR(B(CT_HOLD), 0x5a8) = ctr(0, 2) ? ctpool(ctr(0, 2)) : 0;
    for (int k = 0; k < 0x65; k++) PTR(B(CT_SHP), 4 * k) = (u8 *)(0x00ac0000 + k * 0x10);
    I32(B(CT_SCR), 4) = ctr(0, 50); I32(B(CT_SCR), 8) = ctr(0, 50); I32(B(CT_SCR), 0xc) = I32(B(CT_SCR), 4) + ctr(100, 640);
    I32(B(CT_SCR), 0x10) = I32(B(CT_SCR), 8) + ctr(100, 480);
    /* globals */
    CTG((void)g; gin[o] = (u8)rng_next());
    #define CGS(a, v) CTG(if ((u32)g == (a)) { *(u32 *)(gin + o) = (u32)(v); })
    #define CGS16(a, v) CTG(if ((u32)g == (a)) { *(u16 *)(gin + o) = (u16)(v); })
    CGS(0x49f97c, B(CT_SCR)); CGS(0x4a2208, B(CT_SHP)); CGS(0x4a3350, ctr(0, 1) ? B(CT_HOLD) : 0); CGS(0x4a3358, ctr(0, 1) ? B(CT_RQ) : 0);
    CGS(0x4a41ac, B(CT_MISN)); CGS(0x4ab3c0, ctr(0, 3) ? ctpool(3) : ctpool(ctr(0, 2))); CGS(0x4b186c, ctr(0, 1));
    CGS(0x4b1860, ctr(-100, 700)); CGS(0x4b1864, ctr(-100, 500)); CGS(0x4b1868, ctr(0, 60));
    CGS(0x4b3548, ctr(0x100, 0x2000)); CGS16(0x4b354c, ctr(100, 640)); CGS16(0x4b354e, ctr(100, 480)); CGS16(0x4b3550, ctr(0, 640)); CGS16(0x4b3552, ctr(0, 480));
    CGS(0x4b35b4, ctr(-0x1000, 0x2000));
    u32 seed = rng_next();
    s32 args[8];
    for (int k = 0; k < 6; k++) args[k] = ctr(-0x80000, 0x80000);
    args[6] = (s32)rng_next(); args[7] = ctr(0, 1) ? 0 : (s32)rng_next();
    for (u32 i = 0; i < sizeof g_ct_ar; i++) save[i] = g_ct_ar[i];
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_ct_ar; i++) g_ct_ar[i] = save[i];
      CTG(*g = gin[o]);
      g_ct_seen = 0; g_ct_k = seed; g_ct_nx = 0; g_ct_ri = 0;
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(defs, ND);
      switch (x) {
        case 0x0045c700: ((void(__thiscall *)(u8 *, u8 *))fn)(ct, B(CT_IFF)); break;
        case 0x0045d840: ((void(__thiscall *)(u8 *, s32, s32, s32, s32, s32, s32, s32, s32))fn)(ct, args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]); break;
        default: ((void(__fastcall *)(u8 *))fn)(ct); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_ct_seen;
      CTG(gout[s][o] = *g);
      for (u32 i = 0; i < sizeof g_ct_ar; i++) mout[s][i] = g_ct_ar[i];
    }
    int d = h[0] != h[1], gd = 0, md = 0;
    CTG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)g);
    for (u32 i = 0; i < sizeof g_ct_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    d |= gd || md;
    if (d && bad < 10) log_fmt("  %s step %d: hash %x/%x global %x mem %x\n", hk->name, it, h[0], h[1], gd, md ? md - 1 : 0);
    bad += d;
  }
  CTG(*g = gsave[o]);
  return bad;
}
const Test ctarget_tests[] = {{"cockpit target", t_ctarget}, {0}};
#else
const Test ctarget_tests[] = {{0}};
#endif
