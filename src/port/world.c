/* The space world: WRLD form loading (palette, render settings, lights,
   sky, terrain, dust, asteroid fields, stars, cameras, collision list),
   unloading, the per-frame update, the collision pass and the frame
   timer (which also toggles the automatic detail flag). Ported from the
   assembly.

   WRLD chunks: PALQ (long colour index, 8-char plaque name), INFO (long
   render-list size, short vertex-cache size, short render-list depth,
   long raster arena size), HORZ (two longs), DOTS / BACK (a byte each),
   WTCH (short watch-list size), PALT, LGHT, SKYS, TERA, SCAL (long world
   scale), DUST, ASTR (long count, then that many fields), STAR, cameras.
   With the second argument set World_Load reports progress on screen. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define alldiv ORIG(0x00490890, s64(__stdcall *)(s64, s64))
#define allmul ORIG(0x00490940, s64(__stdcall *)(s64, s64))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *))
#define FatalErrorResource ORIG(0x004703b0, void(__cdecl *)(s32))
#define FixedMul ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FixedDiv ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define IffFile_ctor ORIG(0x004834e0, void(__fastcall *)(u8 *))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_ExitForm ORIG(0x00483950, void(__fastcall *)(u8 *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Close ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define File_ReadByte ORIG(0x00483e30, u8(__fastcall *)(u8 *))
#define File_ReadShort ORIG(0x00483e50, u32(__fastcall *)(u8 *))   /* u16 in ax */
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define Name8_Read ORIG(0x00489900, void(__thiscall *)(char *, u8 *))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define Palette_Load ORIG(0x004893a0, void(__thiscall *)(u8 *, const char *))
#define Palette_Free ORIG(0x00489490, void(__fastcall *)(u8 *))
#define Palette_ApplyToScreen ORIG(0x00488c60, void(__fastcall *)(u8 *))
#define Plaque_Load ORIG(0x00458f30, void(__thiscall *)(u8 *, const char *))
#define FontRef_Get ORIG(0x00459250, s32(__fastcall *)(u8 *))
#define HudPlaque_Free ORIG(0x00459220, void(__fastcall *)(u8 *))
#define HudMessage_Update ORIG(0x004594b0, void(__fastcall *)(u8 *))
#define RasterArena_Init ORIG(0x00470130, void(__cdecl *)(s32))
#define RenderList_Init ORIG(0x0046ff10, void(__thiscall *)(u8 *, s32, s32, s32))
#define RenderList_Free ORIG(0x00470010, void(__fastcall *)(u8 *))
#define PolyPool_Free ORIG(0x00470150, void(__cdecl *)(void))
#define VertexCache_Init ORIG(0x00488a60, void(__thiscall *)(u8 *, s32))
#define VertexCache_Free ORIG(0x00488ae0, void(__fastcall *)(u8 *))
#define WatchList_Init ORIG(0x0048c9e0, void(__thiscall *)(u8 *, s32))
#define WatchList_Free ORIG(0x0048ca00, void(__fastcall *)(u8 *))
#define Lights_SetAmbient ORIG(0x004886d0, void(__thiscall *)(u8 *, s32))
#define Lights_SetBrightness ORIG(0x004886a0, void(__thiscall *)(u8 *, s32))
#define Lights_Add ORIG(0x00488760, void(__thiscall *)(u8 *, s32, s32, s32, s32, u32))
#define Lights_DeleteAll ORIG(0x00488660, void(__fastcall *)(u8 *))
#define Fixed_FromInt ORIG(0x0040fc60, s32 *(__thiscall *)(s32 *, s32))
#define World_ReadSky ORIG(0x004208c0, void(__cdecl *)(u8 *))
#define World_ReadTerrain ORIG(0x00420670, void(__cdecl *)(u8 *))
#define World_ReadPalette_ ORIG(0x004205f0, void(__cdecl *)(u8 *))
#define World_ReadLights_ ORIG(0x004207b0, void(__cdecl *)(u8 *))
#define World_LoadCameras_ ORIG(0x00420910, s32(__cdecl *)(u8 *))
#define World_Load_ ORIG(0x0041fad0, void(__cdecl *)(u8 *, u8))
#define World_ProcessCollisions_ ORIG(0x0041f5d0, void(__cdecl *)(void))
#define Timer_QueryPerfCounter_ ORIG(0x0041f520, u64(__cdecl *)(void))
#define World_PreloadPaletteChunk_ ORIG(0x0041faa0, void(__cdecl *)(u8 *))
#define SpaceDust_Load ORIG(0x00405f40, u8 *(__thiscall *)(u8 *, u8 *))
#define AsteroidField_Load ORIG(0x00457320, u8 *(__thiscall *)(u8 *, u8 *))
#define StarField_Load ORIG(0x00418a00, u8 *(__thiscall *)(u8 *, u8 *))
#define ObjectList_Init ORIG(0x00486760, void(__fastcall *)(u8 *))
#define ObjectList_Add ORIG(0x004867b0, u32(__thiscall *)(u8 *, u8 *))
#define ObjectList_RemoveObject ORIG(0x004869a0, void(__thiscall *)(u8 *, u8 *))
#define ObjectList_Clear ORIG(0x00486930, void(__fastcall *)(u8 *))
#define ObjectList_UpdateAll ORIG(0x00486b00, void(__fastcall *)(u8 *))
#define TypeRegistry_Clear ORIG(0x004560c0, void(__fastcall *)(u8 *))
#define CameraManager_DeleteAll ORIG(0x0048cc90, void(__fastcall *)(u8 *))
#define CameraManager_LoadCameras ORIG(0x0045adf0, s32(__thiscall *)(u8 *, u8 *))
#define CameraManager_RenderActive ORIG(0x0048ce80, void(__fastcall *)(u8 *))
#define CameraManager_HandleViewKeys ORIG(0x0045a470, u8(__fastcall *)(u8 *))
#define Input_PollFrame ORIG(0x0040f740, u8(__fastcall *)(u8 *))
#define Comms_Tick ORIG(0x00431ba0, void(__cdecl *)(void))
#define SoundBank_Play ORIG(0x00438f60, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define Font_DrawString ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, s32, const char *, u8 *))
#define CollisionList_ctor ORIG(0x00448810, u8 *(__fastcall *)(u8 *))
#define CollisionList_Clear ORIG(0x00448860, void(__fastcall *)(u8 *))
#define CollisionList_AllocGrid ORIG(0x00448880, void(__fastcall *)(u8 *))
#define CollisionList_Free ORIG(0x004488c0, void(__fastcall *)(u8 *))
#define CollisionList_AddTerrainPairs ORIG(0x00448af0, void(__fastcall *)(u8 *))
#define CollisionList_BroadPhase ORIG(0x00448aa0, void(__fastcall *)(u8 *))
#define CollisionList_Process ORIG(0x00448c00, void(__fastcall *)(u8 *))

