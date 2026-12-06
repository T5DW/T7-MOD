#include "weapondef.hpp"
#include "utils/hook.hpp"
#include "diagnostics.hpp"
#include "camo.hpp"
#include "lua_log.hpp"
#include "auth.hpp"
#include "window_mode.hpp"
#include "build_profiles.hpp"
#include "beta_startup.hpp"
#include "discord_presence.hpp"
#include "lua_runtime.hpp"
#include <Windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>
#include <mutex>
#include <MinHook.h>
#include <imgui.h>
#include <backends/imgui_impl_win32.h>
#include <backends/imgui_impl_dx11.h>
#include "game_console.hpp"
#include "script_runtime.hpp"
#include "dvar.h"
#include "bots.hpp"
using Microsoft::WRL::ComPtr;
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace
{
    std::recursive_mutex render_mutex;
    using Present = HRESULT(STDMETHODCALLTYPE *)(IDXGISwapChain *, UINT, UINT);
    using Resize = HRESULT(STDMETHODCALLTYPE *)(IDXGISwapChain *, UINT, UINT, UINT, DXGI_FORMAT,
                                                UINT);
    using Fullscreen = HRESULT(STDMETHODCALLTYPE *)(IDXGISwapChain *, BOOL, IDXGIOutput *);
    Fullscreen original_fullscreen{};

    HRESULT STDMETHODCALLTYPE fullscreen_hook(IDXGISwapChain *swap, BOOL requested,
                                              IDXGIOutput *output)
    {
        return original_fullscreen(swap, requested && !WindowMode::Forced(),
                                   WindowMode::Forced() ? nullptr : output);
    }

    Present original_present{};
    Resize original_resize{};
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11RenderTargetView> target;
    IDXGISwapChain *active{};
    HWND window{};
    WNDPROC previous{};
    bool ready = false;

    LRESULT CALLBACK window_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
    {
        std::lock_guard lock(render_mutex);
        if (!ready)
            return CallWindowProcW(previous, h, msg, w, l);
        if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) &&
            w == static_cast<WPARAM>(game_console::toggle_key()))
        {
            if (!(l & (1LL << 30)))
                game_console::console_key_event(0, static_cast<int>(w), 1);
            return 0;
        }
        if ((msg == WM_KEYUP || msg == WM_SYSKEYUP) &&
            w == static_cast<WPARAM>(game_console::toggle_key()))
            return 0;
        if (msg == WM_CHAR && game_console::toggle_key() == VK_OEM_3 && (w == 96 || w == 126))
            return 0;
        bool consoleCapture = game_console::is_open();
        bool capture = consoleCapture || Bots::SetupVisible();
        if (capture && (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && w == VK_ESCAPE)
        {
            if (Bots::SetupVisible())
                Bots::CloseSetup();
            else
                game_console::console_key_event(0, VK_ESCAPE, 1);
            return 0;
        }
        if (consoleCapture && msg == WM_CHAR)
        {
            game_console::console_char_event(0, static_cast<int>(w));
            return 0;
        }
        ImGui_ImplWin32_WndProcHandler(h, msg, w, l);
        if (capture)
        {
            if (msg == WM_INPUT)
                return DefWindowProcW(h, msg, w, l);
            if ((msg >= WM_KEYFIRST && msg <= WM_KEYLAST) ||
                (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST))
                return 0;
        }
        return CallWindowProcW(previous, h, msg, w, l);
    }

    bool make_target(IDXGISwapChain *swap)
    {
        ComPtr<ID3D11Texture2D> back;
        if (FAILED(swap->GetBuffer(0, IID_PPV_ARGS(&back))))
            return false;
        return SUCCEEDED(device->CreateRenderTargetView(back.Get(), nullptr, &target));
    }

    bool initialize(IDXGISwapChain *swap)
    {
        WindowMode::Apply(swap);
        DXGI_SWAP_CHAIN_DESC desc{};
        if (FAILED(swap->GetDesc(&desc)) || !IsWindow(desc.OutputWindow))
            return false;
        if (FAILED(swap->GetDevice(IID_PPV_ARGS(&device))))
            return false;
        device->GetImmediateContext(&context);
        window = desc.OutputWindow;
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        auto &io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        ImGui::StyleColorsDark();
        ImGui::GetStyle().WindowRounding = 0;
        if (!ImGui_ImplWin32_Init(window))
        {
            ImGui::DestroyContext();
            return false;
        }
        if (!ImGui_ImplDX11_Init(device.Get(), context.Get()))
        {
            ImGui_ImplWin32_Shutdown();
            ImGui::DestroyContext();
            return false;
        }
        SetLastError(0);
        previous = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(window_proc)));
        if (!previous)
        {
            ImGui_ImplDX11_Shutdown();
            ImGui_ImplWin32_Shutdown();
            ImGui::DestroyContext();
            return false;
        }
        game_console::initialize();
        Camo::Initialize(device.Get(), context.Get());
        active = swap;
        ready = true;
        game_console::print(
            0, "T7MP-MOD loaded. Press the grave/tilde key to open. Type help for controls.");
        return true;
    }

    HRESULT STDMETHODCALLTYPE present_hook(IDXGISwapChain *swap, UINT sync, UINT flags)
    {
        if (!(flags & DXGI_PRESENT_TEST))
        {
            std::lock_guard lock(render_mutex);
            if ((ready || initialize(swap)) && swap == active)
            {
                if (target || make_target(swap))
                {
                    LuaRuntime::PollRefresh();
                    Camo::Frame();
                    game_console::begin_frame();
                    ImGui_ImplDX11_NewFrame();
                    ImGui_ImplWin32_NewFrame();
                    ImGui::NewFrame();
                    ImGui::GetIO().MouseDrawCursor =
                        game_console::is_open() || Bots::SetupVisible();
                    game_console::draw();
                    ImGui::Render();
                    ID3D11RenderTargetView *old[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
                    ID3D11DepthStencilView *depth{};
                    context->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, old,
                                                &depth);
                    auto view = target.Get();
                    context->OMSetRenderTargets(1, &view, nullptr);
                    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
                    context->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, old, depth);
                    for (auto *p : old)
                        if (p)
                            p->Release();
                    if (depth)
                        depth->Release();
                }
            }
        }
        return original_present(swap, sync, flags);
    }

    HRESULT STDMETHODCALLTYPE resize_hook(IDXGISwapChain *swap, UINT count, UINT width, UINT height,
                                          DXGI_FORMAT format, UINT flags)
    {
        std::lock_guard lock(render_mutex);
        if (ready && swap == active)
        {
            target.Reset();
            ImGui_ImplDX11_InvalidateDeviceObjects();
        }
        auto hr = original_resize(swap, count, width, height, format, flags);
        if (ready && swap == active && SUCCEEDED(hr))
            ImGui_ImplDX11_CreateDeviceObjects();
        return hr;
    }

    LRESULT CALLBACK dummy_proc(HWND h, UINT m, WPARAM w, LPARAM l)
    {
        return DefWindowProcW(h, m, w, l);
    }
} // namespace

