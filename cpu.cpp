#include "cpu.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>

static ULONGLONG fileTimeToUInt64(const FILETIME& fileTime)
{
	ULARGE_INTEGER value;
	value.LowPart = fileTime.dwLowDateTime;
	value.HighPart = fileTime.dwHighDateTime;
	return value.QuadPart;
}

Cpu::Cpu(Wmi* wmi) {
	thisWmi = wmi;
	winRing0 = nullptr;
	winRing0Available = false;
	hasCpuLoadSample = false;
	lastIdleTime = 0;
	lastKernelTime = 0;
	lastUserTime = 0;
	cachedFallbackTemperature = 0;
	lastFallbackTemperatureTick = 0;
	cpuVendor = unknown;
	family = 0x0;
	model = 0x0;

	try
	{
		winRing0 = new WinRing0;
		winRing0Available = true;
		initializeCpuIdentity();
	}
	catch (const std::exception&)
	{
		winRing0 = nullptr;
		winRing0Available = false;
		cpuVendor = unknown;
	}

	initializeCpuLoadSample();
}

Cpu::~Cpu()
{
	if (winRing0 != nullptr) {
		delete winRing0;
		winRing0 = nullptr;
	}
	if (thisWmi != nullptr) {
		delete thisWmi;
		thisWmi = nullptr;
	}
}

void Cpu::initializeCpuIdentity()
{
	if (!winRing0Available || IsCpuid == nullptr || Cpuid == nullptr || IsCpuid() == false)
	{
		return;
	}

	DWORD eax = 0;
	DWORD ebx = 0;
	DWORD ecx = 0;
	DWORD edx = 0;
	if (Cpuid(0, &eax, &ebx, &ecx, &edx) == false) {
		return;
	}

	char vendorId[13] = {};
	std::memcpy(vendorId, &ebx, 4);
	std::memcpy(vendorId + 4, &edx, 4);
	std::memcpy(vendorId + 8, &ecx, 4);
	std::string cpuVendorStr = vendorId;
	if (cpuVendorStr.find("GenuineIntel") != std::string::npos) {
		cpuVendor = intel;
	}
	else if (cpuVendorStr.find("AuthenticAMD") != std::string::npos) {
		cpuVendor = amd;
	}
	else {
		cpuVendor = unknown;
		return;
	}

	if (Cpuid(0x1, &eax, &ebx, &ecx, &edx) == false) {
		cpuVendor = unknown;
		return;
	}

	family = (uint16_t)(eax >> 8) & 0xf;
	model = (uint16_t)(eax >> 4) & 0xf;
	if (family == 0xf || family == 0x6) {
		model = (((eax >> 16) & 0xf) << 4) + model;
	}
	if (family == 0xf) {
		family = ((eax >> 20) & 0xff) + family;
	}
}

void Cpu::initializeCpuLoadSample()
{
	FILETIME idleTime = {};
	FILETIME kernelTime = {};
	FILETIME userTime = {};
	if (GetSystemTimes(&idleTime, &kernelTime, &userTime)) {
		lastIdleTime = fileTimeToUInt64(idleTime);
		lastKernelTime = fileTimeToUInt64(kernelTime);
		lastUserTime = fileTimeToUInt64(userTime);
		hasCpuLoadSample = true;
	}
}

int Cpu::getIntelTjMax(DWORD_PTR processAffinityMask) {
	DWORD eax = 0;
	DWORD edx = 0;
	if (RdmsrPx == nullptr || RdmsrPx(0x1a2, &eax, &edx, processAffinityMask) == false) {
		throw std::invalid_argument("Failed to read Intel TjMax MSR.");
	}
	eax &= 0x00FF0000;
	int tjMax = (eax >> 16) & 0xff;
	if (tjMax <= 0) {
		throw std::invalid_argument("Invalid Intel TjMax value.");
	}
	return tjMax;
}

int Cpu::getIntelDelta(DWORD_PTR processAffinityMask) {
	DWORD eax = 0;
	DWORD edx = 0;
	if (RdmsrPx == nullptr || RdmsrPx(0x19c, &eax, &edx, processAffinityMask) == false) {
		throw std::invalid_argument("Failed to read Intel temperature MSR.");
	}
	eax &= 0x007F0000;
	return (eax >> 16) & 0xff;
}

