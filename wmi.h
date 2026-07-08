#pragma once

#include <Wbemidl.h>
#include <windows.h>
#include <stdexcept>

#ifdef _MSC_VER
#pragma comment(lib, "wbemuuid.lib")
#endif

class Wmi
{
public:
	Wmi();
	~Wmi();
	int getCpuLoadForWmi();
	int getThermalZoneTemperatureForWmi();

private:
	HRESULT hres;
	IWbemServices* pSvc = NULL;
	IWbemLocator* pLoc = NULL;
	IEnumWbemClassObject* pEnumerator = NULL;
	void releaseEnumerator();
};