DWORD WINAPI overlay_start(void *)
{
    Mod::Setup();
    LuaLog::Initialize(Mod::Root() / L"assets/console/lua-runtime.log");
    if (!utils::hook::initialize())
    {
        LuaLog::Write("[T7MP] MinHook initialization failed.");
        return 0;
    }
    WeaponDef::Setup();
    if (BuildProfiles::Verified() && BuildProfiles::IsAug21())
    {
        ScriptRuntime::Install();
        Bots::Install();
    }
    if (BuildProfiles::Verified())
    {
        Auth::Install();
        LuaRuntime::Install();
        Camo::Install();
        BetaStartup::Install();
    }
    HMODULE self{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                       reinterpret_cast<LPCWSTR>(&overlay_start), &self);
    DiscordPresence::Start();
    WNDCLASSW cls{};
    cls.lpfnWndProc = dummy_proc;
    cls.hInstance = self;
    cls.lpszClassName = L"T7MP_MOD_D3D11_PROBE";
    if (!RegisterClassW(&cls))
        return 0;
    HWND probe = CreateWindowW(cls.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr,
                               nullptr, self, nullptr);
    if (!probe)
    {
        UnregisterClassW(cls.lpszClassName, self);
        return 0;
    }
    wchar_t path[MAX_PATH]{};
    GetSystemDirectoryW(path, MAX_PATH);
    wcscat_s(path, L"\\d3d11.dll");
    auto real = GetModuleHandleW(path);
    using Create =
        HRESULT(WINAPI *)(IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL *,
                          UINT, UINT, const DXGI_SWAP_CHAIN_DESC *, IDXGISwapChain **,
                          ID3D11Device **, D3D_FEATURE_LEVEL *, ID3D11DeviceContext **);
    auto create = reinterpret_cast<Create>(GetProcAddress(real, "D3D11CreateDeviceAndSwapChain"));
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferCount = 1;
    desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow = probe;
    desc.SampleDesc.Count = 1;
    desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    ComPtr<IDXGISwapChain> swap;
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    HRESULT hr = create ? create(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                 D3D11_SDK_VERSION, &desc, &swap, &dev, nullptr, &ctx)
                        : E_FAIL;
    if (FAILED(hr) && create)
        hr = create(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &desc,
                    &swap, &dev, nullptr, &ctx);
    if (SUCCEEDED(hr))
    {
        auto table = *reinterpret_cast<void ***>(swap.Get());
        MH_CreateHook(table[10], reinterpret_cast<void *>(fullscreen_hook),
                      reinterpret_cast<void **>(&original_fullscreen));
        if (original_fullscreen)
            MH_EnableHook(table[10]);
        auto a = MH_CreateHook(table[8], reinterpret_cast<void *>(present_hook),
                               reinterpret_cast<void **>(&original_present));
        auto b = MH_CreateHook(table[13], reinterpret_cast<void *>(resize_hook),
                               reinterpret_cast<void **>(&original_resize));
        if (a == MH_OK && b == MH_OK)
        {
            MH_QueueEnableHook(table[8]);
            MH_QueueEnableHook(table[13]);
            if (MH_ApplyQueued() != MH_OK)
                OutputDebugStringA("T7MP-MOD: hook enabling failed\n");
        }
        else
            OutputDebugStringA("T7MP-MOD: hook creation failed\n");
    }
    else
        OutputDebugStringA("T7MP-MOD: D3D11 probe creation failed\n");
    Diagnostics::PrintStartup();
    swap.Reset();
    ctx.Reset();
    dev.Reset();
    DestroyWindow(probe);
    UnregisterClassW(cls.lpszClassName, self);
    return 0;
}