#define g_ObjectList ((u8 *)0x004b2540)
#define g_TypeRegistry ((u8 *)0x004ab360)
#define g_CameraManager ((u8 *)0x004b1830)
#define g_Palette ((u8 *)0x004b3648)
#define g_Lights ((u8 *)0x004b35c0)
#define g_VertexCache ((u8 *)0x004b35e0)
#define g_WatchList ((u8 *)0x004b3958)
#define g_Hud ((u8 *)0x004ab128)
#define g_Input ((u8 *)0x004a9578)
#define g_SoundBank ((u8 *)0x004a9580)
#define g_RenderList GLOBAL(0x004a5a48, u8 *P32)
#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
typedef void(__cdecl *FlipFn)(u8 *, s32, s32, s32, s32);
typedef s32(__stdcall *QpcFn)(void *);
#define g_ScreenFlip NAT(GLOBAL(0x0049f9bc, FlipFn P32))
#define g_UseCdPaths GLOBAL(0x0049f708, u8)
#define g_WorldName ((char *)0x004ab218)
#define g_InFlight GLOBAL(0x004a57d8, u8)
#define g_LoadText ((char *)0x004ab230)
#define g_LoadX GLOBAL(0x004a273c, s32)
#define g_LoadY GLOBAL(0x004a2740, s32)
#define g_LoadColour GLOBAL(0x004a2714, s32)
#define g_ColourTable GLOBAL(0x004a95d0, s32 *P32)
#define g_VertexCacheSize GLOBAL(0x004a2728, s32)
#define g_WorldLoaded GLOBAL(0x004a26dc, u8)
#define g_PalettePreloaded GLOBAL(0x004a26fc, u8)
#define g_Terrain GLOBAL(0x004a2708, u8 *P32)
#define g_Sky GLOBAL(0x004a270c, u8 *P32)
#define g_StarField GLOBAL(0x004a2710, u8 *P32)
#define g_CollList GLOBAL(0x004a2704, u8 *P32)
#define g_WorldScale GLOBAL(0x004ab124, s32)
#define g_WorldScaleInv GLOBAL(0x004ab200, s32)
#define g_HorizonDist GLOBAL(0x004ab120, s32)
#define g_FrameCount GLOBAL(0x004a26f0, s32)
#define g_PerfNow GLOBAL(0x004ab210, u64)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_AutoDetail GLOBAL(0x0049f6f8, u8)
#define g_AutoDetailOn GLOBAL(0x004a2700, u8)
#define g_DetailLocked GLOBAL(0x004a3524, u8)
#define g_DetailTimer GLOBAL(0x004ab224, s32)
#define g_FirstFrameDone GLOBAL(0x004a26e0, u8)
#define g_FrameLimit GLOBAL(0x004a2738, u8)
#define g_MinFrameTicks GLOBAL(0x004a9a78, s64)
#define g_MaxFrameTicks GLOBAL(0x004a9760, s64)
#define g_TicksPerSec GLOBAL(0x004a9768, s64)
#define g_LastTick GLOBAL(0x004a2750, s64)
#define g_Elapsed GLOBAL(0x004a26e8, s64)
#define g_FrameRate100 GLOBAL(0x004a26d8, s32)
#define S_DOTDIR ((const char *)0x004a0df8)
#define S_EXT ((const char *)0x0049fb18)

static void chunk_skip(u8 *iff) { I32(iff, 0x60) = ((I32(iff, 0x90) + 1) & ~1) + I32(iff, 0x94) + 8; }

/* 0041f510: static initialiser */
void __cdecl Horizon_StaticInit(void) { g_HorizonDist = 0xfa000; }

/* 0041fac0: static (palette to screen at exit) */
void __cdecl Palette_StaticApply(void) { Palette_ApplyToScreen(g_Palette); }

/* 0041f520 */
u64 __cdecl Timer_QueryPerfCounter(void) {
  if (!NAT(GLOBAL(0x004b5348, QpcFn P32))((void *)0x004ab210)) FatalErrorResource(2);
  return g_PerfNow;
}

/* 0041f5d0: collision pass, with timings (64-bit counter deltas) */
void __cdecl World_ProcessCollisions(void) {
  u64 t0 = Timer_QueryPerfCounter_();
  GLOBAL(0x004a41d4, u8) = 0;
  CollisionList_Clear(g_CollList);
  GLOBAL(0x004a26c0, u64) = g_PerfNow;
  if (g_Terrain && g_FrameCount > 3) CollisionList_AddTerrainPairs(g_CollList);
  CollisionList_BroadPhase(g_CollList);
  GLOBAL(0x004a26c8, u64) = g_PerfNow;
  CollisionList_Process(g_CollList);
  GLOBAL(0x004a2730, u64) = g_PerfNow - t0;
  GLOBAL(0x004a26d0, u64) = g_PerfNow - GLOBAL(0x004a26c8, u64);
  GLOBAL(0x004a26c8, u64) -= GLOBAL(0x004a26c0, u64);
  GLOBAL(0x004a26c0, u64) -= t0;
}

/* 0041f550: input, objects, collisions (after the first frame), view
   keys, HUD messages, comms; returns the view keys' result */
u8 __cdecl Flight_UpdateWorld(void) {
  u8 r = 0;
  if (!Input_PollFrame(g_Input)) return 0;
  if (GLOBAL(0x004a9b80, s32) == 0x26 && (GLOBAL(0x004b21d4, u8) || GLOBAL(0x004b21b8, u8))) g_AutoDetailOn = g_AutoDetailOn == 0;
  ObjectList_UpdateAll(g_ObjectList);
  if (g_FrameCount > 0) World_ProcessCollisions_();
  g_FrameCount++;
  if (CameraManager_HandleViewKeys(g_CameraManager)) r = 1;
  HudMessage_Update(g_Hud);
  Comms_Tick();
  return r;
}

