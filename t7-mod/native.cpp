#include <cctype>
#include "build_profiles.hpp"
#include "beta_startup.hpp"
#include "lua_runtime.hpp"
#include "dvar.h"
#include "dvar_list.h"
#include "console.h"
#include "uidump.h"
#include "patches.hpp"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <unordered_map>
#include <vector>

struct dvar_t
{
    unsigned char bytes[128];
};

namespace
{
#include "submit.inc"

    bool copy_bytes(void *dst, const void *src, size_t size)
    {
        SIZE_T got = 0;
        return ReadProcessMemory(GetCurrentProcess(), src, dst, size, &got) && got == size;
    }

    template <class T> T read(uintptr_t p)
    {
        T value{};
        copy_bytes(&value, reinterpret_cast<void *>(p), sizeof(value));
        return value;
    }

    uintptr_t image()
    {
        return patches::image_base();
    }

    bool signature(uintptr_t rva, const unsigned char *bytes, size_t size)
    {
        unsigned char buf[64]{};
        return size <= 64 && copy_bytes(buf, reinterpret_cast<void *>(image() + rva), size) &&
               memcmp(buf, bytes, size) == 0;
    }

    uint32_t hash_name(const char *name)
    {
        if (name[0] == '0' && name[1] == 'x')
            return static_cast<uint32_t>(strtoul(name + 2, nullptr, 16));
        uint32_t h = 0x4b9ace2f;
        do
        {
            unsigned char c = static_cast<unsigned char>(*name++);
            if (c >= 'A' && c <= 'Z')
                c += 32;
            h = (h ^ c) * 0x1000193u;
            if (!c)
                break;
        } while (true);
        return h;
    }

    std::string string_at(uintptr_t p)
    {
        std::string out;
        if (!p)
            return out;
        for (size_t i = 0; i < 4096; ++i)
        {
            char c;
            if (!copy_bytes(&c, reinterpret_cast<void *>(p + i), 1))
                return "<unreadable>";
            if (!c)
                return out;
            out += c;
        }
        return out + "...";
    }

    std::unordered_map<uint32_t, std::string> known;
    std::unordered_map<uint32_t, uintptr_t> live;
    std::vector<std::string> live_names;
    ULONGLONG last_refresh = 0;
    std::mutex messages_mutex;
    std::vector<std::string> messages;

    std::string value_of(uintptr_t p, size_t displacement)
    {
        auto type = read<uint32_t>(p + 20);
        uintptr_t at = p + displacement;
        std::ostringstream s;
        switch (type)
        {
        case 1:
            return read<unsigned char>(at) ? "1" : "0";
        case 2:
            s << read<float>(at);
            break;
        case 3:
        case 4:
        case 5:
        case 12:
        case 13:
        case 14:
        {
            int n = type == 3 ? 2 : type == 5 ? 4 : 3;
            for (int i = 0; i < n; ++i)
            {
                if (i)
                    s << ' ';
                s << read<float>(at + i * 4);
            }
            break;
        }
        case 6:
            s << read<int>(at);
            break;
        case 7:
        {
            int n = read<int>(p + 104), i = read<int>(at);
            auto table = read<uintptr_t>(p + 112);
            if (n > 0 && n < 4096 && i >= 0 && i < n)
                return string_at(read<uintptr_t>(table + i * 8));
            s << i;
            break;
        }
        case 8:
            return string_at(read<uintptr_t>(at));
        case 9:
            for (int i = 0; i < 4; ++i)
            {
                if (i)
                    s << ' ';
                s << static_cast<unsigned>(read<unsigned char>(at + i));
            }
            break;
        case 10:
            s << read<int64_t>(at);
            break;
        case 11:
            s << read<uint64_t>(at);
            break;
        case 15:
        {
            int mode = static_cast<int>(read<uint32_t>(patches::SessionMode) & 15u);
            if (mode < 0 || mode > 2)
                return "<no active session mode>";
            auto child = read<uintptr_t>(p + 32 + mode * 8);
            if (!child || child == p || read<uint32_t>(child + 20) == 15)
                return "<session mode unavailable>";
            return value_of(child, displacement);
        }
        default:
            return "<unknown type>";
        }
        return s.str();
    }

