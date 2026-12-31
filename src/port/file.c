/* File layer: Win32 wrappers, FileBase (files inside .tre archives share the
   archive's handle), TreeFile (XTRE archives) and the IffFile reader.
   Ported from WC3W.EXE 0x4834e0-0x4852e0. The memory blocks, file cache and
   decoders it uses are in mem.c; TreeFile_ctor, its cleanup callbacks and the
   PAK and IFF-writer classes are in pakfile.c; File_ReportError is
   debug.c's Debug_ReportError. */
#include "../api.h"
#include "../crt.h"

#define FILE_LOCK ((void *)0x004a9a80)     /* file/stream critical section */
#define g_TreeFiles ((TreeFile *P32 *)0x004b2518)
#define g_TreeFilesInit GLOBAL(0x004a7e70, u8)
#define g_PakReadBuffer GLOBAL(0x004a7e68, u8 *P32)

/* Originals still in use. File_ReportError is variadic; callers pass the
   file (its name is printed with %s). */
#define File_ReportError ORIG(0x004840a0, void(__cdecl *)(u32, ...))
#define Mem_Alloc ORIG(0x00480b0b, void *(__cdecl *)(u32))
#define operator_new ORIG(0x00491080, void *(__cdecl *)(u32))
#define operator_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define TREE_CHILD_CLEANUP ((void *)0x00484f10)
#define TREE_CHILD_NODE ((FileCleanup *)0x004a7e78)
#define IFF_CLEANUP ((void *)0x00483580)

/* ---- Win32 wrappers: 0 on success, nonzero on failure */
/* 00485190 */ BOOL __cdecl File_Exists(const char *name) { return GetFileAttributesA(name) != 0xffffffff; }
/* 004851b0 */ s32 __cdecl File_SeekWin32(HANDLE f, s32 pos, s32 whence, DWORD *out) {
  DWORD m = whence == 1 ? 1 : whence == 2 ? 2 : 0;
  DWORD r = SetFilePointer(f, pos, 0, m);
  if (r == 0xffffffff) return -1;
  if (out) *out = r;
  return 0;
}
/* 00485200 */ s32 __cdecl File_OpenWin32(const char *name, s32 mode, HANDLE P32 *out, DWORD attrs) {
  DWORD access, share, disp;
  if (mode == 0) { access = 0xc0000000; share = 0; disp = 2; }          /* create, read/write */
  else if (mode == 2) { access = 0x40000000; share = 0; disp = 3; }     /* write existing */
  else if (mode == 3) { access = 0xc0000000; share = 0; disp = 3; }     /* read/write existing */
  else { access = 0x80000000; share = 1; disp = 3; }                    /* read, shared */
  HANDLE h = CreateFileA(name, access, share, 0, disp, attrs, 0);
  if (h == INVALID_HANDLE_VALUE) return -1;
  if (out) *out = h;
  return 0;
}
/* 00485280 */ BOOL __cdecl File_CloseWin32(HANDLE f) { return CloseHandle(f) == 0; }
/* 004852a0: the original tests only the low byte of ReadFile's BOOL. */
BOOL __cdecl File_ReadWin32(HANDLE f, void *buf, DWORD n, DWORD *out) {
  DWORD got; BOOL ok = ReadFile(f, buf, n, &got, 0);
  if ((u8)ok && out) *out = got;
  return (u8)ok == 0;
}
/* 004852e0 */ BOOL __cdecl File_WriteWin32(HANDLE f, const void *buf, DWORD n, DWORD *out) {
  DWORD put; BOOL ok = WriteFile(f, buf, n, &put, 0);
  if ((u8)ok && out) *out = put;
  return (u8)ok == 0;
}

s32 __cdecl TreeFile_FindInAllTrees(FileBase *f);
void __thiscall File_Seek(FileBase *f, s32 pos);

/* WC3PORT_TRACE=1: log every open (name, mode, result). */
static int trace_on(void) {
  static int v = -1;
  if (v < 0) { char b[4]; v = GetEnvironmentVariableA("WC3PORT_TRACE", b, sizeof b) > 0; }
  return v;
}

/* ---- FileBase */
/* 00483a60: open `name` from an open .tre if any has it, else from disk. */
s32 __thiscall File_OpenHandle(FileBase *f, s32 report_missing, DWORD attrs) {
  if (f->is_open) { File_ReportError(0x1206, f); return 0; }
  if (TreeFile_FindInAllTrees(f) == 1) {
    if (trace_on()) log_fmt("open %s -> tre member\n", f->name);
    return f->is_open;
  }
  if (File_OpenWin32(f->name, f->mode, &f->handle, attrs) == 0) {
    f->pos = f->os_pos = f->size = f->base_offset = 0;
    f->parent = f->root = 0;
    File_SeekWin32(f->handle, 0, 2, (DWORD *)&f->size);
    File_SeekWin32(f->handle, 0, 0, 0);
    f->is_open = 1;
  } else if (report_missing) {
    File_ReportError(0x121e, f);
  }
  if (trace_on()) log_fmt("open %s mode %d -> %d%s\n", f->name, f->mode, f->is_open, f->parent ? " (tre)" : "");
  return f->is_open;
}

