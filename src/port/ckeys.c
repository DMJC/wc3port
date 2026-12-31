/* The cockpit's VDU key pages: power distribution, damage report paging,
   missile selection and the comm menu, plus the direct comm keys (taunt,
   wingman orders). Ported from the assembly.

   The handler object holds only the cockpit (+0). The cockpit's VDU state
   (+0x14) has one 25-byte record per page, with the page's "shown" flag at
   +9 and its "kept" flag at +0; +0x38 / +0x3c are the cockpit's current
   page and default page. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))

#define Comms_Queue ORIG(0x00431c70, void(__cdecl *)(u8 *, u8 *, s32))
#define rand_ ORIG(0x00491050, s32(__cdecl *)(void))
#define strncpy_ ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define Mission_GetCurrentNavPart ORIG(0x00452c20, u8 *(__fastcall *)(u8 *))
#define PartList_FindByObject ORIG(0x0044f150, u8 *(__thiscall *)(u8 *, u8 *))
#define Mission_GetWingmanSlot ORIG(0x0044f1b0, u8(__thiscall *)(u8 *, u8 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define ObjectList_Contains ORIG(0x00486ac0, s32(__thiscall *)(u8 *, u8 *))
#define CommTarget_GetMenuItem ORIG(0x00433810, s32(__thiscall *)(u8 *, s32))
#define RadioText_Find ORIG(0x00433830, const char *(__cdecl *)(s32))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Sound_Play ORIG(0x00438f60, void(__thiscall *)(u8 *, u32, s32, s32, s32))

#define g_CommVideoOn GLOBAL(0x004a3358, u8 *P32)
#define g_SoundVolume GLOBAL(0x004a3a84, s32)
#define g_OrdersOk GLOBAL(0x004a41a0, u8)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_CommKeyUsed GLOBAL(0x004a41cc, s32)
#define g_Key GLOBAL(0x004a9b80, s32)
#define g_KeyMods GLOBAL(0x004a9b84, u8)
#define g_Sound ((u8 *)0x004a9580)
#define g_FrameTicks GLOBAL(0x004ab280, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_CommItemObj ((u8 *P32 *)0x004b1590)
#define g_CommTarget GLOBAL(0x004b15b8, u8 *P32)
#define g_VduPage GLOBAL(0x004b15bc, u8)
#define g_CommNames ((char *)0x004b15c0)
#define g_CommLevel GLOBAL(0x004b16ec, s32)   /* 0x32: ship list, 0x33: one ship's orders */
#define g_CommCount GLOBAL(0x004b16f0, s32)
#define g_WeaponMode GLOBAL(0x004b16f4, s32)
#define g_CommTitle GLOBAL(0x004b16f8, const char *P32)
#define g_Power ((s32 *P32 *)0x004b1700)          /* indexed by the selection, -1 included */
#define g_CommTimer GLOBAL(0x004b1710, s32)
#define g_PowerSel GLOBAL(0x004b1714, s32)
#define g_DamageCycle GLOBAL(0x004b1718, s32)
#define g_CommItemId ((s32 *)0x004b1720)
#define g_PowerLock ((s32 *)0x004b1748)
#define g_MissileSel GLOBAL(0x004b1758, s32)
#define g_Objects ((u8 *)0x004b2540)
#define KEY(a) GLOBAL(a, u8)

/* 00446b40 */
void CockpitKeys_ctor(void) {
  g_PowerSel = -1;
  g_Power[0] = 0;
  g_PowerLock[0] = 0; g_PowerLock[1] = 0; g_PowerLock[2] = 0; g_PowerLock[3] = 0;
  g_WeaponMode = -1;
  g_MissileSel = 0;
  g_CommCount = 0;
  g_CommTimer = 0;
  g_VduPage = 0xff;
  g_CommLevel = 0x32;
}

/* leave a key page: clear its flag and, unless it is kept, go back to
   the default page (restoring the VDU page, except on the power page's
   step past the last system) */
