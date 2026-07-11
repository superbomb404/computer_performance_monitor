// computer_performance_monitor.cpp : 定义应用程序的入口点。
//

#include "framework.h"
#include "computer_performance_monitor.h"
#include "hardware.h"
#include <objidl.h>
#include <gdiplus.h>
#include <process.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include "serialPorts.h"
#define MAX_LOADSTRING 100
// 定义自定义消息
#define WM_REFRESH_INFO_END (WM_USER + 1)
#define IDM_TRAY_AUTOSTART 1001
#define IDM_TRAY_EXIT 1002

static const wchar_t* AUTOSTART_REG_PATH = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* AUTOSTART_REG_VALUE = L"computer_performance_monitor";

// 全局变量:
HWND hWnd;
HINSTANCE hInst;                                // 当前实例
WCHAR szTitle[MAX_LOADSTRING];                  // 标题栏文本
WCHAR szWindowClass[MAX_LOADSTRING];            // 主窗口类名
static HFONT hFont30;
static HFONT hFontBold20;
static HFONT hFont20;
static ULONG_PTR gGdiplusToken = 0;
static std::unique_ptr<Gdiplus::Image> gAvatarImage;
static HICON hAvatarIcon = NULL;
HWND hLabeHardwareStatusInfoGpuInfo3Value;
HWND hLabeHardwareStatusInfoGpuInfo2Value;
HWND hLabeHardwareStatusInfoGpuInfo1Value;
HWND hLabeHardwareStatusInfoMemoryInfo1Value;
HWND hLabeHardwareStatusInfoCpuInfo2Value;
HWND hLabeHardwareStatusInfoCpuInfo1Value;
HWND hLabeConnentInfo;
HWND listbox_hwnd;
Hardware* hardware = nullptr;
SerialPorts* serialPorts = nullptr;

// 此代码模块中包含的函数的前向声明:
ATOM                MyRegisterClass(HINSTANCE hInstance);
BOOL                InitInstance(HINSTANCE, int);
LRESULT CALLBACK    WndProc(HWND, UINT, WPARAM, LPARAM);

wchar_t  cpuInfo1Value[20];
wchar_t  cpuInfo2Value[20];
wchar_t  memoryInfo1Value[64];
wchar_t  gpuInfo1Value[20];
wchar_t  gpuInfo2Value[20];
wchar_t  gpuInfo3Value[64];
wchar_t  connentInfoValue[20];
wchar_t  logtxt[64];

struct DecimalByteValue
{
	uint8_t integerPart;
	uint8_t decimalPart;
};

static uint8_t clampToByte(int value)
{
	return static_cast<uint8_t>(std::max(0, std::min(255, value)));
}

static DecimalByteValue splitToHundredths(double value)
{
	if (!std::isfinite(value) || value < 0) {
		value = 0;
	}
	int scaled = static_cast<int>(std::lround(value * 100.0));
	scaled = std::max(0, std::min(25599, scaled));
	return { static_cast<uint8_t>(scaled / 100), static_cast<uint8_t>(scaled % 100) };
}

static std::wstring getExecutableDirectory()
{
	wchar_t path[MAX_PATH] = {};
	DWORD length = GetModuleFileNameW(NULL, path, MAX_PATH);
	if (length == 0 || length >= MAX_PATH) {
		return L".";
	}

	std::wstring modulePath(path, length);
	size_t slashIndex = modulePath.find_last_of(L"\\/");
	return slashIndex == std::wstring::npos ? L"." : modulePath.substr(0, slashIndex);
}

