/* Memory blocks, the file cache and the .tre decompressors.
   Ported from WC3W.EXE 0x484740-0x4866f0.

   MemBlock (the game's "CVMManager"): a 12-byte handle whose `bits` hold a
   VirtualAlloc'd pointer (a size dword, then the data) and two flags:
   1 = the handle owns the memory, 2 = purgeable: a file name follows the
   handle (NamedMemBlock) and MemBlock_Touch reloads the data from it when
   the pointer is null. MemBlock_FreeAll purges every block. All handles are
   on one circular list (g_MemBlockList), touched ones moved to the front. A
   handle holding another's pointer without bit 1 set is a weak copy:
   releasing the owner clears the pointer in every copy.

   FileCache: per root file, a ring of cached byte ranges (MemBlocks), most
   recently used first; the cache is trimmed to g_FileCacheLimit bytes after
   every read, and the last read keeps a 4 KB window in g_CacheWinBuf. Files
   flagged 1 (cached) in read mode read through it. An unpacked .tre member
   is a memory file whose one cache block is a weak copy of the decoded data.

   Decoders: LZW (9-12 bit codes, 0x100 reset, 0x101 end, 3-byte dictionary
   entries {u16 prefix, u8 char}) and RefPack (2/3/4-byte copy commands,
   0xe0-0xfb literal runs, 0xfc-0xff end). Both are hand-written assembly in
   the original; they read the first input block from the caller and refill
   the same buffer from the archive as they go. Their refill helpers
   (00486248, 0048643c) return through registers and the carry flag and are
   only called by the decoders, so they are ported as internal functions and
   not hooked.

   The heap these call (Mem_Alloc, Mem_Calloc, Mem_Free) is in heap.c;
   operator new and delete are the CRT's and still original. */
#include "../api.h"
#include "../crt.h"

#define g_MemBlockList GLOBAL(0x004a7ea4, MemBlock *P32)
#define g_MemBlockMaxSize GLOBAL(0x004a7ea8, s32)
#define g_FileCacheBytes GLOBAL(0x004a7e80, s32)
#define g_FileCacheLimit GLOBAL(0x004a7e84, s32)
#define g_FileCacheList GLOBAL(0x004a7e88, CacheEntry *P32)
#define g_FileCacheOn GLOBAL(0x004a7e8c, u8)          /* first byte of a static object */
#define g_CacheWinBuf GLOBAL(0x004a7e90, u8 *P32)        /* 0x1000 bytes */
#define g_CacheWinFile GLOBAL(0x004a7e94, FileBase *P32)
#define g_CacheWinStart GLOBAL(0x004a7e98, s32)
#define g_CacheWinEnd GLOBAL(0x004a7e9c, s32)
#define g_FileCacheBusy GLOBAL(0x004a7ea0, u8)
#define g_hInstance GLOBAL(0x004a7e64, HANDLE P32)
typedef void(__cdecl *FatalErrorFn)(const char *, u32, u32);
#define g_FatalErrorHook NAT(GLOBAL(0x004a09d4, FatalErrorFn P32))
#define g_TreeFiles ((TreeFile *P32 *)0x004b2518)
#define g_TreeFilesInit GLOBAL(0x004a7e70, u8)
#define FILE_WINDOW_VALID 0x80                        /* FileBase.flags */

#define Mem_Alloc ORIG(0x00480b0b, void *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Mem_Calloc ORIG(0x00480dae, void *(__cdecl *)(u32, u32))
#define operator_delete ORIG(0x00490810, void(__cdecl *)(void *))

#define PTR(b) ((b)->bits & ~3u)

s32 __cdecl MemBlock_Reload(MemBlock *b, char fatal);
void __thiscall MemBlock_Move(MemBlock *d, MemBlock *s);
MemBlock *__thiscall MemBlock_Share(MemBlock *d, MemBlock *s);

/* ---- Win32 memory */
/* 00485fb0 */ void *__cdecl Mem_VirtualAlloc(u32 n) { return VirtualAlloc(0, n, 0x1000, 4); }
/* 00485fd0 */ void __cdecl Mem_VirtualFree(void *p) { VirtualFree(p, 0, 0x8000); }
/* 00485ff0 */ u32 __cdecl Mem_GetAvailPhys(void) {
  MEMORYSTATUS m; m.dwLength = 0x20; GlobalMemoryStatus(&m); return m.dwAvailPhys;
}

/* 00485d80: fatal error with a message from the exe's string table. */
void __cdecl Lib_FatalResString(u32 id, u32 a, u32 b) {
  char buf[64];
  LoadStringA(g_hInstance, id, buf, 64);
  if (g_FatalErrorHook) g_FatalErrorHook(buf, a, b);
}

/* ---- the block list */
/* 00485ca0: insert at the tail (just before the head). */
void __cdecl MemBlockList_Insert(MemBlock *b) {
  MemBlock *h = g_MemBlockList;
  if (h) { b->next = h; b->prev = h->prev; h->prev->next = b; h->prev = b; return; }
  g_MemBlockList = b; b->prev = b; b->next = b;
}
/* 00485c60 */
void __cdecl MemBlockList_Remove(MemBlock *b) {
  MemBlock *h = g_MemBlockList;
  if (h == b) { g_MemBlockList = 0; if (h != b->next) g_MemBlockList = b->next; }
  b->next->prev = b->prev; b->prev->next = b->next;
}
/* 00485ce0 */ void __cdecl MemBlockList_PushFront(MemBlock *b) { MemBlockList_Insert(b); g_MemBlockList = b; }
/* 00485b40 */ void __cdecl MemBlock_Register(MemBlock *b) { MemBlockList_Insert(b); }
/* 00485b50 */ void __cdecl MemBlock_Unregister(MemBlock *b) { MemBlockList_Remove(b); }
/* 00485b60: every handle holding pointer `old` gets `new_`, flags kept. */
void __cdecl MemBlockList_ReplacePtr(u32 old, u32 new_) {
  u32 o = old & ~3u, n = new_ & ~3u;
  MemBlock *b = g_MemBlockList;
  if (!b) return;
  do {
    if (PTR(b) == o) b->bits = n | (b->bits & 3);
    b = b->next;
  } while (b != g_MemBlockList);
}

/* 00485c10: free owned memory (clearing every copy of the pointer) and move
   the handle to the tail; a non-owner just drops its pointer. */
void __cdecl MemBlock_Release(MemBlock *b) {
  u32 v = b->bits;
  if (v & 1) {
    if (v & ~3u) Mem_VirtualFree((void *)(v & ~3u));
    MemBlockList_Remove(b);
    MemBlockList_Insert(b);
    MemBlockList_ReplacePtr(b->bits, 0);
    return;
  }
  b->bits = v & 2;
}

