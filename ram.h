#pragma once
#include <stdexcept>
#include <Windows.h>
class  Ram
{
public:
	 Ram();
	~ Ram();
	double readLoad();
	double readTotal();
	double readUsed();

private:
	MEMORYSTATUSEX memoryStatus;
	double load;
	double total;
	double used;
	void upData();
};
