typedef int BOOL; typedef void *HANDLE;
__declspec(dllimport) void __stdcall OutputDebugStringA(const char *);
BOOL __stdcall DllMain(HANDLE h, unsigned r, void *p) { if (r == 1) OutputDebugStringA("hello\n"); return 1; }