    void refresh()
    {
        if (!Dvar::TableReady())
            return;
        int count = Dvar::Count();
        auto now = GetTickCount64();
        if (now - last_refresh < 1000 && static_cast<int>(live_names.size()) == count)
            return;
        last_refresh = now;
        if (known.empty())
            for (auto &e : dvar_list::entries)
                known.emplace(e.hash, e.name);
        std::vector<dvar_t> snapshot(count);
        if (!copy_bytes(snapshot.data(), reinterpret_cast<void *>(patches::DvarPool),
                        snapshot.size() * sizeof(dvar_t)))
            return;
        live.clear();
        live_names.clear();
        for (int i = 0; i < count; ++i)
        {
            uint32_t hash;
            memcpy(&hash, snapshot[i].bytes, 4);
            auto found = known.find(hash);
            char name[16];
            snprintf(name, sizeof(name), "0x%08x", hash);
            live_names.push_back(found == known.end() ? name : found->second);
            live[hash] = patches::DvarPool + i * 128;
        }
    }
} // namespace

namespace Dvar
{
    bool Verified()
    {
        return patches::verify(patches::signatures::Cbuf_AddText);
    }

    bool TableReady()
    {
        if (!Verified() || !patches::verify(patches::signatures::Dvar_Iterator))
            return false;
        auto n = read<int>(patches::DvarCount);
        return n > 0 && n <= 8192;
    }

    int Count()
    {
        return Verified() ? std::clamp(read<int>(patches::DvarCount), 0, 8192) : 0;
    }

    const char *NameAt(int i)
    {
        refresh();
        return i >= 0 && i < static_cast<int>(live_names.size()) ? live_names[i].c_str() : nullptr;
    }

    dvar_t *FindVar(const char *n)
    {
        if (!TableReady() || !n || !*n)
            return nullptr;
        refresh();
        auto it = live.find(hash_name(n));
        return it == live.end() ? nullptr : reinterpret_cast<dvar_t *>(it->second);
    }

    const char *ValueToString(const char *n)
    {
        thread_local std::string value;
        auto d = FindVar(n);
        if (!d)
            return nullptr;
        value = value_of(reinterpret_cast<uintptr_t>(d), 32);
        return value.c_str();
    }

    float GetFloat(const char *n)
    {
        auto s = ValueToString(n);
        return s ? static_cast<float>(atof(s)) : 0;
    }

    const char *Description(const char *n)
    {
        thread_local std::string s;
        auto d = FindVar(n);
        if (!d)
            return nullptr;
        s = string_at(read<uintptr_t>(reinterpret_cast<uintptr_t>(d) + 8));
        return s.c_str();
    }

    const char *DefaultValue(const char *n)
    {
        thread_local std::string s;
        auto d = FindVar(n);
        if (!d)
            return nullptr;
        s = value_of(reinterpret_cast<uintptr_t>(d), 80);
        return s.c_str();
    }

    bool Execute(const char *text)
    {
        if (!Verified())
        {
            Console::Print("^1Engine signature mismatch; command was not queued.");
            return false;
        }
        std::string cmd = text;
        if (cmd.empty() || cmd.back() != '\n')
            cmd += '\n';
        if (!submit_game(cmd.c_str()))
        {
            Console::Print("^1Cbuf_AddText failed; check engine state.");
            return false;
        }
        return true;
    }

    void Set(const char *name, const char *value)
    {
        Execute((std::string(name) + " " + value).c_str());
    }

    int Diagnostics(SigStatus *out, int max)
    {
        SigStatus s[] = {{"Cbuf_AddText", Verified(), patches::Cbuf_AddText},
                         {"DVAR pool / 128-byte stride", TableReady(), patches::DvarPool},
                         {"DVAR count", TableReady(), patches::DvarCount}};
        int n = std::min(max, 3);
        for (int i = 0; i < n; ++i)
            out[i] = s[i];
        return n;
    }
} // namespace Dvar