/* 00485d00: 1 on success. Failure is fatal unless the block is purgeable;
   a size over the pool limit is reported first (0x1217). */
s32 __cdecl MemBlock_AllocImpl(MemBlock *b, s32 size) {
  s32 ok = 0;
  MemBlock_Release(b);
  if (size > g_MemBlockMaxSize) Lib_FatalResString(0x1217, 0, 0);
  else {
    u32 *p = Mem_VirtualAlloc(size + 4);
    if (p) { ok = 1; b->bits |= (u32)p | 1; *p = size; }
  }
  if (!ok && !(b->bits & 2)) Lib_FatalResString(0x121f, 0, 0);
  return ok;
}

/* 00485dd0 */ s32 __cdecl MemBlock_SetLimits(u32 unused, s32 max_size) { g_MemBlockMaxSize = max_size; return 0; }

/* 00485de0: the data pointer (reloading a purged block), and mark used. */
void *__cdecl MemBlock_Touch(MemBlock *b) {
  u8 *r = 0;
  u32 p = PTR(b);
  if (!p) {
    if ((b->bits & 2) && MemBlock_Reload(b, 1)) r = (u8 *)PTR(b) + 4;
  } else r = (u8 *)p + 4;
  if (g_MemBlockList != b) { MemBlockList_Remove(b); MemBlockList_PushFront(b); }
  return r;
}

/* 00485e90: purge: free all owned memory. Flags stay (bit 0 included). */
void __cdecl MemBlock_FreeAll(void) {
  MemBlock *b = g_MemBlockList;
  if (!b) return;
  do {
    if (b->bits & 1) Mem_VirtualFree((void *)PTR(b));
    b->bits &= 3;
    b = b->next;
  } while (b != g_MemBlockList);
}

/* 00485100: the child block of an open archive member named `name`. */
MemBlock *__cdecl TreeFile_FindChildBlock(const char *name) {
  MemBlock *r = 0;
  if (!g_TreeFilesInit) return 0;
  for (int t = 0; t < 8 && !r; t++) {
    TreeFile *tr = g_TreeFiles[t];
    if (!tr) continue;
    for (int i = 0; i < 8; i++) {
      const char *c = tr->child_names[i];   /* the member's FileBase: name first */
      if (c && str_cmp(c, name) == 0) { r = &tr->children[i]; break; }
    }
  }
  return r;
}

/* 004860a0 */
u32 __thiscall File_ReadMemBlock(FileBase *f, MemBlock *b, u32 n) { return File_Read(f, MemBlock_GetPtr(b), n); }

/* 00485ec0: load a purgeable block from its file. An archive member that
   was unpacked on open hands over its decoded block; any other file is read
   into a new allocation. */
s32 __cdecl MemBlock_Reload(MemBlock *b, char fatal) {
  NamedMemBlock *nb = (NamedMemBlock *)b;
  s32 r = 0;
  FileBase f;
  mem_set(&f, 0, sizeof f);
  if (File_Open(&f, nb->name, 1, fatal, 0) == 1) {
    MemBlock *child = TreeFile_FindChildBlock(nb->name);
    if (!child) {
      if (!MemBlock_AllocImpl(b, f.size) && fatal) Lib_FatalResString(0x121f, 0, 0);
      if (!PTR(b)) goto done;
      File_ReadMemBlock(&f, b, f.size);
    } else {
      MemBlock_Move(b, child);
      str_cpy(nb->name, f.name);
    }
    r = 1;
  }
done:
  File_Close(&f);
  return r;
}

/* ---- handle methods */
/* 00484760 */ MemBlock *__fastcall MemBlock_ctor(MemBlock *b) { b->bits = 0; MemBlock_Register(b); return b; }
/* 004847a0 */ void __fastcall MemBlock_Free(MemBlock *b) { if (b->bits & 1) MemBlock_Release(b); b->bits &= 2; }
/* 00484780 */ void __fastcall MemBlock_dtor(MemBlock *b) { MemBlock_Free(b); MemBlock_Unregister(b); }
/* 004847c0 */ s32 __thiscall MemBlock_Alloc(MemBlock *b, s32 size) { return MemBlock_AllocImpl(b, size); }
/* 004847e0 */ void *__fastcall MemBlock_GetPtr(MemBlock *b) { return MemBlock_Touch(b); }
/* 004847f0 */ u32 __fastcall MemBlock_GetSize(MemBlock *b) { u32 *p = MemBlock_Touch(b); return p ? p[-1] : 0; }

/* Shared start of Move and Share: drop d's data, then carry the name over
   between purgeable blocks (a purgeable source is loaded first when d is
   not purgeable, so d gets a valid pointer). */
static void memblock_take(MemBlock *d, MemBlock *s) {
  MemBlock_Free(d);
  if (!(d->bits & 2)) { if (s->bits & 2) MemBlock_Touch(s); }
  else if (!(s->bits & 2)) ((NamedMemBlock *)d)->name[0] = 0;
  else mem_cpy(((NamedMemBlock *)d)->name, ((NamedMemBlock *)s)->name, 80);
}
/* 00484850: d takes s's pointer and ownership. */
void __thiscall MemBlock_Move(MemBlock *d, MemBlock *s) {
  memblock_take(d, s);
  d->bits |= s->bits & ~2u;
  s->bits &= ~1u;
}
/* 004848b0: d becomes a weak copy of s's pointer. */
MemBlock *__thiscall MemBlock_Share(MemBlock *d, MemBlock *s) {
  memblock_take(d, s);
  d->bits |= s->bits & ~3u;
  return d;
}

/* Lock hooks left over from the DOS virtual memory manager: no-ops. */
/* 00484810 */ void __fastcall MemBlock_LockAll(void *unused) {}
/* 00484820 */ void __fastcall MemBlock_UnlockAll(void *unused) {}
/* 00484830 */ void __thiscall Mem_Nop_00484830(void *unused, u32 arg) {}
/* 00485e40 */ s32 __cdecl Mem_Nop_00485e40(void) { return 0; }
/* 00485e50 */ s32 __cdecl Mem_Nop_00485e50(void) { return 0; }
/* 00485e60 */ void __cdecl Mem_Nop_00485e60(void) {}
/* 00485e70 */ void __cdecl Mem_Nop_00485e70(void) {}
/* 00485e80 */ void __cdecl Mem_Nop_00485e80(void) {}
/* 00485b30 */ void __cdecl Mem_Nop_00485b30(void) {}

