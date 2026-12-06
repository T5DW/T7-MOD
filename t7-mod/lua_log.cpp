#include "diagnostics.hpp"
#include "lua_log.hpp"
#include <Windows.h>
#include <fstream>
#include <mutex>

namespace
{
    std::mutex log_mutex;
    HANDLE output = INVALID_HANDLE_VALUE;
    std::filesystem::path log_file;
    bool initialized = false;

    BOOL WINAPI console_control(DWORD event)
    {
        return event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT;
    }

    std::wstring wide(const std::string &s)
    {
        int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
        std::wstring w(n, 0);
        if (n)
            MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
        return w;
    }
} // namespace

namespace LuaLog
{
    void Initialize(const std::filesystem::path &file, bool showWindow)
    {
        std::lock_guard lock(log_mutex);
        if (initialized)
            return;
        initialized = true;
        log_file = file;
        std::error_code ec;
        std::filesystem::create_directories(file.parent_path(), ec);
        if (showWindow)
        {
            if (!GetConsoleWindow())
                AllocConsole();
            SetConsoleTitleW(wide(Diagnostics::ConsoleTitle()).c_str());
            SetConsoleCtrlHandler(console_control, TRUE);
            output = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 nullptr, OPEN_EXISTING, 0, nullptr);
            if (auto window = GetConsoleWindow())
            {
                if (auto menu = GetSystemMenu(window, FALSE))
                    DeleteMenu(menu, SC_CLOSE, MF_BYCOMMAND);
            }
        }
        std::ofstream out(log_file, std::ios::app);
        out << "\n[LUA] T7MP-MOD Lua logger started\n";
    }

    void Write(const std::string &line)
    {
        std::lock_guard lock(log_mutex);
        if (!initialized)
            return;
        auto clean = line;
        for (auto &c : clean)
            if (c == '\r' || c == '\n')
                c = ' ';
        auto text = clean + "\r\n";
        if (output != INVALID_HANDLE_VALUE)
        {
            auto w = wide(text);
            DWORD wrote;
            WriteConsoleW(output, w.data(), static_cast<DWORD>(w.size()), &wrote, nullptr);
        }
        std::ofstream out(log_file, std::ios::binary | std::ios::app);
        out.write(text.data(), text.size());
    }
} // namespace LuaLog