/* 0041f6c0: render, then the frame time (waiting out the frame limit,
   clamped to the maximum); with automatic detail on, a slow frame rate
   for long enough turns detail down and a fast one turns it back up */
void __cdecl Flight_RenderAndTime(void) {
  GLOBAL(0x004ab208, u8) = 0;
  CameraManager_RenderActive(g_CameraManager);
  if (!g_FirstFrameDone) { g_FirstFrameDone = 1; return; }
  if (!g_FrameLimit) g_Elapsed = g_MinFrameTicks;
  else {
    do g_Elapsed = (s64)Timer_QueryPerfCounter_() - g_LastTick;
    while (g_MinFrameTicks > g_Elapsed);
    if (g_MaxFrameTicks < g_Elapsed) g_Elapsed = g_MaxFrameTicks;
  }
  g_FrameRate100 = (s32)alldiv(allmul(GLOBAL(0x004ab660, s64) - GLOBAL(0x004ab640, s64), 100), g_Elapsed);
  g_LastTick = (s64)g_PerfNow;
  s32 r = (s32)alldiv(g_TicksPerSec, g_Elapsed) << 8;
  GLOBAL(0x004ab228, s32) = r;
  g_FrameTime = 0x10000 / r;
  u8 dl = g_AutoDetail, bl, cl;
  if (!dl) {
    bl = g_AutoDetailOn; cl = g_DetailLocked;
    if (bl && !cl) {
      if (r < 0xc00 && g_Elapsed != 0 && g_FrameRate100 >= 0x28) g_DetailTimer += g_FrameTime;
      else g_DetailTimer = 0;
    }
  } else { cl = g_DetailLocked; bl = g_AutoDetailOn; }
  if (dl && bl && !cl) {
    if (r <= 0x1400 && g_FrameRate100 > 0x14) g_DetailTimer = 0;
    else {
      if (g_DetailTimer < 0) g_DetailTimer = 0;
      g_DetailTimer += g_FrameTime;
    }
  }
  if (g_DetailTimer > 0x180 && bl && !cl) { g_DetailTimer = 0; g_AutoDetail = (u8)((dl + 1) & 1); }
  if (!g_FrameTime) g_FrameTime = 1;
  GLOBAL(0x004ab284, s32) = FixedMul(g_WorldScale, r);
  GLOBAL(0x004ab1fc, s32) = FixedMul(g_WorldScaleInv, g_FrameTime);
}

/* 004205f0: PALT names the palette (unless one was preloaded) */
void __cdecl World_ReadPalette(u8 *iff) {
  char nm[9], path[0x50];
  if (g_PalettePreloaded) return;
  for (int i = 0; i < 9; i++) nm[i] = 0;
  if (!IffFile_FindChunk(iff, 0x544c4150, 0)) return;
  Name8_Read(nm, iff);
  Path_Build(path, g_UseCdPaths ? (const char *)0x004aa118 : S_DOTDIR, nm, S_EXT);
  Palette_Load(g_Palette, path);
}

/* 004207b0: LGHT: ambient, brightness (percent, to 0..255), a short, then
   10-byte lights (short intensity, x, y, z, flags) to the chunk's end */
void __cdecl World_ReadLights(u8 *iff) {
  if (!IffFile_FindChunk(iff, 0x5448474c, 0)) return;
  Lights_SetAmbient(g_Lights, (u16)File_ReadShort(iff));
  s32 b = (u16)File_ReadShort(iff);
  if (b >= 100) b = 100;
  Lights_SetBrightness(g_Lights, b * 255 / 100);
  GLOBAL(0x004b35d8, s32) = (u16)File_ReadShort(iff);
  while (I32(iff, 0x90) + I32(iff, 0x94) + 8 > I32(iff, 0x60)) {
    u8 rec[12];
    rec[10] = rec[11] = 0;   /* the original passes two stale stack bytes here; Light_ctor keeps the low byte only */
    File_Read(iff, rec, 10);
    s32 x, y, z;
    Fixed_FromInt(&z, *(s16 *)(rec + 6));
    Fixed_FromInt(&y, *(s16 *)(rec + 4));
    Fixed_FromInt(&x, *(s16 *)(rec + 2));
    Lights_Add(g_Lights, *(s16 *)(rec + 0), x, y, z, *(u32 *)(rec + 8));
  }
}

/* 00420910 */
s32 __cdecl World_LoadCameras(u8 *iff) { return CameraManager_LoadCameras(g_CameraManager, iff); }

static void load_msg(const char *msg, int sound) {
  if (sound) SoundBank_Play(g_SoundBank, 0xdeaf000b, 0x8000, GLOBAL(0x004a3a84, s32), 0);
  crt_sprintf(g_LoadText, msg);
  Font_DrawString(g_Screen, g_LoadX, g_LoadY, g_LoadColour, g_LoadText, (u8 *)0x004aa950);
  g_LoadY += 10;
  g_ScreenFlip(g_Screen, 0, 0, 0x27f, 0x1df);
}

