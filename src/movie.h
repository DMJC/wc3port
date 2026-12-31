/* Movie player structures. The stream handler base class lives in XANLIB.DLL
   (__STREAMHANDLER); its layout is taken from the exe's uses of it. */
#pragma once
#include "api.h"

typedef struct StreamHandler StreamHandler;
typedef s32(__cdecl *XlReadFn)(u32 ctx, void *buf, u32 n);
typedef s32(__cdecl *XlSeekFn)(u32 ctx, u32 pos);
typedef struct StreamHandlerVtbl {
  void *(__thiscall *P32 deleting_dtor)(StreamHandler *, u32);
  void(__thiscall *P32 reset)(StreamHandler *);
  void *P32 initStreamer_callbacks, *P32 initStreamer_handle, *P32 initStreamer_file;
  s32(__thiscall *P32 setLanguage)(StreamHandler *, s32);
  s32(__thiscall *P32 getPalette)(StreamHandler *, s32, u8 *P32 *);
  void *P32 getLookup, *P32 seekFrame;
  s32(__thiscall *P32 readNextVideoFrame)(StreamHandler *, void *P32 *);
  s32(__thiscall *P32 readNextAudioFrame)(StreamHandler *, void *P32 *);
  s32(__thiscall *P32 readNextTextFrame)(StreamHandler *, void *P32 *);
  void *P32 getStartFrame;
} StreamHandlerVtbl;

struct StreamHandler {
  const StreamHandlerVtbl *P32 vtable;
  s32 frame_us;            /* 0x04 microseconds per frame */
  s32 unk_08, unk_0c, unk_10;
  u32 frame_limit;         /* 0x14 */
  s32 unk_18;
  s32 streams;             /* 0x1c 1 video, 2 video+sound */
  s32 chunk_size;          /* 0x20 */
  s32 width, height;       /* 0x24 */
  u8 pad2c[0x10];
  s16 snd_format, snd_channels;  /* 0x3c */
  s32 snd_rate, snd_bytes_per_sec;
  s16 snd_block_align, snd_bits;
  s32 version;             /* 0x4c */
  u32 frame;               /* 0x50 */
  u32 branch_count;        /* 0x54 */
  s32 count;               /* 0x58 header block's third word */
  s32 unk_5c;
  s32 shot;                /* 0x60 last SHOT chunk */
  u32 flags;               /* 0x64 2 header read, 4 sound, 0x10 small read-ahead */
  HANDLE P32 file;         /* 0x68 */
  XlReadFn P32 read_cb;    /* 0x6c callback stream (file == 0) */
  u32 read_ctx;            /* 0x70 */
  XlSeekFn P32 seek_cb;    /* 0x74 */
  u32 seek_ctx;            /* 0x78 */
  s32 owns_file;           /* 0x7c file opened by name: closed by reset */
  s32 file_base;           /* 0x80 */
  s32 pos;                 /* 0x84 */
  s32 read_ahead;          /* 0x88 ring capacity */
  u8 *P32 buffer;              /* 0x8c */
  u8 *P32 rd;                  /* 0x90 ring read head (buffered_read) */
  u8 *P32 wr;                  /* 0x94 ring write head (read_ahead) */
  u8 *P32 end;                 /* 0x98 end of valid data before the wrap */
  void *P32 released;          /* 0x9c oldest data still in use (read_ahead stops there) */
  s32 language;            /* 0xa0 */
};
OFFSET_CHECK(StreamHandler, snd_format, 0x3c); OFFSET_CHECK(StreamHandler, version, 0x4c);
OFFSET_CHECK(StreamHandler, file, 0x68); OFFSET_CHECK(StreamHandler, file_base, 0x80);
OFFSET_CHECK(StreamHandler, rd, 0x90); OFFSET_CHECK(StreamHandler, released, 0x9c);
SIZE_CHECK(StreamHandler, 0xa4);

typedef struct SigStreamer {
  StreamHandler base;
  u8 *P32 header;              /* 0xa4 header chunks, lengths byte-swapped in place */
  s32 header_size;
  u32 *P32 branches;           /* 0xac INDX offsets */
} SigStreamer;
SIZE_CHECK(SigStreamer, 0xb0);

