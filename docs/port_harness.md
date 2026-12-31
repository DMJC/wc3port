# wc3port: incremental port of WC3W.EXE

Method: run the original GOG Kilrathi Saga `WC3W.EXE` (760,192 bytes, the
build in the Ghidra project) and replace its functions one at a time with C
ports, testing each against the original. When every function is ported, the
exe is no longer needed.

## How it works
- The exe imports `DirectDrawCreate` (ordinal 5) from `WC3EN.dll`, the GOG
  enhancement patch. We supply our own `WC3EN.dll` instead: it forwards
  `DirectDrawCreate` to the system `ddraw.dll` and, in `DllMain`, writes a
  `JMP` from each original function to its port (`Hook` tables). The GOG
  patch is not loaded, so the original engine runs unmodified apart from our
  hooks.
- The exe loads at 0x400000, so original functions and globals are used at
  their Ghidra addresses (`ORIG()` / `GLOBAL()` in `src/port.h`).
- Ports keep the original calling convention (`__cdecl`, `__stdcall`,
  `__thiscall`, `__fastcall`) so unported code can call them.
- `Test` tables compare a port with the original on generated inputs.
  `WC3PORT_VERIFY=1` runs them at start-up, before the hooks go in.
  Each test's random inputs are seeded from its name (WC3PORT_SEQRNG=1: one
  sequence through all, as before), and "start <name>" is logged before it
  runs. The log gives the DLL's load address; build/WC3EN.map (base
  10000000) maps fault addresses to functions.

## Layout
- `src/main.c`: DLL entry, hook installer, log (`run/wc3port.log`), DirectDraw forwarder.
- `src/port/*.c`: ported functions, one file per subsystem, each with its
  `*_hooks` and `*_tests` table (register new tables in `main.c` and `port.h`).
- `run/`: links to the GOG data (read-only) plus writable copies of
  `SFOSAVED.DAT` and `WC3.CON`; `run/WC3EN.dll` links to the build.
- `prefix/`: private Wine prefix.

## Build and run
    ./build.sh                       # clang + lld-link, i686, no CRT or SDK
    WC3PORT_VERIFY=1 ./run.sh        # game on a nested Xephyr display :9
    WC3PORT_TRACE=1 ./run.sh         # log every file open; File_ReportError and
                                     # FatalError log their caller and exit
    WC3PORT_SKIP=File_,Iff ./run.sh  # leave out hooks by name prefix (bisecting)
    DISPLAY=:9 xdotool key Escape    # skip a movie
    import -display :9 -window root shot.png   # screenshot of the game only

Toolchain: clang 21 (`--target=i686-pc-windows-msvc`, freestanding), lld-link,
llvm-dlltool (import libs from `tools/*.def`). Wine: Lutris wine-staging-11.2.
64-bit division must not appear in ports (no CRT `__alldiv`); use the
original's `idiv` via inline asm, as in `FixedDiv`.

### Linux standalone and releases
    sh sa/build64.sh                 # build/sa64/wc3 (x86-64); CC=clang-21 for another clang
    sh sa/build.sh                   # build/sa/wc3 (i686); SA_OUT=<dir> builds elsewhere
    sa/play.sh                       # plays from run_sa (WC3SA_64=1: the 64-bit build)
    sh sa/tools/package.sh <version> # dist/wc3port-<version>-linux.tar.gz (launcher sa/dist/wc3port)
    sh sa/tools/update_tables.sh     # regenerate sa/gen from WC3W.EXE (after sa/data changes)

The build needs no game files: the tables it takes from WC3W.EXE (addresses
and names only) are committed in sa/gen, listing every one-instruction stub;
the loader skips stubs where a port function already jumps.
`.github/workflows/release.yml` builds both standalones on Ubuntu 24.04 with
clang 21 and FFmpeg's headers; pushing a tag `v*` publishes a GitHub release
with the package, and "Run workflow" builds it as an artifact only. The HD
movie code loads the FFmpeg libraries of the major versions it was built
against.

## Status
- math.c: FixedMul, FixedDiv, Int_MulDiv, Vec3_Dot, Vec3_Cross,
  Vec3_MulMatrix(T), Vec3_ApproxLength, Fixed16_MulTo. All match the
  original on 20,000 inputs each (Vec3_Cross returns `out`: Ghidra typed
  it void, but every caller uses EAX; the void port broke flight).
