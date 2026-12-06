#include "window_mode.hpp"
#include "dvar.h"
#include <Windows.h>
#include <dxgi.h>
#include <filesystem>
#include <fstream>
#include <algorithm>

namespace WindowMode
{
    bool Forced()
    {
        auto path = Mod::Root() / L"window.ini";
        return GetPrivateProfileIntW(L"Window", L"windowed", 1, path.c_str()) != 0;
    }

    void Prepare(DXGI_SWAP_CHAIN_DESC &desc)
    {
        if (!Forced())
            return;
        auto path = Mod::Root() / L"window.ini";
        desc.Windowed = TRUE;
        desc.Flags &= ~DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
        desc.BufferDesc.RefreshRate = {0, 1};
        desc.BufferDesc.Width =
            std::clamp(GetPrivateProfileIntW(L"Window", L"width", 1280, path.c_str()), 640u, 3840u);
        desc.BufferDesc.Height =
            std::clamp(GetPrivateProfileIntW(L"Window", L"height", 720, path.c_str()), 360u, 2160u);
    }

    void Apply(IDXGISwapChain *swap)
    {
        auto path = Mod::Root() / L"window.ini";
        std::error_code ec;
        if (!std::filesystem::exists(path, ec))
        {
            std::filesystem::create_directories(path.parent_path(), ec);
            std::ofstream out(path);
            out << "[Window]\nwindowed=1\nwidth=1280\nheight=720\n";
        }
        if (!GetPrivateProfileIntW(L"Window", L"windowed", 1, path.c_str()))
            return;
        DXGI_SWAP_CHAIN_DESC desc{};
        if (FAILED(swap->GetDesc(&desc)) || !IsWindow(desc.OutputWindow))
            return;
        DWORD owner = 0;
        GetWindowThreadProcessId(desc.OutputWindow, &owner);
        if (owner != GetCurrentProcessId())
            return;
        auto hr = swap->SetFullscreenState(FALSE, nullptr);
        if (FAILED(hr))
        {
            Mod::QueueLine("^1Windowed mode switch failed; use Start-T7MP-Windowed.cmd.");
            return;
        }
        if (Dvar::Verified())
            Dvar::Execute("r_fullscreen 0");
        MONITORINFO monitor{sizeof(monitor)};
        if (!GetMonitorInfoW(MonitorFromWindow(desc.OutputWindow, MONITOR_DEFAULTTONEAREST),
                             &monitor))
            return;
        auto style = GetWindowLongPtrW(desc.OutputWindow, GWL_STYLE);
        style = (style & ~WS_POPUP) | WS_OVERLAPPEDWINDOW;
        RECT frame{0, 0, 0, 0};
        AdjustWindowRectEx(&frame, static_cast<DWORD>(style), FALSE,
                           static_cast<DWORD>(GetWindowLongPtrW(desc.OutputWindow, GWL_EXSTYLE)));
        int borderW = frame.right - frame.left, borderH = frame.bottom - frame.top;
        int workW = monitor.rcWork.right - monitor.rcWork.left,
            workH = monitor.rcWork.bottom - monitor.rcWork.top;
        int width = std::clamp(
            static_cast<int>(GetPrivateProfileIntW(L"Window", L"width", 1280, path.c_str())), 640,
            3840);
        int height = std::clamp(
            static_cast<int>(GetPrivateProfileIntW(L"Window", L"height", 720, path.c_str())), 360,
            2160);
        width = std::min(width, std::max(1, workW - borderW));
        height = std::min(height, std::max(1, workH - borderH));
        SetWindowLongPtrW(desc.OutputWindow, GWL_STYLE, style);
        SetWindowPos(desc.OutputWindow, nullptr,
                     monitor.rcWork.left + (workW - width - borderW) / 2,
                     monitor.rcWork.top + (workH - height - borderH) / 2, width + borderW,
                     height + borderH, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE);
        Mod::QueueLine("^2Windowed mode requested: " + std::to_string(width) + "x" +
                       std::to_string(height) + " client area.");
    }
} // namespace WindowMode
