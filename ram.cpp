#include "ram.h"

Ram::Ram()
{
    load = 0;
    used = 0;
    total = 0;
    memoryStatus.dwLength = sizeof(memoryStatus);
}

Ram::~Ram()
{
}

void Ram::upData() {
    if (GlobalMemoryStatusEx(&memoryStatus)) {
        DWORDLONG totalPhysicalMemory = memoryStatus.ullTotalPhys;
        DWORDLONG availablePhysicalMemory = memoryStatus.ullAvailPhys;
        DWORDLONG usedPhysicalMemory = totalPhysicalMemory - availablePhysicalMemory;
        const double bytesPerGiB = 1024.0 * 1024.0 * 1024.0;

        total = totalPhysicalMemory / bytesPerGiB;
        used = usedPhysicalMemory / bytesPerGiB;
        load = totalPhysicalMemory == 0 ? 0 : (usedPhysicalMemory * 100.0 / totalPhysicalMemory);
    }
    else {
        throw std::invalid_argument("Failed to read memory information.");
    }
}

double Ram::readLoad() {
    try
    {
        Ram::upData();
    }
    catch (const std::exception& e)
    {
        throw std::invalid_argument(e.what());
    }
    return load;
}

double Ram::readTotal() {
    try
    {
        Ram::upData();
    }
    catch (const std::exception& e)
    {
        throw std::invalid_argument(e.what());
    }
    return total;
}

double Ram::readUsed() {
    try
    {
        Ram::upData();
    }
    catch (const std::exception& e)
    {
        throw std::invalid_argument(e.what());
    }
    return used;
}