static void ck_leave(u8 *k, s32 flag, s32 kept, int page) {
  u8 *vs = PTR(PTR(k, 0), 0x14);
  I32(vs, flag) = 0;
  if (I32(vs, kept)) return;
  I32(PTR(k, 0), 0x38) = 0;
  u8 *c = PTR(k, 0);
  I32(PTR(c, 0x14), I32(PTR(c, 0x3c), 0) * 25 + 9) = 1;
  if (page) g_VduPage = U8(PTR(PTR(k, 0), 0x3c), 0);
}

/* 00446c10: select a system (guns / shields / engines / ... ), move power
   to or from it in 15-unit steps spread 5 at a time over the unlocked
   others; shift: all to it / even out, ctrl: lock it */
void __fastcall CockpitKeys_PowerPage(u8 *k) {
  s32 inc = 1;
  if (!g_Power[0]) {
    g_Power[0] = (s32 *)(PTR(PTR(k, 0), 0x58) + 0x14);
    g_Power[1] = (s32 *)(PTR(PTR(k, 0), 0x5c) + 0x48);
    g_Power[2] = (s32 *)(PTR(PTR(k, 0), 0x60) + 0x14);
    g_Power[3] = (s32 *)(PTR(PTR(k, 0), 0x64) + 0x14);
  }
  switch (g_Key) {
    case 1:
      g_PowerSel = -1;
      g_VduPage = 0xff;
      ck_leave(k, 0x9f, 0x96, 1);
      return;
    case 0x19:
      if (KEY(0x4b21d4) || KEY(0x4b21b8)) return;
      if (++g_PowerSel <= 3) return;
      g_PowerSel = -1;
      g_VduPage = 0xff;
      ck_leave(k, 0x9f, 0x96, 0);
      return;
    case 0x1a:
      if (KEY(0x4b21aa) || KEY(0x4b21b6)) {
        for (int i = 0; i < 4; i++) *g_Power[i] = 0x40;
        return;
      }
      inc = 0;
      /* fall through */
    case 0x1b:
      break;
    default:
      return;
  }
  if (KEY(0x4b21aa) || KEY(0x4b21b6)) {
    for (int i = 0; i < 4; i++) *g_Power[i] = g_PowerSel == i ? 0x100 : 0;
    return;
  }
  if (KEY(0x4b219d) || KEY(0x4b21d5)) { g_PowerLock[g_PowerSel] ^= 1; return; }
  int locked = 0;
  for (int i = 0; i < 4; i++) if (g_PowerLock[i]) locked++;
  if (locked > 3) return;
  s32 *p = g_Power[g_PowerSel], old = *p, amt = 0xf;
  *p = inc ? old + 0xf : old - 0xf;
  p = g_Power[g_PowerSel];
  if (*p > 0x100) { amt = 0x100 - old; *p = 0x100; }
  p = g_Power[g_PowerSel];
  if (*p < 0) { amt = old; *p = 0; }
  s32 i = -1, n = 0;
  if (amt <= 0) return;
  do {
    if (n++ >= 0x10) {
      if (inc) *g_Power[g_PowerSel] -= amt;
      else *g_Power[g_PowerSel] += amt;
      return;
    }
    if (g_PowerSel == ++i) i++;
    i %= 4;
    if (g_PowerLock[i]) continue;
    s32 st = amt < 5 ? amt : 5, cur = *g_Power[i];
    *g_Power[i] = inc ? cur - st : cur + st;
    amt -= st;
    s32 v = *g_Power[i];
    if (v > 0x100) { amt += v - 0x100; *g_Power[i] = 0x100; }
    v = *g_Power[i];
    if (v < 0) { amt += -v; *g_Power[i] = 0; }
  } while (amt > 0);
}

/* 00447090: page through the damaged systems (below 100%) */
void __fastcall CockpitKeys_DamagePage(u8 *k) {
  if (g_Key == 1) {
    g_VduPage = 0xff;
    ck_leave(k, 0x86, 0x7d, 1);
    return;
  }
  if (g_Key == 0x20) { g_DamageCycle ^= 1; return; }
  if (g_Key != 0x1b) return;
  u8 *d = PTR(PTR(k, 0), 0x64);
  if (I32(d, 0x44) <= 0 || !g_DamageCycle) return;
  s32 g = I32(d, 0x48), start = I32(d, 0x4c), i = start + 1;
  for (s32 n = 1; n < 5; n++) {
    s32 end = n < 4 ? I32(PTR(k, 0), g * 4 + 0x78) : start;
    for (; i < end; i++) {
      u8 v = U8(PTR(d, g * 4 + 0x18), i);
      if (v && v < 0x64) {
        I32(d, 0x48) = g;
        I32(PTR(PTR(k, 0), 0x64), 0x4c) = i;
        return;
      }
    }
    i = 0;
    g = (g + 1) % 4;
    if (!g) g = 1;
  }
}