- file.c (33 hooks): Win32 file wrappers, FileBase open/close/seek/read/
  write (members of .tre archives are views on the archive's handle), XTRE
  archives (TreeFile_Open/OpenSearchCD/NameHash/FindEntry/OpenChild/
  FindInAllTrees, Pak_FillReadBuffer, the unpacked-member cleanup) and the IffFile reader (ctor, ReadChunkHeader,
  Rewind, Enter/ExitForm, FindForm, FindChunk, OpenForm). Tests: name hash
  (10,000 names), an IFF walk of GLOBALS.IFF/MUSICTYP.IFF, and lookups of all
  1,077 known names (run/tre_names.txt) in five archives with stored members
  opened and read through both versions. Packed members can't be opened
  before Game_Init sets up the memory pool, so they are covered by play:
  the game boots through the intro movies to the hangar with every file
  hook in.
- mem.c (51 hooks, 0x484740-0x4866f0): MemBlock handles and list (the
  game's "CVMManager": purgeable blocks reload from their file name),
  the file cache (per-file block rings, LRU trim, 4 KB read window), memory
  files (File_OpenMemBlock), and the LZW and RefPack decoders. Tests run each
  script on the originals, then on the ports, from the same state, and
  compare traces: all 586 packed members of four archives decoded at three
  input sizes (241 LZW, 345 RefPack, byte-identical); 600 random MemBlock
  operations; packed and cached stored members read through the cache, plus
  reloads by member name. The tests lift the pool limit and turn the cache
  on for their duration, so packed members are now tested at start-up.
- app.c: App_MakeRasterCodeWritable (fix: the original passes NULL to
  VirtualProtect, which only Windows 95 accepts; NT and Wine refuse).
- xan.c (9 hooks): the Xan video decoder, which is in the exe, not in
  XANLIB.DLL (Huffman opcodes, the two hand-written opcode loops for 8-bit
  and pixel-doubled output, decoder create/destroy/decode/copy). Test:
  every frame of six movies (11,748 frames) decoded by original and port in
  both modes, output and previous-frame buffers compared after each frame.
- sigstream.c (13 hooks): SigStreamer, the .MVE reader (header, palettes,
  VGA/AUDI/TEXT chunks, branch seek) over XANLIB's __STREAMHANDLER, which
  stays original. Test: original and port read the same movies through
  Movie_Play's callbacks, in the player's chunk order, every result and the
  stream state compared (all segments, three languages).
- sigmovie.c (17 hooks): SigMovie, the frame queue, audio ring, DirectSound
  feed and frame clock. Test: original and port play whole movies (every
  BRCH segment, and every INDX branch of SC_205 and SC_201) into a fake DirectSound with a deterministic play cursor;
  every COM call and every present is traced and compared. A planted
  off-by-one in QueueAudio was caught (mutation check).
- player.c (21 hooks): Movie_Play, MoviePlayer_PresentFrame, the branch
  seek thread, skip / pause / gamma keys, the window hook, half-res
  DirectDraw path, end fade, and InflightMovie (comm videos). Checked in
  play: the intro plays in step with the unhooked original, the gameflow
  movies play and skip, and a wingman comm video plays in flight.
- gfmovie.c (4 hooks): Gameflow_HandleMovie, the gameflow interpreter's
  movie opcodes (FACE002D-0031 file/queue/play/choice, FACE005C-5E branch
  subtitles) and the subtitle buffers. Logs each movie played and each
  branch choice ("gameflow:" lines in run/wc3port.log).
- credits.c (4 hooks): Credits_Play (the scrolling end credits over a
  640x480 ring buffer, optional WAV on a XANLIB WAVEPLAYER thread),
  Credits_HandleChunk (TEXT/CRED/VFX/PALT/ALIG/LOOP/TIME chunks) and the
  music thread / frame hook. WC3PORT_CREDITS=1 runs, at the first gameflow
  call, an in-game side-by-side check of Credits_HandleChunk on
  SCEN0054.IFF and then plays it with CREDITS.WAV (CREDITS.IFF itself is
  only in the disc 3/4 movie archives). Port and original both take 167 s.
- xanlib.c (22 import slots): XANLIB.DLL's part the game used, so the DLL
  is no longer called: __STREAMHANDLER (ring-buffered stream from a handle,
  a name or callbacks), __WAVESTREAMHANDLER (RIFF WAVE as 1/15 s frames),
  WAVEPLAYER (two-half looping DirectSound buffer fed from a decoded ring)
  and the 0x594a decoder (all 88 music WAVs are 0x594a stereo 16-bit
  22050 Hz). The installer writes these into the exe's import table
  (0x4b54b0-0x4b5504) instead of patching code. Tests against XANLIB's own
  exports: decoder (all 8 output variants), WAV stream (callbacks and file
  handle, random seeks, full object state), the stream base under the
  original movie streamer (import slots switched per call), and WAVEPLAYER
  into a fake DirectSound (every COM call and buffer write traced).
  WAVEPLAYER logs one "waveplayer:" line per playback.
- gfx2d.c (19 hooks): the 8-bit 2D surface library (0x470a28-0x475fff,
  hand-written assembly): PutPixel, Clear, clipped lines (Cohen-Sutherland
  in 0.32 fixed point; plain, table-mapped and callback modes), ellipse
  outline/fill, rectangle copy/fill (overlap-safe order), RLE shape frames
  and their queries, bitmap fonts, Surface_Create/Free. The RLE encoder,
  remapped/transformed blits and LBM/PCX/GIF readers in that block are not
  called by the game and are not ported. Dead (no call, jump or pointer
  reaches them, checked against the whole exe): Surface_FillRectClip
  004715db, Shape_SetRemapTable 00471bdf, Shape_BlitRemapped 00471bfe
  (called only from Shape_BlitTransformed) and its 004720d6,
  Shape_BlitTransformed 00472209, 00472db5, 00472f2d and its 00473242 /
  004733cb, Shape_RemapFrame 004731b0. Test: each routine against the
  original on twin surfaces with random clips, generated shapes and fonts
  (30000 calls; seven planted bugs all caught). Types in src/gfx.h.
  WC3PORT_ONLY=<prefix> runs only the self-tests whose names start with it.
- palette.c (36 hooks): the palette object (PALT/BLWH/RANG/TABL chunks,
  FTBL fade and depth-haze tables), shade/haze lookups, the fade-cache
  globals, fades toward a table/colour/base/BLWH, gamma, brightest/gray
  search, screen fade out/in, Name8/Path_Build helpers. Compiled C, but
  ported from the assembly (Ghidra turns several `sar` into `>>` on uint).
  Test (late, see below): the four PALT palettes loaded by both and
  compared field by field, then 6000 random calls each with
  Video_SetPaletteRange pointed at a recorder (24000 calls; planted bugs
  caught: haze exact-hit search, light level, name padding, fade minimum).
- raster.c (9 hooks): the polygon fillers (0x476000-0x480950, hand-written
  assembly). FillFlat/FillGouraud/FillGouraudDither/FillRemap/FillTextured
  share one scan converter (clip box clamped to the surface, coordinates
  relative to it, spans clipped only when a vertex is outside);
  Raster_ClipAndDrawPoly clips Sutherland-Hodgman against the raw box,
  ping-ponging between the caller's array and 0x4a75c8, then runs the
  span routine for its mode from the table at 0x476080: 0x080 (remap),
  0x300 (dithered Gouraud), 0x601/0x681 (perspective texture, 16-pixel
  segments; the original patches the row table and colour map into its
  code, the port reads them from the arguments). The other six table
  modes, the 0x47cf16 entry and 0x47f306 are never called: not ported.
  SurfaceClip_Create/Free (0x476000/0x476070, named in Ghidra). Tests: each
  filler against the original on twin guarded surfaces (40000 calls), and
  ClipAndDrawPoly with all four modes (30000 calls; caller's array,
  0x4a75c8 and g_RasterPixels compared too). Planted bugs caught: clip
  rounding, dither's kept upward edge, perspective segment shift, last
  row step, 0x300 dither order (the 16-bit texture v step crashes the
  test instead).
- polydraw.c (35 hooks): the draw items, the per-face polygons the 3D
  renderer puts in the render list (PolyTri*/PolyQuad*/PolyTerrainTri
  Draw, MSVC __thiscall, 33 methods; PolyTriTexRemap shares PolyTriTex's
  code) and Surface_DrawTriangleOutline/QuadOutline. Plain classes (SUPR
  faces) and U classes (ordinary faces) keep their texture fields in two
  different layouts after count; flags per family (tri/quad x plain/U:
  Gouraud, textured, wireframe) pick flat, Gouraud, remap, affine or
  perspective texture, or the 0x300 fallback. Original quirks kept (see
  the file's header): quad Gouraud means stored as sum << 2, equal-shade
  TexGouraud filling 3 vertices unshifted, TriTexGouraud testing the U
  wireframe flag. Test: 60000 random items (about 1800 per class) on
  twin screens, comparing pixels, item, texture global, colour map and
  0x4a75c8; planted bugs caught (quad mean shift, centre texel, wire
  colour). Original hazards the test avoids: count 0 reaching a filler
  (its outcode loop runs through memory), a clipped polygon larger than
  the item's slots (ClipAndDrawPoly writes passes 2 and 4 back into the
  item, over count and the texture fields), and a fallback item whose
  0x300 pass leaves u/v/w stale for its texture pass.
- polyface.c (102 hooks): draw-item construction for ordinary faces: the 18
  Tri*/Quad* Create methods (pool allocated downwards, refused with the
  offset still moved unless size + 0xd2 bytes remain; lit colours via the
  palette), the 20 PolyTriU*/PolyQuadU* ctors and the near clippers
  PolyTriU_ClipNear / PolyQuadU_ClipNear (re-project the face from view
  space against g_View.near; crossing vertices interpolated in 2.30, w =
  0xffff (tri) / 0x10000 (quad) / (y << 4)). Face record offsets in the
  file header (the shade level follows the nv u/v pairs: +0x28 tri,
  +0x30 quad). The tri "V" classes (TriTex*V_Create 0048f0f0 / 0048f8d0 /
  0048fe40 / 00490330, reached only through their vtable, and their
  ctors 0048f1c0 / 0048fad0 / 00490030 / 00490400; port-only names) keep
  u/v as bytes from +0x1c, the level at +0x24 and lights / lit block at
  +0x28, and keep the perspective flag on with no texture rows. Fixed30_Mul/Div added to math.c. Late test: 30000 random
  faces against the original (this table unhooked while it runs), pool,
  offset, count, result, face and depth-fade cache compared; planted bugs
  caught. Original oddities kept: crossing vertices' u/v always scaled by
  w; TexGouraud/TexLit/TexRemap write shades after clipping, so extra
  clipped vertices keep values from stale pool memory; an unclipped
  perspective face closer than ~1024 view units would overflow
  Fixed30_Div (the game never builds one).
  Plain (SUPR) faces too: the 23 SuprTri*/SuprQuad* Creates (tri "V"
  classes have byte u/v, shade level at 0x28), 24 PolyTri*/PolyQuad*
  ctors and PolyTriTex_ClipNear / PolyQuadTex_ClipNear (thiscall on the
  item; only textured SUPR items are clipped; FatalError on a bad count,
  too many work vertices or a fully clipped face; w numerator 0x10000).
  Untextured SUPR items never clip, and their Remap ctors zero only three
  shades (quads too). The test loads PALETTE.IFF itself (the world
  palette is still empty at the first gameflow movie, which made every
  shading call return 0 and hid the shading paths) and picks haze rows,
  shade levels 0 / small / random and depths across the haze range.
  Terrain: TerrainTri_Create (0x453920, no Ghidra function), the
  PolyTerrainTri ctor, TerrainTri_PickRange (colour range of the highest
  vertex), TerrainTri_SetupTexture (bitmap from the terrain texture tables
  by diagonal, u/v inset from the edges; reads the bitmap before its null
  test, sic), PolyTerrainTri_ClipNear (w = 0xffff / (y << 8), no >> 4;
  only reached for untextured faces, so its w is never used) and
  PolyTerrainTri_ClipViaFace (textured faces: builds a temporary
  ordinary TriTex face, puts its item on the render list and frees the
  temporaries; the unclipped terrain item is still returned). Near clip
  only when the OR of the clip bytes is exactly 1. Late test "terrain
  items": fake texture tables, RenderList_Add redirected to a recorder.
- appr.c (11 hooks): PolyApprInst_Draw (cull by radius / haze / near
  distance / frustum angle; dot item for a projected radius 0x1a..0x266;
  LOD pick; object-to-view matrix and object-space camera; per face:
  visible -> transform -> shade -> Create -> render list) and its helpers
  Matrix3_SetIdentity/ctor/Copy, Matrix3_MulToMatrix34(+Thunk),
  AtanLookup (u16 tangent table at 0x46ee57), Angle_AtanRatio,
  RenderList_Add, Appearance_SelectLod, VertexCache_Clear. Early tests;
  the Draw test uses fake instances whose face methods log their calls,
  a fake render list and a recorder for RenderList_PushGroup (still the
  original, as are RenderGroup_Sort / RadixSort). g_LodMin must be < 8:
  the original indexes the 8 face lists with it unchecked.
- render.c (17 hooks): the render list - RenderList_Init/Clear/PushGroup/
  Sort/Draw, the unnamed free at 0x470010, RenderGroup_Init/Sort/Draw and
  RenderGroup_RadixSort (8 passes of 4 bits, 0x400-entry buckets that
  spill into the next when full) - plus RasterArena_Init/Reset,
  PolyPool_Free and the 2D items DotSprite / ShapeSprite / LineSprite
  (0x470190, vtable only) / EllipseSprite_Draw. Everything sorts far to
  near: items by depth descending, groups by key descending. Original
  oddities: RenderList_Init with 0 groups stores 0 and then overruns its
  block by one group; PushGroup carries on after its overflow FatalError.
  Early tests (radix sort, random op sequences on twin lists, draw order
  and primitive calls recorded) and a late one for Init/Free/pool (needs
  the memory manager: Mem_Alloc stalls on an error dialog before it).
  check_hooks.py LABELS now lists 0x453920 and 0x470190.
- face.c (25 hooks): the face methods PolyApprInst_Draw calls -
  Tri/Quad_TransformProject (back-face test normal . (centroid + object
  camera) >= 0 culls; transform each vertex not yet in the vertex cache,
  behind the near distance 0x4b3548 or project), SuprTri_IsBackFace, the
  sort depth (deepest vertex), clipped count, OffsetVertices and the shade
  overrides (SUPR versions share the tri/quad code) - plus
  Vec3_TransformMatrix34, Vec3_DotTo, Point_Project (depth <= 0x19 gives
  0x7d00) and VertexCache_Init/Free/EntryClear. 0x48f140 (shade at +0x24,
  vtables only) is in check_hooks.py LABELS. SuprTri/SuprQuad_
  TransformProject: as tri/quad, plus the sub-instance (tri +0x18, quad
  +0x1c; mat +0x3c / +0x40 parameter): < 0 tests a 0x100 "BIGSPHER"
  extent at the camera against the sub-instance's extent list and draws
  it on a hit; >= 0 draws it when the face is no deeper than the
  parameter. The sort-depth methods return the depth (SUPR uses it).
  VertexCache_Init with 0 entries shows the game's
  "Allocated 0 bytes" error (operator_new), original too.
- appr.c also has SuprApprInst_Draw (as PolyApprInst_Draw with the exact
  Vec3_Length, shade override only when set, no forced texture, and a
  first pass setting 0x4a3c88 when a face (vtable +0x44) contains the
  camera) and SuprFaceApprInst_Draw (sub-instance of a SUPR face; own
  vertex cache at appearance +0xb4). Original bug kept: SuprFace's LOD
  distance is an uninitialised stack word (entry esp - 0x34); a naked
  entry stub copies it before the C body runs, and the test plants it
  with a trampoline.
- math.c adds Vec3_Length (exact: scale into range with
  Vec3_ShiftUpToRange / ShiftDownToRange, FixedMul squares, FixedSqrt via
  the bit-by-bit square root at 0x46f365, scale back; returns the out
  pointer, which callers dereference).
- list.c (5 hooks): the generic singly linked list - SList_Append (keeps
  the node's stale next, sic), List_Unlink, List_RemoveAndDelete,
  SList_DeleteAll, List_Count. light.c adds the light list: Lights_Add /
  Append (a second light clears the single-light flag), DeleteAll, the
  destructors, Light_ctor(intensity, x, y, z, directional).
- hit.c (32 hooks): hit testing. Face methods: HitTestPoint (signed
  distance behind the plane if the projected point is inside the vertex
  box grown by 0x100), GetHitPoint (SUPR: zero), PlaneDot, UsesVertex /
  UsesVertexIn (al only), MarkVertices (marks vertex 0 n times, sic), the
  face radius (slot +0x58). Vec3_Normalize / Negate / ScaleInPlace.
  PolyApprInst / SuprApprInst / SuprFaceApprInst_HitTest: shot point into
  object space, nearest visible vertex, first face behind which the point
  lies, energy from the approach angle, g_HitPoint (0x4b18c8). The SUPR
  test first asks near SUPR faces' sub-instances, with the shot's
  orientation in 0x4b3568 (left set after a sub-instance hit, sic).
  Checked in game too: >1000 real calls compared original vs port (with
  the hook taken off around the original call), 0 differences, hits
  included.
- Return values matter even where the original looks void: a scan of
  every call site for eax/al reads after the call is in the work log.
- light.c (78 hooks): Lights (0x4b35c0: SetBrightness, SetAmbient,
  Normalize, Init, ToObjectSpace(orient, pos), Lights_Intensity /
  Light_Intensity), Vec3_NormalizeFast, the four *_ComputeLighting lit
  colour helpers (front/back cached separately; tri bits C=2 B=1, quad
  C=1 B=2), every face +0 reset and +0x20 shade method (flat, lit,
  Gouraud, SUPR Gouraud), and the per-frame face reset at 0x487c10 (no
  Ghidra function). Original bug kept: QuadTexGouraud_Light and
  SuprQuadTexGouraud_Shade take the 4th vertex intensity from the 3rd
  vertex's cache entry.
- build.sh uses -fwrapv: signed arithmetic wraps like the assembly's
  (without it clang turned |INT_MIN| < 1 into x == 0 in SurfaceClip_Create).
- Late tests: tests needing an initialised game (the memory pool) are in
  late_test_tables (main.c) and run at the first gameflow movie, after the
  hooks are in; port_set_hooks(table, 0/1) puts a table's original code
  back for the test. Log line: "late tests done, N mismatches".
- frame.c: the frame chain. View_SetupFromCamera, the object bucket /
  list draws, SpaceObject_Draw, the camera background and Render methods,
  the turret / missile / ship draws, Matrix34_FromOrientPos, and
  PolyApprInst's per-frame methods (UpdateToWorld, PrepareFrame,
  ApplyShadeOverride, Animate).
- sky.c: StarField_Draw (four star sets projected through g_ProjX/Y, dots
  from the polygon pool into the render list), the Sky object, the space
  dust (SpaceDust_Draw/Scatter/Update, dtors), Random_Int / Random_Signed /
  Random_Chance / Vec3s_RandomInBox over the CRT rand (seed 0x4a834c, reset
  per side in the tests).
- trig.c: Sin/Cos/Tan/Asin/AcosLookup (tables in the code segment), the
  Angle_* wrappers, Angle_Normalize, Vec3_LengthXY, Vec2_Normalize,
  Matrix34_SetIdentity.
- camera.c: Camera_SetViewport, SetFov (writes the 0x200-entry projection
  tables 0x4b2d48 / 0x4b2548), ComputeProjection, Reset, Init, Activate /
  Deactivate, and the camera manager (RenderActive, ActivateAll,
  FindByType, Switch, DeleteAll, ctor / dtors).
- vecmat.c: Vec3 helpers (ShiftDownToRange3 / To256, ProjectOnto,
  RejectFrom, Pitch, Heading, RotateYZ, SetLength, AngleBetween,
  Vec2_Rotate), Matrix3_ApplyPitch / Roll / Yaw (roll's signs are the
  opposite of the other two), the Orthonormalize variants, Matrix3_Pitch /
  Roll / Yaw / RotatePRY, GetPitch / GetHeading / GetRoll, FromForward.
- apprinst.c: Flat and Shield mesh draws (Flat copies the view orientation
  into the owner first; Shield draws only face kinds below 6 when 0x4a3970
  or force-texture is set), AftbApprInst_DrawLod (no culling),
  DfltApprInst_Draw (the camera-facing sprite quad), and the Flat / Dflt /
  Aftb / Shield Load, CreateInstance, AnimateTextures, Animate, ctors and
  dtors.
- laser.c: LaserApprInst_Draw (tail point, near-end cross of four width
  points, two quads; far lasers are a line in colour 0xc), ProjectPoint,
  Int_MulDivTo, Vec3_SubInPlace, LaserAppr_Load ("INFO"), CreateInstance,
  ctor / dtors.
- facemat.c: face materials and faces: Face_ctor, Quad/Tri/SuprTri/
  SuprQuad Mat ComputeNormal / ComputeCentroid, QuadMat / TriMat ctors and
  the Wire / Flat / Remap / Lit / Gouraud (/ Tex) variant ctors, the lit
  and gouraud SetColour (palette ranges), Quad/Tri/SuprTri/SuprQuad Init
  (plane distance) and the FlatLit / Gouraud / TexLit / TexGouraud Inits,
  TypeIds, the Supr sub-appearance Release / CreateSubInstance / hit test,
  and the PolyApprInst ctor / dtors. Return values copy the original eax
  (QuadMat_ctor returns its last vertex + 0xc, the Wire ctor that with the
  colour in the low byte). The 40 prototype face objects set up by CRT
  static initializers (before any hook) are listed in docs/face_protos.md.
  The remaining per-type mats and Inits (SUPR triangles and quads, the
  textured lit / gouraud triangles, and their colour setters) are there
  too; the shipped models use none of them (types 3, 7, 8, 10 and SUPR
  triangles never occur), so only the table test covers them.
- loader.c: model loading: Appearance_Load, the Mesh / Poly appearance
  ctors / dtors, PolyAppr_Load and its readers (VERT, DETA, TRIS / QUAD
  forms, VTRI, FACE, MAPS, UVXY, TXMS / TXMP / TXMA / TXMV, ATTR / XATR,
  SUPR, lines / sprites / parts), ReadPrimitives (the mesh sizes per face
  type), the per-type face tables of the FACE readers (ctor, prototype,
  Init, sizes; extracted from the switch jump tables), bitmaps
  (Alloc / Free / Load / ctor / dtor), animated textures (TXMA frames,
  TXMV video, Advance), the texture set, PolyAppr / SuprAppr / SuprFace
  CreateInstance, the SuprApprInst ctor / dtor, the SUPR mat ctors (they
  load the sub-model file, and for a negative distance its explosion list)
  and the scalar deleting dtors. Late tests "load models" (29 models
  chosen to cover every face type and texture chunk in the shipped data:
  load, instance, delete, the original and the port each in a fresh region
  of a 400 MB arena with the allocators redirected; heap image, alloc /
  free log and return compared) and "supr mats" (both SUPR mat ctors on
  five real SUPR entries). Each side gets a warm-up pass first: a cold
  file cache adds allocations.
- terrain.c (56 hooks): planet terrain. TerrainView spans (AddSpanPoint,
  ScanEdge, ComputeSpans), ProjectVertex, TerrainView_Draw (triangle faces
  into the render list), view init/size/free, blocks and cells (load,
  sample, fill height pointers, UpdateCells, debug maps), TerrainViewer,
  Terrain_Update/Draw/HeightAt/Load/dtor, TerrainView_HeightAt, the ground
  object map (load, cells, destroyed bits, draw), AnimTex_LoadNames,
  TerrainTextures_Load, World_ReadTerrain. Early tests: helpers, spans,
  projection, draw, view, cells, height, frame. WC3PORT_TERRAIN_AB=1 makes
  World_ReadTerrain load each terrain a second time through the original
  and log "terrain A/B <name>: same/DIFFERENT" (all four shipped
  terrains: same, see Open issues).
- asteroid.c (24 hooks): asteroid fields. AsteroidField_Load (ASTR
  record), LoadAppearance/LoadType, Activate (records, the Asteroid pool,
  an object-list bucket) / Deactivate, Generate (random records), Update
  (in-range test, puts a pooled Asteroid on each on-screen record within the
  class quotas), AcquireSlot, Draw, dtors; Asteroid ctor/Init/Update/dtors;
  AsteroidType Load/OnHit/dtors. Early tests: small, generate, update,
  spin, hit (every callee recorded). Late test "asteroid load": the fields
  of WRLDD1/I1/L2 loaded, placed, spun, deactivated and freed both ways
  in arena regions (warm-up pass first). 00457010 (a bare ret) is too
  short to hook. Shipped worlds use only class 0 ("astroid1", type
  "aster").
- rmisc.c (10 hooks): renderer odds and ends. Resource ctor / dtor /
  DeletingDtor (the 0x20-byte base of Sky, SpaceDust and the other world
  resources), View_Init (the default 320x200 view; returns the view, not
  &near as Ghidra shows), ApprInst_Init / ApprInst_dtor, the static
  render list's CRT constructor (0046fd30, 0x4b1980), and World_Load's
  loaders: Sky_ctor (SKYS chunk), Sky_Load (0x18-byte records: name,
  direction normalised from 24.8, distance at object +0x7c; the object
  type must be 0x46 or it is fatal) and SpaceDust_Load. Early tests:
  "renderer small" (each method on random objects, 3000 calls) and
  "sky / dust load" (the loaders with allocation, file reads, preload,
  spawn, list adds, fatal error, scatter and FindChunk recorded; 6000
  calls). Not ported, as camera behaviour rather than rendering: the
  Cockpit/Rotate/Track/Vdu/Target/Chase/Weapon/Victim/Auto camera ctors
  that call View_Init. Too short to hook: PaletteRange_ctor and the other
  one- or two-instruction stubs.
- objcore.c (42 hooks): object lists and buckets, the SpaceObject base,
  the watch list behind ObjRef (0x4b3958; deleting an object clears every
  ObjRef to it). Early test "object lists / refs".
- typereg.c (40 hooks): the type registry (0x4ab360), its preload cache,
  the ObjectType base and ObjectType_Load. Early tests "type registry" and
  "type load".
- collide.c (52 hooks): the extent classes (box / sphere / link, double
  dispatch through g_ExtFlip), the swept-sphere test, the extent pair test,
  the broad-phase grid and the frame's collision list. Early tests
  "extents" (calls the port methods directly: a vtable call in an early
  test reaches the original) and "collision grid / list" (a fast close
  cluster reaches the nonzero hit time). Mutations: 45 of 52 caught; the
  survivors change only equality or zero-vector edge cases.
- world.c (14 hooks): the space world - World_Open / Load (WRLD: PALQ,
  INFO, HORZ, DOTS, BACK, WTCH, PALT, LGHT, SKYS, TERA, SCAL, DUST, ASTR,
  STAR, cameras) / Unload, the palette preload, lights, the per-frame
  update, the collision pass and the frame timer (QueryPerformanceCounter;
  it also toggles the automatic detail flag). Early test "world" (a fake
  IFF stream, 62 recorders).
- clipset.c (11 hooks): ClipSetCache - named sets of up to 12 clips read
  from 19-byte records (plus an optional CONT reference count), shared by
  reference count. Early test "clip sets".
- dynamics.c (38 hooks): flight dynamics - DYNM data, the base, fighter
  and capital dynamics (update, predict, place, tumble, speed) and the
  ShipInput they read, with the AI's SteerToward. Early test "dynamics"
  (40000 calls; rand, random spin, terrain height, file, allocation and
  the appearance's moved mark recorded).
- weapons.c (20 hooks): fighter weapons - the GUNS / MISL / DECY / TURT
  data, FighterWeapons create / init / update (energy recharge, gun
  groups, alternate or synced fire, missiles, decoys, mines), target
  picking (NewTarget, NextTarget, NextSubTarget, InTargetCone,
  UpdateTarget) and the loadout to and from the gameflow (ApplyLoadout,
  the dtor). GunRail_GroupOf (0040c230) is __stdcall though called with
  ecx set. Early test "weapons" (33 recorders, a pool of fake objects
  with fake vtables for the object list and targets; 30000 calls).
  Mutations: 9 of 12 caught, 3 equivalent.
- parts.c (25 hooks): the Weapons base and its factory, the gun
  (InitFromMount, TickRefire, Fire with the aiming cone), the missile
  rail (InitFromMount, Fire with the launch camera and next missile) and
  the gun shot type / object. Early test "weapon parts".
- trace.c: a call tracer for twin tests. trace_begin(defs, n) redirects
  each def's address (or hands out g_trace_thunks[i] as a vtable entry or
  function pointer) to a thunk that logs ecx and the stack arguments and
  returns def.ret (or def.fn's value); trace_hash() compares two runs. Run
  both sides on the same objects (restored from a copy in between): the
  log holds addresses.
- With all 1189 hooks the game boots, plays the intro, runs the gameflow,
  plays comm videos and flies the first mission (guns, missiles, decoys)
  like the unhooked original.
- tools/check_hooks.py: every hook address starts a function at least 5
  bytes long, no address hooked twice (LABELS lists code with no Ghidra
  function: the movie stream callbacks and window hook). tools/check_void_returns.py <dis>:
  call sites that read EAX after calling a port declared void (dis =
  `objdump -d -M intel` of the exe, reduced to "addr insn" lines).

## Lessons (check these for every port)
- Initialise every byte a test copies into both runs: clang may drop
  stores of uninitialised fields, so "identical" copies differed (a clip
  buffer with only some fields set made the draw test fail falsely).
- Match the original's register-level return: File_ReadByte/ReadShort load
  AL/AX over File_Read's result, so callers may test all of EAX. Return 32
  bits zero-extended.
- Re-read Ghidra's control flow against the assembly: TreeFile_FindEntry
  returns the node's offset directly when it lies past the names section;
  the decompiled loop made that easy to misread.
- Tests must use realistic inputs: names stored in an archive are only the
  hash-collision cases, so testing with them alone missed the common path.
- File_ReportError is variadic: most callers pass the file (printed with %s).
- Ghidra's "void" is not proof: Vec3_Cross and File_WriteByte/WriteLong
  leave a value in EAX that callers use. Run tools/check_void_returns.py
  after adding void ports, and have tests compare return values too.
- Shared global state (block list, file cache) can't be tested side by
  side; run original and port sequentially from the same state.
- File_Seek does an OS seek; memory files are positioned by setting pos.
- In-game checks: the mouse steers the ship, so centre it before comparing
  flights with and without hooks.
- Several movie decompiles were wrong or truncated (MoviePlayer_SeekBranch
  order, Gamma_HandleKeys, Movie_Play's lock re-take after RunFrames,
  QueueAudio/SigMovie_Init stack locals): port from the assembly.
- Tests must drive a component the way the game does: the streamer test
  first stalled because it never handed frames back (`released`, +0x9c) and
  drained AUDI and TEXT in a different order from RunFrames.
- Ghidra's SigMovie audio_read (+0xac) is the ring's write head and
  audio_write (+0xa8) its read head; frame_size (+0x64) holds TEXT pointers.

- Take string addresses from the disassembly, not from a file offset:
  .data strings sit 0x1a00 above their file offset (".iff" is 0x4a3020,
  file offset 0xa1620). The wrong one gave the "Application files could
  not be found" dialog.

## Original bugs seen (keep in the hook port, fix in the clean port)
- TerrainView_HeightAt reads uninitialised stack when the triangle it
  finds does not start at the point's cell (the port uses a flat plane at
  the vertex height there).
- TerrainView_Draw still draws after a failed face allocation; steep
  terrain slopes round the normal's z to 0 and FixedDiv faults.
- AnimTex_LoadNames is fatal (0x4a7f44) when given a path, and
  TerrainTextures_Load passes one for 0x80-flag records.
- Raster_FillGouraudDither keeps a first edge going up (the other fillers
  abort the polygon); its count runs negative and never ends the edge.
- Raster_ClipAndDrawPoly writes past n in the caller's vertex array, and
  long non-convex polygons can run 0x4a75c8 into the flags after it.
- Palette_FindBrightest/FindClosestGray stop at colour 254 (the loop bound
  is the last byte of the palette, not the end).
- Palette_SelectFadeLevel indexes its table with a negative depth unchecked.
- Keymap_Load (00403d40) appends "keycode" to an uninitialised stack buffer
  and leaves its IffFile's parent field uninitialised: the open fails and
  default keys are used.

- TanLookup (0046f1bc) adds 0x5a0 to bx instead of the angle for a
  negative input (the caller's ebx changes; the angle stays negative and
  the table is read before its start). Its one caller does not use ebx.
- Asin/AcosLookup return their incoming eax for |x| > 1 (reached only for
  x = INT_MIN).
- LaserApprInst_ctor calls the quad-face ctor even when the face
  allocation failed (this = 0).
- Int_MulDiv (0046eade) faults (idiv overflow) when a*b/c does not fit in
  32 bits; laser and sprite projections depend on the 0xa00 near limit.

- SuprTriFlatLit_Init (0042cba0) copies the lit colour from mat +0x38,
  where a SUPR triangle mat keeps its sub-appearance pointer (the colour
  is at +0x40). No shipped model has a SUPR triangle.
- SuprFaceAppr_dtor (00431440) frees the vertex cache twice; the SUPR mat
  ctors write through a null sub-appearance if its allocation failed.
- FighterDynamics_Update leaves the pitch / yaw factors stale for the
  player with turning off (ship +0xe8); CapitalDynamics_Update leaves the
  pitch factor stale at a zero pitch rate and clamps roll by the yaw rate.
  The port uses 0.
- FighterWeapons_ApplyLoadout passes a stack mount record whose unset
  bytes are stale (m[9] for loadout type 8); type -1 adds its count at
  weapons -0x10. The port zeroes the record.
- FighterWeapons_NextSubTarget reads the target's components with no
  target; FighterWeapons_Update reads a selected rail's missile unchecked.
- World_Load leaves PALQ name byte 8 stale; World_ReadLights passes stale
  stack bytes (Light_ctor uses only the low byte).
- The game heap runs out after loading about 25 big models in a row
  without play in between ("malloc() failed"): test loads go to an arena.

## Open issues
- Terrain: WC3PORT_TERRAIN_AB=1 gave "same" for ALCOR, REACTOR, TSTPLNT
  and KILRAH (2026-12-29); terrain draws in flight like the original.
- Wine reports the file/stream lock 0x4a9a80 (File_Read, movie and music
  threads) held by the main thread for 60 s after start-up. Unclear whether
  it is a Win9x timing assumption or a real deadlock.
- XANLIB.DLL is still loaded (the exe imports it) but nothing in it is
  called. Not exercised by any test: __STREAMHANDLER::initStreamer by file
  name (the movie code opens by callbacks), the WAV stream's flag-2
  unbuffered reopen, and readNextVideoFrame on a WAV stream with flag 2.
  One of four in-play runs lost the :10 Xephyr during the launch movie;
  it did not happen again.
- CDnMOVIE.TRE movies have a 4-byte INDX (one branch; scenes are
  BRCH-separated segments played in sequence); MOVIES.TRE movies (SC_200-205,
  JUMP, LIFT) have real INDX branch tables. Checked in play: a Rollins
  campaign choice (BRANCH1 entry 0) played the matching scene.
- Original quirks kept: QueueAudio locks the sound buffer from offset 0 but
  writes at block_pos; Movie_FadeOut writes 3 bytes past the palette;
  Movie_Play takes (name, 1, language, sound, fade, 0x12f, 0x87) and stores the font byte in its (unused) argument 2's slot and
  passes that slot to MovieText_SelectFont.

## Flying a mission straight from the command line
    ./run.sh 5 -Mitchell -Safe -MMISNLG04 -C3
- The first number is the game state (5 = campaign mission). Game_Init
  throws the state, scene and mission away again unless debug keys are on
  (-Mitchell). A second -M gives the mission name (flown in place of the
  LOOKMISN lookup). -Safe (with debug keys) = invulnerable (not against
  the ground). -C<n> picks the CD set in WC3.CON: the planet elevation
  PAKs are ALCOR.ELV on CD3, KILRAH/REACTOR.ELV on CD4.
- Planet missions: MISNLG04 (Alcor, -C3), MISNM02G (reactor), MISNN01G
  (TSTPLNT), MISNP004 (Kilrah), all -C4. Asteroid fields: worlds WRLDD1,
  I1, L2... (see the ASTR chunks).
- -W<slot> (boot into a save) ends on a black screen even unhooked.

## Test runs beside play

run.sh takes XDISP=10 (another nested Xephyr) and WC3PORT_LOG=<name> (log
file in run/), so test runs don't disturb a game being played on :9.
Xephyr lists a 480x640 mode before 640x480, so Wine's switch to 640x480
rotated the window's picture 90 degrees counter-clockwise (screenshots of
the root window looked right). run.sh now runs a watcher that sets the
display back to 640x480, unrotated. Turning off Wine's XRandR instead
(UseXRandR=N) makes the game draw at quarter size: don't.
Don't put the text "Xephyr :10" in the same shell command that runs a
script doing `pkill -f "Xephyr :10"`: pkill matches its own caller.
