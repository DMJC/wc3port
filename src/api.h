/* Ported functions called across modules. Each keeps the original's calling
   convention and is also hooked at the original address. */
#pragma once
#include "win32.h"
#include "wc3types.h"

/* file.c */
s32 __thiscall File_Open(FileBase *f, const char *name, s32 mode, s32 report_missing, DWORD attrs);
void __fastcall File_Close(FileBase *f);
void __thiscall File_Seek(FileBase *f, s32 pos);
u32 __thiscall File_Read(FileBase *f, void *buf, u32 n);
s32 __thiscall TreeFile_Open(TreeFile *t, const char *name);
u32 __thiscall TreeFile_FindEntry(TreeFile *t, const u8 *name);
s32 __thiscall TreeFile_OpenChild(TreeFile *t, FileBase *f);

/* mem.c */
MemBlock *__fastcall MemBlock_ctor(MemBlock *b);
void __fastcall MemBlock_dtor(MemBlock *b);
void __fastcall MemBlock_Free(MemBlock *b);
s32 __thiscall MemBlock_Alloc(MemBlock *b, s32 size);
void *__fastcall MemBlock_GetPtr(MemBlock *b);
u32 __fastcall MemBlock_GetSize(MemBlock *b);
void __fastcall MemBlock_LockAll(void *unused);
void __fastcall MemBlock_UnlockAll(void *unused);
s32 __cdecl FileCache_Remove(const char *name);
u32 __cdecl File_ReadMemory(FileBase *f, void *buf, u32 n);
s32 __thiscall File_OpenMemBlock(FileBase *f, const char *name, MemBlock *b);
s32 __cdecl Lzw_Decode(u8 *dst, u8 *src, s32 total, s32 got, FileBase *file);
s32 __cdecl RefPack_Decode(u8 *dst, u8 *src, s32 total, s32 got, FileBase *file);
s32 __cdecl File_OpenWin32(const char *name, s32 mode, HANDLE P32 *out, DWORD attrs);
BOOL __cdecl File_CloseWin32(HANDLE f);

/* xan.c */
typedef struct XanDecoder XanDecoder;
XanDecoder *__cdecl XanDecoder_Create(s32 w, s32 h, u32 flags, u32 version);
BOOL __cdecl XanDecoder_Destroy(XanDecoder *x);
s32 __cdecl XanDecoder_DecodeFrame(XanDecoder *x, const u16 *chunk, u8 *out);
s32 __cdecl XanDecoder_CopyFrame(XanDecoder *x, u8 *dst, s32 pitch, u8 opts);
s32 __thiscall File_ReadString(FileBase *f, char *out);
IffFile *__fastcall IffFile_ctor(IffFile *f);
s32 __thiscall IffFile_FindForm(IffFile *f, u32 type, s32 next);
s32 __thiscall IffFile_FindChunk(IffFile *f, u32 id, s32 next);
u32 __fastcall File_ReadShort(FileBase *f);
u32 __fastcall File_ReadLong(FileBase *f);
