#include "serialPorts.h"

HANDLE hSerial = NULL;

void SerialPorts::close() {
	if (hSerial != NULL && hSerial != INVALID_HANDLE_VALUE) {
		CloseHandle(hSerial);
		hSerial = NULL;
	}
	isLink = false;
	optionalDataSupported = true;
}

SerialPorts::SerialPorts()
{
	isLink = false;
	optionalDataSupported = true;
	try
	{
		SerialPorts::linkSreialPorts();
	}
	catch (const std::exception&)
	{
		isLink = false;
	}
}

SerialPorts::~SerialPorts()
{
	try
	{
		SerialPorts::close();
	}
	catch (const std::exception&)
	{
	}
}

std::vector<std::wstring> SerialPorts::enumSerialPorts() {
	std::vector<std::wstring> ports;
	std::vector<std::wstring> usbPorts;
	std::vector<std::wstring> otherPorts;
	HKEY hKey;
	if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
		throw std::invalid_argument("Failed to enumerate serial ports.");
	}

	for (DWORD i = 0;; i++) {
		wchar_t valueName[256] = {};
		wchar_t portName[256] = {};
		DWORD valueNameSize = sizeof(valueName) / sizeof(valueName[0]);
		DWORD portNameSize = sizeof(portName);
		DWORD type = 0;
		LONG result = RegEnumValueW(hKey, i, valueName, &valueNameSize, NULL, &type, reinterpret_cast<LPBYTE>(portName), &portNameSize);
		if (result == ERROR_NO_MORE_ITEMS) {
			break;
		}
		if (result == ERROR_SUCCESS && type == REG_SZ && portName[0] != L'\0') {
			std::wstring deviceName = valueName;
			if (deviceName.find(L"BthModem") != std::wstring::npos) {
				continue;
			}

			std::wstring portPath = L"\\\\.\\";
			portPath += portName;
			if (deviceName.find(L"USBSER") != std::wstring::npos) {
				usbPorts.push_back(portPath);
			}
			else {
				otherPorts.push_back(portPath);
			}
		}
	}

	RegCloseKey(hKey);
	ports.insert(ports.end(), usbPorts.begin(), usbPorts.end());
	ports.insert(ports.end(), otherPorts.begin(), otherPorts.end());
	return ports;
}

uint32_t SerialPorts::encode(uint32_t data) {
	uint32_t dataTemp = data;
	for (uint8_t i = 0; i < sizeof(data) - 1; i++)
	{
		dataTemp = dataTemp << 8;
		uint32_t dataTemp8 = data << ((2 - i) * 8);
		dataTemp8 = dataTemp8 >> (3 * 8);
		dataTemp = dataTemp + dataTemp8;
	}
	return dataTemp;
}

void SerialPorts::linkSreialPorts() {
	std::vector<std::wstring> serialPorts = enumSerialPorts();
	for (const auto& port : serialPorts) {
		hSerial = CreateFile(port.c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		if (hSerial == INVALID_HANDLE_VALUE) {
			continue;
		}

		COMMTIMEOUTS timeouts = { 0 };
		timeouts.ReadIntervalTimeout = MAXDWORD;
		timeouts.ReadTotalTimeoutConstant = 500;
		timeouts.ReadTotalTimeoutMultiplier = 100;
		if (!SetCommTimeouts(hSerial, &timeouts)) {
			SerialPorts::close();
			continue;
		}

		DCB dcbSerialParams = { 0 };
		dcbSerialParams.DCBlength = sizeof(dcbSerialParams);
		if (!GetCommState(hSerial, &dcbSerialParams)) {
			SerialPorts::close();
			continue;
		}
		dcbSerialParams.BaudRate = CBR_9600;
		dcbSerialParams.ByteSize = 8;
		dcbSerialParams.StopBits = ONESTOPBIT;
		dcbSerialParams.Parity = NOPARITY;
		dcbSerialParams.fParity = false;
		dcbSerialParams.fDtrControl = DTR_CONTROL_ENABLE;
		if (!SetCommState(hSerial, &dcbSerialParams)) {
			SerialPorts::close();
			continue;
		}

		uint32_t data = encode(0x5aa5ff01);
		DWORD bytesWritten = 0;
		if (!WriteFile(hSerial, &data, sizeof(data), &bytesWritten, NULL) || bytesWritten != sizeof(data)) {
			SerialPorts::close();
			continue;
		}

		data = 0x0;
		DWORD bytesRead = 0;
		if (!ReadFile(hSerial, &data, sizeof(data), &bytesRead, NULL) || bytesRead != sizeof(data)) {
			SerialPorts::close();
			continue;
		}

		data = encode(data);
		if (data == 0x5AA5FF10) {
			isLink = true;
			optionalDataSupported = true;
			break;
		}

		SerialPorts::close();
	}
}

bool SerialPorts::writeDataInternal(uint32_t cmd, uint8_t data, bool requireAck) {
	if (!isLink) {
		SerialPorts::linkSreialPorts();
		if (!isLink) {
			throw std::invalid_argument("Serial device is not connected.");
		}
	}

	uint32_t dataTemp = cmd << 8;
	dataTemp = dataTemp + data;
	dataTemp = encode(dataTemp);
	DWORD bytesWritten = 0;
	if (!WriteFile(hSerial, &dataTemp, sizeof(dataTemp), &bytesWritten, NULL) || bytesWritten != sizeof(dataTemp)) {
		SerialPorts::close();
		throw std::invalid_argument("Failed to write serial data.");
	}

	DWORD bytesRead = 0;
	if (!ReadFile(hSerial, &dataTemp, sizeof(dataTemp), &bytesRead, NULL) || bytesRead != sizeof(dataTemp)) {
		if (requireAck) {
			SerialPorts::close();
			throw std::invalid_argument("Failed to read serial ACK.");
		}
		return false;
	}

	dataTemp = encode(dataTemp);
	if (dataTemp != ((cmd << 8) + 0xff)) {
		if (requireAck) {
			SerialPorts::close();
			throw std::invalid_argument("Serial ACK validation failed.");
		}
		return false;
	}

	return true;
}

void SerialPorts::writeData(uint32_t cmd, uint8_t data) {
	writeDataInternal(cmd, data, true);
}

void SerialPorts::writeOptionalData(uint32_t cmd, uint8_t data) {
	if (!optionalDataSupported) {
		return;
	}

	optionalDataSupported = writeDataInternal(cmd, data, false);
}