/* 0041fad0 */
void __cdecl World_Load(u8 *iff, u8 verbose) {
  char buf[12];
  if (!IffFile_FindChunk(iff, 0x51414c50, 0)) FatalError((const char *)0x004a2910);
  else {
    s32 i = File_ReadLong(iff);
    g_LoadColour = g_ColourTable[i];
    File_Read(iff, buf, 8);
    buf[8] = 0;   /* the original ends the name at [9], leaving [8] stale; [8] is the end of an 8-char name */
    buf[9] = 0;
    Plaque_Load(g_Hud, buf);
    g_LoadColour = FontRef_Get(g_Hud);
  }
  s32 rlsize = 800, arena = 65000;
  u16 depth = 200;
  if (IffFile_FindChunk(iff, 0x4f464e49, 0)) {
    rlsize = File_ReadLong(iff);
    g_VertexCacheSize = (u16)File_ReadShort(iff);
    depth = (u16)File_ReadShort(iff);
    arena = File_ReadLong(iff);
    chunk_skip(iff);
  }
  if (IffFile_FindChunk(iff, 0x5a524f48, 0)) {
    GLOBAL(0x004ab22c, s32) = File_ReadLong(iff);
    g_HorizonDist = File_ReadLong(iff);
    chunk_skip(iff);
  }
  if (IffFile_FindChunk(iff, 0x53544f44, 0)) { GLOBAL(0x004a26f4, u8) = File_ReadByte(iff); chunk_skip(iff); }
  if (IffFile_FindChunk(iff, 0x4b434142, 0)) { GLOBAL(0x004a26f8, u8) = File_ReadByte(iff); chunk_skip(iff); }
  if (verbose) load_msg((const char *)0x004a28f4, 1);
  RasterArena_Init(arena);
  if (verbose) load_msg((const char *)0x004a28e0, 0);
  RenderList_Init(g_RenderList, rlsize, 1, depth);
  if (verbose) load_msg((const char *)0x004a28c4, 1);
  VertexCache_Init(g_VertexCache, g_VertexCacheSize);
  if (verbose) load_msg((const char *)0x004a28ac, 0);
  WatchList_Init(g_WatchList, IffFile_FindChunk(iff, 0x48435457, 0) ? (s32)(u16)File_ReadShort(iff) : 0x100);
  if (verbose) load_msg((const char *)0x004a2894, 1);
  World_ReadPalette_(iff);
  if (verbose) load_msg((const char *)0x004a2874, 0);
  World_ReadLights_(iff);
  if (verbose) load_msg((const char *)0x004a2854, 1);
  World_ReadSky(iff);
  if (verbose) load_msg((const char *)0x004a2830, 0);
  World_ReadTerrain(iff);
  if (IffFile_FindChunk(iff, 0x4c414353, 0)) {
    g_WorldScale = File_ReadLong(iff);
    g_WorldScaleInv = FixedDiv(0x100, g_WorldScale);
  }
  if (verbose) load_msg((const char *)0x004a281c, 1);
  if (IffFile_FindChunk(iff, 0x54535544, 0)) {
    u8 *o = op_new(0x48);
    ObjectList_Add(g_ObjectList, o ? SpaceDust_Load(o, iff) : 0);
  }
  if (verbose) load_msg((const char *)0x004a2808, 0);
  if (IffFile_FindChunk(iff, 0x52545341, 0)) {
    s32 n = File_ReadLong(iff);
    if (n > 0) do {
      u8 *o = op_new(0xb4);
      ObjectList_Add(g_ObjectList, o ? AsteroidField_Load(o, iff) : 0);
    } while (--n);
  }
  if (verbose) load_msg((const char *)0x004a27f0, 1);
  if (IffFile_FindChunk(iff, 0x52415453, 0)) {
    u8 *o = op_new(0x4c), *s = 0;
    if (o) s = StarField_Load(o, iff);
    ObjectList_Add(g_ObjectList, s);
    g_StarField = s;
  }
  if (verbose) { load_msg((const char *)0x004a27d8, 1); load_msg((const char *)0x004a27c0, 1); load_msg((const char *)0x004a27a4, 1); }
  World_LoadCameras_(iff);
  if (verbose) load_msg((const char *)0x004a2784, 1);
  u8 *l = op_new(0xc);
  if (l) { CollisionList_ctor(l); CollisionList_Clear(l); g_CollList = l; }
  else g_CollList = 0;
  CollisionList_AllocGrid(g_CollList);
  g_WorldLoaded = 1;
  if (verbose) {
    SoundBank_Play(g_SoundBank, 0xdeaf000b, 0x8000, GLOBAL(0x004a3a84, s32), 0);
    SoundBank_Play(g_SoundBank, 0xdeaf0031, 0x8000, GLOBAL(0x004a3a84, s32), 0);
    load_msg((const char *)0x004a2760, 0);
  }
}

/* 0041f930 */
void __cdecl World_Open(const char *name, u8 verbose) {
  u8 iff[0xa4];
  char path[0x50];
  g_InFlight = 1;
  crt_strncpy(g_WorldName, name, 8);
  g_WorldName[8] = 0;
  ObjectList_Init(g_ObjectList);
  IffFile_ctor(iff);
  Path_Build(path, g_UseCdPaths ? (const char *)0x004a9eb0 : S_DOTDIR, name, S_EXT);
  File_Open(iff, path, 1, 1, 0);
  if (IffFile_FindForm(iff, 0x444c5257, 0)) { World_Load_(iff, verbose); IffFile_ExitForm(iff); }
  File_Close(iff);
}

/* 0041faa0 */
void __cdecl World_PreloadPaletteChunk(u8 *iff) { World_ReadPalette_(iff); g_PalettePreloaded = 1; }

/* 0041f9f0: the world's palette ahead of loading it */
void __cdecl World_PreloadPalette(const char *name) {
  u8 iff[0xa4];
  char path[0x50];
  crt_strncpy(g_WorldName, name, 8);
  g_WorldName[8] = 0;
  IffFile_ctor(iff);
  Path_Build(path, g_UseCdPaths ? (const char *)0x004a9eb0 : S_DOTDIR, name, S_EXT);
  File_Open(iff, path, 1, 1, 0);
  if (IffFile_FindForm(iff, 0x444c5257, 0)) { World_PreloadPaletteChunk_(iff); IffFile_ExitForm(iff); }
  File_Close(iff);
}

static void drop_object(u8 *P32 *slot) {
  if (!*slot) return;
  ObjectList_RemoveObject(g_ObjectList, *slot);
  if (*slot) ((void(__thiscall *)(u8 *, u32))VT(*slot)[0])(*slot, 1);
  *slot = 0;
}

/* 00420920 */
void __cdecl World_Unload(void) {
  if (!g_WorldLoaded) return;
  g_WorldLoaded = 0;
  g_PalettePreloaded = 0;
  g_LoadX = 0x3c; g_LoadY = 0x3c;
  GLOBAL(0x004a2744, s32) = 0x1e;
  GLOBAL(0x004a2748, s32) = 0x14;
  drop_object(&g_Terrain);
  drop_object(&g_Sky);
  drop_object(&g_StarField);
  ObjectList_Clear(g_ObjectList);
  TypeRegistry_Clear(g_TypeRegistry);
  CameraManager_DeleteAll(g_CameraManager);
  Palette_Free(g_Palette);
  PolyPool_Free();
  RenderList_Free(g_RenderList);
  VertexCache_Free(g_VertexCache);
  WatchList_Free(g_WatchList);
  u8 *l = g_CollList;
  if (l) { CollisionList_Free(l); op_delete(l); }
  g_CollList = 0;
  HudPlaque_Free(g_Hud);
  Lights_DeleteAll(g_Lights);
}

