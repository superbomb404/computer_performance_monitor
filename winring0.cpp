#include "winring0.h"

GetDllStatusFunc GetDllStatus = NULL;
InitializeOlsFunc InitializeOls = NULL;
DeinitializeOlsFunc DeinitializeOls = NULL;
IsCpuidFunc IsCpuid = NULL;
CpuidFunc Cpuid = NULL;
RdmsrPxFunc RdmsrPx = NULL;

static HMODULE hOls = NULL;

static FARPROC loadOlsProc(const char* name)
{
	FARPROC proc = GetProcAddress(hOls, name);
	if (proc == NULL) {
		throw std::invalid_argument("底层驱动DLL函数加载失败");
	}
	return proc;
}

WinRing0::WinRing0() {
	if (hOls == NULL) {
#ifdef _WIN64
		hOls = LoadLibraryW(L"WinRing0x64.dll");
#else
		hOls = LoadLibraryW(L"WinRing0.dll");
#endif
	}
	if (hOls == NULL) {
		throw std::invalid_argument("底层驱动DLL加载失败");
	}

	GetDllStatus = reinterpret_cast<GetDllStatusFunc>(loadOlsProc("GetDllStatus"));
	InitializeOls = reinterpret_cast<InitializeOlsFunc>(loadOlsProc("InitializeOls"));
	DeinitializeOls = reinterpret_cast<DeinitializeOlsFunc>(loadOlsProc("DeinitializeOls"));
	IsCpuid = reinterpret_cast<IsCpuidFunc>(loadOlsProc("IsCpuid"));
	Cpuid = reinterpret_cast<CpuidFunc>(loadOlsProc("Cpuid"));
	RdmsrPx = reinterpret_cast<RdmsrPxFunc>(loadOlsProc("RdmsrPx"));

	if (InitializeOls() == false) {
		DWORD str = GetDllStatus();//获取失败原因代码
		switch (GetDllStatus())
		{
		case OLS_DLL_NO_ERROR:
			break;
		case OLS_DLL_UNSUPPORTED_PLATFORM:
			throw std::invalid_argument("底层驱动DLL初始化失败，平台不支持");
			break;
		case OLS_DLL_DRIVER_NOT_LOADED:
			throw std::invalid_argument("底层驱动DLL初始化失败，驱动没有加载");
			break;
		case OLS_DLL_DRIVER_NOT_FOUND:
			throw std::invalid_argument("底层驱动DLL初始化失败，驱动找不到");
			break;
		case OLS_DLL_DRIVER_UNLOADED:
			throw std::invalid_argument("底层驱动DLL初始化失败，驱动已卸载");
			break;
		case OLS_DLL_DRIVER_NOT_LOADED_ON_NETWORK:
			throw std::invalid_argument("底层驱动DLL初始化失败，网络上没有驱动程序");
			break;
		case OLS_DLL_UNKNOWN_ERROR:
		default:
			throw std::invalid_argument("底层驱动DLL初始化失败，驱动找不到，未知的错误");
			break;
		}
		throw std::invalid_argument("底层驱动DLL初始化失败，初始化失败");
	}
}

WinRing0::~WinRing0() {
	if (DeinitializeOls != NULL) {
		DeinitializeOls();
	}
}