/* 00483a00 */
s32 __thiscall File_Open(FileBase *f, const char *name, s32 mode, s32 report_missing, DWORD attrs) {
  if (f->is_open) { File_ReportError(0x1206, f); return 0; }
  str_ncpy(f->name, name, 0x4f);
  str_upr(f->name);
  f->mode = mode;
  return File_OpenHandle(f, report_missing, attrs);
}

/* 00483bb0: make `f` a view of [offset, offset+size) inside `tree`. */
s32 __thiscall File_OpenInParent(FileBase *f, TreeFile *tree, s32 offset, s32 size) {
  if (f->is_open) { File_ReportError(0x1206, f); return 0; }
  FileCleanup keep = f->cleanup;
  *f = tree->file;               /* name, handle, root, base_offset, is_open ... */
  f->cleanup = keep;
  f->parent = &tree->file;
  if (!f->root) f->root = &tree->file;
  f->base_offset += offset;
  f->size = size;
  f->flags &= 0x7f;
  f->pos = 0;
  return 1;
}

/* 00483b10 */
void __fastcall File_Close(FileBase *f) {
  if (f->is_open) {
    for (FileCleanup *c = &f->cleanup; c->callback; c = c->next)
      ((void(__thiscall *)(FileBase *))c->callback)(f);
    if (f->mode == 0) {
      FileBase *p = f;
      do { p->pos = p->size; p = p->parent; } while (p);
      File_Seek(f, f->size);
    }
    if (!f->parent) {
      if (!(f->flags & 0x40) && File_CloseWin32(f->handle)) File_ReportError(0x1205, f);
      if (f->mode != 1 || (f->flags & 0x40)) FileCache_Remove(f->name);
    }
  }
  f->is_open = 0;
  f->flags &= 1;
}

/* 00484020 */
void __thiscall File_Seek(FileBase *f, s32 pos) {
  if (!f->is_open) { File_ReportError(0x1210, f); return; }
  s32 os = f->base_offset + pos;
  FileBase *r = f->root ? (FileBase *)f->root : f;   /* (cast: see mem.c) */
  if (r->os_pos != os && File_SeekWin32(f->handle, os, 0, (DWORD *)&r->os_pos) != 0)
    File_ReportError(0x1201, f);
  f->pos = pos;
}

/* 00483c50: reads over 16 KB are split into 16 KB pieces (Sleep(0) between). */
u32 __thiscall File_Read(FileBase *f, void *buf, u32 n) {
  DWORD got = 0;
  if ((s32)n > 0x4000) {
    while ((s32)n > 0) {
      Sleep(0);
      u32 piece = (s32)n > 0x3fff ? 0x4000 : n;
      u32 r = File_Read(f, buf, piece);
      if (!r) break;
      n -= r; got += r; buf = (u8 *)buf + r;
    }
    return got;
  }
  if (f->is_open != 1) { File_ReportError(0x1207, f); return 0; }
  if (f->mode == 2) { File_ReportError(0x1208, f); return 0; }
  if (!n) { File_ReportError(0x1209, f); return 0; }
  if (!buf) { File_ReportError(0x120a, f); return 0; }
  if ((s32)(n + f->pos) > f->size) { n = f->size - f->pos; if ((s32)n < 0) n = 0; }
  if (f->flags & 1) {
    if (!n) return 0;
    if (f->mode == 1) { got = File_ReadMemory(f, buf, n); n -= got; buf = (u8 *)buf + got; }
  }
  if (n) {
    EnterCriticalSection(FILE_LOCK);
    File_Seek(f, f->pos);
    if (File_ReadWin32(f->handle, buf, n, &got)) {
      LeaveCriticalSection(FILE_LOCK);
      File_ReportError(0x1202, f);
      return 0;
    }
    if (f->root) f->root->os_pos += got; else f->os_pos += got;
    f->pos += got;
    LeaveCriticalSection(FILE_LOCK);
  }
  return got;
}

/* 00483e30 / 00483e50 / 00483e70. The originals load AL / AX over File_Read's
   result (the byte count), so the value comes back zero-extended in EAX and
   callers may test all of EAX: return 32 bits. */
u32 __fastcall File_ReadByte(FileBase *f) { u8 v; File_Read(f, &v, 1); return v; }
u32 __fastcall File_ReadShort(FileBase *f) { u16 v; File_Read(f, &v, 2); return v; }
u32 __fastcall File_ReadLong(FileBase *f) { u32 v; File_Read(f, &v, 4); return v; }

/* 004839a0: reads a NUL-terminated string; returns its length with the NUL. */
s32 __thiscall File_ReadString(FileBase *f, char *out) {
  s32 n = 0; char c;
  do { n++; c = (char)File_ReadByte(f); *out++ = c; } while (c);
  return n;
}

