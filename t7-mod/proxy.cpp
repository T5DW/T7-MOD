#include <d3d11.h>
#include "window_mode.hpp"
#include <Windows.h>
#include <mutex>
#include <cstdlib>
extern DWORD WINAPI overlay_start(void *);
static HMODULE real_module;
static std::once_flag once;
static const char *names[] = {"CreateDirect3D11DeviceFromDXGIDevice",
                              "CreateDirect3D11SurfaceFromDXGISurface",
                              "D3D11CoreCreateDevice",
                              "D3D11CoreCreateLayeredDevice",
                              "D3D11CoreGetLayeredDeviceSize",
                              "D3D11CoreRegisterLayers",
                              "D3D11CreateDevice",
                              "D3D11CreateDeviceAndSwapChain",
                              "D3D11CreateDeviceForD3D12",
                              "D3D11On12CreateDevice",
                              "D3DKMTCloseAdapter",
                              "D3DKMTCreateAllocation",
                              "D3DKMTCreateContext",
                              "D3DKMTCreateDevice",
                              "D3DKMTCreateSynchronizationObject",
                              "D3DKMTDestroyAllocation",
                              "D3DKMTDestroyContext",
                              "D3DKMTDestroyDevice",
                              "D3DKMTDestroySynchronizationObject",
                              "D3DKMTEscape",
                              "D3DKMTGetContextSchedulingPriority",
                              "D3DKMTGetDeviceState",
                              "D3DKMTGetDisplayModeList",
                              "D3DKMTGetMultisampleMethodList",
                              "D3DKMTGetRuntimeData",
                              "D3DKMTGetSharedPrimaryHandle",
                              "D3DKMTLock",
                              "D3DKMTOpenAdapterFromHdc",
                              "D3DKMTOpenResource",
                              "D3DKMTPresent",
                              "D3DKMTQueryAdapterInfo",
                              "D3DKMTQueryAllocationResidency",
                              "D3DKMTQueryResourceInfo",
                              "D3DKMTRender",
                              "D3DKMTSetAllocationPriority",
                              "D3DKMTSetContextSchedulingPriority",
                              "D3DKMTSetDisplayMode",
                              "D3DKMTSetDisplayPrivateDriverFormat",
                              "D3DKMTSetGammaRamp",
                              "D3DKMTSetVidPnSourceOwner",
                              "D3DKMTSignalSynchronizationObject",
                              "D3DKMTUnlock",
                              "D3DKMTWaitForSynchronizationObject",
                              "D3DKMTWaitForVerticalBlankEvent",
                              "D3DPerformance_BeginEvent",
                              "D3DPerformance_EndEvent",
                              "D3DPerformance_GetStatus",
                              "D3DPerformance_SetMarker",
                              "EnableFeatureLevelUpgrade",
                              "OpenAdapter10",
                              "OpenAdapter10_2"};

static HRESULT WINAPI create_windowed_device(IDXGIAdapter *adapter, D3D_DRIVER_TYPE driver,
                                             HMODULE software, UINT flags,
                                             const D3D_FEATURE_LEVEL *levels, UINT count, UINT sdk,
                                             const DXGI_SWAP_CHAIN_DESC *requested,
                                             IDXGISwapChain **swap, ID3D11Device **device,
                                             D3D_FEATURE_LEVEL *selected,
                                             ID3D11DeviceContext **context)
{
    using Create = decltype(&D3D11CreateDeviceAndSwapChain);
    auto real =
        reinterpret_cast<Create>(GetProcAddress(real_module, "D3D11CreateDeviceAndSwapChain"));
    DXGI_SWAP_CHAIN_DESC desc{};
    if (requested)
    {
        desc = *requested;
        WindowMode::Prepare(desc);
    }
    return real(adapter, driver, software, flags, levels, count, sdk, requested ? &desc : nullptr,
                swap, device, selected, context);
}

extern "C" void *resolve_export(unsigned index)
{
    std::call_once(once,
                   []
                   {
                       wchar_t path[MAX_PATH]{};
                       GetSystemDirectoryW(path, MAX_PATH);
                       wcscat_s(path, L"\\d3d11.dll");
                       real_module = LoadLibraryExW(path, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
                       if (!real_module)
                           std::abort();
                       HANDLE t = CreateThread(nullptr, 0, overlay_start, nullptr, 0, nullptr);
                       if (t)
                           CloseHandle(t);
                   });
    if (index == 7)
        return reinterpret_cast<void *>(&create_windowed_device);
    auto p = GetProcAddress(real_module, names[index]);
    if (!p)
        std::abort();
    return reinterpret_cast<void *>(p);
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void *)
{
    if (r == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(h);
    return TRUE;
}
