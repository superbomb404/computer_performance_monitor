#pragma once
#include <stdexcept>
#include "nvml.h"
//#pragma comment(lib, "nvml.lib")
#include <Windows.h>
enum GpuVendor
{
	gpu_nvidia,
	gpu_amd,
	gpu_unknown
};
class Gpu
{
public:
	Gpu();
	~Gpu();
	int getGpuLoad();
	int getGpuTemperature();
	double getGpuRamLoad();
	double getGpuRamUsed();
	double getGpuRamTotal();

private:
	nvmlReturn_t result;
	HMODULE nvmlLibrary = NULL;
	void upDate();
	int gpuLoad;
	int gpuTemperature;
	double gpuRamLoad;
	double gpuRamUsed;
	double gpuRamTotal;
	void nvidiaInit();
	void amdInit();
	GpuVendor gpuVendor;
};