/* 00483e90 */
u32 __thiscall File_Write(FileBase *f, const void *buf, u32 n) {
  DWORD put;
  if (f->is_open != 1) { File_ReportError(0x120b, f); return 0; }
  if (f->mode == 1) { File_ReportError(0x120c, f); return 0; }
  if (!n) { File_ReportError(0x120d, f); return 0; }
  if (!buf) { File_ReportError(0x120e, f); return 0; }
  File_Seek(f, f->pos);
  if (File_WriteWin32(f->handle, buf, n, &put)) { File_ReportError(0x1203, f); return 0; }
  if (put != n) File_ReportError(0x1203, f);
  if (!f->parent) {
    f->os_pos += put;
  } else {
    if (f->base_offset + f->size < f->parent->size) File_ReportError(0x120f, f);
    f->root->os_pos += put;
    for (FileBase *p = f->parent; p; p = p->parent)
      if (p->size + p->base_offset < f->root->os_pos) p->size = f->root->os_pos - p->base_offset;
  }
  f->pos += put;
  if (f->size < f->pos) f->size = f->pos;
  return put;
}

/* 00484000 / 00484010: return File_Write's count (IffFile_WriteFormStart
   adds them up; Ghidra typed them void). */
u32 __thiscall File_WriteByte(FileBase *f, u32 v) { return File_Write(f, &v, 1); }
u32 __thiscall File_WriteLong(FileBase *f, u32 v) { return File_Write(f, &v, 4); }

/* ---- TreeFile (XTRE): index = header, binary search tree of
   {hash, name_offset}, then names as {len, chars, entry_offset}, then entries
   {start, size}; size <= 0 marks a packed member (bit 30: RefPack, else LZW;
   low 30 bits: unpacked size). */

/* 00485080 */
u32 __thiscall TreeFile_NameHash(TreeFile *t, const u8 *name) {
  u32 h = 0;
  if ((s32)t->header.version < 1) {
    if (name && *name)
      for (; *name; name++) h = *name + ((h << 3) | (h >> 29));
    return h;
  }
  h = (u32)name[0] << 8;
  s32 i = 0;
  for (const u8 *p = name + 1; *p; p++, i++) h = h + (h >> 4) * *p + i;
  return h;
}

/* 00484f90: offset of the name's entry in the index, or 0. Each tree node
   is {hash, offset}. */
u32 __thiscall TreeFile_FindEntry(TreeFile *t, const u8 *name) {
  if (!t->index) return 0;
  u32 h = TreeFile_NameHash(t, name);
  s32 node = 1;
  u32 *p = (u32 *)(t->index + t->header.tree_offset);
  u32 *end = (u32 *)(t->index + t->header.tree_end);
  while (p < end) {
    if (h == *p) break;
    s32 step;
    if (h < *p) { step = node * 2; node = node * 2; }
    else { step = node * 2 + 2; node = node * 2 + 1; }
    p += step;
  }
  if (p >= end) return 0;
  /* p[1] is the entry offset itself, unless it points into the names
     section: then the hash is shared and the names there pick the entry. */
  s32 names_end = t->header.names_end;
  u32 off = p[1];
  if ((s32)off >= names_end) return off;
  u8 *q = t->index + off;
  u8 len = *q++;
  while (q < t->index + names_end) {
    if (str_ncmp((const char *)q, (const char *)name, len) == 0) return *(u32 *)(q + len);
    u8 next = q[len + 4];
    q += len + 5;
    len = next;
  }
  return 0;
}

/* 00484120: read up to 16 KB of packed data into the shared buffer. */
u32 __thiscall Pak_FillReadBuffer(TreeFile *t, u32 n) {
  if (n && !g_PakReadBuffer) g_PakReadBuffer = VirtualAlloc(0, 0x4000, 0x1000, 4);
  if (!g_PakReadBuffer) return 0;
  if ((s32)n > 0x4000) n = 0x4000;
  return File_Read(&t->file, g_PakReadBuffer, n);
}

/* 00484f10: cleanup callback of an unpacked member: frees its block. */
void __fastcall TreeFile_ChildCleanup(FileBase *f) {
  for (int t = 0; t < 8; t++) {
    TreeFile *tr = g_TreeFiles[t];
    if (!tr || !tr->file.is_open || !tr->index) continue;
    for (int i = 0; i < 8; i++)
      if (tr->child_names[i] == (char *)f) { tr->child_names[i] = 0; MemBlock_Free(&tr->children[i]); return; }
  }
}

