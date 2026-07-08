#pragma once
#include "windows.h"
#include <stdexcept>

typedef DWORD(WINAPI* GetDllStatusFunc)();
typedef BOOL(WINAPI* InitializeOlsFunc)();
typedef VOID(WINAPI* DeinitializeOlsFunc)();
typedef BOOL(WINAPI* IsCpuidFunc)();
typedef BOOL(WINAPI* CpuidFunc)(DWORD index, PDWORD eax, PDWORD ebx, PDWORD ecx, PDWORD edx);
typedef BOOL(WINAPI* RdmsrPxFunc)(DWORD index, PDWORD eax, PDWORD edx, DWORD_PTR processAffinityMask);

extern GetDllStatusFunc GetDllStatus;
extern InitializeOlsFunc InitializeOls;
extern DeinitializeOlsFunc DeinitializeOls;
extern IsCpuidFunc IsCpuid;
extern CpuidFunc Cpuid;
extern RdmsrPxFunc RdmsrPx;

#ifdef _MSC_VER
#ifdef _WIN64
#pragma comment(lib, "WinRing0x64.lib")
#else
#pragma comment(lib, "WinRing0.lib")
#endif
#endif

// winRing0驱动初始化需要的参数
#define OLS_DLL_NO_ERROR						0
#define OLS_DLL_UNSUPPORTED_PLATFORM			1
#define OLS_DLL_DRIVER_NOT_LOADED				2
#define OLS_DLL_DRIVER_NOT_FOUND				3
#define OLS_DLL_DRIVER_UNLOADED					4
#define OLS_DLL_DRIVER_NOT_LOADED_ON_NETWORK	5
#define OLS_DLL_UNKNOWN_ERROR					9

class WinRing0 {
private:

public:
	WinRing0();
	~WinRing0();
};