const Hook world_hooks[] = {
  {0x0041f510, (void *)Horizon_StaticInit, "Horizon_StaticInit"}, {0x0041f520, (void *)Timer_QueryPerfCounter, "Timer_QueryPerfCounter"},
  {0x0041f550, (void *)Flight_UpdateWorld, "Flight_UpdateWorld"}, {0x0041f5d0, (void *)World_ProcessCollisions, "World_ProcessCollisions"},
  {0x0041f6c0, (void *)Flight_RenderAndTime, "Flight_RenderAndTime"}, {0x0041f930, (void *)World_Open, "World_Open"},
  {0x0041f9f0, (void *)World_PreloadPalette, "World_PreloadPalette"}, {0x0041faa0, (void *)World_PreloadPaletteChunk, "World_PreloadPaletteChunk"},
  {0x0041fac0, (void *)Palette_StaticApply, "Palette_StaticApply"}, {0x0041fad0, (void *)World_Load, "World_Load"},
  {0x004205f0, (void *)World_ReadPalette, "World_ReadPalette"}, {0x004207b0, (void *)World_ReadLights, "World_ReadLights"},
  {0x00420910, (void *)World_LoadCameras, "World_LoadCameras"}, {0x00420920, (void *)World_Unload, "World_Unload"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: every routine against the original, with recorders for
   all callees, a fake IFF stream and a fake performance counter */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
typedef struct {
  u8 iff[0xa4], objs[3][0x20], cl[0x10], stream[0x100];
  s32 colours[10];
  char name[12];
  u8 heap[0x400];
} WSide;
static WSide g_ws[2];
static int g_wsd;
static u32 g_wstk;
static u32 g_wlog[2][1024], g_wln[2], g_wpos[2], g_wheap[2], g_wfail, g_wmask, g_wret;
static u64 g_wqpc[2], g_wstep;
static void wlog(u32 v) { if (g_wln[g_wsd] < 1024) g_wlog[g_wsd][g_wln[g_wsd]] = v; g_wln[g_wsd]++; }
static u32 woff(const void *p) {
  const u8 *b = (const u8 *)&g_ws[g_wsd];
  if ((u32)p < g_wstk && (u32)p > g_wstk - 0x20000) return 0x57ac0000u;   /* a stack buffer */
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(WSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static void wstr(const char *n) { u32 w = 0; for (int i = 0; i < 8 && n[i]; i++) w = w * 31 + (u8)n[i]; wlog(w); }
static u8 wbyte(void) { return g_ws[g_wsd].stream[g_wpos[g_wsd]++ & 0xff]; }
static void wadv(u8 *f, s32 n) { I32(f, 0x60) += n; }
static s32 __thiscall wr_find(u8 *f, u32 tag, s32 next) {
  wlog(0x100); wlog(woff(f)); wlog(tag); wlog((u32)next);
  u32 h = (tag ^ (tag >> 7) ^ (tag >> 17)) % 31;
  if (!((g_wmask >> h) & 1)) return 0;
  I32(f, 0x94) = 0x100; I32(f, 0x90) = (s32)(h * 3 % 40); I32(f, 0x60) = 0x108;
  return 1;
}
static s32 __thiscall wr_form(u8 *f, u32 tag, s32 next) { wlog(0x110); wlog(woff(f)); wlog(tag); wlog((u32)next); return (g_wmask >> 31) & 1; }
static s32 __fastcall wr_long(u8 *f) {   /* small: a colour index, sizes, the asteroid count, a scale */
  wlog(0x120); wlog(woff(f)); u32 v = 0; for (int i = 0; i < 4; i++) v |= (u32)wbyte() << (8 * i); wadv(f, 4); return 1 + (s32)(v % 8); }
static s32 __thiscall wr_open(u8 *f, const char *p, s32 a, s32 b, s32 c) { wlog(0x125); wlog(woff(f)); wstr(p); wlog((u32)a); wlog((u32)b); wlog((u32)c); return 1; }
static u32 __fastcall wr_short(u8 *f) { wlog(0x130); wlog(woff(f)); u32 v = wbyte(); v |= (u32)wbyte() << 8; wadv(f, 2); return v | 0xabcd0000u; }
static u8 __fastcall wr_byte(u8 *f) { wlog(0x140); wlog(woff(f)); wadv(f, 1); return wbyte(); }
static u32 __thiscall wr_read(u8 *f, void *d, u32 n) { wlog(0x150); wlog(woff(f)); wlog(n); for (u32 i = 0; i < n; i++) ((u8 *)d)[i] = wbyte(); wadv(f, (s32)n); return n; }
static void __thiscall wr_name8(char *n, u8 *f) { wlog(0x160); wlog(woff(f)); for (int i = 0; i < 8; i++) n[i] = (char)('A' + wbyte() % 26); n[8] = 0; }
static void __thiscall wr_path(char *out, const char *a, const char *b, const char *c) {
  wlog(0x170); wlog((u32)a); wstr(b); wlog((u32)c);
  out[0] = 'P'; for (int i = 0; i < 8; i++) out[1 + i] = b[i]; out[9] = 0;
}
static void __thiscall wr_this1(u8 *t, s32 a) { wlog(0x180); wlog(woff(t)); wlog((u32)a); }
static void __fastcall wr_this0(u8 *t) { wlog(0x190); wlog(woff(t)); }
static void __cdecl wr_c0(void) { wlog(0x1a0); }
static void __cdecl wr_c1(s32 a) { wlog(0x1b0); wlog(woff((void *)a)); }
static void __thiscall wr_strarg(u8 *t, const char *s) { wlog(0x1c0); wlog(woff(t)); wstr(s); }
static s32 __fastcall wr_fontref(u8 *t) { wlog(0x1d0); wlog(woff(t)); return 0x77; }
static void __thiscall wr_rlinit(u8 *t, s32 a, s32 b, s32 c) { wlog(0x1e0); wlog(woff(t)); wlog((u32)a); wlog((u32)b); wlog((u32)c); }
static void __thiscall wr_light(u8 *t, s32 i, s32 x, s32 y, s32 z, u32 d) { wlog(0x1f0); wlog(woff(t)); wlog((u32)i); wlog((u32)x); wlog((u32)y); wlog((u32)z); wlog(d & 0xffff); }
static u8 *__cdecl wr_new(u32 n) {
  wlog(0x200); wlog(n);
  if (g_wfail & 1) { g_wfail >>= 1; return 0; }
  g_wfail >>= 1;
  u32 at = (g_wheap[g_wsd] + 3) & ~3u;
  if (at + n > sizeof g_ws[0].heap) return 0;
  g_wheap[g_wsd] = at + n;
  return g_ws[g_wsd].heap + at;
}
static void __cdecl wr_delete(void *p) { wlog(0x210); wlog(woff(p)); }
static u8 *__thiscall wr_load(u8 *o, u8 *f) { wlog(0x220); wlog(woff(o)); wlog(woff(f)); return (g_wret & 1) ? 0 : o; }
static u32 __thiscall wr_add(u8 *l, u8 *o) { wlog(0x230); wlog(woff(l)); wlog(woff(o)); return 1; }
static s32 __thiscall wr_cams(u8 *m, u8 *f) { wlog(0x240); wlog(woff(m)); wlog(woff(f)); return 0x55; }
static void __thiscall wr_sound(u8 *b, u32 id, s32 v, s32 x, s32 y) { wlog(0x250); wlog(woff(b)); wlog(id); wlog((u32)v); wlog((u32)x); wlog((u32)y); }
static int __cdecl wr_sprintf(char *d, const char *f) { wlog(0x260); wlog((u32)d); wlog((u32)f); return 0; }
static void __cdecl wr_draw(u8 *s, s32 x, s32 y, s32 c, const char *t, u8 *f) { wlog(0x270); wlog((u32)s); wlog((u32)x); wlog((u32)y); wlog((u32)c); wlog((u32)t); wlog((u32)f); }
static void __cdecl wr_flip(u8 *s, s32 a, s32 b, s32 c, s32 d) { wlog(0x280); wlog((u32)s); wlog((u32)a); wlog((u32)b); wlog((u32)c); wlog((u32)d); }
static void __thiscall wr_rmobj(u8 *l, u8 *o) { wlog(0x290); wlog(woff(l)); wlog(woff(o)); }
static void __thiscall wr_ddtor(u8 *o, u32 f) { wlog(0x2a0); wlog(woff(o)); wlog(f); }
static u8 __fastcall wr_poll(u8 *t) { wlog(0x2b0); wlog(woff(t)); return (u8)(g_wret >> 1); }
static u8 __fastcall wr_keys(u8 *t) { wlog(0x2c0); wlog(woff(t)); return (u8)(g_wret >> 9); }
static s32 __stdcall wr_qpc(u64 *out) { wlog(0x2d0); wlog((u32)out); g_wqpc[g_wsd] += g_wstep; *out = g_wqpc[g_wsd]; return (g_wret >> 17) & 3; }
static void __cdecl wr_fatal(const char *m) { wlog(0x2e0); wlog((u32)m); }
static void *g_wvt[1] = {(void *)wr_ddtor};
/* the globals the routines read or write: (address, bytes) */
static const u16 g_wglob[][2] = {
  {0xb218, 9}, {0x57d8, 1}, {0x2714, 4}, {0x2728, 4}, {0xb22c, 4}, {0xb120, 4}, {0x26f4, 1}, {0x26f8, 1}, {0x273c, 4}, {0x2740, 4},
  {0x2744, 4}, {0x2748, 4}, {0x26dc, 1}, {0x26fc, 1}, {0x2708, 4}, {0x270c, 4}, {0x2710, 4}, {0x2704, 4}, {0xb124, 4}, {0xb200, 4},
  {0x26f0, 4}, {0xb210, 8}, {0xb280, 4}, {0x2700, 1}, {0xb224, 4}, {0x26e0, 1}, {0x26e8, 8}, {0x2750, 8}, {0x26d8, 4}, {0xb228, 4},
  {0xb284, 4}, {0xb1fc, 4}, {0x26c0, 8}, {0x26c8, 8}, {0x2730, 8}, {0x26d0, 8}, {0x41d4, 1}, {0xb208, 1}, {0x2738, 1}, {0x9a78, 8},
  {0x9760, 8}, {0x9768, 8}, {0xb660, 8}, {0xb640, 8}, {0x3524, 1}, {0x9b80, 4}, {0x3a84, 4}, {0x95d0, 4}};
#define WG_ADDR(i) (0x004a0000u + g_wglob[i][0])
static const u32 g_wglob2[][2] = {{0x0049f6f8, 1}, {0x004b21d4, 1}, {0x004b21b8, 1}, {0x0049f708, 1}, {0x004a5a48, 4}, {0x0049f97c, 4},
                                  {0x0049f9bc, 4}, {0x004b35d8, 4}, {0x004b5348, 4}};
#define WG_N (sizeof g_wglob / sizeof g_wglob[0])
#define WG2_N (sizeof g_wglob2 / sizeof g_wglob2[0])
static void wg_save(u8 *buf) {
  u32 k = 0;
  for (u32 i = 0; i < WG_N; i++) for (u32 j = 0; j < g_wglob[i][1]; j++) buf[k++] = ((u8 *)WG_ADDR(i))[j];
  for (u32 i = 0; i < WG2_N; i++) for (u32 j = 0; j < g_wglob2[i][1]; j++) buf[k++] = ((u8 *)g_wglob2[i][0])[j];
}
static void wg_load(const u8 *buf) {
  u32 k = 0;
  for (u32 i = 0; i < WG_N; i++) for (u32 j = 0; j < g_wglob[i][1]; j++) ((u8 *)WG_ADDR(i))[j] = buf[k++];
  for (u32 i = 0; i < WG2_N; i++) for (u32 j = 0; j < g_wglob2[i][1]; j++) ((u8 *)g_wglob2[i][0])[j] = buf[k++];
}
/* the same snapshot with side pointers made relative */
static void wg_rel(u32 *out) {
  for (u32 i = 0; i < WG_N; i++) {
    u32 v = 0;
    for (u32 j = 0; j < g_wglob[i][1] && j < 4; j++) v |= (u32)((u8 *)WG_ADDR(i))[j] << (8 * j);
    out[2 * i] = g_wglob[i][1] == 4 ? woff((void *)v) : v;
    out[2 * i + 1] = g_wglob[i][1] == 8 ? *(u32 *)(WG_ADDR(i) + 4) : g_wglob[i][1] == 9 ? *(u32 *)(WG_ADDR(i) + 4) ^ ((u8 *)WG_ADDR(i))[8] : 0;
  }
  for (u32 i = 0; i < WG2_N; i++) { u32 v = 0; for (u32 j = 0; j < g_wglob2[i][1]; j++) v |= (u32)((u8 *)g_wglob2[i][0])[j] << (8 * j); out[2 * WG_N + i] = v; }
}
static void w_build(WSide *s) {
  rng_fill(s, sizeof(WSide));
  for (int i = 0; i < 3; i++) *(void *P32 *P32 *)s->objs[i] = g_wvt;
  for (int i = 0; i < 11; i++) s->name[i] = (char)('A' + fr(0, 25));
  s->name[fr(3, 11)] = 0;
}
static void w_seed(WSide *s, const u32 *seed) {
  /* the globals from a per-iteration seed, side pointers into this side */
  u32 k = 0;
  for (u32 i = 0; i < WG_N; i++) for (u32 j = 0; j < g_wglob[i][1]; j++) ((u8 *)WG_ADDR(i))[j] = (u8)(seed[k++ % 64] >> (j * 3));
  /* a random value that looks like a side or stack address would be logged
     relative to one side and not the other: move it off */
  for (u32 i = 0; i < WG_N; i++) if (g_wglob[i][1] == 4) {
    u32 v = *(u32 *)WG_ADDR(i);
    if (v - (u32)&g_ws[0] < 2 * sizeof(WSide) || v - (g_wstk - 0x20000) < 0x20000) *(u32 *)WG_ADDR(i) = v ^ 0x40000000u;
  }
  GLOBAL(0x004a2738, u8) = (u8)(seed[1] & 1);
  GLOBAL(0x004a9a78, s64) = (s64)(seed[2] % 50 + 1);
  GLOBAL(0x004a9760, s64) = (s64)(seed[3] % 200 + 1);
  GLOBAL(0x004a9768, s64) = (s64)(seed[4] % 5000 + 250);
  GLOBAL(0x004ab660, s64) = (s64)(seed[5] % 1000); GLOBAL(0x004ab640, s64) = (s64)(seed[6] % 1000);
  GLOBAL(0x004a2750, s64) = (s64)g_wqpc[g_wsd] - (s64)(seed[7] % 100);
  GLOBAL(0x004a26f0, s32) = (s32)(seed[8] % 7) - 1;
  GLOBAL(0x004a9b80, s32) = (seed[9] & 3) ? 0x26 : 0x25;
  GLOBAL(0x004a3524, u8) = (u8)((seed[10] & 7) == 0);
  GLOBAL(0x004a2700, u8) = (u8)(seed[10] >> 3 & 1);
  GLOBAL(0x004a26e0, u8) = (u8)((seed[10] >> 4 & 7) != 0);
  GLOBAL(0x004ab224, s32) = (s32)(seed[11] % 0x300) - 0x80;
  GLOBAL(0x004a26dc, u8) = (u8)(seed[12] & 1); GLOBAL(0x004a26fc, u8) = (u8)(seed[12] >> 1 & 1);
  GLOBAL(0x004a2708, u8 *P32) = (seed[13] & 1) ? s->objs[0] : 0;
  GLOBAL(0x004a270c, u8 *P32) = (seed[13] & 2) ? s->objs[1] : 0;
  GLOBAL(0x004a2710, u8 *P32) = (seed[13] & 4) ? s->objs[2] : 0;
  GLOBAL(0x004a2704, u8 *P32) = (seed[13] & 8) ? s->cl : 0;
  GLOBAL(0x004a95d0, s32 *P32) = s->colours;
  GLOBAL(0x0049f6f8, u8) = (u8)(seed[14] & 1);
  GLOBAL(0x004b21d4, u8) = (u8)(seed[14] >> 1 & 1); GLOBAL(0x004b21b8, u8) = (u8)(seed[14] >> 2 & 1);
  GLOBAL(0x0049f708, u8) = (u8)(seed[14] >> 3 & 1);
  GLOBAL(0x004a5a48, u32) = 0x5a48; GLOBAL(0x0049f97c, u32) = 0x597c;
  GLOBAL(0x0049f9bc, void *P32) = (void *)wr_flip;
  GLOBAL(0x004b5348, void *P32) = (void *)wr_qpc;
}
#define WNOP 14
static u32 w_call(int op, int s, WSide *S, u32 a) {
#define W1(ad, Ty, f, ...) (s ? (u32)f(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define WV(ad, Ty, f, ...) do { if (s) f(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  u8 v = (u8)(a & 1);
  switch (op) {
    case 0: WV(0x0041fad0, void(__cdecl *)(u8 *, u8), World_Load, S->iff, v); return 0;
    case 1: WV(0x0041f930, void(__cdecl *)(const char *, u8), World_Open, S->name, v); return 0;
    case 2: WV(0x0041f9f0, void(__cdecl *)(const char *), World_PreloadPalette, S->name); return 0;
    case 3: WV(0x0041faa0, void(__cdecl *)(u8 *), World_PreloadPaletteChunk, S->iff); return 0;
    case 4: WV(0x004205f0, void(__cdecl *)(u8 *), World_ReadPalette, S->iff); return 0;
    case 5: WV(0x004207b0, void(__cdecl *)(u8 *), World_ReadLights, S->iff); return 0;
    case 6: return W1(0x00420910, s32(__cdecl *)(u8 *), World_LoadCameras, S->iff);
    case 7: WV(0x00420920, void(__cdecl *)(void), World_Unload); return 0;
    case 8: return 0xff & W1(0x0041f550, u8(__cdecl *)(void), Flight_UpdateWorld);
    case 9: WV(0x0041f5d0, void(__cdecl *)(void), World_ProcessCollisions); return 0;
    case 10: WV(0x0041f6c0, void(__cdecl *)(void), Flight_RenderAndTime); return 0;
    case 11: { u64 r = s ? Timer_QueryPerfCounter() : ORIG(0x0041f520, u64(__cdecl *)(void))(); return (u32)r ^ (u32)(r >> 32); }
    case 12: WV(0x0041f510, void(__cdecl *)(void), Horizon_StaticInit); return 0;
    case 13: WV(0x0041fac0, void(__cdecl *)(void), Palette_StaticApply); return 0;
  }
  return 0;
}
static int t_world(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x483830, (void *)wr_find}, {0x4835b0, (void *)wr_form}, {0x483e70, (void *)wr_long}, {0x483e50, (void *)wr_short},
    {0x483e30, (void *)wr_byte}, {0x483c50, (void *)wr_read}, {0x489900, (void *)wr_name8}, {0x489980, (void *)wr_path},
    {0x4702b0, (void *)wr_fatal}, {0x4703b0, (void *)wr_c1}, {0x458f30, (void *)wr_strarg}, {0x459250, (void *)wr_fontref},
    {0x470130, (void *)wr_c1}, {0x46ff10, (void *)wr_rlinit}, {0x488a60, (void *)wr_this1}, {0x48c9e0, (void *)wr_this1},
    {0x4208c0, (void *)wr_c1}, {0x420670, (void *)wr_c1}, {0x491080, (void *)wr_new}, {0x490810, (void *)wr_delete},
    {0x405f40, (void *)wr_load}, {0x457320, (void *)wr_load}, {0x418a00, (void *)wr_load}, {0x4867b0, (void *)wr_add},
    {0x45adf0, (void *)wr_cams}, {0x448810, (void *)wr_this0}, {0x448860, (void *)wr_this0}, {0x448880, (void *)wr_this0},
    {0x4488c0, (void *)wr_this0}, {0x438f60, (void *)wr_sound}, {0x490820, (void *)wr_sprintf}, {0x4753e1, (void *)wr_draw},
    {0x4893a0, (void *)wr_strarg}, {0x4886d0, (void *)wr_this1}, {0x4886a0, (void *)wr_this1}, {0x488760, (void *)wr_light},
    {0x4869a0, (void *)wr_rmobj}, {0x486930, (void *)wr_this0}, {0x4560c0, (void *)wr_this0}, {0x48cc90, (void *)wr_this0},
    {0x489490, (void *)wr_this0}, {0x470150, (void *)wr_c0}, {0x470010, (void *)wr_this0}, {0x488ae0, (void *)wr_this0},
    {0x48ca00, (void *)wr_this0}, {0x459220, (void *)wr_this0}, {0x488660, (void *)wr_this0}, {0x486760, (void *)wr_this0},
    {0x4834e0, (void *)wr_this0}, {0x483a00, (void *)wr_open}, {0x483950, (void *)wr_this0}, {0x484090, (void *)wr_this0},
    {0x40f740, (void *)wr_poll}, {0x486b00, (void *)wr_this0}, {0x45a470, (void *)wr_keys}, {0x4594b0, (void *)wr_this0},
    {0x431ba0, (void *)wr_c0}, {0x48ce80, (void *)wr_this0}, {0x448af0, (void *)wr_this0}, {0x448aa0, (void *)wr_this0},
    {0x448c00, (void *)wr_this0}, {0x488c60, (void *)wr_this0},
  };
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5], gsave[512];
  static u32 rel[2][2 * WG_N + WG2_N];
  wg_save(gsave);
  u8 here; g_wstk = (u32)&here + 0x1000;
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 12000; it++) {
    int op = it % WNOP;
    w_build(&g_ws[0]);
    u32 seed[64];
    for (int i = 0; i < 64; i++) seed[i] = rng_next();
    g_wmask = rng_next(); g_wret = rng_next(); g_wstep = (u64)fr(1, 20);
    u32 fail = fr(0, 3) ? 0 : rng_next(), a = rng_next(), r[2];
    u64 q0 = ((u64)rng_next() << 32 | rng_next()) >> 8;
    /* copy side 0 to side 1, pointers moved */
    const u8 *A = (const u8 *)&g_ws[0]; u8 *B = (u8 *)&g_ws[1];
    for (u32 i = 0; i + 4 <= sizeof(WSide); i += 4) {
      u32 x = *(const u32 *)(A + i);
      if (x >= (u32)A && x < (u32)A + sizeof(WSide)) x = x - (u32)A + (u32)B;
      *(u32 *)(B + i) = x;
    }
    for (int s = 0; s < 2; s++) {
      g_wsd = s; g_wln[s] = 0; g_wpos[s] = 0; g_wheap[s] = 0; g_wfail = fail; g_wqpc[s] = q0;
      w_seed(&g_ws[s], seed);
      r[s] = w_call(op, s, &g_ws[s], a);
      wg_rel(rel[s]);
    }
    int ld = g_wln[0] != g_wln[1];
    for (u32 i = 0; !ld && i < g_wln[0] && i < 1024; i++) ld = g_wlog[0][i] != g_wlog[1][i];
    int gd = 0;
    for (u32 i = 0; i < 2 * WG_N + WG2_N; i++) if (rel[0][i] != rel[1][i]) { gd = (int)i + 1; break; }
    int md = 0;
    for (u32 i = 0; i < sizeof(WSide); i++) {
      u8 x = A[i], y = B[i];
      if (x != y && i % 4 == 0) {
        u32 p = *(const u32 *)(A + i), q = *(const u32 *)(B + i);
        if (p >= (u32)A && p < (u32)A + sizeof(WSide) && p - (u32)A == q - (u32)B) { i += 3; continue; }
      }
      if (x != y) { md = (int)i + 1; break; }
    }
    int d = ld || gd || md || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: log %d (%u/%u) globals %d mem %d ret %x/%x\n", op, it, ld, g_wln[0], g_wln[1], gd, md, r[0], r[1]);
    bad += d;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  wg_load(gsave);
  return bad;
}
const Test world_tests[] = {{"world", t_world}, {0}};
#else
const Test world_tests[] = {{0}};
#endif