/* 00484d00: open archive member `f->name` as `f`. */
s32 __thiscall TreeFile_OpenChild(TreeFile *t, FileBase *f) {
  s32 ok = 0;
  u32 e = TreeFile_FindEntry(t, (const u8 *)f->name);
  if (!e) return 0;
  s32 *ent = (s32 *)(t->index + e);
  s32 start = ent[0]; u32 size = (u32)ent[1];
  if ((s32)size >= 1) {
    char saved[80]; u8 cached = f->flags & 1;
    u32 n = str_len(f->name) + 1;
    for (u32 k = 0; k < n; k++) saved[k] = f->name[k];
    ok = File_OpenInParent(f, t, start, size);
    for (u32 k = 0; k < n; k++) f->name[k] = saved[k];
    f->flags = (f->flags & 0xfe) | (cached != 0);
    return ok;
  }
  s32 next_start = (s32)(e + 8) < t->header.index_size ? ent[2] : t->file.size;
  u32 packed = next_start - start;
  int i = 0;
  while (i < 8 && t->child_names[i]) i++;
  if (i >= 8) { File_ReportError(0x121d); return 0; }
  MemBlock *mb = &t->children[i];
  MemBlock_Alloc(mb, size & 0x3fffffff);
  u32 want = (s32)packed > 0xfffe ? 0xffff : packed;
  t->file.pos = start;
  MemBlock_LockAll(0);
  u32 got = Pak_FillReadBuffer(t, want);
  if (got) {
    if (!((size >> 30) & 1)) Lzw_Decode(MemBlock_GetPtr(mb), g_PakReadBuffer, packed, got, &t->file);
    else RefPack_Decode(MemBlock_GetPtr(mb), g_PakReadBuffer, packed, got, &t->file);
    t->child_names[i] = (char *)f;
    ok = File_OpenMemBlock(f, f->name, mb);
    if (ok == 1) {
      /* hook the member's cleanup chain so closing it frees the block */
      FileCleanup *c = &f->cleanup;
      while (c->callback && c->next != TREE_CHILD_NODE) c = c->next;
      c->next = TREE_CHILD_NODE;
      c->callback = TREE_CHILD_CLEANUP;
    } else {
      MemBlock_Free(mb);
      t->child_names[i] = 0;
    }
  }
  MemBlock_UnlockAll(0);
  return ok;
}

/* 00484cb0 */
s32 __cdecl TreeFile_FindInAllTrees(FileBase *f) {
  s32 r = 0;
  if (!g_TreeFilesInit) return 0;
  TreeFile *P32 *p = g_TreeFiles;
  do {
    TreeFile *t = *p;
    if (t && t->file.is_open && t->index) {
      r = TreeFile_OpenChild(t, f);
      if (trace_on() && r != 1) {
        u32 e = TreeFile_FindEntry(t, (const u8 *)f->name);
        if (e) log_fmt("  tree %s: entry %x start %x size %x but open -> %d\n", t->file.name, e,
                       *(u32 *)(t->index + e), *(u32 *)(t->index + e + 4), r);
      }
    }
  } while (r != 1 && ++p < g_TreeFiles + 8);
  return r;
}

/* for tests: is `name` a member of an open tree (no dialog when not) */
int port_tre_has(const char *name) {
  if (!g_TreeFilesInit) return 0;
  for (int i = 0; i < 8; i++) {
    TreeFile *t = g_TreeFiles[i];
    if (t && t->file.is_open && t->index && TreeFile_FindEntry(t, (const u8 *)name)) return 1;
  }
  return 0;
}

/* 00484b50: open `name`; if missing and it has no path, try each CD drive. */
s32 __thiscall TreeFile_OpenSearchCD(TreeFile *t, const char *name) {
  char drives[256];
  s32 ok = File_Open(&t->file, name, 1, 0, 0);
  DWORD n;
  if (ok == 1 || str_chr(name, '\\') || str_chr(name, ':') || !(n = GetLogicalDriveStringsA(256, drives)))
    return ok;
  t->file.mode = 1;
  s32 i = 0;
  while (ok == 0 && i < (s32)n) {
    if (GetDriveTypeA(drives + i) == 5) {        /* DRIVE_CDROM */
      char *d = t->file.name; const char *s = drives + i;
      while ((*d++ = *s++)) {}
      d--; s = name;
      while ((*d++ = *s++)) {}
      str_upr(t->file.name);
      ok = File_OpenHandle(&t->file, 0, 0);
    }
    while (i < (s32)n && drives[i]) i++;
    while (i < (s32)n && !drives[i]) i++;
  }
  return ok;
}

/* 00484a80 */
s32 __thiscall TreeFile_Open(TreeFile *t, const char *name) {
  if (t->index || t->file.is_open) { File_ReportError(0x121b); return 0; }
  if (TreeFile_OpenSearchCD(t, name) != 1) return t->file.is_open;
  File_Read(&t->file, &t->header, 0x18);
  if (t->header.magic == TRE_MAGIC && t->header.version < 2) {
    t->index = Mem_Alloc(t->header.index_size);
    if (t->index) {
      t->file.pos = 0;
      File_Read(&t->file, t->index, t->header.index_size);
      return t->file.is_open;
    }
    File_Close(&t->file);
    return t->file.is_open;
  }
  File_ReportError(0x121c, t);
  File_Close(&t->file);
  return t->file.is_open;
}

/* ---- IffFile reader. Chunk = {id, big-endian length, data, pad to even}. */
static u32 bswap32(u32 v) { return (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24); }

/* 004834e0 */
IffFile *__fastcall IffFile_ctor(IffFile *f) {
  f->file.cleanup.callback = 0; f->file.cleanup.next = 0;
  f->file.is_open = 0; f->file.name[0x4f] = 0; f->file.name[0] = 0; f->file.flags = 0;
  f->chunk_start = f->chunk_len = 0; f->chunk_id = 0; f->form_type = 0;
  f->form_stack = 0;
  f->p_chunk_id = &f->chunk_id; f->p_form_type = &f->form_type;
  f->cleanup_tail.next = 0;
  f->cleanup_tail.callback = f->file.cleanup.callback;
  f->file.cleanup.callback = IFF_CLEANUP;
  f->file.cleanup.next = &f->cleanup_tail;
  f->file.flags = 1;
  return f;
}

