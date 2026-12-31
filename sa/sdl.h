/* The part of SDL2 the platform layer uses, declared here (the 32-bit
   build has no SDL2 development files) and loaded with dlopen. The struct
   layouts are SDL2's stable ABI. */
#pragma once
#include "sa.h"

#define SDL_INIT_TIMER 0x01u
#define SDL_INIT_AUDIO 0x10u
#define SDL_INIT_VIDEO 0x20u
#define SDL_INIT_JOYSTICK 0x200u
#define SDL_INIT_EVENTS 0x4000u

#define SDL_WINDOWPOS_CENTERED 0x2FFF0000u
#define SDL_WINDOW_FULLSCREEN_DESKTOP 0x1001u
#define SDL_WINDOW_RESIZABLE 0x20u
#define SDL_WINDOW_HIDDEN 0x8u
#define SDL_RENDERER_ACCELERATED 0x2u
#define SDL_RENDERER_PRESENTVSYNC 0x4u
#define SDL_PIXELFORMAT_ARGB8888 0x16362004u
#define SDL_PIXELFORMAT_IYUV 0x56555949u
#define SDL_TEXTUREACCESS_STREAMING 1

#define SDL_QUIT 0x100
#define SDL_WINDOWEVENT 0x200
#define SDL_KEYDOWN 0x300
#define SDL_KEYUP 0x301
#define SDL_TEXTINPUT 0x303
#define SDL_MOUSEMOTION 0x400
#define SDL_MOUSEBUTTONDOWN 0x401
#define SDL_MOUSEBUTTONUP 0x402
#define SDL_WINDOWEVENT_FOCUS_GAINED 12
#define SDL_WINDOWEVENT_FOCUS_LOST 13
#define SDL_WINDOWEVENT_CLOSE 14

#define KMOD_LSHIFT 0x0001
#define KMOD_RSHIFT 0x0002
#define KMOD_LCTRL 0x0040
#define KMOD_RCTRL 0x0080
#define KMOD_LALT 0x0100
#define KMOD_RALT 0x0200

#define AUDIO_S16LSB 0x8010
#define AUDIO_U8 0x0008

typedef struct { s32 scancode, sym; u16 mod; u32 unused; } SDL_Keysym;
typedef struct { u32 type, timestamp, windowID; u8 state, repeat, pad2, pad3; SDL_Keysym keysym; } SDL_KeyboardEvent;
typedef struct { u32 type, timestamp, windowID; char text[32]; } SDL_TextInputEvent;
typedef struct { u32 type, timestamp, windowID, which, state; s32 x, y, xrel, yrel; } SDL_MouseMotionEvent;
typedef struct { u32 type, timestamp, windowID, which; u8 button, state, clicks, pad1; s32 x, y; } SDL_MouseButtonEvent;
typedef struct { u32 type, timestamp, windowID; u8 event, pad1, pad2, pad3; s32 data1, data2; } SDL_WindowEvent;
typedef union {
  u32 type;
  SDL_KeyboardEvent key;
  SDL_TextInputEvent text;
  SDL_MouseMotionEvent motion;
  SDL_MouseButtonEvent button;
  SDL_WindowEvent window;
  u8 pad[56];
} SDL_Event;
typedef struct { s32 freq; u16 format; u8 channels, silence; u16 samples, padding; u32 size; void (*callback)(void *, u8 *, int); void *userdata; } SDL_AudioSpec;
typedef struct { s32 x, y, w, h; } SDL_Rect;

/* name, return type, arguments */
#define SDL_FUNCS(X) \
  X(SDL_Init, int, (u32)) \
  X(SDL_Quit, void, (void)) \
  X(SDL_GetError, const char *, (void)) \
  X(SDL_SetHint, int, (const char *, const char *)) \
  X(SDL_CreateWindow, void *, (const char *, int, int, int, int, u32)) \
  X(SDL_DestroyWindow, void, (void *)) \
  X(SDL_SetWindowTitle, void, (void *, const char *)) \
  X(SDL_ShowWindow, void, (void *)) \
  X(SDL_SetWindowFullscreen, int, (void *, u32)) \
  X(SDL_GetWindowFlags, u32, (void *)) \
  X(SDL_GetWindowSize, void, (void *, int *, int *)) \
  X(SDL_CreateRenderer, void *, (void *, int, u32)) \
  X(SDL_RenderSetLogicalSize, int, (void *, int, int)) \
  X(SDL_GetRendererOutputSize, int, (void *, int *, int *)) \
  X(SDL_CreateTexture, void *, (void *, u32, int, int, int)) \
  X(SDL_UpdateTexture, int, (void *, const SDL_Rect *, const void *, int)) \
  X(SDL_RenderClear, int, (void *)) \
  X(SDL_RenderCopy, int, (void *, void *, const SDL_Rect *, const SDL_Rect *)) \
  X(SDL_RenderPresent, void, (void *)) \
  X(SDL_UpdateYUVTexture, int, (void *, const SDL_Rect *, const u8 *, int, const u8 *, int, const u8 *, int)) \
  X(SDL_SetTextureBlendMode, int, (void *, int)) \
  X(SDL_SetTextureColorMod, int, (void *, u8, u8, u8)) \
  X(SDL_DestroyTexture, void, (void *)) \
  X(SDL_PollEvent, int, (SDL_Event *)) \
  X(SDL_WaitEventTimeout, int, (SDL_Event *, int)) \
  X(SDL_GetTicks, u32, (void)) \
  X(SDL_Delay, void, (u32)) \
  X(SDL_GetPerformanceCounter, u64, (void)) \
  X(SDL_GetPerformanceFrequency, u64, (void)) \
  X(SDL_ShowCursor, int, (int)) \
  X(SDL_WarpMouseInWindow, void, (void *, int, int)) \
  X(SDL_GetModState, u32, (void)) \
  X(SDL_StartTextInput, void, (void)) \
  X(SDL_ShowSimpleMessageBox, int, (u32, const char *, const char *, void *)) \
  X(SDL_OpenAudioDevice, u32, (const char *, int, const SDL_AudioSpec *, SDL_AudioSpec *, int)) \
  X(SDL_PauseAudioDevice, void, (u32, int)) \
  X(SDL_LockAudioDevice, void, (u32)) \
  X(SDL_UnlockAudioDevice, void, (u32)) \
  X(SDL_CloseAudioDevice, void, (u32)) \
  X(SDL_NumJoysticks, int, (void)) \
  X(SDL_JoystickOpen, void *, (int)) \
  X(SDL_JoystickUpdate, void, (void)) \
  X(SDL_JoystickNumAxes, int, (void *)) \
  X(SDL_JoystickNumButtons, int, (void *)) \
  X(SDL_JoystickGetAxis, s16, (void *, int)) \
  X(SDL_JoystickGetButton, u8, (void *, int)) \
  X(SDL_JoystickGetHat, u8, (void *, int)) \
  X(SDL_JoystickNumHats, int, (void *)) \
  X(SDL_JoystickName, const char *, (void *))

#define SDL_DECL(name, ret, args) extern ret(*name) args;
SDL_FUNCS(SDL_DECL)
#undef SDL_DECL
