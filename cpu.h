#pragma once
#include<stdint.h>
#include<Windows.h>
#include"wmi.h"
#include"winring0.h"
// 存储CPU厂商标记
enum CpuVendor
{
	intel,
	amd,
	unknown
};

class Cpu
{
public:
	Cpu(Wmi* wmi);
	~Cpu();
	int getCpuTemperature();
	int getCpuLoad();

private:
	int getIntelTjMax(DWORD_PTR processAffinityMask);
	int getIntelDelta(DWORD_PTR processAffinityMask);
	void initializeCpuIdentity();
	void initializeCpuLoadSample();
	int getCpuLoadFromSystemTimes();
	CpuVendor cpuVendor;
	uint16_t family;
	uint8_t model;
	Wmi* thisWmi;
	WinRing0* winRing0;
	bool winRing0Available;
	bool hasCpuLoadSample;
	ULONGLONG lastIdleTime;
	ULONGLONG lastKernelTime;
	ULONGLONG lastUserTime;
	int cachedFallbackTemperature;
	ULONGLONG lastFallbackTemperatureTick;
};