/* ---- file cache */
/* 00485430 */
void __cdecl Ring_InsertTail(Ring *P32 *h, Ring *n) {
  if (!n) return;
  if (*h) { n->next = *h; n->prev = (*h)->prev; (*h)->prev->next = n; (*h)->prev = n; return; }
  *h = n; n->prev = n; n->next = n;
}
/* 00485410 */ void __cdecl Ring_InsertHead(Ring *P32 *h, Ring *n) { if (n) { Ring_InsertTail(h, n); *h = n; } }
/* 00485470 */
void __cdecl Ring_Unlink(Ring *P32 *h, Ring *n) {
  if (!n) return;
  if (*h == n) { Ring *nx = n->next; *h = 0; if (nx != n) *h = nx; }
  n->next->prev = n->prev; n->prev->next = n->next;
}
#define RING(p) ((Ring *P32 *)(p))

/* 004853d0 */
CacheEntry *__cdecl FileCache_Find(const char *name) {
  CacheEntry *e = g_FileCacheList;
  if (!e) return 0;
  while (str_icmp(name, e->name)) { e = e->next; if (e == g_FileCacheList) return 0; }
  return e;
}

static void cache_block_delete(CacheEntry *e, CacheBlock *b) {
  Ring_Unlink(RING(&e->blocks), (Ring *)b);
  if (b->mb.bits & 1) g_FileCacheBytes -= b->size;
  MemBlock_dtor(&b->mb);
  operator_delete(b);
}

/* 004854b0: drop a file's cache entry and blocks. */
s32 __cdecl FileCache_Remove(const char *name) {
  CacheEntry *e = FileCache_Find(name);
  if (!e) return 0;
  while (e->blocks) cache_block_delete(e, e->blocks);
  Ring_Unlink(RING(&g_FileCacheList), (Ring *)e);
  operator_delete(e);
  return 1;
}

/* 00485540: the entry of f's root file, created (most recent) if new. */
CacheEntry *__cdecl FileCache_FindOrAdd(FileBase *f) {
  const char *name = f->root ? (const char *)f->root->name : f->name;   /* (a cast: clang miscompiles a ?: mixing __ptr32 and native pointers) */
  CacheEntry *e = FileCache_Find(name);
  if (!e) {
    e = Mem_Calloc(0x60, 1);
    if (e) { Ring_InsertHead(RING(&g_FileCacheList), (Ring *)e); str_ncpy(e->name, name, 0x4f); }
  }
  return e;
}

/* 004855a0: add a weak copy of `src` as f's bytes [off, off+size). */
void __cdecl FileCache_AddBlock(FileBase *f, s32 off, s32 size, MemBlock *src) {
  CacheEntry *e = FileCache_FindOrAdd(f);
  if (!e) return;
  CacheBlock *b = Mem_Calloc(0x1c, 1);
  if (!b) return;
  MemBlock_ctor(&b->mb);
  b->start = f->base_offset + off;
  b->size = size;
  MemBlock_Share(&b->mb, src);
  Ring_InsertHead(RING(&e->blocks), (Ring *)b);
}

/* 00485610: evict least recently used blocks until under the limit. An
   entry is evictable unless pinned or its newest block is a weak copy. */
void __cdecl FileCache_Trim(void) {
  while (g_FileCacheLimit < g_FileCacheBytes) {
    CacheEntry *e = g_FileCacheList;
    if (!e) return;
    int found = 0;
    do {
      e = e->prev;
      if (!e->pinned && (!e->blocks || (e->blocks->mb.bits & 1))) { found = 1; break; }
    } while (e != g_FileCacheList);
    if (!found) return;
    if (e->blocks) {
      cache_block_delete(e, e->blocks->prev);
      if (e->blocks) continue;
    }
    Ring_Unlink(RING(&g_FileCacheList), (Ring *)e);
    operator_delete(e);
  }
}

/* 004856f0: copy up to n bytes at f's position from cached blocks into *dst
   (advancing both); stops at the first byte not cached. */
s32 __cdecl FileCache_ReadBlocks(FileBase *f, CacheEntry *e, s32 n, u8 *P32 *dst) {
  s32 total = 0;
  if (!e || !n) return 0;
  for (;;) {
    CacheBlock *h = e->blocks, *b = h;
    s32 at = f->base_offset + f->pos;
    if (!h) return total;
    while (at < b->start || b->size + b->start <= at) { b = b->next; if (b == h) return total; }
    s32 k = b->size - at + b->start;
    if (n < k) k = n;
    u8 *p = MemBlock_GetPtr(&b->mb);
    mem_cpy(*dst, p + (at - b->start), k);
    f->pos += k; total += k; *dst += k; n -= k;
    if (e->blocks != b) { Ring_Unlink(RING(&e->blocks), (Ring *)b); Ring_InsertHead(RING(&e->blocks), (Ring *)b); }
    if (!n) return total;
  }
}

static void window_set(FileBase *f, s32 start, s32 end) {
  g_CacheWinStart = start; g_CacheWinEnd = end; g_CacheWinFile = f;
  f->flags |= FILE_WINDOW_VALID;
}

/* 004857f0: read through the cache; returns the bytes read (0 when the
   cache is off or busy: File_Read then reads the file itself, which is how
   the cache's own reads below get through). Misses are read in blocks of up
   to 32 KB. */
u32 __cdecl File_ReadMemory(FileBase *f, void *buf, u32 n) {
  u8 *P32 dst = buf;
  if (g_FileCacheBusy || !g_FileCacheOn) return 0;
  g_FileCacheBusy = 1;
  if (g_CacheWinFile == f && (f->flags & FILE_WINDOW_VALID)) {
    s32 pos = f->pos, off = pos - g_CacheWinStart;
    if (off >= 0 && (s32)n <= g_CacheWinEnd - pos) {
      f->pos = pos + n;
      mem_cpy(dst, g_CacheWinBuf + off, n);
      g_FileCacheBusy = 0;
      return n;
    }
  }
  u32 total = 0;
  if (n && dst) {
    CacheEntry *e = FileCache_FindOrAdd(f);
    if (e) {
      if (e != g_FileCacheList) { Ring_Unlink(RING(&g_FileCacheList), (Ring *)e); Ring_InsertHead(RING(&g_FileCacheList), (Ring *)e); }
      while (n) {
        s32 got = FileCache_ReadBlocks(f, e, n, &dst);
        total += got; n -= got;
        if (!n) {
          s32 pos = f->pos; u8 *P32 w = g_CacheWinBuf;
          s32 wn = FileCache_ReadBlocks(f, e, 0x1000, &w);
          f->pos = pos;
          if (wn) window_set(f, pos, f->pos + wn);
          break;
        }
        s32 chunk = f->size - f->pos;
        if (chunk > 0x8000) chunk = 0x8000;
        CacheBlock *b = Mem_Calloc(0x1c, 1);
        if (!b) break;
        MemBlock_ctor(&b->mb);
        if (!MemBlock_Alloc(&b->mb, chunk)) { MemBlock_dtor(&b->mb); operator_delete(b); break; }
        u8 *p = MemBlock_GetPtr(&b->mb);
        b->start = f->base_offset + f->pos;
        s32 save = f->pos;
        chunk = File_Read(f, p, chunk);
        f->pos = save;
        b->size = chunk;
        g_FileCacheBytes += chunk;
        Ring_InsertHead(RING(&e->blocks), (Ring *)b);
        if ((s32)n <= chunk) {
          s32 wn = chunk > 0xfff ? 0x1000 : chunk;
          window_set(f, f->pos, f->pos + wn);
          mem_cpy(g_CacheWinBuf, p, wn);
        }
        if ((s32)n < chunk) chunk = n;
        mem_cpy(dst, p, chunk);
        dst += chunk; n -= chunk; total += chunk; f->pos += chunk;
      }
    }
  }
  FileCache_Trim();
  g_FileCacheBusy = 0;
  return total;
}