static s32 iff_end(IffFile *f) { return f->form_stack ? f->form_stack->end : f->file.size; }

/* 004837a0 */
void __fastcall IffFile_ReadChunkHeader(IffFile *f) {
  u32 hdr[3];
  if (f->file.pos >= iff_end(f)) return;
  f->chunk_start = f->file.pos;
  File_Read(&f->file, hdr, 12);
  f->chunk_id = hdr[0];
  f->chunk_len = (s32)bswap32(hdr[1]);
  if (f->chunk_id != IFF_FORM) { f->file.pos = f->chunk_start + 8; return; }
  f->form_type = hdr[2];
}

/* 004836e0 */
void __fastcall IffFile_Rewind(IffFile *f) {
  f->file.pos = f->form_stack ? f->form_stack->chunk_start + 12 : 0;
  IffFile_ReadChunkHeader(f);
}

/* 00483710 */
void __fastcall IffFile_EnterForm(IffFile *f) {
  if (f->file.pos == 0) IffFile_ReadChunkHeader(f);
  if (f->chunk_id == IFF_FORM && (!f->form_stack || f->form_stack->chunk_start != f->chunk_start)) {
    IffFormState *s = operator_new(sizeof *s);
    if (s) {
      s->prev = f->form_stack;
      s->chunk_start = f->chunk_start;
      s->chunk_len = f->chunk_len;
      s->end = ((f->chunk_len + 1u) & ~1u) + f->chunk_start + 8;
      s->form_type = f->form_type;
      f->chunk_len = 4;
      f->form_stack = s;
    }
  }
}

/* 00483950 */
void __fastcall IffFile_ExitForm(IffFile *f) {
  IffFormState *s = f->form_stack;
  if (!s) return;
  f->file.pos = s->end;
  f->chunk_id = IFF_FORM;
  f->form_stack = s->prev;
  f->chunk_len = s->chunk_len;
  f->chunk_start = s->chunk_start;
  f->form_type = s->form_type;
  operator_delete(s);
}

/* Shared by FindForm / FindChunk: step to the first candidate (rewind, or
   the chunk after the current one when `next`); 0 if there is none. */
static int iff_first(IffFile *f, s32 next) {
  if (!next || !f->form_stack) { IffFile_Rewind(f); return 1; }
  s32 p = ((f->chunk_len + 1u) & ~1u) + 8 + f->chunk_start;
  f->file.pos = p;
  if (iff_end(f) <= p) return 0;
  f->file.pos = p;
  IffFile_ReadChunkHeader(f);
  return 1;
}

/* 004835b0: find FORM `type` in the current form and enter it. */
s32 __thiscall IffFile_FindForm(IffFile *f, u32 type, s32 next) {
  s32 pos = f->file.pos, len = f->chunk_len, start = f->chunk_start; u32 id = f->chunk_id;
  if (iff_first(f, next)) {
    for (;;) {
      if (f->chunk_id == IFF_FORM && f->form_type == type) { IffFile_EnterForm(f); return 1; }
      if (iff_end(f) <= f->file.pos) break;
      f->file.pos = ((f->chunk_len + 1u) & ~1u) + f->chunk_start + 8;
      IffFile_ReadChunkHeader(f);
    }
  }
  f->chunk_id = id; f->chunk_len = len; f->chunk_start = start; f->file.pos = pos;
  return 0;
}

/* 00483830: find chunk `id` (not a FORM) in the current form. */
s32 __thiscall IffFile_FindChunk(IffFile *f, u32 id, s32 next) {
  s32 pos = f->file.pos, len = f->chunk_len, start = f->chunk_start; u32 old = f->chunk_id;
  if (iff_first(f, next)) {
    for (;;) {
      if (f->chunk_id != IFF_FORM && f->chunk_id == id) return 1;
      if (iff_end(f) <= f->file.pos) break;
      f->file.pos = ((f->chunk_len + 1u) & ~1u) + f->chunk_start + 8;
      IffFile_ReadChunkHeader(f);
    }
  }
  f->chunk_len = len; f->chunk_id = old; f->chunk_start = start; f->file.pos = pos;
  return 0;
}

/* 00483550 */
void __thiscall IffFile_OpenForm(IffFile *f, const char *name, u32 type) {
  File_Open(&f->file, name, 1, 1, 0);
  IffFile_FindForm(f, type, 0);
}