static bool fileExists(const std::wstring& path)
{
	DWORD attributes = GetFileAttributesW(path.c_str());
	return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static std::wstring getAvatarImagePath()
{
	std::wstring executableDirectory = getExecutableDirectory();
	std::wstring candidates[] = {
		executableDirectory + L"\\头像.jpg",
		executableDirectory + L"\\assets\\头像.jpg",
		L"C:\\Users\\Superbomb\\Documents\\电脑副屏-计算机性能监视器\\头像.jpg",
		L".\\头像.jpg"
	};

	for (const std::wstring& candidate : candidates) {
		if (fileExists(candidate)) {
			return candidate;
		}
	}

	return L"";
}

static HICON createAvatarIcon(UINT size)
{
	if (!gAvatarImage) {
		return NULL;
	}

	UINT imageWidth = gAvatarImage->GetWidth();
	UINT imageHeight = gAvatarImage->GetHeight();
	if (imageWidth == 0 || imageHeight == 0) {
		return NULL;
	}

	UINT sourceSize = std::min(imageWidth, imageHeight);
	INT sourceX = static_cast<INT>((imageWidth - sourceSize) / 2);
	INT sourceY = static_cast<INT>((imageHeight - sourceSize) / 2);

	Gdiplus::Bitmap bitmap(size, size, PixelFormat32bppARGB);
	Gdiplus::Graphics graphics(&bitmap);
	graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
	graphics.Clear(Gdiplus::Color(0, 0, 0, 0));
	graphics.DrawImage(gAvatarImage.get(), Gdiplus::Rect(0, 0, size, size),
		sourceX, sourceY, sourceSize, sourceSize, Gdiplus::UnitPixel);

	HICON icon = NULL;
	return bitmap.GetHICON(&icon) == Gdiplus::Ok ? icon : NULL;
}

static HICON getAppIcon(HINSTANCE hInstance)
{
	return hAvatarIcon != NULL ? hAvatarIcon : LoadIcon(hInstance, MAKEINTRESOURCE(IDI_LOGO_32));
}

static void initializeAvatarAssets()
{
	Gdiplus::GdiplusStartupInput gdiplusStartupInput;
	if (Gdiplus::GdiplusStartup(&gGdiplusToken, &gdiplusStartupInput, NULL) != Gdiplus::Ok) {
		gGdiplusToken = 0;
		return;
	}

	std::wstring avatarPath = getAvatarImagePath();
	if (!avatarPath.empty()) {
		std::unique_ptr<Gdiplus::Image> avatarImage(Gdiplus::Image::FromFile(avatarPath.c_str(), FALSE));
		if (avatarImage && avatarImage->GetLastStatus() == Gdiplus::Ok) {
			gAvatarImage = std::move(avatarImage);
			hAvatarIcon = createAvatarIcon(64);
		}
	}
}

static void cleanupAvatarAssets()
{
	if (hAvatarIcon != NULL) {
		DestroyIcon(hAvatarIcon);
		hAvatarIcon = NULL;
	}
	gAvatarImage.reset();
	if (gGdiplusToken != 0) {
		Gdiplus::GdiplusShutdown(gGdiplusToken);
		gGdiplusToken = 0;
	}
}

static void showStartupNotification(HWND owner)
{
	NOTIFYICONDATA nid = {};
	nid.cbSize = sizeof(NOTIFYICONDATA);
	nid.hWnd = owner;
	nid.uID = 1;
	nid.uFlags = NIF_ICON | NIF_INFO;
	nid.hIcon = getAppIcon(hInst);
	lstrcpyW(nid.szInfoTitle, L"傻逼波奇监视器");
	lstrcpyW(nid.szInfo, L"傻逼波奇已启动");
	nid.dwInfoFlags = NIIF_USER;
	Shell_NotifyIconW(NIM_MODIFY, &nid);
}

static void showTrayNotification(HWND owner, const wchar_t* title, const wchar_t* message)
{
	NOTIFYICONDATA nid = {};
	nid.cbSize = sizeof(NOTIFYICONDATA);
	nid.hWnd = owner;
	nid.uID = 1;
	nid.uFlags = NIF_ICON | NIF_INFO;
	nid.hIcon = getAppIcon(hInst);
	lstrcpyW(nid.szInfoTitle, title);
	lstrcpyW(nid.szInfo, message);
	nid.dwInfoFlags = NIIF_USER;
	Shell_NotifyIconW(NIM_MODIFY, &nid);
}

static void removeTrayIcon(HWND owner)
{
	NOTIFYICONDATA nid = {};
	nid.cbSize = sizeof(NOTIFYICONDATA);
	nid.hWnd = owner;
	nid.uID = 1;
	Shell_NotifyIconW(NIM_DELETE, &nid);
}

static void drawAvatarBackground(HDC hdc, const RECT& clientRect)
{
	if (gGdiplusToken == 0) {
		FillRect(hdc, &clientRect, (HBRUSH)GetStockObject(WHITE_BRUSH));
		return;
	}

	INT width = clientRect.right - clientRect.left;
	INT height = clientRect.bottom - clientRect.top;
	Gdiplus::Graphics graphics(hdc);
	Gdiplus::SolidBrush backgroundBrush(Gdiplus::Color(255, 255, 255));
	graphics.FillRectangle(&backgroundBrush, clientRect.left, clientRect.top, width, height);

	if (!gAvatarImage) {
		return;
	}

	UINT imageWidth = gAvatarImage->GetWidth();
	UINT imageHeight = gAvatarImage->GetHeight();
	if (imageWidth == 0 || imageHeight == 0) {
		return;
	}

	Gdiplus::REAL scale = std::max(
		static_cast<Gdiplus::REAL>(width) / static_cast<Gdiplus::REAL>(imageWidth),
		static_cast<Gdiplus::REAL>(height) / static_cast<Gdiplus::REAL>(imageHeight));
	INT drawWidth = static_cast<INT>(imageWidth * scale + 0.5f);
	INT drawHeight = static_cast<INT>(imageHeight * scale + 0.5f);
	INT drawX = clientRect.left + (width - drawWidth) / 2;
	INT drawY = clientRect.top + (height - drawHeight) / 2;

	Gdiplus::ImageAttributes attributes;
	Gdiplus::ColorMatrix colorMatrix = {
		1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 0.0f, 0.16f, 0.0f,
		0.0f, 0.0f, 0.0f, 0.0f, 1.0f
	};
	attributes.SetColorMatrix(&colorMatrix, Gdiplus::ColorMatrixFlagsDefault, Gdiplus::ColorAdjustTypeBitmap);

	graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
	graphics.DrawImage(gAvatarImage.get(), Gdiplus::Rect(drawX, drawY, drawWidth, drawHeight),
		0, 0, imageWidth, imageHeight, Gdiplus::UnitPixel, &attributes);
}

unsigned __stdcall refreshInfoThreadFunc(void* data) {

	while (true)
	{
		Sleep(600);
		CpuInfo cpuInfo = {};
		RamInfo ramInfo = {};
		GpuInfo gpuInfo = {};

		if (hardware != nullptr)
		{
			try
			{
				cpuInfo = hardware->getCpuInfo();
				ramInfo = hardware->getRamInfo();
				gpuInfo = hardware->getGpuInfo();
			}
			catch (const std::exception& e)
			{
				std::string str = "[异常] 硬件信息读取失败：";
				str += e.what();
				SendMessageA(listbox_hwnd, LB_ADDSTRING, 0, (LPARAM)str.c_str());
			}
		}

		// 处理器占用率
		swprintf_s(cpuInfo1Value, 10, L"%d%%", cpuInfo.load);

		// 处理器温度
		swprintf_s(cpuInfo2Value, 10, L"%d℃", cpuInfo.temperature);

		// 内存占用率
		swprintf_s(memoryInfo1Value, 64, L"%.2f%% （%.2fGB/%.2fGB）", ramInfo.load, ramInfo.used, ramInfo.total);

		// 获取GPU信息
		swprintf_s(gpuInfo1Value, 20, L"%d%%", gpuInfo.load);
		swprintf_s(gpuInfo2Value, 20, L"%d℃", gpuInfo.temperature);
		swprintf_s(gpuInfo3Value, 64, L"%.2f%% （%.2fGB/%.2fGB）", gpuInfo.ramInfo.load, gpuInfo.ramInfo.used, gpuInfo.ramInfo.total);
		swprintf_s(connentInfoValue, 20, serialPorts != nullptr && serialPorts->isLink ? L"已连接" : L"未连接");
		
		if (serialPorts != nullptr)
		{
			try
			{
				DecimalByteValue ramLoad = splitToHundredths(ramInfo.load);
				DecimalByteValue ramUsed = splitToHundredths(ramInfo.used);
				DecimalByteValue ramTotal = splitToHundredths(ramInfo.total);
				DecimalByteValue gpuRamLoad = splitToHundredths(gpuInfo.ramInfo.load);
				DecimalByteValue gpuRamUsed = splitToHundredths(gpuInfo.ramInfo.used);
				DecimalByteValue gpuRamTotal = splitToHundredths(gpuInfo.ramInfo.total);

				serialPorts->writeData(0x5aa501, clampToByte(cpuInfo.temperature));
				serialPorts->writeData(0x5aa502, clampToByte(cpuInfo.load));
				serialPorts->writeData(0x5aa503, ramLoad.integerPart);
				serialPorts->writeData(0x5aa504, ramUsed.integerPart);
				serialPorts->writeData(0x5aa505, ramTotal.integerPart);
				serialPorts->writeData(0x5aa506, clampToByte(gpuInfo.temperature));
				serialPorts->writeData(0x5aa507, clampToByte(gpuInfo.load));
				serialPorts->writeData(0x5aa508, gpuRamLoad.integerPart);
				serialPorts->writeData(0x5aa509, gpuRamUsed.integerPart);
				serialPorts->writeData(0x5aa50a, gpuRamTotal.integerPart);

				serialPorts->writeOptionalData(0x5aa50b, ramLoad.decimalPart);
				serialPorts->writeOptionalData(0x5aa50c, ramUsed.decimalPart);
				serialPorts->writeOptionalData(0x5aa50d, ramTotal.decimalPart);
				serialPorts->writeOptionalData(0x5aa50e, gpuRamLoad.decimalPart);
				serialPorts->writeOptionalData(0x5aa50f, gpuRamUsed.decimalPart);
				serialPorts->writeOptionalData(0x5aa510, gpuRamTotal.decimalPart);
			}
			catch (const std::exception&e)
			{
				std::string str = "[异常] ";
				str += e.what();
				SendMessageA(listbox_hwnd, LB_ADDSTRING, 0, (LPARAM)str.c_str());
			}
		}
		
		PostMessage(hWnd, WM_REFRESH_INFO_END, 0, 0);
	}

	return 0;
}

void refreshInfo() {

	uintptr_t threadHandle = _beginthreadex(NULL, 0, &refreshInfoThreadFunc, NULL, 0, NULL);
	if (threadHandle == -1) {
		// 处理创建子线程失败的情况
	}
	else {
		// 关闭线程句柄
		if (threadHandle != 0) {
			CloseHandle(reinterpret_cast<HANDLE>(threadHandle));
		}
	}

}

unsigned __stdcall initializeAppThreadFunc(void* data) {
	swprintf_s(logtxt, L"[...] 正在抽插波奇（初始化串口）");
	SendMessage(listbox_hwnd, LB_ADDSTRING, 0, (LPARAM)logtxt);
	try
	{
		serialPorts = new SerialPorts();
		swprintf_s(logtxt, serialPorts->isLink ? L"[成功] 抽插完成，波奇已发射" : L"[提示] 抽插完成，波奇已发射，暂未连接设备");
		SendMessage(listbox_hwnd, LB_ADDSTRING, 0, (LPARAM)logtxt);
	}
	catch (const std::exception& e)
	{
		std::string str = "[异常] ";
		str += e.what();
		SendMessageA(listbox_hwnd, LB_ADDSTRING, 0, (LPARAM)str.c_str());
		serialPorts = nullptr;
	}

	swprintf_s(logtxt, L"[...] 正在分析波奇XP");
	SendMessage(listbox_hwnd, LB_ADDSTRING, 0, (LPARAM)logtxt);
	try
	{
		hardware = new Hardware;
		hardware->getCpuInfo();
		hardware->getRamInfo();
		hardware->getGpuInfo();
		swprintf_s(logtxt, L"[成功] 正在分析波奇XP完成");
	}
	catch (const std::exception& e)
	{
		std::string str = "[异常] ";
		str += e.what();
		SendMessageA(listbox_hwnd, LB_ADDSTRING, 0, (LPARAM)str.c_str());
		hardware = nullptr;
		swprintf_s(logtxt, L"[异常] 正在分析波奇XP失败");
	}
	SendMessage(listbox_hwnd, LB_ADDSTRING, 0, (LPARAM)logtxt);
	swprintf_s(logtxt, L"[提示] 读数为0表示没有找到对应设备");
	SendMessage(listbox_hwnd, LB_ADDSTRING, 0, (LPARAM)logtxt);

	refreshInfo();
	return 0;
}

void initializeAppAsync() {
	uintptr_t threadHandle = _beginthreadex(NULL, 0, &initializeAppThreadFunc, NULL, 0, NULL);
	if (threadHandle != 0 && threadHandle != -1) {
		CloseHandle(reinterpret_cast<HANDLE>(threadHandle));
	}
}

static bool getCurrentExecutableRunCommand(wchar_t* runCommand, DWORD runCommandCount)
{
	wchar_t exePath[MAX_PATH] = {};
	DWORD length = GetModuleFileNameW(NULL, exePath, MAX_PATH);
	if (length == 0 || length >= MAX_PATH) {
		return false;
	}

	return swprintf_s(runCommand, runCommandCount, L"\"%s\"", exePath) > 0;
}

static bool isAutoStartEnabled()
{
	wchar_t expectedCommand[MAX_PATH + 2] = {};
	if (!getCurrentExecutableRunCommand(expectedCommand, _countof(expectedCommand))) {
		return false;
	}

	HKEY hKey = NULL;
	if (RegOpenKeyExW(HKEY_CURRENT_USER, AUTOSTART_REG_PATH, 0, KEY_QUERY_VALUE, &hKey) != ERROR_SUCCESS) {
		return false;
	}

	wchar_t currentCommand[MAX_PATH + 2] = {};
	DWORD currentCommandSize = sizeof(currentCommand);
	LSTATUS result = RegGetValueW(hKey, NULL, AUTOSTART_REG_VALUE, RRF_RT_REG_SZ, NULL, currentCommand, &currentCommandSize);
	RegCloseKey(hKey);
	if (result != ERROR_SUCCESS) {
		return false;
	}

	if (wcscmp(currentCommand, expectedCommand) == 0) {
		return true;
	}

	wchar_t exePath[MAX_PATH] = {};
	DWORD length = GetModuleFileNameW(NULL, exePath, MAX_PATH);
	return length > 0 && length < MAX_PATH && wcscmp(currentCommand, exePath) == 0;
}

static bool setAutoStartEnabled(bool enabled)
{
	HKEY hKey = NULL;
	LSTATUS result = RegCreateKeyExW(HKEY_CURRENT_USER, AUTOSTART_REG_PATH, 0, NULL, 0, KEY_SET_VALUE, NULL, &hKey, NULL);
	if (result != ERROR_SUCCESS) {
		return false;
	}

	if (enabled) {
		wchar_t runCommand[MAX_PATH + 2] = {};
		if (!getCurrentExecutableRunCommand(runCommand, _countof(runCommand))) {
			RegCloseKey(hKey);
			return false;
		}

		result = RegSetValueExW(hKey, AUTOSTART_REG_VALUE, 0, REG_SZ,
			reinterpret_cast<const BYTE*>(runCommand),
			static_cast<DWORD>((wcslen(runCommand) + 1) * sizeof(wchar_t)));
	}
	else {
		result = RegDeleteValueW(hKey, AUTOSTART_REG_VALUE);
		if (result == ERROR_FILE_NOT_FOUND) {
			result = ERROR_SUCCESS;
		}
	}

	RegCloseKey(hKey);
	return result == ERROR_SUCCESS;
}

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ LPWSTR    lpCmdLine,
	_In_ int       nCmdShow)
{
	HANDLE hMutex = CreateMutex(NULL, TRUE, L"ComputerPerformanceMonitorUniqueMutex");
	if (GetLastError() == ERROR_ALREADY_EXISTS && hMutex != 0)
	{
		// 互斥体已经存在，表示程序已经在运行，用来限制程序只能同时启动一个实例
		CloseHandle(hMutex);
		return 0;
	}

	UNREFERENCED_PARAMETER(hPrevInstance);
	UNREFERENCED_PARAMETER(lpCmdLine);

	// TODO: 在此处放置代码。
	initializeAvatarAssets();

	// 初始化全局字符串
	LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
	LoadStringW(hInstance, IDC_COMPUTERPERFORMANCEMONITOR, szWindowClass, MAX_LOADSTRING);
	lstrcpyW(szTitle, L"傻逼波奇监视器");
	MyRegisterClass(hInstance);

	// 执行应用程序初始化:
	if (!InitInstance(hInstance, nCmdShow))
	{
		cleanupAvatarAssets();
		return FALSE;
	}

	HACCEL hAccelTable = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_COMPUTERPERFORMANCEMONITOR));

	initializeAppAsync();

	MSG msg;

	// 主消息循环:
	while (GetMessage(&msg, nullptr, 0, 0))
	{
		if (!TranslateAccelerator(msg.hwnd, hAccelTable, &msg))
		{
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
	}

	int exitCode = (int)msg.wParam;
	cleanupAvatarAssets();
	return exitCode;
}

