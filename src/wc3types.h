/* Game structures used by the ports. Layouts follow the Ghidra /WC3 types;
   offsets are checked at compile time. */
#pragma once
#include "port.h"
#define OFFSET_CHECK(T, f, off) _Static_assert(__builtin_offsetof(T, f) == (off), #T "." #f)
#define SIZE_CHECK(T, n) _Static_assert(sizeof(T) == (n), "sizeof " #T)

typedef struct FileCleanup { struct FileCleanup *P32 next; void *P32 callback; /* __thiscall(FileBase *) */ } FileCleanup;

typedef struct FileBase {
  char name[80];
  struct FileBase *P32 parent;   /* enclosing file for a file inside a .tre */
  struct FileBase *P32 root;     /* outermost file: owns the OS handle and os_pos */
  s32 base_offset;           /* start of this file inside root */
  s32 os_pos;                /* OS file pointer (root only) */
  s32 pos;
  s32 size;
  s32 mode;                  /* 0 create r/w, 1 read, 2 write, 3 r/w existing */
  s32 is_open;
  void *P32 handle;
  u8 flags;                  /* 1 cached/memory, 0x40 handle not owned */
  u8 pad75[3];
  FileCleanup cleanup;
} FileBase;
OFFSET_CHECK(FileBase, parent, 0x50); OFFSET_CHECK(FileBase, flags, 0x74);
OFFSET_CHECK(FileBase, cleanup, 0x78); SIZE_CHECK(FileBase, 0x80);

typedef struct MemBlock { u32 bits; struct MemBlock *P32 prev, *P32 next; } MemBlock;
SIZE_CHECK(MemBlock, 12);

typedef struct TreeHeader { u32 magic, version; s32 tree_offset, tree_end, names_end, index_size; } TreeHeader;

typedef struct TreeFile {
  FileBase file;
  MemBlock children[8];      /* unpacked members currently open */
  char *P32 child_names[8];      /* the FileBase * using each child block */
  TreeHeader header;
  u8 *P32 index;                 /* whole index (header included) */
  u8 unk_11c; u8 pad11d[3];
  FileCleanup cleanup_tail;
} TreeFile;
OFFSET_CHECK(TreeFile, child_names, 0xe0); OFFSET_CHECK(TreeFile, header, 0x100);
OFFSET_CHECK(TreeFile, index, 0x118); SIZE_CHECK(TreeFile, 0x128);

typedef struct IffFormState { struct IffFormState *P32 prev; s32 chunk_start, chunk_len; u32 form_type; s32 end; } IffFormState;

typedef struct IffFile {
  FileBase file;
  FileCleanup cleanup_tail;
  IffFormState *P32 form_stack;
  u32 chunk_id;
  s32 chunk_len;
  s32 chunk_start;
  u32 form_type;
  u32 *P32 p_chunk_id;
  u32 *P32 p_form_type;
} IffFile;
OFFSET_CHECK(IffFile, form_stack, 0x88); SIZE_CHECK(IffFile, 0xa4);

#define IFF_FORM 0x4d524f46u   /* 'FORM' as read little-endian */
#define TRE_MAGIC 0x45525458u  /* 'XTRE' */

/* A purgeable MemBlock (bits & 2): the file its data reloads from follows. */
typedef struct NamedMemBlock { MemBlock mb; char name[80]; } NamedMemBlock;
SIZE_CHECK(NamedMemBlock, 0x5c);

/* Circular doubly linked node used by the file cache rings. */
typedef struct Ring { struct Ring *P32 next, *P32 prev; } Ring;

/* One cached byte range of a file (Mem_Calloc'd). */
typedef struct CacheBlock {
  struct CacheBlock *P32 next, *P32 prev;
  MemBlock mb;               /* owned (bit 0) when read in by the cache */
  s32 start;                 /* offset in the root file */
  s32 size;
} CacheBlock;
SIZE_CHECK(CacheBlock, 0x1c);

/* The cached blocks of one root file, most recently used first. */
typedef struct CacheEntry {
  struct CacheEntry *P32 next, *P32 prev;
  char name[80];
  CacheBlock *P32 blocks;
  u8 pinned;                 /* never trimmed */
  u8 pad5d[3];
} CacheEntry;
OFFSET_CHECK(CacheEntry, blocks, 0x58); SIZE_CHECK(CacheEntry, 0x60);