static u8 *ck_rail(u8 *k) { return PTR(PTR(PTR(k, 0), 0x5c), 0x18) + g_MissileSel * 0x30; }

/* 004471c0: arm / step through the missile rails */
void __fastcall CockpitKeys_WeaponsPage(u8 *k) {
  s32 n;
  switch (g_Key) {
    case 1:
      g_VduPage = 0xff;
      ck_leave(k, 0x54, 0x4b, 1);
      return;
    case 0x11: g_WeaponMode = -1; return;
    case 0x1a:
      if (g_WeaponMode != 1) return;
      if (I32(ck_rail(k), 0x10)) U8(ck_rail(k), 0x20) ^= 1;
      return;
    case 0x1b:
      if (g_WeaponMode != 1) return;
      n = I32(PTR(PTR(PTR(k, 0), 0x5c), 8), 8);
      for (s32 i = 0; i < n; i++) {
        g_MissileSel = (g_MissileSel + 1) % n;
        if (I32(ck_rail(k), 0x10)) return;
      }
      return;
    case 0x22: g_WeaponMode = 0; return;
    case 0x32:
      n = I32(PTR(PTR(PTR(k, 0), 0x5c), 8), 8);
      g_WeaponMode = 1;
      U8(ck_rail(k), 0x20) = 0;
      for (s32 i = 0; i < n; i++) {
        g_MissileSel = (g_MissileSel + 1) % n;
        if (I32(ck_rail(k), 0x10)) { U8(ck_rail(k), 0x20) = 1; return; }
      }
      return;
  }
}

/* 004473c0: the direct comm keys (with alt / shift): taunt the target,
   order the wingman */
void __fastcall CommKeys_Handle(u8 *k) {
  if (!(g_KeyMods & 3)) return;
  u8 *e = PTR(PTR(PTR(k, 0), 0x50), 0x94) + 0xc;
  g_CommKeyUsed = 1;
  u8 *part = Mission_GetCurrentNavPart(g_Mission), *wing = 0;
  if (part && !(U8(part, 0x50) & 4)) wing = PTR(part, 0x76);
  s32 msg;
  switch (g_Key) {
    case 0x14: {
      u8 *t = PTR(PTR(PTR(k, 0), 0x5c), 0x68);
      if (!t || I32(t, 0x70) != -1 || (U8(t, 0x1c) & 0x7f) != 0x5e || I32(t, 0xd0) != (s32)0xbeef0002) return;
      s32 n = I32(e, 0x5d0);
      if (!n) return;
      msg = rand_() % n + 0x6e;
      if (U8(e, 0x68)) Comms_Queue(e, t, msg);
      return;
    }
    case 0x1e: msg = 0x69; break;
    case 0x20: msg = 0x64; break;
    case 0x21: msg = 0x68; break;
    case 0x23: msg = 0x6b; break;
    case 0x30: msg = 0x67; break;
    default: return;
  }
  if (wing && U8(e, 0x68)) Comms_Queue(e, wing, msg);
}

/* 00447a20: whether a ship's comm menu offers an order */
u8 __thiscall CommMenu_IsItemEnabled(u8 *k, u8 *ct, s32 id) {
  switch (id) {
    case 0x66: {
      u8 *p = g_Player, *o = PTR(g_CommTarget, 0x5a8);
      s32 v0 = I32(p, 0x28) - I32(o, 0x28), v1 = I32(p, 0x2c) - I32(o, 0x2c), v2 = I32(p, 0x30) - I32(o, 0x30);
      return (s32)((u32)Vec3_ApproxLength(v0, v1, v2) & 0xffffff00u) < 0x271000;
    }
    case 0x67: return U8(PTR(PTR(ct, 0x5a8), 0x94), 0x711) != 0;
    case 0x68: {
      u8 *o = PTR(ct, 0x5a8);
      if (U8(PTR(o, 0x94), 0x711)) return 0;
      return Mission_GetWingmanSlot(g_Mission + 0x3b, o) != 0;
    }
    case 0x69: return PTR(PTR(PTR(k, 0), 0x5c), 0x68) != 0;
    case 0x6c: return U8(PTR(PTR(ct, 0x5a8), 0x94), 0x712) == 0;
    case 0x6d: return U8(PTR(PTR(ct, 0x5a8), 0x94), 0x712) != 0;
    case 0x7f: case 0x80: return g_OrdersOk != 0;
  }
  return 1;
}