/* 00486020: open a MemBlock as a read-only memory file. */
s32 __thiscall File_OpenMemBlock(FileBase *f, const char *name, MemBlock *b) {
  if (f->is_open) File_Close(f);
  str_ncpy(f->name, name, 0x4f);
  str_upr(f->name);
  f->pos = 0; f->os_pos = 0; f->base_offset = 0;
  f->parent = 0; f->root = 0;
  f->mode = 1;
  u32 size = MemBlock_GetSize(b);
  f->size = size;
  f->flags |= 0x41;
  f->is_open = 1;
  FileCache_AddBlock(f, 0, size, b);
  return f->is_open;
}

/* 00484740 */ u32 __cdecl File_ReadC(FileBase *f, void *buf, u32 n) { return File_Read(f, buf, n); }

/* 00485ae0 / 00485b00: static constructor and destructor of the cache
   object at 0x4a7e8c (run by the C runtime, before the hooks go in). */
u8 *__fastcall FileCache_StaticInit(u8 *self) { *self = 0; g_CacheWinBuf = Mem_Alloc(0x1000); return self; }
void __cdecl FileCache_StaticExit(void) { Mem_Free(g_CacheWinBuf); g_CacheWinBuf = 0; }

/* ---- RefPack (004862f0) */
static struct { FileBase *P32 file; u32 remaining; u8 *P32 buf; u32 end; } rp;

/* 00486248: refill the input buffer from the archive, keeping the unread
   tail [in, end) at its start. Returns 1 when the input is exhausted. */
static int rp_refill(const u8 **in) {
  if (!rp.file || !rp.remaining) return 0;
  s32 tail = rp.end - (u32)*in;
  u8 save[16];
  for (s32 k = 0; k < tail; k++) save[k] = (*in)[k];
  u32 want = (rp.end - (u32)rp.buf) - tail;
  if (want > rp.remaining) want = rp.remaining;
  u32 got = File_Read(rp.file, rp.buf + tail, want);
  for (s32 k = 0; k < tail; k++) rp.buf[k] = save[k];
  rp.remaining -= got;
  if (!got && !tail) return 1;
  *in = rp.buf;
  return 0;
}

/* dst: output; src/got: the first `got` input bytes; total: packed size. */
s32 __cdecl RefPack_Decode(u8 *dst, u8 *src, s32 total, s32 got, FileBase *file) {
  rp.file = file;
  rp.remaining = total - got;
  rp.buf = src;
  u32 end = (u32)src + got;
  if (end <= (u32)src) end = 0xffffffff;
  rp.end = end;
  u32 limit = end - 7;
  const u8 *s = src; u8 *d = dst;
  for (;;) {
    if ((u32)s > limit && rp_refill(&s)) break;
    u32 c = *s++;
    if (!(c & 0x80)) {                 /* 0ooxxxll oooooooo */
      u32 b1 = *s++;
      for (u32 k = c & 3; k; k--) *d++ = *s++;
      const u8 *r = d - (((c & 0x60) << 3) + b1 + 1);
      for (u32 k = ((c & 0x1c) >> 2) + 3; k; k--) *d++ = *r++;
    } else if (!(c & 0x40)) {          /* 10xxxxxx lloooooo oooooooo */
      u32 b1 = s[0], b2 = s[1];
      s += 2;
      for (u32 k = b1 >> 6; k; k--) *d++ = *s++;
      const u8 *r = d - (((b1 & 0x3f) << 8) + b2 + 1);
      for (u32 k = (c & 0x3f) + 4; k; k--) *d++ = *r++;
    } else if (!(c & 0x20)) {          /* 110oxxll oooooooo oooooooo xxxxxxxx */
      u32 b1 = s[0], b2 = s[1], b3 = s[2];
      s += 3;
      for (u32 k = c & 3; k; k--) *d++ = *s++;
      const u8 *r = d - ((((c & 0x10) >> 4) << 16) + (b1 << 8) + b2 + 1);
      for (u32 k = b3 + 5 + ((c & 0xc) << 6); k; k--) *d++ = *r++;
    } else {                           /* 111xxxxx: literals */
      u32 n = ((c & 0x1f) << 2) + 4;
      if (n > 0x70) {                  /* 0xfc-0xff: last 0-3 literals, end */
        for (u32 k = c & 3; k; k--) *d++ = *s++;
        break;
      }
      if ((u32)s + n > limit) {
        s32 over = (s32)((u32)s + n - limit) - 7;   /* bytes past the buffer end */
        if (over > 0) {
          for (u32 k = n - over; k; k--) *d++ = *s++;
          if (rp_refill(&s)) break;
          n = over;
        }
      }
      for (; n; n--) *d++ = *s++;
    }
  }
  return d - dst;
}

/* ---- LZW (00486549) */
static struct {
  u8 *P32 dict; FileBase *P32 file; u32 remaining;
  const u8 *P32 in; u8 *P32 buf; u32 limit;
  u32 bitpos, nbits, max, mask, next, prev, first;
} lz;
static u8 lz_stack[0x4000];

/* 0048643c: next code; returns 1 when the input is exhausted. */
static int lz_code(u32 *code) {
  const u8 *s = lz.in;
  if ((u32)s > lz.limit && lz.file && lz.remaining) {
    s32 tail = lz.limit + 3 - (u32)s;
    u8 save[4];
    for (s32 k = 0; k < tail; k++) save[k] = s[k];
    u32 want = (lz.limit + 3 - (u32)lz.buf) - tail;
    if (want > lz.remaining) want = lz.remaining;
    u32 got = File_Read(lz.file, lz.buf + tail, want);
    for (s32 k = 0; k < tail; k++) lz.buf[k] = save[k];
    lz.remaining -= got;
    if (!got && !tail) { *code = 0; return 1; }
    lz.in = s = lz.buf;
  }
  u32 v = ((u32)s[0] | (u32)s[1] << 8 | (u32)s[2] << 16) >> lz.bitpos;
  *code = v & 0xffff & lz.mask;
  u32 bits = lz.bitpos + lz.nbits;
  lz.in = s + (bits >> 3);
  lz.bitpos = bits & 7;
  return 0;
}
static void lz_reset(void) { lz.nbits = 9; lz.mask = 0x1ff; lz.max = 0x200; lz.next = 0x102; }
static void lz_set(u32 code, u32 prefix, u32 ch) {
  u8 *e = lz.dict + code * 3;
  e[0] = (u8)prefix; e[1] = (u8)(prefix >> 8); e[2] = (u8)ch;
}