int Cpu::getCpuTemperature() {
	if (winRing0Available && cpuVendor == intel)
	{
		switch (family)
		{
		case 0x6:
			switch (model)
			{
			case 0x1A:
			case 0x1E:
			case 0x1F:
			case 0x25:
			case 0x2C:
			case 0x2E:
			case 0x2F:
			case 0x2A:
			case 0x2D:
			case 0x3A:
			case 0x3E:
			case 0x3C:
			case 0x3F:
			case 0x45:
			case 0x46:
			case 0x3D:
			case 0x47:
			case 0x4F:
			case 0x56:
			case 0x36:
			case 0x37:
			case 0x4A:
			case 0x4D:
			case 0x5A:
			case 0x5D:
			case 0x4E:
			case 0x5E:
			case 0x55:
			case 0x4C:
			case 0x8E:
			case 0x9E:
			case 0x97:
			case 0x9A:
			case 0x5C:
			case 0x5F:
			case 0x7A:
			case 0x66:
			case 0x7D:
			case 0x7E:
			case 0x6A:
			case 0x6C:
			case 0xA5:
			case 0xA6:
			case 0x86:
			case 0x8C:
			case 0x8D:
			case 0xB7:
			case 0xBA:
			{
				SYSTEM_INFO systemInfo = {};
				GetSystemInfo(&systemInfo);
				DWORD processorsNumber = systemInfo.dwNumberOfProcessors;
				DWORD_PTR maxMaskBits = sizeof(DWORD_PTR) * 8;
				DWORD processorsToRead = std::min<DWORD>(processorsNumber, static_cast<DWORD>(maxMaskBits));
				int temperatureAll = 0;
				int temperatureCount = 0;

				for (DWORD i = 0; i < processorsToRead; i++)
				{
					try
					{
						DWORD_PTR affinityMask = static_cast<DWORD_PTR>(1) << i;
						int tjMax = Cpu::getIntelTjMax(affinityMask);
						int delta = Cpu::getIntelDelta(affinityMask);
						int temperature = tjMax - delta;
						if (temperature > 0 && temperature < 130) {
							temperatureAll += temperature;
							temperatureCount++;
						}
					}
					catch (const std::exception&)
					{
					}
				}

				if (temperatureCount > 0) {
					return temperatureAll / temperatureCount;
				}
				break;
			}
			default:
				break;
			}
			break;
		default:
			break;
		}
	}

	ULONGLONG now = GetTickCount64();
	if (cachedFallbackTemperature > 0 && now - lastFallbackTemperatureTick < 5000)
	{
		return cachedFallbackTemperature;
	}

	try
	{
		Wmi thermalWmi;
		cachedFallbackTemperature = thermalWmi.getThermalZoneTemperatureForWmi();
		lastFallbackTemperatureTick = now;
		return cachedFallbackTemperature;
	}
	catch (const std::exception&)
	{
	}

	return 0;
}

int Cpu::getCpuLoadFromSystemTimes() {
	FILETIME idleTime = {};
	FILETIME kernelTime = {};
	FILETIME userTime = {};
	if (!GetSystemTimes(&idleTime, &kernelTime, &userTime)) {
		throw std::invalid_argument("Failed to read CPU times.");
	}

	ULONGLONG currentIdleTime = fileTimeToUInt64(idleTime);
	ULONGLONG currentKernelTime = fileTimeToUInt64(kernelTime);
	ULONGLONG currentUserTime = fileTimeToUInt64(userTime);

	if (!hasCpuLoadSample) {
		lastIdleTime = currentIdleTime;
		lastKernelTime = currentKernelTime;
		lastUserTime = currentUserTime;
		hasCpuLoadSample = true;
		return 0;
	}

	ULONGLONG idleDiff = currentIdleTime - lastIdleTime;
	ULONGLONG kernelDiff = currentKernelTime - lastKernelTime;
	ULONGLONG userDiff = currentUserTime - lastUserTime;
	ULONGLONG totalDiff = kernelDiff + userDiff;

	lastIdleTime = currentIdleTime;
	lastKernelTime = currentKernelTime;
	lastUserTime = currentUserTime;

	if (totalDiff == 0 || totalDiff < idleDiff) {
		return 0;
	}

	int load = static_cast<int>(((totalDiff - idleDiff) * 100 + totalDiff / 2) / totalDiff);
	return std::max(0, std::min(100, load));
}

int Cpu::getCpuLoad() {
	try
	{
		return getCpuLoadFromSystemTimes();
	}
	catch (const std::exception&)
	{
	}

	if (thisWmi != nullptr)
	{
		try
		{
			return thisWmi->getCpuLoadForWmi();
		}
		catch (const std::exception&)
		{
		}
	}

	try
	{
		Wmi loadWmi;
		return loadWmi.getCpuLoadForWmi();
	}
	catch (const std::exception&)
	{
	}

	return 0;
}