static void ck_add(const char *name, s32 id, u8 *obj) {
  strncpy_(g_CommNames + g_CommCount * 0x1e, name, 0x1d);
  s32 n = g_CommCount++;
  g_CommNames[n * 0x1e + 0x1d] = 0;
  g_CommItemObj[n] = obj;
  g_CommItemId[n] = id;
}

/* 00447550: the comm page: pick a ship, then one of its orders; the
   lists are rebuilt every 0x40 ticks */
void __fastcall CommMenu_Handle(u8 *k) {
  u8 *c = PTR(k, 0), *tgt = PTR(PTR(c, 0x5c), 0x68);
  if (g_VduPage == 4) {
    s32 key = g_Key;
    if (key == 1) {
      if (g_CommVideoOn) goto list;
      if (g_CommLevel == 0x32) {
        g_VduPage = 0xff;
        u8 *vs = PTR(PTR(k, 0), 0x14);
        I32(vs, 0x6d) = 0;
        if (I32(vs, 0x64)) return;
        I32(PTR(k, 0), 0x38) = 0;
        u8 *cc = PTR(k, 0);
        I32(PTR(cc, 0x14), I32(PTR(cc, 0x3c), 0) * 25 + 9) = 1;
        g_VduPage = U8(PTR(PTR(k, 0), 0x3c), 0);
        return;
      }
      g_CommLevel = 0x32;
      g_CommTimer = 0;
    } else if (key >= 2 && key <= 0xb) {
      if (KEY(0x4b21d4) || KEY(0x4b21b8)) goto list;
      s32 i = key - 2;
      if (i >= g_CommCount) goto list;
      if (g_CommLevel == 0x32) {
        g_CommLevel = g_CommItemId[i];
        g_CommTarget = g_CommItemObj[i];
        g_CommTimer = 0;
      } else if (g_CommLevel == 0x33) {
        u8 *e = PTR(PTR(c, 0x50), 0x94) + 0xc;
        s32 msg = g_CommItemId[i];
        if (msg >= 0x6e && msg <= 0x7e && I32(e, 0x5d0)) msg = rand_() % I32(e, 0x5d0) + 0x6e;
        u8 *to = PTR(g_CommTarget, 0x5a8);
        if (U8(e, 0x68)) Comms_Queue(e, to, msg);
        g_CommLevel = 0x32;
        g_CommCount = 0;
        g_CommTimer = 0;
      }
      Sound_Play(g_Sound, 0xdeaf0001, 0x8000, g_SoundVolume, 0);
    } else if (key == 0x2e) {
      if (KEY(0x4b21d4) || KEY(0x4b21b8) || g_CommLevel == 0x32) goto list;
      g_CommLevel = 0x32;
      g_CommTimer = 0;
    }
  }
list:
  if (g_CommTimer > 0) goto tick;
  g_CommTimer = 0x40;
  if (g_CommCount == -1) { g_CommCount = 0; return; }
  g_CommCount = 0;
  if (g_CommLevel != 0x33) {
    /* the ships that can be called: wingmen in the mission (and the target) */
    g_CommTitle = (const char *)0x004a3f8c;
    u8 *P32 it = 0;
    for (;;) {
      if (it && PTR(it, 0x10)) it = PTR(it, 0x10);
      else if (!ObjectList_Next(g_Objects, &it)) break;
      if (!VT(it, 0xc, s32(__fastcall *)(u8 *))(it)) continue;
      u8 *ct = 0;
      if (I32(it, 0x70) == -1 && tgt != it) continue;
      if (VT(it, 0x1c, s32(__fastcall *)(u8 *))(it) == 0x28 && g_Player != it) {
        u8 *p = PartList_FindByObject(g_Mission + 0x3b, it);
        if (p && !(U8(p, 0x50) & 4)) ct = PTR(it, 0x94) + 0xc;
      }
      if (!ct || !I32(ct, 0x5cc)) continue;
      ck_add((const char *)ct + 0x5bb, 0x33, ct);
    }
    if (!g_CommCount) { g_CommCount = -1; g_CommTimer = 0x40; }
  } else {
    /* the chosen ship's orders */
    u8 *p = PartList_FindByObject(g_Mission + 0x3b, PTR(g_CommTarget, 0x5a8));
    if (!ObjectList_Contains(g_Objects, PTR(g_CommTarget, 0x5a8)) || (p && (U8(p, 0x50) & 4))) {
      g_CommLevel = 0x32;
      g_CommTimer = 0;
      g_CommCount = 0;
    } else {
      g_CommTitle = (const char *)g_CommTarget + 0x5bb;
      for (s32 i = 0; I32(g_CommTarget, 0x5cc) > i; i++) {
        s32 id = CommTarget_GetMenuItem(g_CommTarget, i);
        u8 ok = CommMenu_IsItemEnabled(k, g_CommTarget, id);
        if (id == -1 || !ok) continue;
        u8 *ct = g_CommTarget;
        ck_add(RadioText_Find(id), id, ct);
      }
    }
  }
tick:
  g_CommTimer -= g_FrameTicks;
}