//
//  函数: MyRegisterClass()
//
//  目标: 注册窗口类。
//
ATOM MyRegisterClass(HINSTANCE hInstance)
{
	WNDCLASSEXW wcex;

	wcex.cbSize = sizeof(WNDCLASSEX);

	wcex.style = CS_HREDRAW | CS_VREDRAW;
	wcex.lpfnWndProc = WndProc;
	wcex.cbClsExtra = 0;
	wcex.cbWndExtra = 0;
	wcex.hInstance = hInstance;
	wcex.hIcon = getAppIcon(hInstance);
	wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wcex.lpszMenuName = NULL;
	wcex.lpszClassName = szWindowClass;
	wcex.hIconSm = getAppIcon(wcex.hInstance);

	return RegisterClassExW(&wcex);
}

//
//   函数: InitInstance(HINSTANCE, int)
//
//   目标: 保存实例句柄并创建主窗口
//
//   注释:
//
//        在此函数中，我们在全局变量中保存实例句柄并
//        创建和显示主程序窗口。
//
BOOL InitInstance(HINSTANCE hInstance, int nCmdShow)
{
	hInst = hInstance; // 将实例句柄存储在全局变量中

	hWnd = CreateWindowW(szWindowClass, szTitle, WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MINIMIZEBOX & ~WS_MAXIMIZEBOX,
		CW_USEDEFAULT, 0, 400, 400, nullptr, nullptr, hInstance, nullptr);

	if (!hWnd)
	{
		return FALSE;
	}

	// 创建并设置任务栏图标
	NOTIFYICONDATA nid = {};
	nid.cbSize = sizeof(NOTIFYICONDATA);
	nid.hWnd = hWnd;
	nid.uID = 1;
	nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
	nid.hIcon = getAppIcon(hInstance);
	nid.uCallbackMessage = WM_USER;
	lstrcpyW(nid.szTip, L"傻逼波奇监视器");

	Shell_NotifyIconW(NIM_ADD, &nid);
	showStartupNotification(hWnd);

	// 创建字体句柄
	hFont30 = CreateFont(30, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
		ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
		DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"微软雅黑");

	hFontBold20 = CreateFont(20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
		ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
		DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"微软雅黑");

	hFont20 = CreateFont(20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
		ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
		DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"微软雅黑");

	// 创建静态文本控件
	HWND hLabeTitle = CreateWindowEx(0, L"STATIC", L"傻逼波奇监视器 V114.514", WS_VISIBLE | WS_CHILD,
		12, 12, 360, 30, hWnd, NULL, NULL, NULL);

	// 设置字体
	SendMessage(hLabeTitle, WM_SETFONT, (WPARAM)hFont30, TRUE);

	HWND hLabeConnent = CreateWindowEx(0, L"STATIC", L"傻逼波奇连接状态：", WS_VISIBLE | WS_CHILD,
		12, 54, 180, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeConnent, WM_SETFONT, (WPARAM)hFontBold20, TRUE);

	hLabeConnentInfo = CreateWindowEx(0, L"STATIC", L"未连接", WS_VISIBLE | WS_CHILD,
		196, 54, 130, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeConnentInfo, WM_SETFONT, (WPARAM)hFont20, TRUE);

	HWND hLabeHardwareStatus = CreateWindowEx(0, L"STATIC", L"硬件状态：", WS_VISIBLE | WS_CHILD,
		12, 78, 130, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatus, WM_SETFONT, (WPARAM)hFontBold20, TRUE);

	HWND hLabeHardwareStatusInfoCpuTitle = CreateWindowEx(0, L"STATIC", L"处理器", WS_VISIBLE | WS_CHILD,
		20, 118, 46, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoCpuTitle, WM_SETFONT, (WPARAM)hFont20, TRUE);

	HWND hLabeHardwareStatusInfoCpuInfo1 = CreateWindowEx(0, L"STATIC", L"使用率", WS_VISIBLE | WS_CHILD,
		80, 106, 50, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoCpuInfo1, WM_SETFONT, (WPARAM)hFont20, TRUE);

	hLabeHardwareStatusInfoCpuInfo1Value = CreateWindowEx(0, L"STATIC", L"加载中", WS_VISIBLE | WS_CHILD,
		170, 106, 180, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoCpuInfo1Value, WM_SETFONT, (WPARAM)hFont20, TRUE);

	HWND hLabeHardwareStatusInfoCpuInfo2 = CreateWindowEx(0, L"STATIC", L"温度", WS_VISIBLE | WS_CHILD,
		80, 130, 50, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoCpuInfo2, WM_SETFONT, (WPARAM)hFont20, TRUE);

	hLabeHardwareStatusInfoCpuInfo2Value = CreateWindowEx(0, L"STATIC", L"加载中", WS_VISIBLE | WS_CHILD,
		170, 130, 180, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoCpuInfo2Value, WM_SETFONT, (WPARAM)hFont20, TRUE);

	HWND hLabeHardwareStatusInfoMemoryTitle = CreateWindowEx(0, L"STATIC", L"内存", WS_VISIBLE | WS_CHILD,
		26, 154, 30, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoMemoryTitle, WM_SETFONT, (WPARAM)hFont20, TRUE);

	HWND hLabeHardwareStatusInfoMemoryInfo1 = CreateWindowEx(0, L"STATIC", L"占用率", WS_VISIBLE | WS_CHILD,
		80, 154, 50, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoMemoryInfo1, WM_SETFONT, (WPARAM)hFont20, TRUE);

	hLabeHardwareStatusInfoMemoryInfo1Value = CreateWindowEx(0, L"STATIC", L"加载中", WS_VISIBLE | WS_CHILD,
		170, 154, 200, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoMemoryInfo1Value, WM_SETFONT, (WPARAM)hFont20, TRUE);

	HWND hLabeHardwareStatusInfoGpuTitle = CreateWindowEx(0, L"STATIC", L"显卡", WS_VISIBLE | WS_CHILD,
		26, 202, 30, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoGpuTitle, WM_SETFONT, (WPARAM)hFont20, TRUE);

	HWND hLabeHardwareStatusInfoGpuInfo1 = CreateWindowEx(0, L"STATIC", L"使用率", WS_VISIBLE | WS_CHILD,
		80, 178, 50, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoGpuInfo1, WM_SETFONT, (WPARAM)hFont20, TRUE);

	hLabeHardwareStatusInfoGpuInfo1Value = CreateWindowEx(0, L"STATIC", L"加载中", WS_VISIBLE | WS_CHILD,
		170, 178, 180, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoGpuInfo1Value, WM_SETFONT, (WPARAM)hFont20, TRUE);

	HWND hLabeHardwareStatusInfoGpuInfo2 = CreateWindowEx(0, L"STATIC", L"核心温度", WS_VISIBLE | WS_CHILD,
		80, 202, 70, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoGpuInfo2, WM_SETFONT, (WPARAM)hFont20, TRUE);

	hLabeHardwareStatusInfoGpuInfo2Value = CreateWindowEx(0, L"STATIC", L"加载中", WS_VISIBLE | WS_CHILD,
		170, 202, 180, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoGpuInfo2Value, WM_SETFONT, (WPARAM)hFont20, TRUE);

	HWND hLabeHardwareStatusInfoGpuInfo3 = CreateWindowEx(0, L"STATIC", L"显存占用率", WS_VISIBLE | WS_CHILD,
		80, 226, 70, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoGpuInfo3, WM_SETFONT, (WPARAM)hFont20, TRUE);

	hLabeHardwareStatusInfoGpuInfo3Value = CreateWindowEx(0, L"STATIC", L"加载中", WS_VISIBLE | WS_CHILD,
		170, 226, 200, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeHardwareStatusInfoGpuInfo3Value, WM_SETFONT, (WPARAM)hFont20, TRUE);

	HWND hLabeLog = CreateWindowEx(0, L"STATIC", L"运行日志：", WS_VISIBLE | WS_CHILD,
		12, 258, 130, 20, hWnd, NULL, NULL, NULL);
	SendMessage(hLabeLog, WM_SETFONT, (WPARAM)hFontBold20, TRUE);

	// 创建多项列表控件
	listbox_hwnd = CreateWindow(
		L"LISTBOX",
		NULL,
		WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY,
		10,
		282,
		370,
		70,
		hWnd,
		NULL,
		hInstance,
		NULL
	);

	
	swprintf_s(logtxt, L"[成功] 傻逼波奇启动");
	SendMessage(listbox_hwnd, LB_ADDSTRING, 0, (LPARAM)logtxt);

	ShowWindow(hWnd, SW_SHOWNORMAL);
	UpdateWindow(hWnd);

	return TRUE;
}