s32 __cdecl Lzw_Decode(u8 *dst, u8 *src, s32 total, s32 got, FileBase *file) {
  if (!lz.dict) lz.dict = VirtualAlloc(0, 0x3ffe, 0x1000, 4);   /* 0048652f */
  lz.remaining = total - got;
  lz.in = src; lz.buf = src;
  u32 lim = (u32)src + got - 3;
  if (lim <= (u32)src) lim = 0xffffffff;
  lz.limit = lim;
  lz.file = file;
  lz.prev = 0; lz.bitpos = 0; lz.first = 0;
  lz_reset();
  u8 *out = dst;
  for (;;) {
    u32 c;
    if (lz_code(&c) || c == 0x101) break;
    if (c == 0x100) {
      lz_reset();
      if (lz_code(&c)) break;
      lz.prev = c; lz.first = c;
      *out++ = (u8)c;
      continue;
    }
    u32 cur = c, x = c, sp = 0;
    if ((s32)c >= (s32)lz.next) {      /* code not in the table yet */
      lz_stack[sp++] = (u8)lz.first;
      lz_set(c, lz.prev, lz.first);
      x = lz.prev;
    }
    while (x & 0xff00) {
      const u8 *e = lz.dict + x * 3;
      if (sp < sizeof lz_stack) lz_stack[sp++] = e[2];
      x = e[0] | e[1] << 8;
    }
    lz.first = x;
    if (sp < sizeof lz_stack) lz_stack[sp++] = (u8)x;   /* full only on corrupt input */
    while (sp) *out++ = lz_stack[--sp];
    lz_set(lz.next, lz.prev, lz.first);
    lz.next++;
    lz.prev = cur;
    if ((s32)lz.next >= (s32)lz.max && lz.nbits != 12) { lz.nbits++; lz.max <<= 1; lz.mask = lz.mask * 2 + 1; }
  }
  return out - dst;
}