const Hook file_hooks[] = {
  {0x00485190, (void *)File_Exists, "File_Exists"},
  {0x004851b0, (void *)File_SeekWin32, "File_SeekWin32"},
  {0x00485200, (void *)File_OpenWin32, "File_OpenWin32"},
  {0x00485280, (void *)File_CloseWin32, "File_CloseWin32"},
  {0x004852a0, (void *)File_ReadWin32, "File_ReadWin32"},
  {0x004852e0, (void *)File_WriteWin32, "File_WriteWin32"},
  {0x00483a60, (void *)File_OpenHandle, "File_OpenHandle"},
  {0x00483a00, (void *)File_Open, "File_Open"},
  {0x00483bb0, (void *)File_OpenInParent, "File_OpenInParent"},
  {0x00483b10, (void *)File_Close, "File_Close"},
  {0x00484020, (void *)File_Seek, "File_Seek"},
  {0x00483c50, (void *)File_Read, "File_Read"},
  {0x00483e30, (void *)File_ReadByte, "File_ReadByte"},
  {0x00483e50, (void *)File_ReadShort, "File_ReadShort"},
  {0x00483e70, (void *)File_ReadLong, "File_ReadLong"},
  {0x004839a0, (void *)File_ReadString, "File_ReadString"},
  {0x00483e90, (void *)File_Write, "File_Write"},
  {0x00484000, (void *)File_WriteByte, "File_WriteByte"},
  {0x00484010, (void *)File_WriteLong, "File_WriteLong"},
  {0x00485080, (void *)TreeFile_NameHash, "TreeFile_NameHash"},
  {0x00484f90, (void *)TreeFile_FindEntry, "TreeFile_FindEntry"},
  {0x00484d00, (void *)TreeFile_OpenChild, "TreeFile_OpenChild"},
  {0x00484cb0, (void *)TreeFile_FindInAllTrees, "TreeFile_FindInAllTrees"},
  {0x00484b50, (void *)TreeFile_OpenSearchCD, "TreeFile_OpenSearchCD"},
  {0x00484a80, (void *)TreeFile_Open, "TreeFile_Open"},
  {0x00484120, (void *)Pak_FillReadBuffer, "Pak_FillReadBuffer"},
  {0x00484f10, (void *)TreeFile_ChildCleanup, "TreeFile_ChildCleanup"},
  {0x004834e0, (void *)IffFile_ctor, "IffFile_ctor"},
  {0x004837a0, (void *)IffFile_ReadChunkHeader, "IffFile_ReadChunkHeader"},
  {0x004836e0, (void *)IffFile_Rewind, "IffFile_Rewind"},
  {0x00483710, (void *)IffFile_EnterForm, "IffFile_EnterForm"},
  {0x00483950, (void *)IffFile_ExitForm, "IffFile_ExitForm"},
  {0x004835b0, (void *)IffFile_FindForm, "IffFile_FindForm"},
  {0x00483830, (void *)IffFile_FindChunk, "IffFile_FindChunk"},
  {0x00483550, (void *)IffFile_OpenForm, "IffFile_OpenForm"},
  {0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- differential tests: the same operations through the original code
   (object A) and the port (object B), comparing state after every step. */
typedef struct {
  s32(__thiscall *P32 open)(FileBase *, const char *, s32, s32, DWORD);
  void(__fastcall *P32 close)(FileBase *);
  u32(__thiscall *P32 read)(FileBase *, void *, u32);
  void(__thiscall *P32 seek)(FileBase *, s32);
  IffFile *(__fastcall *P32 iff_ctor)(IffFile *);
  void(__fastcall *P32 hdr)(IffFile *);
  void(__fastcall *P32 rewind)(IffFile *);
  void(__fastcall *P32 enter)(IffFile *);
  void(__fastcall *P32 exitf)(IffFile *);
  s32(__thiscall *P32 find_form)(IffFile *, u32, s32);
  s32(__thiscall *P32 find_chunk)(IffFile *, u32, s32);
  s32(__thiscall *P32 tre_open)(TreeFile *, const char *);
  u32(__thiscall *P32 find_entry)(TreeFile *, const u8 *);
  s32(__thiscall *P32 open_child)(TreeFile *, FileBase *);
  u32(__thiscall *P32 hash)(TreeFile *, const u8 *);
} FileImpl;

static const FileImpl IMPL_ORIG = {
  (void *)0x483a00, (void *)0x483b10, (void *)0x483c50, (void *)0x484020, (void *)0x4834e0,
  (void *)0x4837a0, (void *)0x4836e0, (void *)0x483710, (void *)0x483950, (void *)0x4835b0,
  (void *)0x483830, (void *)0x484a80, (void *)0x484f90, (void *)0x484d00, (void *)0x485080};
static const FileImpl IMPL_PORT = {
  File_Open, File_Close, File_Read, File_Seek, IffFile_ctor, IffFile_ReadChunkHeader,
  IffFile_Rewind, IffFile_EnterForm, IffFile_ExitForm, IffFile_FindForm, IffFile_FindChunk,
  TreeFile_Open, TreeFile_FindEntry, TreeFile_OpenChild, TreeFile_NameHash};

static int g_bad;
static void chk(int ok, const char *what, u32 a, u32 b) {
  if (!ok && g_bad++ < 20) log_fmt("  mismatch %s: orig %x port %x\n", what, a, b);
}
static void cmp_file(const FileBase *a, const FileBase *b, const char *ctx) {
  chk(a->pos == b->pos, ctx, a->pos, b->pos);
  chk(a->size == b->size, ctx, a->size, b->size);
  chk(a->base_offset == b->base_offset, ctx, a->base_offset, b->base_offset);
  chk(a->is_open == b->is_open, ctx, a->is_open, b->is_open);
  chk(a->flags == b->flags, ctx, a->flags, b->flags);
  chk(str_ncmp(a->name, b->name, 80) == 0, ctx, 0, 1);
}
static void cmp_iff(const IffFile *a, const IffFile *b, const char *ctx) {
  cmp_file(&a->file, &b->file, ctx);
  chk(a->chunk_id == b->chunk_id, ctx, a->chunk_id, b->chunk_id);
  chk(a->chunk_len == b->chunk_len, ctx, a->chunk_len, b->chunk_len);
  chk(a->chunk_start == b->chunk_start, ctx, a->chunk_start, b->chunk_start);
  chk(a->form_type == b->form_type, ctx, a->form_type, b->form_type);
  chk(!a->form_stack == !b->form_stack, ctx, (u32)a->form_stack, (u32)b->form_stack);
}
static void cmp_read(FileBase *a, FileBase *b, u32 n, const char *ctx) {
  static u8 ba[4096], bb[4096];
  if (n > sizeof ba) n = sizeof ba;
  u32 ra = NAT(IMPL_ORIG.read)(a, ba, n), rb = NAT(IMPL_PORT.read)(b, bb, n);
  chk(ra == rb, ctx, ra, rb);
  for (u32 k = 0; k < ra && k < rb; k++) if (ba[k] != bb[k]) { chk(0, ctx, ba[k], bb[k]); break; }
}

static int g_steps;
/* Walk every chunk of the current form in both files. */
static void iff_walk(IffFile *a, IffFile *b, int depth) {
  NAT(IMPL_ORIG.rewind)(a); NAT(IMPL_PORT.rewind)(b); cmp_iff(a, b, "rewind");
  for (int guard = 0; guard < 4000; guard++) {
    g_steps++;
    s32 start = a->chunk_start;
    if (a->chunk_id == IFF_FORM && depth < 8) {
      u32 type = a->form_type;
      NAT(IMPL_ORIG.enter)(a); NAT(IMPL_PORT.enter)(b); cmp_iff(a, b, "enter");
      iff_walk(a, b, depth + 1);
      NAT(IMPL_ORIG.exitf)(a); NAT(IMPL_PORT.exitf)(b); cmp_iff(a, b, "exit");
      s32 fa = NAT(IMPL_ORIG.find_form)(a, type, 0), fb = NAT(IMPL_PORT.find_form)(b, type, 0);
      chk(fa == fb, "find_form", fa, fb); cmp_iff(a, b, "find_form");
      if (fa) { NAT(IMPL_ORIG.exitf)(a); NAT(IMPL_PORT.exitf)(b); }
    } else if (a->chunk_id != IFF_FORM) {
      u32 id = a->chunk_id;
      cmp_read(&a->file, &b->file, a->chunk_len, "chunk data");
      s32 fa = NAT(IMPL_ORIG.find_chunk)(a, id, 0), fb = NAT(IMPL_PORT.find_chunk)(b, id, 0);
      chk(fa == fb, "find_chunk", fa, fb); cmp_iff(a, b, "find_chunk");
      fa = NAT(IMPL_ORIG.find_chunk)(a, id, 1); fb = NAT(IMPL_PORT.find_chunk)(b, id, 1);
      chk(fa == fb, "find_chunk next", fa, fb); cmp_iff(a, b, "find_chunk next");
    }
    /* back to the chunk just walked, then on to the next one */
    a->file.pos = b->file.pos = start;
    NAT(IMPL_ORIG.hdr)(a); NAT(IMPL_PORT.hdr)(b); cmp_iff(a, b, "reread header");
    s32 end = a->form_stack ? a->form_stack->end : a->file.size;
    s32 next = ((a->chunk_len + 1u) & ~1u) + a->chunk_start + 8;
    if (next >= end) break;
    a->file.pos = b->file.pos = next;
    NAT(IMPL_ORIG.hdr)(a); NAT(IMPL_PORT.hdr)(b); cmp_iff(a, b, "next header");
  }
}

static IffFile iffA, iffB;
static int t_iff(void) {
  g_bad = 0; g_steps = 0;
  static const char *files[] = {"GLOBALS.IFF", "MUSICTYP.IFF", 0};
  for (int k = 0; files[k]; k++) {
    NAT(IMPL_ORIG.iff_ctor)(&iffA); NAT(IMPL_PORT.iff_ctor)(&iffB);
    cmp_iff(&iffA, &iffB, "ctor");
    s32 oa = NAT(IMPL_ORIG.open)(&iffA.file, files[k], 1, 1, 0), ob = NAT(IMPL_PORT.open)(&iffB.file, files[k], 1, 1, 0);
    chk(oa == ob, "open", oa, ob);
    if (oa == 1 && ob == 1) {
      cmp_file(&iffA.file, &iffB.file, "open");
      iff_walk(&iffA, &iffB, 0);
      NAT(IMPL_ORIG.seek)(&iffA.file, 3); NAT(IMPL_PORT.seek)(&iffB.file, 3); cmp_read(&iffA.file, &iffB.file, 4000, "seek+read");
    }
    NAT(IMPL_ORIG.close)(&iffA.file); NAT(IMPL_PORT.close)(&iffB.file);
    while (iffA.form_stack) NAT(IMPL_ORIG.exitf)(&iffA);
    while (iffB.form_stack) NAT(IMPL_PORT.exitf)(&iffB);
  }
  log_fmt("  iff: %d chunk steps\n", g_steps);
  return g_bad;
}

static int t_hash(void) {
  int bad = 0; TreeFile t; u8 name[40];
  for (int v = 0; v < 2; v++) {
    t.header.version = v;
    for (int i = 0; i < 5000; i++) {
      int n = 1 + rng_next() % 30;
      for (int k = 0; k < n; k++) name[k] = 32 + rng_next() % 95;
      name[n] = 0;
      bad += NAT(IMPL_ORIG.hash)(&t, name) != TreeFile_NameHash(&t, name);
    }
  }
  return bad;
}

/* Open one archive twice (original and port), look up every member name in
   both and open a sample of members through each. */
#define TreeFile_ctor_orig ORIG(0x00484910, TreeFile *(__fastcall *)(TreeFile *))
static TreeFile treA, treB;
static char g_names[96 * 1024]; static u32 g_names_len;
/* Known member names, one per line, as NUL-separated upper-case strings. */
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
static FileBase memA, memB;
#define MemBlock_dtor_orig ORIG(0x00484780, void(__fastcall *)(MemBlock *))
/* Undo TreeFile_ctor: the child blocks leave the block list (the same
   objects are constructed again for the next archive) and the tree leaves
   g_TreeFiles. */
static void unregister_tree(TreeFile *t) {
  for (int k = 0; k < 8; k++) MemBlock_dtor_orig(&t->children[k]);
  for (int k = 0; k < 8; k++) if (g_TreeFiles[k] == t) g_TreeFiles[k] = 0;
}
static int t_tree_one(const char *arc) {
  g_bad = 0;
  TreeFile_ctor_orig(&treA); TreeFile_ctor_orig(&treB);
  s32 oa = NAT(IMPL_ORIG.tre_open)(&treA, arc), ob = NAT(IMPL_PORT.tre_open)(&treB, arc);
  chk(oa == ob, "tre_open", oa, ob);
  int names = 0, opened = 0, packed = 0;
  if (oa == 1 && ob == 1) {
    cmp_file(&treA.file, &treB.file, "tre_open");
    for (u32 k = 0; k < (u32)treA.header.index_size; k++)
      if (treA.index[k] != treB.index[k]) { chk(0, "index", k, 0); break; }
    /* every known archive name (run/tre_names.txt), plus the names stored
       in the archive's own names section */
    char *nm = g_names;
    for (u32 k = 0; k < g_names_len; k += str_len(g_names + k) + 1) {
      nm = g_names + k;
      u32 ea = NAT(IMPL_ORIG.find_entry)(&treA, (u8 *)nm), eb = NAT(IMPL_PORT.find_entry)(&treB, (u8 *)nm);
      chk(ea == eb, nm, ea, eb);
      if (!ea) continue;
      names++;
      s32 *ent = (s32 *)(treA.index + ea);
      if (ent[1] < 1) { packed++; continue; }   /* packed: needs the memory pool (not up yet) */
      if (opened >= 40) continue;
      u32 len = str_len(nm);
      for (u32 c = 0; c <= len; c++) memA.name[c] = memB.name[c] = nm[c];
      memA.cleanup.next = memB.cleanup.next = 0; memA.cleanup.callback = memB.cleanup.callback = 0;
      memA.is_open = memB.is_open = 0; memA.flags = memB.flags = 0; memA.mode = memB.mode = 1;
      memA.root = memB.root = 0; memA.base_offset = memB.base_offset = 0;
      s32 ca = NAT(IMPL_ORIG.open_child)(&treA, &memA), cb = NAT(IMPL_PORT.open_child)(&treB, &memB);
      chk(ca == cb, "open_child", ca, cb);
      if (ca == 1 && cb == 1) {
        opened++;
        cmp_file(&memA, &memB, nm);
        cmp_read(&memA, &memB, 3000, nm);
        NAT(IMPL_ORIG.seek)(&memA, memA.size / 2); NAT(IMPL_PORT.seek)(&memB, memB.size / 2);
        cmp_read(&memA, &memB, 500, nm);
        NAT(IMPL_ORIG.close)(&memA); NAT(IMPL_PORT.close)(&memB);
      }
    }
  }
  log_fmt("  %s: %d known names found (%d packed), %d stored members opened\n", arc, names, packed, opened);
  NAT(IMPL_ORIG.close)(&treA.file); NAT(IMPL_ORIG.close)(&treB.file);
  unregister_tree(&treA); unregister_tree(&treB);
  return g_bad;
}
static int t_tree(void) {
  if (!load_names()) { log_str("  run/tre_names.txt missing\n"); return 1; }
  return t_tree_one("GAMEFLOW.TRE") + t_tree_one("OBJECTS.TRE") + t_tree_one("MISSIONS.TRE") +
         t_tree_one("CD1MISS.TRE") + t_tree_one("CD1MOVIE.TRE");
}

const Test file_tests[] = {{"TreeFile_NameHash", t_hash}, {"IffFile walk", t_iff}, {"TreeFile members", t_tree}, {0}};
#else
const Test file_tests[] = {{0}};
#endif