namespace Mod
{
    int InstanceNumber()
    {
        static int value = []()
        {
            const wchar_t *command = GetCommandLineW();
            const wchar_t *flag = wcsstr(command, L"-t7mp-lan-instance ");
            if (!flag)
                return 0;
            wchar_t *end = nullptr;
            long number = wcstol(flag + 19, &end, 10);
            return number >= 1 && number <= 16 && end && (*end == 0 || *end == L' ')
                       ? static_cast<int>(number)
                       : 0;
        }();
        return value;
    }

    std::filesystem::path BaseRoot()
    {
        wchar_t p[32768]{};
        GetModuleFileNameW(nullptr, p, 32768);
        return std::filesystem::path(p).parent_path() / L".t7mp-mod";
    }

    std::filesystem::path Root()
    {
        auto base = BaseRoot();
        return InstanceNumber() ? base / L"lan-instances" / std::to_wstring(InstanceNumber())
                                : base;
    }

    void CopyInstanceResources()
    {
        if (!InstanceNumber())
            return;
        static std::once_flag once;
        std::call_once(
            once,
            []
            {
                namespace f = std::filesystem;
                std::error_code error;
                for (auto folder : {L"tools", L"lua", L"assets/audio", L"compiled", L"source", L"gsc"})
                {
                    auto source = BaseRoot() / folder, destination = Root() / folder;
                    if (!f::exists(source))
                        continue;
                    for (f::recursive_directory_iterator
                             it(source, f::directory_options::skip_permission_denied, error),
                         end;
                         it != end; it.increment(error))
                    {
                        if (error)
                        {
                            error.clear();
                            continue;
                        }
                        if (!it->is_regular_file(error))
                            continue;
                        auto name = it->path().filename().u8string();
                        if (name == "native_bot_profiles.lua" || name == "profile.lua" ||
                            name.rfind("native_weapon_kills_", 0) == 0 ||
                            name.rfind("lan_command", 0) == 0 || name == "openmenu.lua" ||
                            name == "unlockall.lua")
                            continue;
                        if (std::wstring(folder) == L"source" && it->path().extension() != L".gsc")
                            continue;
                        auto rel = f::relative(it->path(), source, error);
                        if (error)
                        {
                            error.clear();
                            continue;
                        }
                        auto target = destination / rel;
                        if (f::exists(target, error) && f::last_write_time(target, error) >=
                                                            f::last_write_time(it->path(), error))
                            continue;
                        f::create_directories(target.parent_path(), error);
                        f::copy_file(it->path(), target, f::copy_options::overwrite_existing,
                                     error);
                        if (error)
                        {
                            QueueLine("^1LAN instance resource copy failed: " + error.message());
                            error.clear();
                        }
                    }
                }
            });
    }