/* XANLIB.DLL __STREAMHANDLER members, called through the exe's imports. */
typedef void(__thiscall *XlVoidFn)(StreamHandler *);
typedef s32(__thiscall *XlIntFn)(StreamHandler *);
typedef s32(__thiscall *XlIntArgFn)(StreamHandler *, s32);
typedef StreamHandler *(__thiscall *XlCtorFn)(StreamHandler *);
typedef s32(__thiscall *XlInitFileFn)(StreamHandler *, const char *, s32);
typedef s32(__thiscall *XlInitHandleFn)(StreamHandler *, u32, s32, s32);
typedef s32(__thiscall *XlInitCbFn)(StreamHandler *, XlReadFn, u32, XlSeekFn, u32, s32);
typedef s32(__thiscall *XlReadIntoFn)(StreamHandler *, void *, u32);
typedef void *(__thiscall *XlBufReadFn)(StreamHandler *, s32);
typedef void(__cdecl *XlDeleteFn)(void *);
typedef void *(__cdecl *XlNewFn)(u32);
#define XL(iat, type) NAT(*(type P32 *)(iat))   /* (an import slot: 4 bytes) */
#define XL_setLanguage XL(0x4b54b0, XlIntArgFn)
#define XL_dtor XL(0x4b54b4, XlVoidFn)
#define XL_seek XL(0x4b54c0, XlIntArgFn)
#define XL_initFile XL(0x4b54c4, XlInitFileFn)
#define XL_initHandle XL(0x4b54c8, XlInitHandleFn)
#define XL_initCallbacks XL(0x4b54cc, XlInitCbFn)
#define XL_flush_buffer XL(0x4b54d0, XlVoidFn)
#define XL_read XL(0x4b54d4, XlReadIntoFn)
#define XL_read_long XL(0x4b54d8, XlIntFn)
#define XL_buffered_read XL(0x4b54dc, XlBufReadFn)
#define XL_delete XL(0x4b54e0, XlDeleteFn)
#define XL_ctor XL(0x4b54e4, XlCtorFn)
#define XL_read_ahead XL(0x4b54f4, XlIntFn)
#define XL_new XL(0x4b54f8, XlNewFn)
#define XL_reset XL(0x4b5500, XlVoidFn)

typedef struct SigMovie SigMovie;
typedef struct SigMovieVtbl {
  s32(__thiscall *P32 present)(SigMovie *, s32 late);
  void *P32 deleting_dtor, *P32 init;
  void(__thiscall *P32 release)(SigMovie *);
  void *P32 run_frames, *P32 stop_audio;
} SigMovieVtbl;

#pragma pack(push, 4)
struct SigMovie {
  const SigMovieVtbl *P32 vtable;
  s32 frames_left;           /* 0x04 to read from the stream */
  s32 frames_pending;        /* 0x08 to present */
  s32 frames_shown;          /* 0x0c */
  SigStreamer *P32 stream;       /* 0x10 */
  void *P32 *P32 dsbuffer;           /* 0x14 IDirectSoundBuffer */
  u32 audio_block;           /* 0x18 sound buffer bytes */
  u8 shots[8];               /* 0x1c per queue slot */
  void *P32 frames[8];           /* 0x24 VGA chunk per slot (null = empty) */
  u32 frame_no[8];           /* 0x44 */
  void *P32 texts[8];            /* 0x64 TEXT string per slot */
  u32 head, tail;            /* 0x84 */
  s32 playing;               /* 0x8c sound buffer playing */
  s32 audio_queued;          /* 0x90 bytes written to the sound buffer */
  s32 last_queued;           /* 0x94 */
  s32 audio_ahead;           /* 0x98 bytes written but not played */
  u32 block_pos;             /* 0x9c write position in the sound buffer */
  u32 audio_len;             /* 0xa0 sound bytes per frame */
  u8 *P32 ring;                  /* 0xa4 */
  u8 *P32 ring_out, *P32 ring_in;    /* 0xa8 read / write heads */
  s32 ring_size;             /* 0xb0 */
  s32 underrun;              /* 0xb4 sound buffer nearly drained */
  s64 ticks_per_frame;       /* 0xb8 performance-counter ticks */
  s64 start_time;            /* 0xc0 when the next frame is due (0 = now) */
  s32 prefilled;             /* 0xc8 queue filled once */
  u8 *P32 silence;               /* 0xcc audio_len bytes */
  s32 unk_d0;
  s32 seeking;               /* 0xd4 set by the player during a branch seek */
  u8 pad_d8[0x14];
};
#pragma pack(pop)
SIZE_CHECK(SigMovie, 0xec);
OFFSET_CHECK(SigMovie, ticks_per_frame, 0xb8); OFFSET_CHECK(SigMovie, seeking, 0xd4);

typedef struct MoviePlayer {
  SigMovie base;
  HANDLE P32 thread;           /* 0xec branch-seek thread */
  struct XanDecoder *P32 decoder;/* 0xf0 */
  u32 seek_state;            /* 0xf4 1 seeking, 2 failed, 4 done */
} MoviePlayer;
SIZE_CHECK(MoviePlayer, 0xf8);

typedef struct InflightMovie {
  SigStreamer *P32 streamer;
  FileBase *P32 file;
  struct XanDecoder *P32 decoder;
  s32 width, height, frame;
  u8 playing;
} InflightMovie;

/* sigmovie.c */
SigMovie *__fastcall SigMovie_ctor(SigMovie *m);
void __fastcall SigMovie_dtor(SigMovie *m);
s32 __thiscall SigMovie_Init(SigMovie *m, void *ds, void *primary, SigStreamer *stream, u32 buffer_flags);
s32 __thiscall SigMovie_RunFrames(SigMovie *m, s32 n);

/* sigstream.c */
SigStreamer *__fastcall SigStreamer_ctor(SigStreamer *s);
s32 __thiscall SigStreamer_InitCallbacks(SigStreamer *s, XlReadFn rd, u32 rctx, XlSeekFn sk, u32 sctx, s32 flags);
s32 __thiscall SigStreamer_SeekBranch(SigStreamer *s, u32 branch);

