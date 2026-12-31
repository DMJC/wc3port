/* Minimal Win32 declarations (no SDK headers: freestanding i686 build). */
#pragma once
typedef int BOOL; typedef void *HANDLE; typedef void *HMODULE; typedef void *FARPROC;
#if defined(__x86_64__)   /* (Windows' sizes: long is 8 bytes on 64-bit Linux) */
typedef unsigned int DWORD; typedef int HRESULT;
#else
typedef unsigned long DWORD; typedef long HRESULT;
#endif
#define WINAPI __stdcall
#ifdef _WIN32
#define IMP __declspec(dllimport)
#else
#define IMP
#endif
IMP BOOL WINAPI VirtualProtect(void *addr, DWORD size, DWORD prot, DWORD *old);
IMP BOOL WINAPI FlushInstructionCache(HANDLE proc, const void *addr, DWORD size);
IMP HANDLE WINAPI GetCurrentProcess(void);
IMP HMODULE WINAPI LoadLibraryA(const char *name);
IMP FARPROC WINAPI GetProcAddress(HMODULE mod, const char *name);
IMP unsigned WINAPI GetSystemDirectoryA(char *buf, unsigned size);
IMP HANDLE WINAPI CreateFileA(const char *name, DWORD access, DWORD share, void *sec, DWORD disp, DWORD flags, HANDLE tmpl);
IMP BOOL WINAPI WriteFile(HANDLE f, const void *buf, DWORD n, DWORD *written, void *ov);
IMP BOOL WINAPI FlushFileBuffers(HANDLE f);
IMP DWORD WINAPI GetEnvironmentVariableA(const char *name, char *buf, DWORD size);
IMP DWORD WINAPI GetTickCount(void);
IMP void WINAPI OutputDebugStringA(const char *s);
IMP DWORD WINAPI SetFilePointer(HANDLE f, long dist, long *high, DWORD method);
IMP BOOL WINAPI CloseHandle(HANDLE h);
IMP BOOL WINAPI ReadFile(HANDLE f, void *buf, DWORD n, DWORD *read, void *ov);
IMP DWORD WINAPI GetFileAttributesA(const char *name);
IMP DWORD WINAPI GetLogicalDriveStringsA(DWORD n, char *buf);
IMP unsigned WINAPI GetDriveTypeA(const char *root);
IMP void WINAPI Sleep(DWORD ms);
IMP void WINAPI EnterCriticalSection(void *cs);
IMP void WINAPI LeaveCriticalSection(void *cs);
IMP BOOL WINAPI QueryPerformanceFrequency(long long *f);
IMP BOOL WINAPI QueryPerformanceCounter(long long *c);
IMP void *WINAPI VirtualAlloc(void *addr, DWORD size, DWORD type, DWORD prot);
IMP void *WINAPI LocalAlloc(DWORD flags, DWORD n);
IMP void *WINAPI LocalFree(void *p);
IMP BOOL WINAPI VirtualFree(void *addr, DWORD size, DWORD type);
typedef struct { DWORD dwLength, dwMemoryLoad, dwTotalPhys, dwAvailPhys, dwTotalPageFile, dwAvailPageFile, dwTotalVirtual, dwAvailVirtual; } MEMORYSTATUS;
IMP void WINAPI GlobalMemoryStatus(MEMORYSTATUS *m);
/* user32 */
IMP int WINAPI LoadStringA(HANDLE inst, unsigned id, char *buf, int n);
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_READWRITE 0x04
#define GENERIC_WRITE 0x40000000
#define FILE_SHARE_READ 1
#define CREATE_ALWAYS 2
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
