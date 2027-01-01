// Just enough of Windows, and of the other mods' headers, to build src/*.cpp for test/game/play.cpp
#pragma once
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#define __declspec(x)
#define WINAPI
#define TRUE 1
#define MAX_PATH 260
#define CP_UTF8 65001
#define DLL_PROCESS_ATTACH 1
#define sscanf_s sscanf
using BOOL = int; using DWORD = unsigned long; using HINSTANCE = void*; using LPVOID = void*;
inline void DisableThreadLibraryCalls(HINSTANCE) {}
inline DWORD GetModuleFileNameW(HINSTANCE, wchar_t* out, DWORD) { wcscpy(out, L"build-test\\game\\concrete.dll"); return 28; }
inline int WideCharToMultiByte(int, int, const wchar_t* w, int, char* out, int n, void*, void*) { return (int)wcstombs(out, w, (size_t)n); }
inline DWORD GetEnvironmentVariableW(const wchar_t*, wchar_t* out, DWORD) { *out = 0; return 0; }
inline DWORD GetEnvironmentVariableA(const char*, char* out, DWORD) { *out = 0; return 0; }
inline BOOL SetEnvironmentVariableA(const char*, const char*) { return 1; }
union LARGE_INTEGER { long long QuadPart; };
inline BOOL QueryPerformanceCounter(LARGE_INTEGER* t) { t->QuadPart = std::chrono::steady_clock::now().time_since_epoch().count(); return 1; }
inline BOOL QueryPerformanceFrequency(LARGE_INTEGER* per) { per->QuadPart = std::chrono::steady_clock::period::den; return 1; }
struct MLApi; struct HandToolsApi; struct PlannerApi; struct EconomyApi; struct ScenariosApi;
const MLApi* MLBind();
const HandToolsApi* HandToolsBind();
const PlannerApi* PlannerBind();
const EconomyApi* EconomyBind();
const ScenariosApi* ScenariosBind();