    void Setup()
    {
        QueueLine(std::string("^7Detected build: ") + BuildProfiles::Name());
        CopyInstanceResources();
        std::error_code error;
        for (auto p : {L"assets/console", L"assets/player", L"source", L"gsc", L"compiled", L"tools/acts",
                       L"tools/lua", L"lua/mp/frontend", L"lua-dump", L"lua-cache"})
            std::filesystem::create_directories(Root() / p, error);
        // A full-package install already has the root directory before the first launch.
        // Seed only a fresh player profile, including after a DLL-only install.
        auto player = Root() / L"assets/player";
        if (!std::filesystem::exists(player / L"settings.ini", error) && !error &&
            !std::filesystem::exists(Root() / L"auth.ini", error) && !error)
        {
            auto file = CreateFileW((player / L"name.txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                                    nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file != INVALID_HANDLE_VALUE)
            {
                constexpr char name[] = "UnamedPlayer";
                DWORD written{};
                if (!WriteFile(file, name, sizeof(name) - 1, &written, nullptr) ||
                    written != sizeof(name) - 1)
                    QueueLine("^1Could not save the first-launch player name.");
                CloseHandle(file);
            }
        }
        static bool exported = false;
        if (!exported)
        {
            exported = true;
            std::ofstream out(Root() / L"assets/dvars-from-dump.tsv");
            out << "name\thash\tdescription\tdefault_at_dump\n";
            for (auto &e : dvar_list::entries)
                out << e.name << '\t' << std::hex << e.hash << std::dec << '\t' << e.description
                    << '\t' << e.reset << '\n';
        }
    }

    void QueueLine(const std::string &s)
    {
        std::lock_guard lock(messages_mutex);
        messages.push_back(s);
    }

    void DrainLines()
    {
        std::vector<std::string> pending;
        {
            std::lock_guard lock(messages_mutex);
            pending.swap(messages);
        }
        for (auto &s : pending)
            Console::Print(s);
    }

    void ExportDvars()
    {
        if (!Dvar::TableReady())
        {
            Console::Print(
                "^1Live DVAR pool is not ready. The dump catalog is assets/dvars-from-dump.tsv.");
            return;
        }
        std::ofstream out(Root() / L"assets/dvars.tsv");
        out << "name\tcurrent\tdefault\tdescription\n";
        refresh();
        for (auto n : live_names)
        {
            auto v = Dvar::ValueToString(n.c_str());
            out << n << '\t' << (v ? v : "") << '\t';
            auto reset = Dvar::DefaultValue(n.c_str());
            out << (reset ? reset : "") << '\t';
            auto desc = Dvar::Description(n.c_str());
            out << (desc ? desc : "") << '\n';
        }
        Console::Printf(out ? "^2Dumped %zu live DVARs to .t7mp-mod/assets/dvars.tsv"
                            : "^1Could not write DVAR dump.",
                        live_names.size());
    }
} // namespace Mod

namespace Uidump
{
    bool OpenMenu(const char *args)
    {
        std::istringstream stream(args);
        std::string name;
        int controller = 0;
        stream >> name;
        if (stream >> controller)
        {
            if (controller < 0 || controller > 3)
                return false;
        }
        if (name.empty() || name.size() > 128 ||
            name.find_first_not_of(
                "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_./") !=
                std::string::npos)
            return false;
        std::string key = name;
        std::transform(key.begin(), key.end(), key.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (key == "mplobbylangame" || key == "ui_mplobbylangame" || key == "main" ||
            key == "ui_main" || key == "modeselect" || key == "ui_modeselect" ||
            key == "mplobbyonline" || key == "ui_mplobbyonline")
        {
            if (!LuaRuntime::Installed())
                return false;
            LuaRuntime::ExecuteSource(
                "if CoD and CoD.T7MPMod and CoD.T7MPMod.navigation then "
                "CoD.T7MPMod.navigation.open('" +
                    name + "'," + std::to_string(controller) +
                    ") else Engine.Exec(0,'t7mp_lualog Lobby navigation module is not ready - wait "
                    "for frontend Lua to load') end",
                "lobby_navigation_request");
            Console::Print("^8Queued lobby navigation target: ^7" + name);
            return true;
        }
        if (BuildProfiles::IsAug26())
            return BetaStartup::OpenMenu(name, controller);
        std::string lua = "local n='" + name + "';local c=" + std::to_string(controller) +
                          ";if not LUI.createMenu[n] then pcall(require,'ui.uieditor.menus.'..n) "
                          "end;local f=LUI.createMenu[n];assert(f,'T7MP-MOD: menu factory not "
                          "loaded');local r=LUI.roots.UIRootFull or LUI.roots.UIRoot0 or "
                          "LUI.roots.UIRoot;assert(r,'T7MP-MOD: no LUI root');local "
                          "m=f(c);r:addElement(m);_G.t7mp_mod_menu=m;m:processEvent({name='menu_"
                          "opened',controller=c});m:processEvent({name='gain_focus',controller=c})";
        if (!LuaRuntime::Installed())
            return false;
        LuaRuntime::ExecuteSource(lua, "openmenu");
        Console::Printf("^8Queued LUI factory request: ^7%s ^8(controller %d).", name.c_str(),
                        controller);
        return true;
    }

    int Dump(const wchar_t *)
    {
        return -1;
    }

    int DumpWeapons(const wchar_t *)
    {
        return -1;
    }

    int DumpMenus(const wchar_t *)
    {
        return -1;
    }
} // namespace Uidump