/* 00446ba0 */
void __fastcall CockpitKeys_Dispatch(u8 *k) {
  CommKeys_Handle(k);
  switch (g_VduPage) {
    case 3: CockpitKeys_WeaponsPage(k); return;
    case 4: if (I32(PTR(PTR(k, 0), 0x14), 0x71)) CommMenu_Handle(k); return;
    case 5: CockpitKeys_DamagePage(k); return;
    case 6: CockpitKeys_PowerPage(k); return;
  }
}

const Hook ckeys_hooks[] = {
  {0x00446b40, (void *)CockpitKeys_ctor, "CockpitKeys_ctor"}, {0x00446ba0, (void *)CockpitKeys_Dispatch, "CockpitKeys_Dispatch"},
  {0x00446c10, (void *)CockpitKeys_PowerPage, "CockpitKeys_PowerPage"}, {0x00447090, (void *)CockpitKeys_DamagePage, "CockpitKeys_DamagePage"},
  {0x004471c0, (void *)CockpitKeys_WeaponsPage, "CockpitKeys_WeaponsPage"}, {0x004473c0, (void *)CommKeys_Handle, "CommKeys_Handle"},
  {0x00447550, (void *)CommMenu_Handle, "CommMenu_Handle"}, {0x00447a20, (void *)CommMenu_IsItemEnabled, "CommMenu_IsItemEnabled"},
  {0, 0, 0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: the key handlers over a fake cockpit (VDU state, systems,
   rails, damage groups), a pool of ships each with its comm block, and
   the key / menu globals */
static u8 g_ck2_ar[0x2c00];
enum { K_K = 0, K_C = 0x10, K_VS = 0xa0, K_IDX = 0x160, K_SYS = 0x170 /* 4 x 0x60 */, K_W = 0x2f0, K_RAIL = 0x300 /* 6 x 0x30 */,
  K_DG = 0x420 /* 4 x 0x20 bytes */, K_PART = 0x4a0, K_TXT = 0x500, K_POOL = 0x540 /* 4 x 0xe0 */, K_E = 0x8c0 /* 4 x 0x720 */ };
static void *g_ck2_vt[8];
static u32 g_ck2_k, g_ck2_n, g_ck2_nx;
static u32 k2h(u32 k) { u32 x = g_ck2_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 k2s(s32 lo, s32 hi) { return lo + (s32)(k2h(g_ck2_n++) % (u32)(hi - lo + 1)); }
static s32 k2r(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static u8 *k2pool(int i) { return g_ck2_ar + K_POOL + 0xe0 * i; }
static s32 k2_rand(u32 ecx, const u32 *a) { return k2s(0, 0x7fff); }
static s32 k2_strncpy(u32 ecx, const u32 *a) { char *d = (char *)a[0]; const char *s = (const char *)a[1]; u32 i = 0;
  for (; i < a[2] && s[i]; i++) d[i] = s[i];
  for (; i < a[2]; i++) d[i] = 0;
  return (s32)a[0]; }
static s32 k2_part(u32 ecx, const u32 *a) { return k2s(0, 2) ? (s32)(g_ck2_ar + K_PART + 0x20 * k2s(0, 2)) : 0; }
static s32 k2_bit(u32 ecx, const u32 *a) { return k2s(0, 1); }
static s32 k2_next(u32 ecx, const u32 *a) {
  if (g_ck2_nx++ >= 2 || !k2s(0, 4)) return 0;
  *(u8 *P32 *)a[0] = k2pool(k2s(0, 3));
  return 1;
}
static s32 k2_item(u32 ecx, const u32 *a) { static const s32 ids[] = {-1, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x6c, 0x6d, 0x6e, 0x75, 0x7f, 0x80};
  return ids[k2s(0, 11)]; }
static s32 k2_text(u32 ecx, const u32 *a) { return (s32)(g_ck2_ar + K_TXT + 0x10 * k2s(0, 3)); }
static s32 k2_len(u32 ecx, const u32 *a) { return (s32)((a[0] ^ a[1] * 3 ^ a[2] * 5) & 0x3fffff); }
static s32 k2_valid(u32 ecx, const u32 *a) { return I32(ecx, 0xd8); }
static s32 k2_class(u32 ecx, const u32 *a) { return I32(ecx, 0xdc); }
static int t_ckeys(void) {
  static TraceDef defs[] = {
    {0x431c70, 3, 0, 1}, {0x491050, 0, 0, 1, 0, 0, k2_rand}, {0x490b20, 3, 0, 1, 0, 0, k2_strncpy}, {0x452c20, 0, 1, 0, 0, 0, k2_part},
    {0x44f150, 1, 1, 0, 0, 0, k2_part}, {0x44f1b0, 1, 1, 0, 0, 0, k2_bit}, {0x486a40, 1, 1, 0, 0, 0, k2_next}, {0x486ac0, 1, 1, 0, 0, 0, k2_bit},
    {0x433810, 1, 1, 0, 0, 0, k2_item}, {0x433830, 1, 0, 1, 0, 0, k2_text}, {0x46f320, 3, 0, 1, 0, 0, k2_len}, {0x438f60, 4, 1, 0},
    {0, 0, 1, 0, 0, 0, k2_valid}, {0, 0, 1, 0, 0, 0, k2_class},   /* 12 / 13: object vt +0xc / +0x1c */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static const u32 rg[][2] = {{0x4a3358, 4}, {0x4a3a84, 4}, {0x4a41a0, 1}, {0x4a41ac, 4}, {0x4a41cc, 4}, {0x4a9b80, 8}, {0x4ab280, 4},
    {0x4ab3c0, 4}, {0x4b1590, 0x1cc}, {0x4b2190, 0x50}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 0x24 + 0x1cc + 0x50 };
  static u8 save[sizeof g_ck2_ar], mout[2][sizeof g_ck2_ar], gsave[NG], gin[NG], gout[2][NG];
  #define KG(body) { u32 o = 0; for (u32 kr_ = 0; kr_ < NR; kr_++) for (u32 ki_ = 0; ki_ < rg[kr_][1]; ki_++, o++) { u8 *g = (u8 *)rg[kr_][0] + ki_; body; } }
  #define KB(o) (g_ck2_ar + (o))
  #define KS(a, v) KG(if ((u32)g == (a)) { *(u32 *)(gin + o) = (u32)(v); })
  #define KS8(a, v) KG(if ((u32)g == (a)) { gin[o] = (u8)(v); })
  KG(gsave[o] = *g);
  int bad = 0;
  enum { NH = sizeof ckeys_hooks / sizeof ckeys_hooks[0] - 1 };
  static const s32 keys[] = {1, 2, 3, 5, 0xb, 0xc, 0x11, 0x14, 0x19, 0x1a, 0x1b, 0x1e, 0x20, 0x21, 0x22, 0x23, 0x2e, 0x30, 0x32, 0x40};
  for (int it = 0; it < 16000; it++) {
    const Hook *hk = &ckeys_hooks[it % NH];
    u32 x = hk->addr, h[2];
    rng_fill(g_ck2_ar, sizeof g_ck2_ar);
    g_ck2_vt[3] = g_trace_thunks[12]; g_ck2_vt[7] = g_trace_thunks[13];
    u8 *k = KB(K_K), *c = KB(K_C), *vs = KB(K_VS);
    PTR(k, 0) = c; PTR(c, 0x14) = vs; PTR(c, 0x3c) = KB(K_IDX); I32(KB(K_IDX), 0) = k2r(0, 6);
    I32(vs, 0x96) = k2r(0, 1) ? 0 : 1; I32(vs, 0x7d) = k2r(0, 1) ? 0 : 1; I32(vs, 0x4b) = k2r(0, 1) ? 0 : 1; I32(vs, 0x64) = k2r(0, 1) ? 0 : 1;
    I32(vs, 0x71) = k2r(0, 3);
    for (int i = 0; i < 4; i++) { PTR(c, 0x58 + 4 * i) = KB(K_SYS + 0x60 * i); I32(KB(K_SYS + 0x60 * i), 0x14) = k2r(-0x20, 0x120); }
    PTR(c, 0x5c) = KB(K_SYS + 0x60); I32(KB(K_SYS + 0x60), 0x48) = k2r(-0x20, 0x120);
    u8 *ws = KB(K_SYS + 0x60), *d = KB(K_SYS + 0x60 * 3);
    PTR(ws, 8) = KB(K_W); I32(KB(K_W), 8) = k2r(-1, 6); PTR(ws, 0x18) = KB(K_RAIL);
    for (int i = 0; i < 6; i++) { I32(KB(K_RAIL + 0x30 * i), 0x10) = k2r(0, 1) ? 0 : k2r(1, 9); }
    PTR(ws, 0x68) = k2r(0, 2) ? k2pool(k2r(0, 3)) : 0;
    I32(d, 0x44) = k2r(-1, 5); I32(d, 0x48) = k2r(0, 3); I32(d, 0x4c) = k2r(-1, 0x18);
    for (int i = 0; i < 4; i++) {
      PTR(d, 0x18 + 4 * i) = KB(K_DG + 0x20 * i); I32(c, 0x78 + 4 * i) = k2r(0, 0x20);
      for (int j = 0; j < 0x20; j++) U8(KB(K_DG + 0x20 * i), j) = (u8)(k2r(0, 2) ? 0x64 + k2r(0, 3) : k2r(0, 0x63));
    }
    PTR(c, 0x50) = k2pool(0);
    for (int i = 0; i < 4; i++) {
      u8 *o = k2pool(i), *e = KB(K_E + 0x720 * i);
      PTR(o, 0) = (u8 *)g_ck2_vt; PTR(o, 0x10) = i < 3 && k2r(0, 1) ? k2pool(i + 1) : 0; U8(o, 0x1c) = (u8)(k2r(0, 2) ? 0x5e : 0x13);
      for (int j = 0; j < 3; j++) I32(o, 0x28 + 4 * j) = k2r(-0x400000, 0x400000);
      I32(o, 0x70) = k2r(-2, 1); PTR(o, 0x94) = e; I32(o, 0xd0) = k2r(0, 1) ? (s32)0xbeef0002 : 7;
      I32(o, 0xd8) = k2r(0, 4); I32(o, 0xdc) = k2r(0, 2) ? 0x28 : 0x32;
      I32(e, 0xc + 0x5d0) = k2r(0, 2) ? k2r(1, 5) : 0; U8(e, 0xc + 0x68) = (u8)k2r(0, 1); I32(e, 0xc + 0x5cc) = k2r(-1, 8);
      U8(e, 0xc + 0x5bb + k2r(0, 0x20)) = 0; PTR(e, 0xc + 0x5a8) = k2pool(k2r(0, 3)); U8(e, 0x711) = (u8)k2r(0, 1); U8(e, 0x712) = (u8)k2r(0, 1);
    }
    for (int i = 0; i < 3; i++) { U8(KB(K_PART + 0x20 * i), 0x50) = (u8)k2r(0, 7); PTR(KB(K_PART + 0x20 * i), 0x76) = k2r(0, 2) ? k2pool(k2r(0, 3)) : 0; }
    for (int i = 0; i < 4; i++) U8(KB(K_TXT + 0x10 * i), k2r(0, 0xf)) = 0;
    KG((void)g; gin[o] = (u8)rng_next());
    KS(0x4a3358, k2r(0, 3) ? 0 : (u32)KB(K_TXT)); KS(0x4a3a84, k2r(0, 127)); KS8(0x4a41a0, k2r(0, 1)); KS(0x4a41ac, KB(K_PART + 0x60));
    KS(0x4a9b80, keys[k2r(0, sizeof keys / 4 - 1)]); KS8(0x4a9b84, k2r(0, 7)); KS(0x4ab280, k2r(0, 0x30)); KS(0x4ab3c0, k2pool(k2r(0, 3)));
    s32 cnt = k2r(-1, 10), lvl = k2r(0, 3) ? 0x32 + k2r(0, 1) : k2r(0x60, 0x70);
    for (int i = 0; i < 10; i++) { KS(0x4b1590 + 4 * i, KB(K_E + 0x720 * k2r(0, 3) + 0xc)); KS(0x4b1720 + 4 * i, k2r(0, 1) ? 0x33 : k2r(0x64, 0x80)); }
    KS(0x4b15b8, KB(K_E + 0x720 * k2r(0, 3) + 0xc)); KS8(0x4b15bc, k2r(0, 3) ? k2r(3, 6) : 0xff); KS(0x4b16ec, lvl); KS(0x4b16f0, cnt);
    KS(0x4b16f4, k2r(-1, 1)); KS(0x4b1710, k2r(-8, 8));
    s32 sel = k2r(-1, 3);
    KS(0x4b1714, sel); KS(0x4b1718, k2r(0, 1)); KS(0x4b1758, k2r(0, 5));
    for (int i = 0; i < 4; i++) KS(0x4b1748 + 4 * i, !k2r(0, 3));
    if (k2r(0, 2)) { for (int i = -1; i < 4; i++) KS(0x4b1700 + 4 * i, KB(K_SYS + 0x60 * (i < 0 ? 1 : i) + (i == 1 ? 0x48 : 0x14))); }
    else { KS(0x4b1700, 0); KS(0x4b16fc, KB(K_SYS + 0x14)); }
    for (u32 a = 0x4b219d; a <= 0x4b21d5; a++) KS8(a, !k2r(0, 3));
    u32 seed = rng_next();
    s32 ia = k2r(-1, 0x82);
    u8 *ict = KB(K_E + 0x720 * k2r(0, 3) + 0xc);
    for (u32 i = 0; i < sizeof g_ck2_ar; i++) save[i] = g_ck2_ar[i];
    u32 ret[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_ck2_ar; i++) g_ck2_ar[i] = save[i];
      KG(*g = gin[o]);
      g_ck2_k = seed; g_ck2_n = 0; g_ck2_nx = 0;
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(defs, ND);
      if (x == 0x00446b40) ((void(__fastcall *)(u8 *))fn)(k);
      else if (x == 0x00447a20) ret[s] = ((u8(__thiscall *)(u8 *, u8 *, s32))fn)(k, ict, ia);
      else ((void(__fastcall *)(u8 *))fn)(k);
      trace_end();
      h[s] = trace_hash();
      KG(gout[s][o] = *g);
      for (u32 i = 0; i < sizeof g_ck2_ar; i++) mout[s][i] = g_ck2_ar[i];
    }
    int dd = h[0] != h[1] || ret[0] != ret[1], gd = 0, md = 0;
    KG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)g);
    for (u32 i = 0; i < sizeof g_ck2_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    dd |= gd || md;
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x global %x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], gd, md ? md - 1 : 0);
    bad += dd;
  }
  KG(*g = gsave[o]);
  return bad;
}
const Test ckeys_tests[] = {{"cockpit keys", t_ckeys}, {0}};
#else
const Test ckeys_tests[] = {{0}};
#endif