const Hook mem_hooks[] = {
  {0x00484740, (void *)File_ReadC, "File_ReadC"},
  {0x00484760, (void *)MemBlock_ctor, "MemBlock_ctor"},
  {0x00484780, (void *)MemBlock_dtor, "MemBlock_dtor"},
  {0x004847a0, (void *)MemBlock_Free, "MemBlock_Free"},
  {0x004847c0, (void *)MemBlock_Alloc, "MemBlock_Alloc"},
  {0x004847e0, (void *)MemBlock_GetPtr, "MemBlock_GetPtr"},
  {0x004847f0, (void *)MemBlock_GetSize, "MemBlock_GetSize"},
  {0x00484810, (void *)MemBlock_LockAll, "MemBlock_LockAll"},
  {0x00484820, (void *)MemBlock_UnlockAll, "MemBlock_UnlockAll"},
  {0x00484830, (void *)Mem_Nop_00484830, "Mem_Nop_00484830"},
  {0x00484850, (void *)MemBlock_Move, "MemBlock_Move"},
  {0x004848b0, (void *)MemBlock_Share, "MemBlock_Share"},
  {0x00485100, (void *)TreeFile_FindChildBlock, "TreeFile_FindChildBlock"},
  {0x004853d0, (void *)FileCache_Find, "FileCache_Find"},
  {0x00485410, (void *)Ring_InsertHead, "Ring_InsertHead"},
  {0x00485430, (void *)Ring_InsertTail, "Ring_InsertTail"},
  {0x00485470, (void *)Ring_Unlink, "Ring_Unlink"},
  {0x004854b0, (void *)FileCache_Remove, "FileCache_Remove"},
  {0x00485540, (void *)FileCache_FindOrAdd, "FileCache_FindOrAdd"},
  {0x004855a0, (void *)FileCache_AddBlock, "FileCache_AddBlock"},
  {0x00485610, (void *)FileCache_Trim, "FileCache_Trim"},
  {0x004856f0, (void *)FileCache_ReadBlocks, "FileCache_ReadBlocks"},
  {0x004857f0, (void *)File_ReadMemory, "File_ReadMemory"},
  {0x00485ae0, (void *)FileCache_StaticInit, "FileCache_StaticInit"},
  {0x00485b00, (void *)FileCache_StaticExit, "FileCache_StaticExit"},
  {0x00485b30, (void *)Mem_Nop_00485b30, "Mem_Nop_00485b30"},
  {0x00485b40, (void *)MemBlock_Register, "MemBlock_Register"},
  {0x00485b50, (void *)MemBlock_Unregister, "MemBlock_Unregister"},
  {0x00485b60, (void *)MemBlockList_ReplacePtr, "MemBlockList_ReplacePtr"},
  {0x00485c10, (void *)MemBlock_Release, "MemBlock_Release"},
  {0x00485c60, (void *)MemBlockList_Remove, "MemBlockList_Remove"},
  {0x00485ca0, (void *)MemBlockList_Insert, "MemBlockList_Insert"},
  {0x00485ce0, (void *)MemBlockList_PushFront, "MemBlockList_PushFront"},
  {0x00485d00, (void *)MemBlock_AllocImpl, "MemBlock_AllocImpl"},
  {0x00485d80, (void *)Lib_FatalResString, "Lib_FatalResString"},
  {0x00485dd0, (void *)MemBlock_SetLimits, "MemBlock_SetLimits"},
  {0x00485de0, (void *)MemBlock_Touch, "MemBlock_Touch"},
  {0x00485e40, (void *)Mem_Nop_00485e40, "Mem_Nop_00485e40"},
  {0x00485e50, (void *)Mem_Nop_00485e50, "Mem_Nop_00485e50"},
  {0x00485e60, (void *)Mem_Nop_00485e60, "Mem_Nop_00485e60"},
  {0x00485e70, (void *)Mem_Nop_00485e70, "Mem_Nop_00485e70"},
  {0x00485e80, (void *)Mem_Nop_00485e80, "Mem_Nop_00485e80"},
  {0x00485e90, (void *)MemBlock_FreeAll, "MemBlock_FreeAll"},
  {0x00485ec0, (void *)MemBlock_Reload, "MemBlock_Reload"},
  {0x00485fb0, (void *)Mem_VirtualAlloc, "Mem_VirtualAlloc"},
  {0x00485fd0, (void *)Mem_VirtualFree, "Mem_VirtualFree"},
  {0x00485ff0, (void *)Mem_GetAvailPhys, "Mem_GetAvailPhys"},
  {0x00486020, (void *)File_OpenMemBlock, "File_OpenMemBlock"},
  {0x004860a0, (void *)File_ReadMemBlock, "File_ReadMemBlock"},
  {0x004862f0, (void *)RefPack_Decode, "RefPack_Decode"},
  {0x00486549, (void *)Lzw_Decode, "Lzw_Decode"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests: original vs port. The block list and the cache are
   globals shared with the rest of the game, so each test runs the same
   seeded script twice, once on the originals and once on the ports, from
   the same starting state, and compares the two traces. */
typedef struct {
  MemBlock *(__fastcall *P32 ctor)(MemBlock *);
  void(__fastcall *P32 dtor)(MemBlock *);
  void(__fastcall *P32 free_)(MemBlock *);
  s32(__thiscall *P32 alloc)(MemBlock *, s32);
  void *(__fastcall *P32 get_ptr)(MemBlock *);
  u32(__fastcall *P32 get_size)(MemBlock *);
  void(__thiscall *P32 move)(MemBlock *, MemBlock *);
  MemBlock *(__thiscall *P32 share)(MemBlock *, MemBlock *);
  void(__cdecl *P32 release)(MemBlock *);
  s32(__cdecl *P32 reload)(MemBlock *, char);
  s32(__cdecl *P32 lzw)(u8 *, u8 *, s32, s32, FileBase *);
  s32(__cdecl *P32 refpack)(u8 *, u8 *, s32, s32, FileBase *);
  u32(__thiscall *P32 read)(FileBase *, void *, u32);
  void(__thiscall *P32 seek)(FileBase *, s32);
  void(__fastcall *P32 close)(FileBase *);
  s32(__thiscall *P32 tre_open)(TreeFile *, const char *);
  s32(__thiscall *P32 open_child)(TreeFile *, FileBase *);
  s32(__cdecl *P32 cache_remove)(const char *);
} MemImpl;
static const MemImpl M_ORIG = {
  (void *)0x484760, (void *)0x484780, (void *)0x4847a0, (void *)0x4847c0, (void *)0x4847e0,
  (void *)0x4847f0, (void *)0x484850, (void *)0x4848b0, (void *)0x485c10, (void *)0x485ec0,
  (void *)0x486549, (void *)0x4862f0, (void *)0x483c50, (void *)0x484020, (void *)0x483b10,
  (void *)0x484a80, (void *)0x484d00, (void *)0x4854b0};
static const MemImpl M_PORT = {
  MemBlock_ctor, MemBlock_dtor, MemBlock_Free, MemBlock_Alloc, MemBlock_GetPtr,
  MemBlock_GetSize, MemBlock_Move, MemBlock_Share, MemBlock_Release, MemBlock_Reload,
  Lzw_Decode, RefPack_Decode, File_Read, File_Seek, File_Close,
  TreeFile_Open, TreeFile_OpenChild, FileCache_Remove};
#define TreeFile_ctor_orig ORIG(0x00484910, TreeFile *(__fastcall *)(TreeFile *))

#define TRACE_MAX 0x20000
static u32 g_tr[2][TRACE_MAX], g_trn[2];
static int g_ph;
static void tr(u32 tag, u32 v) {
  u32 n = g_trn[g_ph];
  if (n + 2 > TRACE_MAX) return;
  g_tr[g_ph][n] = tag; g_tr[g_ph][n + 1] = v; g_trn[g_ph] = n + 2;
}
static void tr_begin(int ph) { g_ph = ph; g_trn[ph] = 0; }
static int tr_compare(const char *what) {
  int bad = 0;
  if (g_trn[0] != g_trn[1]) { log_fmt("  %s: trace length orig %u port %u\n", what, g_trn[0] / 2, g_trn[1] / 2); bad++; }
  if (g_trn[0] >= TRACE_MAX - 2) log_fmt("  %s: trace full\n", what);
  u32 n = g_trn[0] < g_trn[1] ? g_trn[0] : g_trn[1];
  for (u32 k = 0; k < n; k += 2)
    if (g_tr[0][k] != g_tr[1][k] || g_tr[0][k + 1] != g_tr[1][k + 1])
      if (bad++ < 10) log_fmt("  %s: entry %u tag %x/%x: orig %x port %x\n", what, k / 2, g_tr[0][k], g_tr[1][k], g_tr[0][k + 1], g_tr[1][k + 1]);
  return bad;
}

static u32 g_seed;
static u32 rnd(void) { g_seed = g_seed * 1103515245u + 12345u; return g_seed >> 8; }
static u32 fnv_add(u32 h, const u8 *p, u32 n) { while (n--) h = (h ^ *p++) * 0x01000193u; return h; }
static u32 fnv(const u8 *p, u32 n) { return fnv_add(0x811c9dc5u, p, n); }
static u32 ring_len(const void *head) {
  const Ring *h = head, *r = h; u32 n = 0;
  if (r) do { n++; r = r->next; } while (r != h && n < 1000000);
  return n;
}
static u32 memlist_len(void) {
  MemBlock *h = g_MemBlockList, *b = h; u32 n = 0;
  if (b) do { n++; b = b->next; } while (b != h && n < 1000000);
  return n;
}

/* Saved game state the tests change. */
static MemBlock *g_head0;
static s32 g_save_max, g_save_limit; static u8 g_save_on;
static void state_begin(u8 cache_on) {
  g_save_max = g_MemBlockMaxSize; g_save_limit = g_FileCacheLimit; g_save_on = g_FileCacheOn;
  g_MemBlockMaxSize = 0x7fffffff;
  g_FileCacheOn = cache_on; g_FileCacheLimit = 0x20000;   /* the game's usual limit */
}
static void state_end(void) {
  g_MemBlockMaxSize = g_save_max; g_FileCacheLimit = g_save_limit; g_FileCacheOn = g_save_on;
  g_CacheWinFile = 0;
}
/* Same list rotation and no read window at the start of every phase. */
static void phase_begin(int ph) {
  tr_begin(ph);
  if (g_head0) g_MemBlockList = g_head0;
  else if (g_MemBlockList) log_str("  warning: block list not empty at phase start\n");
  g_CacheWinFile = 0; g_FileCacheBusy = 0;
}

static TreeFile g_tre;
static void tree_destroy(const MemImpl *X, TreeFile *t) {
  for (int k = 0; k < 8; k++) NAT(X->dtor)(&t->children[k]);
  for (int k = 0; k < 8; k++) if (g_TreeFiles[k] == t) g_TreeFiles[k] = 0;
}

/* -- decoders: every packed member of four archives, decoded from the
   original's first-block size (0x4000) and from two smaller ones so that
   refills happen often and with every tail length. */
#define DST_MAX 0x100000
static u8 *g_dst[2], *g_src[2];
static int t_decode(void) {
  static const char *arcs[] = {"GAMEFLOW.TRE", "OBJECTS.TRE", "MISSIONS.TRE", "CD1MISS.TRE", 0};
  static const u32 wins[] = {0x4000, 0x400, 0x101};
  int bad = 0, members = 0, lzw = 0, mism_size = 0;
  for (int x = 0; x < 2; x++) {
    if (!g_dst[x]) g_dst[x] = VirtualAlloc(0, DST_MAX, 0x1000, 4);
    if (!g_src[x]) g_src[x] = VirtualAlloc(0, 0x5000, 0x1000, 4);
    if (!g_dst[x] || !g_src[x]) return 1;
  }
  state_begin(0);
  for (int a = 0; arcs[a]; a++) {
    TreeFile_ctor_orig(&g_tre);
    if (NAT(M_ORIG.tre_open)(&g_tre, arcs[a]) != 1) { log_fmt("  %s: open failed\n", arcs[a]); bad++; tree_destroy(&M_ORIG, &g_tre); continue; }
    TreeHeader *hd = &g_tre.header;
    for (s32 e = hd->names_end; e + 8 <= hd->index_size; e += 8) {
      s32 *ent = (s32 *)(g_tre.index + e);
      s32 start = ent[0]; u32 size = (u32)ent[1];
      if ((s32)size >= 1) continue;
      s32 next = e + 8 < hd->index_size ? ent[2] : g_tre.file.size;
      s32 packed = next - start; u32 unpacked = size & 0x3fffffff;
      int refpack = (size >> 30) & 1;
      if (unpacked + 0x100 > DST_MAX) { log_fmt("  skip member at %x: %u bytes\n", start, unpacked); continue; }
      members++; lzw += !refpack;
      for (int w = 0; w < 3; w++) {
        u32 want = (u32)packed < wins[w] ? (u32)packed : wins[w];
        s32 r[2], pos[2];
        for (int x = 0; x < 2; x++) {
          const MemImpl *X = x ? &M_PORT : &M_ORIG;
          mem_set(g_dst[x], 0xcd, unpacked + 0x100);
          mem_set(g_src[x], 0, 0x5000);
          g_tre.file.pos = start;
          u32 got = NAT(X->read)(&g_tre.file, g_src[x], want);
          r[x] = (refpack ? X->refpack : X->lzw)(g_dst[x], g_src[x], packed, got, &g_tre.file);
          pos[x] = g_tre.file.pos;
        }
        int diff = r[0] != r[1] || pos[0] != pos[1];
        u32 k = 0;
        if (!diff) for (; k < unpacked + 0x100; k++) if (g_dst[0][k] != g_dst[1][k]) { diff = 1; break; }
        if (diff && bad++ < 10)
          log_fmt("  %s member at %x (%s, window %x): orig %d bytes pos %x, port %d bytes pos %x, first diff %u\n",
                  arcs[a], start, refpack ? "refpack" : "lzw", wins[w], r[0], pos[0], r[1], pos[1], k);
        if (w == 0 && (u32)r[0] != unpacked) mism_size++;
      }
    }
    NAT(M_ORIG.close)(&g_tre.file);
    tree_destroy(&M_ORIG, &g_tre);
  }
  state_end();
  log_fmt("  decoders: %d packed members (%d lzw, %d refpack) x 3 input sizes; %d decoded to a size other than the index's\n",
          members, lzw, members - lzw, mism_size);
  return bad;
}

/* -- MemBlock handles: 600 random operations on 8 handles (4 purgeable,
   named after loose files, so a null pointer reloads from disk). */
#define NB 8
static NamedMemBlock g_nb[NB];
static u8 g_live[NB];
static const char *const g_nbname[NB] = {0, 0, 0, 0, "GLOBALS.IFF", "MUSICTYP.IFF", "GLOBALS.IFF", "MUSICTYP.IFF"};
static void nb_snapshot(u32 step) {
  for (int k = 0; k < NB; k++) {
    u32 p = PTR(&g_nb[k].mb), cls = 0xff;
    if (p) for (int q = 0; q < NB; q++) if (PTR(&g_nb[q].mb) == p) { cls = q; break; }
    tr(step << 8 | 0x10 | k, g_live[k] | (g_nb[k].mb.bits & 3) << 1 | cls << 8);
    if (p) tr(step << 8 | 0x20 | k, *(u32 *)p ^ (u32)((u8 *)p)[4] << 24);
  }
  MemBlock *h = g_MemBlockList, *b = h; u32 order = 0, n = 0, head = 0xff;
  if (b) do {
    for (int k = 0; k < NB; k++) if (b == &g_nb[k].mb) { order = order * 9 + k + 1; if (b == h) head = k; }
    n++; b = b->next;
  } while (b != h && n < 1000000);
  tr(step << 8 | 0x30, order); tr(step << 8 | 0x31, head); tr(step << 8 | 0x32, n);
}
static void nb_script(const MemImpl *X) {
  g_seed = 12345;
  mem_set(g_nb, 0, sizeof g_nb);
  for (int k = 0; k < NB; k++) g_live[k] = 0;
  for (u32 step = 0; step < 600; step++) {
    u32 op = rnd() % 10, i = rnd() % NB, j = rnd() % NB;
    s32 size = 1 + rnd() % 0x3000;
    MemBlock *a = &g_nb[i].mb, *b = &g_nb[j].mb;
    /* a purgeable handle may only take from another purgeable one (else it
       would lose its file name and a later reload would be fatal) */
    int pair_ok = g_live[j] && i != j && !(g_nbname[i] && !g_nbname[j]);
    if (!g_live[i]) {
      NAT(X->ctor)(a); g_live[i] = 1;
      if (g_nbname[i]) { a->bits |= 2; str_ncpy(g_nb[i].name, g_nbname[i], 80); }
    } else switch (op) {
      case 0: NAT(X->dtor)(a); g_live[i] = 0; break;
      case 1: {
        s32 r = NAT(X->alloc)(a, size); tr(step << 8 | 1, r);
        if (r) { u8 *p = NAT(X->get_ptr)(a); p[0] = (u8)step; p[size - 1] = (u8)(step >> 1); }
        break;
      }
      case 2: NAT(X->free_)(a); break;
      case 3: { u8 *p = NAT(X->get_ptr)(a); tr(step << 8 | 3, p ? p[0] | 0x100 : 0); break; }
      case 4: tr(step << 8 | 4, NAT(X->get_size)(a)); break;
      case 5: if (pair_ok) NAT(X->move)(a, b); break;
      case 6: if (pair_ok) tr(step << 8 | 6, NAT(X->share)(a, b) == a); break;
      case 7: NAT(X->release)(a); break;
      case 8: if (g_nbname[i]) tr(step << 8 | 8, NAT(X->reload)(a, 0)); break;
      default: break;
    }
    nb_snapshot(step);
  }
  for (int k = 0; k < NB; k++) if (g_live[k]) { NAT(X->dtor)(&g_nb[k].mb); g_live[k] = 0; }
  nb_snapshot(0xffff);
}
static int t_memblock(void) {
  state_begin(0);
  for (int ph = 0; ph < 2; ph++) { phase_begin(ph); nb_script(ph ? &M_PORT : &M_ORIG); }
  state_end();
  log_fmt("  memblock: %u trace entries\n", g_trn[0] / 2);
  return tr_compare("memblock");
}

/* -- archive members through the cache: every known packed member (decoded
   on open, read as a memory file) and up to 30 stored members flagged as
   cached (read through 32 KB cache blocks of the archive), read in random
   pieces and at random offsets; three purgeable blocks per archive reloaded
   by member name (the decoded block is handed over). The cache is on, with
   the game's 128 KB limit, so the archive's own reads go through it too. */
static FileBase g_mf;
static NamedMemBlock g_rb;
static u8 g_rbuf[0x8000];
static char g_names[96 * 1024]; static u32 g_names_len;
static int load_names(void) {
  HANDLE h = CreateFileA("tre_names.txt", 0x80000000, 1, 0, 3, 0, 0);
  if (h == INVALID_HANDLE_VALUE) return 0;
  DWORD got = 0; ReadFile(h, g_names, sizeof g_names - 1, &got, 0); CloseHandle(h);
  for (DWORD k = 0; k < got; k++) {
    char c = g_names[k];
    if (c == '\r' || c == '\n') g_names[k] = 0;
    else if (c >= 'a' && c <= 'z') g_names[k] = c - 32;
  }
  g_names[got] = 0; g_names_len = got;
  return 1;
}
static int g_np, g_ns, g_nr;
static void members_phase(const MemImpl *X, const char *arc) {
  g_seed = 777;
  s32 bytes0 = g_FileCacheBytes;
  char arcname[80];
  g_np = g_ns = g_nr = 0;
  TreeFile_ctor_orig(&g_tre);
  s32 o = NAT(X->tre_open)(&g_tre, arc);
  tr(1, o);
  str_ncpy(arcname, g_tre.file.name, 80);
  if (o == 1) {
    for (u32 n = 0; n < g_names_len; n += str_len(g_names + n) + 1) {
      const char *nm = g_names + n;
      u32 e = TreeFile_FindEntry(&g_tre, (const u8 *)nm);
      if (!e) continue;
      int packed = ((s32 *)(g_tre.index + e))[1] < 1;
      if (!packed && g_ns >= 30) continue;
      if (packed) g_np++; else g_ns++;
      mem_set(&g_mf, 0, sizeof g_mf);
      str_ncpy(g_mf.name, nm, 80);
      g_mf.mode = 1;
      g_mf.flags = packed ? 0 : 1;
      s32 ok = NAT(X->open_child)(&g_tre, &g_mf);
      tr(0x100 | packed, ok);
      if (ok == 1) {
        tr(0x110, g_mf.size); tr(0x111, g_mf.flags);
        u32 h = 0x811c9dc5u, total = 0;
        for (int guard = 0; guard < 10000; guard++) {
          u32 k = 1 + rnd() % ((rnd() & 1) ? 0x7fff : 0x200);
          u32 r = NAT(X->read)(&g_mf, g_rbuf, k);
          h = fnv_add(h, g_rbuf, r); total += r;
          if (!r) break;
        }
        tr(0x120, h); tr(0x121, total); tr(0x122, g_mf.pos);
        /* File_Seek does an OS seek, which a memory file cannot take (the
           game's IFF reader sets pos directly, as here) */
        for (int s = 0; s < 4 && g_mf.size > 0; s++) {
          s32 at = rnd() % g_mf.size;
          if (packed) g_mf.pos = at; else NAT(X->seek)(&g_mf, at);
          u32 r = NAT(X->read)(&g_mf, g_rbuf, 1 + rnd() % 0x1800);
          tr(0x130, r); tr(0x131, fnv(g_rbuf, r));
        }
        NAT(X->close)(&g_mf);
      }
      tr(0x140, g_FileCacheBytes - bytes0); tr(0x141, ring_len(g_FileCacheList)); tr(0x142, memlist_len());
      if (packed && ok == 1 && g_nr < 3) {
        g_nr++;
        NAT(X->ctor)(&g_rb.mb);
        g_rb.mb.bits |= 2;
        str_ncpy(g_rb.name, nm, 80);
        tr(0x150, NAT(X->reload)(&g_rb.mb, 0));
        u32 sz = NAT(X->get_size)(&g_rb.mb);
        u8 *p = NAT(X->get_ptr)(&g_rb.mb);
        tr(0x151, sz); tr(0x152, p ? fnv(p, sz) : 0); tr(0x153, str_cmp(g_rb.name, nm)); tr(0x154, g_rb.mb.bits & 3);
        NAT(X->dtor)(&g_rb.mb);
        tr(0x155, g_FileCacheBytes - bytes0); tr(0x156, ring_len(g_FileCacheList)); tr(0x157, memlist_len());
      }
    }
  }
  NAT(X->close)(&g_tre.file);
  tree_destroy(X, &g_tre);
  NAT(X->cache_remove)(arcname);
  tr(0x160, g_FileCacheBytes - bytes0); tr(0x161, ring_len(g_FileCacheList)); tr(0x162, memlist_len());
}
static int t_members(void) {
  static const char *arcs[] = {"GAMEFLOW.TRE", "OBJECTS.TRE", "MISSIONS.TRE", "CD1MISS.TRE", 0};
  if (!load_names()) { log_str("  run/tre_names.txt missing\n"); return 1; }
  int bad = 0;
  state_begin(1);
  for (int a = 0; arcs[a]; a++) {
    for (int ph = 0; ph < 2; ph++) { phase_begin(ph); members_phase(ph ? &M_PORT : &M_ORIG, arcs[a]); }
    log_fmt("  %s: %d packed and %d cached stored members read, %d blocks reloaded by name, %u trace entries\n",
            arcs[a], g_np, g_ns, g_nr, g_trn[0] / 2);
    bad += tr_compare(arcs[a]);
  }
  state_end();
  return bad;
}

static int t_begin(void) { g_head0 = g_MemBlockList; return 0; }
const Test mem_tests[] = {{"mem state", t_begin}, {"LZW/RefPack decoders", t_decode},
                          {"MemBlock handles", t_memblock}, {"members through the cache", t_members}, {0}};
#else
const Test mem_tests[] = {{0}};
#endif