//
//  函数: WndProc(HWND, UINT, WPARAM, LPARAM)
//
//  目标: 处理主窗口的消息。
//
//  WM_COMMAND  - 处理应用程序菜单
//  WM_PAINT    - 绘制主窗口
//  WM_DESTROY  - 发送退出消息并返回
//
//
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_COMMAND:
	{
		int wmId = LOWORD(wParam);
		// 分析菜单选择:
		switch (wmId)
		{
		case IDM_TRAY_AUTOSTART:
		{
			bool shouldEnable = !isAutoStartEnabled();
			if (setAutoStartEnabled(shouldEnable)) {
				showTrayNotification(hWnd, L"傻逼波奇监视器",
					shouldEnable ? L"开机自启已打开" : L"开机自启已关闭");
			}
			else {
				showTrayNotification(hWnd, L"傻逼波奇监视器",
					shouldEnable ? L"开机自启打开失败" : L"开机自启关闭失败");
			}
			break;
		}
		case IDM_TRAY_EXIT:
			DestroyWindow(hWnd);
			break;
		default:
			return DefWindowProc(hWnd, message, wParam, lParam);
		}
	}
	break;
	case WM_CLOSE:
		// 点击任务栏图标的关闭按钮时关闭程序
		// PostQuitMessage(0);
		ShowWindow(hWnd, SW_HIDE);
		return 0;
	case WM_USER:
		// 处理自定义消息
		// TODO: 在这里执行你的自定义操作
		if (lParam == WM_LBUTTONUP)
		{
			// 处理任务栏图标的左键点击事件
			if (!IsWindowVisible(hWnd))
			{
				// 窗口不可见时，重新显示窗口
				ShowWindow(hWnd, SW_SHOW);
			}
		}
		if (lParam == WM_RBUTTONUP)
		{
			// 处理任务栏图标的右键点击事件
			POINT cursorPos;
			GetCursorPos(&cursorPos);

			HMENU hPopupMenu = CreatePopupMenu();
			// 添加子菜单项
			UINT autoStartFlags = MF_STRING | (isAutoStartEnabled() ? MF_CHECKED : MF_UNCHECKED);
			AppendMenu(hPopupMenu, autoStartFlags, IDM_TRAY_AUTOSTART, L"开机自启");
			AppendMenu(hPopupMenu, MF_SEPARATOR, 0, NULL);
			AppendMenu(hPopupMenu, MF_STRING, IDM_TRAY_EXIT, L"退出程序");

			// 显示悬浮子菜单
			SetForegroundWindow(hWnd);
			TrackPopupMenu(hPopupMenu, TPM_LEFTALIGN | TPM_RIGHTBUTTON, cursorPos.x, cursorPos.y, 0, hWnd, NULL);
			DestroyMenu(hPopupMenu);
		}
		return 0;
	case WM_CTLCOLORSTATIC:
	{
		HDC hdcStatic = (HDC)wParam;
		SetBkMode(hdcStatic, TRANSPARENT);
		return (INT_PTR)GetStockObject(HOLLOW_BRUSH);
	}
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT:
	{
		PAINTSTRUCT ps;
		HDC hdc1 = BeginPaint(hWnd, &ps);
		RECT clientRect;
		GetClientRect(hWnd, &clientRect);
		drawAvatarBackground(hdc1, clientRect);
		// 创建画笔
		HPEN hPen = CreatePen(PS_SOLID, 1, RGB(0, 0, 0));
		HPEN hOldPen = (HPEN)SelectObject(hdc1, hPen);
		// 设置起始点并绘制直线
		MoveToEx(hdc1, 12, 104, NULL);
		LineTo(hdc1, 370, 104);
		MoveToEx(hdc1, 70, 128, NULL);
		LineTo(hdc1, 370, 128);
		MoveToEx(hdc1, 12, 152, NULL);
		LineTo(hdc1, 370, 152);
		MoveToEx(hdc1, 12, 176, NULL);
		LineTo(hdc1, 370, 176);
		MoveToEx(hdc1, 70, 200, NULL);
		LineTo(hdc1, 370, 200);
		MoveToEx(hdc1, 70, 224, NULL);
		LineTo(hdc1, 370, 224);
		MoveToEx(hdc1, 12, 248, NULL);
		LineTo(hdc1, 370, 248);
		MoveToEx(hdc1, 12, 104, NULL);
		LineTo(hdc1, 12, 248);
		MoveToEx(hdc1, 70, 104, NULL);
		LineTo(hdc1, 70, 248);
		MoveToEx(hdc1, 160, 104, NULL);
		LineTo(hdc1, 160, 248);
		MoveToEx(hdc1, 370, 104, NULL);
		LineTo(hdc1, 370, 248);

		// 清理
		SelectObject(hdc1, hOldPen);
		DeleteObject(hPen);
		EndPaint(hWnd, &ps);
	}
	break;
	case WM_DESTROY:
		removeTrayIcon(hWnd);
		PostQuitMessage(0);
		break;
	case WM_SYSCOMMAND:
		if (wParam == SC_MINIMIZE)
		{
			// 拦截最小化命令
			return 0;
		}
		else if (wParam == SC_MAXIMIZE)
		{
			// 拦截全屏命令
			return 0;
		}
		return DefWindowProc(hWnd, message, wParam, lParam);
	case WM_REFRESH_INFO_END: {
		SetWindowText(hLabeHardwareStatusInfoCpuInfo1Value, cpuInfo1Value);
		SetWindowText(hLabeHardwareStatusInfoCpuInfo2Value, cpuInfo2Value);
		SetWindowText(hLabeHardwareStatusInfoMemoryInfo1Value, memoryInfo1Value);
		SetWindowText(hLabeHardwareStatusInfoGpuInfo1Value, gpuInfo1Value);
		SetWindowText(hLabeHardwareStatusInfoGpuInfo2Value, gpuInfo2Value);
		SetWindowText(hLabeHardwareStatusInfoGpuInfo3Value, gpuInfo3Value);
		SetWindowText(hLabeConnentInfo, connentInfoValue);
		RedrawWindow(hWnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
		return 0;
	}
	default:
		return DefWindowProc(hWnd, message, wParam, lParam);
	}
	return 0;
}
