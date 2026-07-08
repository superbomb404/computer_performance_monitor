#include "wmi.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

static int variantToInt(const VARIANT& value)
{
	switch (value.vt)
	{
	case VT_I1:
		return value.cVal;
	case VT_UI1:
		return value.bVal;
	case VT_I2:
		return value.iVal;
	case VT_UI2:
		return value.uiVal;
	case VT_I4:
	case VT_INT:
		return value.intVal;
	case VT_UI4:
	case VT_UINT:
		return static_cast<int>(value.uintVal);
	case VT_I8:
		return static_cast<int>(value.llVal);
	case VT_UI8:
		return static_cast<int>(value.ullVal);
	case VT_BSTR:
		return _wtoi(value.bstrVal);
	default:
		throw std::invalid_argument("Unsupported WMI property type.");
	}
}

Wmi::Wmi()
{
	hres = CoInitializeEx(0, COINIT_MULTITHREADED);
	if (FAILED(hres))
	{
		throw std::invalid_argument("Failed to initialize COM library.");
	}

	hres = CoInitializeSecurity(
		NULL,
		-1,
		NULL,
		NULL,
		RPC_C_AUTHN_LEVEL_DEFAULT,
		RPC_C_IMP_LEVEL_IMPERSONATE,
		NULL,
		EOAC_NONE,
		NULL
	);

	if (FAILED(hres) && hres != RPC_E_TOO_LATE)
	{
		CoUninitialize();
		throw std::invalid_argument("Failed to initialize COM security.");
	}

	hres = CoCreateInstance(
		CLSID_WbemLocator,
		0,
		CLSCTX_INPROC_SERVER,
		IID_IWbemLocator,
		(LPVOID*)&pLoc
	);
	if (FAILED(hres))
	{
		CoUninitialize();
		throw std::invalid_argument("Failed to create IWbemLocator object.");
	}

	BSTR wmiNamespace = SysAllocString(L"ROOT\\CIMV2");
	hres = pLoc->ConnectServer(
		wmiNamespace,
		NULL,
		NULL,
		NULL,
		0,
		NULL,
		NULL,
		&pSvc
	);
	SysFreeString(wmiNamespace);
	if (FAILED(hres))
	{
		pLoc->Release();
		pLoc = NULL;
		CoUninitialize();
		throw std::invalid_argument("Could not connect to WMI.");
	}

	hres = CoSetProxyBlanket(
		pSvc,
		RPC_C_AUTHN_WINNT,
		RPC_C_AUTHZ_NONE,
		NULL,
		RPC_C_AUTHN_LEVEL_CALL,
		RPC_C_IMP_LEVEL_IMPERSONATE,
		NULL,
		EOAC_NONE
	);

	if (FAILED(hres))
	{
		pSvc->Release();
		pSvc = NULL;
		pLoc->Release();
		pLoc = NULL;
		CoUninitialize();
		throw std::invalid_argument("Could not set WMI security levels.");
	}
}

Wmi::~Wmi()
{
	releaseEnumerator();
	if (pSvc != NULL) {
		pSvc->Release();
		pSvc = NULL;
	}
	if (pLoc != NULL) {
		pLoc->Release();
		pLoc = NULL;
	}
	CoUninitialize();
}

void Wmi::releaseEnumerator()
{
	if (pEnumerator != NULL) {
		pEnumerator->Release();
		pEnumerator = NULL;
	}
}

int Wmi::getCpuLoadForWmi() {
	releaseEnumerator();

	BSTR queryLanguage = SysAllocString(L"WQL");
	BSTR query = SysAllocString(L"SELECT PercentProcessorTime FROM Win32_PerfFormattedData_PerfOS_Processor WHERE Name='_Total'");
	hres = pSvc->ExecQuery(
		queryLanguage,
		query,
		WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
		NULL,
		&pEnumerator
	);
	SysFreeString(queryLanguage);
	SysFreeString(query);
	if (FAILED(hres))
	{
		throw std::invalid_argument("Could not execute CPU load WMI query.");
	}

	int cpuLoad = 0;
	IWbemClassObject* pclsObj = NULL;
	ULONG uReturn = 0;
	HRESULT hr = pEnumerator->Next(WBEM_INFINITE, 1, &pclsObj, &uReturn);
	if (SUCCEEDED(hr) && uReturn != 0 && pclsObj != NULL)
	{
		VARIANT vtProp;
		VariantInit(&vtProp);
		hr = pclsObj->Get(L"PercentProcessorTime", 0, &vtProp, 0, 0);
		if (SUCCEEDED(hr)) {
			cpuLoad = std::max(0, std::min(100, variantToInt(vtProp)));
		}
		VariantClear(&vtProp);
		pclsObj->Release();
	}

	releaseEnumerator();
	return cpuLoad;
}

int Wmi::getThermalZoneTemperatureForWmi()
{
	releaseEnumerator();

	BSTR queryLanguage = SysAllocString(L"WQL");
	BSTR query = SysAllocString(L"SELECT Temperature FROM Win32_PerfFormattedData_Counters_ThermalZoneInformation");
	hres = pSvc->ExecQuery(
		queryLanguage,
		query,
		WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
		NULL,
		&pEnumerator
	);
	SysFreeString(queryLanguage);
	SysFreeString(query);
	if (FAILED(hres))
	{
		throw std::invalid_argument("Could not execute thermal zone WMI query.");
	}

	int maxTemperature = std::numeric_limits<int>::min();
	IWbemClassObject* pclsObj = NULL;
	ULONG uReturn = 0;
	while (pEnumerator != NULL)
	{
		HRESULT hr = pEnumerator->Next(WBEM_INFINITE, 1, &pclsObj, &uReturn);
		if (FAILED(hr) || uReturn == 0) {
			break;
		}

		VARIANT vtProp;
		VariantInit(&vtProp);
		hr = pclsObj->Get(L"Temperature", 0, &vtProp, 0, 0);
		if (SUCCEEDED(hr)) {
			int rawTemperature = variantToInt(vtProp);
			int celsius = rawTemperature;
			if (rawTemperature > 2000) {
				celsius = (rawTemperature - 2732) / 10;
			}
			else if (rawTemperature > 200) {
				celsius = rawTemperature - 273;
			}

			if (celsius > -20 && celsius < 130) {
				maxTemperature = std::max(maxTemperature, celsius);
			}
		}
		VariantClear(&vtProp);
		pclsObj->Release();
		pclsObj = NULL;
	}

	releaseEnumerator();
	if (maxTemperature == std::numeric_limits<int>::min()) {
		throw std::invalid_argument("No valid thermal zone temperature.");
	}
	return maxTemperature;
}
