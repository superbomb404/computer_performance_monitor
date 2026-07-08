#pragma once
#include <stdexcept>
#include <Windows.h>
#include <setupapi.h>
#include <devguid.h>
#include <iostream>
#include <string>
#include <vector>

#pragma comment(lib, "setupapi.lib")

class SerialPorts
{
public:
	SerialPorts();
	~SerialPorts();
	void writeData(uint32_t cmd, uint8_t data);
	void writeOptionalData(uint32_t cmd, uint8_t data);
	bool isLink;

private:
	std::vector<std::wstring> enumSerialPorts();
	void linkSreialPorts();
	void close();
	bool writeDataInternal(uint32_t cmd, uint8_t data, bool requireAck);
	uint32_t encode(uint32_t data);
	bool optionalDataSupported;
};
