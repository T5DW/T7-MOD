#include "build_profiles.hpp"
#include "camo.hpp"
#include "bots.hpp"
#include "discord_presence.hpp"
#include "native_progression.hpp"
#include "lua_log.hpp"
#include "lua_runtime.hpp"
#include "patches.hpp"
#include "utils/hook.hpp"
#include "dvar.h"
#include "console.h"
#include <Windows.h>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>
#include <set>

namespace
{
    namespace f = std::filesystem;

    struct RawFile
    {
        const char *name;
        int size;
        int padding;
        const char *data;
    };

    static_assert(sizeof(RawFile) == 24);

    struct Asset
    {
        std::string name, bytes;
        RawFile raw{};

        void bind()
        {
            raw = {name.c_str(), static_cast<int>(bytes.size()), 0, bytes.data()};
        }
    };

    using Find = RawFile *(__fastcall *)(const char *);
    utils::hook::detour find_hook, exec_hook, error_hook;
    using ExecFile = bool(__fastcall *)(void *, const char *);
    std::atomic<bool> exec_installed = false, error_installed = false;
    std::vector<std::string> autorun_files;
    std::map<std::string, uint64_t> source_signatures, refresh_attempts;
    std::set<std::string> generated_sources;
    std::atomic<bool> refresh_enabled = false, refresh_busy = false;
    std::atomic<ULONGLONG> refresh_next = 0;

    uint64_t source_signature(const std::string &bytes)
    {
        uint64_t value = 14695981039346656037ull;
        for (unsigned char c : bytes)
            value = (value ^ c) * 1099511628211ull;
        return value;
    }

    bool refreshable(const std::string &name)
    {
        return name != "t7mp/profile.lua" && name != "t7mp/online.lua" &&
               name.rfind("t7mp/native_", 0) != 0 && name.rfind("t7mp/lan_command_", 0) != 0 &&
               !generated_sources.count(name);
    }

    thread_local bool in_autorun = false;
    std::atomic<bool> notes_seen = false;
    std::atomic<bool> raw_export_requested = false, raw_export_busy = false;
    std::atomic<size_t> raw_export_count = 0;
    std::atomic<bool> installed = false, dumping = false, enumerate_requested = false;
    std::mutex state_mutex;
    std::string dump_filter;
    std::map<std::string, std::string> originals;
    std::map<std::string, std::shared_ptr<Asset>> overrides;
    std::vector<std::shared_ptr<Asset>> retained;
    size_t retained_bytes = 0, original_bytes = 0;
    std::mutex jobs_mutex;
    std::condition_variable jobs_ready;
    std::deque<std::function<void()>> jobs;

    std::string normalize(std::string s)
    {
        for (auto &c : s)
        {
            if (c == '\\')
                c = '/';
            else if (c >= 'A' && c <= 'Z')
                c += 32;
        }
        if (s.rfind(".t7mp-mod/", 0) == 0)
            s.erase(0, 10);
        if (s.rfind("lua/", 0) == 0)
            s.erase(0, 4);
        if (s.size() < 4 || s.substr(s.size() - 4) != ".lua")
            s += ".lua";
        return s;
    }

    bool valid(const std::string &n)
    {
        return n.size() > 4 && n.size() < 220 && n.front() != '/' &&
               n.find("..") == std::string::npos &&
               n.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_./-") ==
                   std::string::npos &&
               n.substr(n.size() - 4) == ".lua";
    }

    std::string read_file(const f::path &p)
    {
        std::ifstream in(p, std::ios::binary | std::ios::ate);
        if (!in)
            return {};
        auto n = in.tellg();
        if (n <= 0 || n > 8 * 1024 * 1024)
            return {};
        std::string b(static_cast<size_t>(n), '\0');
        in.seekg(0);
        if (!in.read(b.data(), b.size()))
            return {};
        return b;
    }

    bool bytecode(const std::string &b)
    {
        return b.size() >= 12 && b.compare(0, 4, "\x1bLua") == 0 &&
               static_cast<unsigned char>(b[4]) == 0x51 && static_cast<unsigned char>(b[5]) == 0x0e;
    }

    std::wstring quote(const std::wstring &s)
    {
        std::wstring o = L"\"";
        size_t n = 0;
        for (auto c : s)
        {
            if (c == L'\\')
            {
                ++n;
                continue;
            }
            o.append(c == L'\"' ? n * 2 + 1 : n, L'\\');
            o += c;
            n = 0;
        }
        o.append(n * 2, L'\\');
        return o + L"\"";
    }

    bool run(const f::path &tool, const std::vector<std::wstring> &args, const f::path &log)
    {
        std::error_code ec;
        f::create_directories(log.parent_path(), ec);
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        HANDLE out = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS,
                                 FILE_ATTRIBUTE_NORMAL, nullptr);
        auto write = [&](const std::string &text)
        {
            if (out != INVALID_HANDLE_VALUE)
            {
                DWORD wrote;
                WriteFile(out, text.data(), static_cast<DWORD>(text.size()), &wrote, nullptr);
            }
        };
        auto error = [&](const std::string &what, DWORD code)
        {
            auto msg = "[LUA] " + what + " (Windows error " + std::to_string(code) +
                       "): " + tool.u8string();
            write(msg + "\r\n");
            LuaLog::Write(msg);
            Mod::QueueLine("^1" + msg);
        };
        if (out == INVALID_HANDLE_VALUE)
        {
            error("Cannot open tool log", GetLastError());
            return false;
        }
        write("[tool] " + tool.u8string() + "\r\n");
        HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (input == INVALID_HANDLE_VALUE)
        {
            auto code = GetLastError();
            error("Cannot open tool stdin", code);
            CloseHandle(out);
            return false;
        }
        STARTUPINFOW si{sizeof(si)};
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = input;
        si.hStdOutput = out;
        si.hStdError = out;
        PROCESS_INFORMATION pi{};
        auto cmd = quote(tool.wstring());
        for (auto &a : args)
            cmd += L" " + quote(a);
        bool ok = CreateProcessW(tool.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                 nullptr, tool.parent_path().c_str(), &si, &pi) != FALSE;
        DWORD launch_error = ok ? 0 : GetLastError();
        CloseHandle(input);
        if (!ok)
            error("Cannot launch tool", launch_error);
        if (ok)
        {
            auto wait = WaitForSingleObject(pi.hProcess, 60000);
            if (wait != WAIT_OBJECT_0)
            {
                TerminateProcess(pi.hProcess, 1);
                WaitForSingleObject(pi.hProcess, 5000);
                error("Tool timed out", WAIT_TIMEOUT);
            }
            DWORD code = 1;
            GetExitCodeProcess(pi.hProcess, &code);
            ok = wait == WAIT_OBJECT_0 && code == 0;
            write("\r\n[tool] Exit code: " + std::to_string(code) + "\r\n");
            if (!ok)
                LuaLog::Write("[LUA] Tool failed: " + tool.u8string() + " (exit " +
                              std::to_string(code) + ")");
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
        CloseHandle(out);
        return ok;
    }

    void enqueue(std::function<void()> job)
    {
        {
            std::lock_guard lock(jobs_mutex);
            jobs.push_back(std::move(job));
        }
        jobs_ready.notify_one();
    }

    bool should_dump(const std::string &n)
    {
        if (!dumping)
            return false;
        std::lock_guard lock(state_mutex);
        return dump_filter.empty() || dump_filter == n;
    }

    void dump_asset(const std::string &name, const std::string &bytes)
    {
        auto dump = Mod::Root() / L"lua-dump" / f::path(name);
        dump.replace_extension(L".luac");
        f::create_directories(dump.parent_path());
        {
            std::ofstream out(dump, std::ios::binary);
            out.write(bytes.data(), bytes.size());
            if (!out)
                throw std::runtime_error("cannot write Lua dump");
        }
        auto dest = Mod::Root() / L"lua" / f::path(name);
        f::create_directories(dest.parent_path());
        if (bytes.size() >= 4 && bytes.compare(0, 4, "\x1bLua") == 0)
        {
            auto dec = dump;
            dec.replace_extension(L".dec.lua");
            std::error_code ec;
            f::remove(dec, ec);
            auto tool = Mod::Root() / L"tools/lua/CoDLuaDecompiler.exe";
            bool ok =
                run(tool, {dump.wstring()}, Mod::Root() / L"assets/console/lua-decompile.log");
            if (ok && f::exists(dec))
            {
                if (!f::exists(dest))
                    f::copy_file(dec, dest);
                Mod::QueueLine("^2Lua dumped/decompiled: ^7" + name +
                               "^8 (existing editable file preserved)");
            }
            else
                Mod::QueueLine("^1Lua bytecode dumped, decompilation failed: ^7" + name +
                               "^8. See lua-decompile.log; beta bytecode may differ.");
        }
        else
        {
            if (!f::exists(dest))
            {
                std::ofstream out(dest, std::ios::binary);
                out.write(bytes.data(), bytes.size());
            }
            Mod::QueueLine("^2Lua source dumped: ^7" + name);
        }
    }

    void __fastcall capture_loaded(RawFile *raw, void *rawOnly)
    {
        try
        {
            RawFile a{};
            if (!raw || !utils::hook::read(reinterpret_cast<std::uintptr_t>(raw), &a, sizeof(a)) ||
                !a.name || !a.data || a.size <= 0 || a.size > 8 * 1024 * 1024)
                return;
            std::string n;
            for (size_t i = 0; i < 240; ++i)
            {
                char c;
                if (!utils::hook::read(reinterpret_cast<std::uintptr_t>(a.name) + i, &c, 1))
                    return;
                if (!c)
                    break;
                n += c;
            }
            if (n.size() < 4 || n.substr(n.size() - 4) != ".lua")
                return;
            n = normalize(n);
            if (!valid(n))
                return;
            std::string b(a.size, '\0');
            if (!utils::hook::read(reinterpret_cast<std::uintptr_t>(a.data), b.data(), b.size()))
                return;
            bool fresh = false;
            {
                std::lock_guard lock(state_mutex);
                if (!originals.count(n) && original_bytes + b.size() <= 128 * 1024 * 1024)
                {
                    original_bytes += b.size();
                    originals[n] = b;
                    fresh = true;
                }
            }
            if (!rawOnly && fresh && should_dump(n))
                enqueue([n, b] { dump_asset(n, b); });
        }
        catch (...)
        {
            Mod::QueueLine("^1A Lua asset could not be captured.");
        }
    }

    bool stage(const std::string &name, bool execute)
    {
        auto source = Mod::Root() / L"lua" / f::path(name);
        auto bytes = read_file(source);
        if (bytes.empty())
        {
            Mod::QueueLine("^1Missing or empty Lua file: ^7" + source.string());
            return false;
        }
        const auto signature = source_signature(bytes);
        if (!bytecode(bytes))
        {
            auto output = Mod::Root() / L"lua-cache" / f::path(name);
            output.replace_extension(L".building.luac");
            f::create_directories(output.parent_path());
            std::error_code ec;
            f::remove(output, ec);
            if (!run(Mod::Root() / L"tools/lua/hksc.exe",
                     {L"-a", L"-c", L"-s", L"-m64", L"-o", output.wstring(), source.wstring()},
                     Mod::Root() / L"assets/console/lua-compile.log"))
            {
                Mod::QueueLine(
                    "^1Lua compile failed; previous replacement kept. See lua-compile.log.");
                return false;
            }
            bytes = read_file(output);
            if (!bytecode(bytes))
            {
                Mod::QueueLine("^1Compiler output is not T7 HKS bytecode; replacement rejected.");
                return false;
            }
        }
        auto cache = Mod::Root() / L"lua-cache" / f::path(name);
        f::create_directories(cache.parent_path());
        {
            auto temp = cache;
            temp += L".tmp";
            {
                std::ofstream out(temp, std::ios::binary);
                out.write(bytes.data(), bytes.size());
                if (!out)
                    throw std::runtime_error("cannot write Lua cache");
            }
            if (!MoveFileExW(temp.c_str(), cache.c_str(),
                             MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("cannot publish Lua cache");
        }
        auto asset = std::make_shared<Asset>();
        asset->name = "lua/" + name;
        asset->bytes = std::move(bytes);
        asset->bind();
        {
            std::lock_guard lock(state_mutex);
            if (retained_bytes + asset->bytes.size() > 128 * 1024 * 1024)
            {
                Mod::QueueLine("^1Lua retained-buffer limit reached; restart the game.");
                return false;
            }
            retained_bytes += asset->bytes.size();
            retained.push_back(asset);
            overrides[name] = asset;
            source_signatures[name] = refresh_attempts[name] = signature;
        }
        Mod::QueueLine("^2Lua compiled/staged: ^7lua/" + name);
        if (execute)
            Dvar::Execute(("execlua \"lua/" + name + "\"").c_str());
        return true;
    }

    void scan_refresh(bool force)
    {
        std::vector<std::pair<std::string, uint64_t>> candidates;
        {
            std::lock_guard lock(state_mutex);
            for (auto &[name, signature] : source_signatures)
                if (refreshable(name))
                    candidates.emplace_back(name, refresh_attempts[name]);
        }
        size_t changed = 0, compiled = 0;
        std::vector<std::string> ready;
        for (auto &[name, previous] : candidates)
        {
            if (!refresh_enabled)
                break;
            auto bytes = read_file(Mod::Root() / L"lua" / f::path(name));
            if (bytes.empty())
                continue;
            const auto signature = source_signature(bytes);
            if (!force && signature == previous)
                continue;
            {
                std::lock_guard lock(state_mutex);
                refresh_attempts[name] = signature;
            }
            ++changed;
            LuaLog::Write("[LUA] Changed source detected: " + name);
            if (stage(name, false))
            {
                ++compiled;
                ready.push_back(name);
            }
        }
        if (compiled)
        {
            std::string prepare = "if CoD and CoD.T7MPMod then local m=CoD.T7MPMod;";
            for (auto &name : ready)
            {
                if (name == "t7mp/leveling.lua")
                    prepare += "if m.leveling then local s=m.leveling;if s.timer then "
                               "s.timer:close() end;s.timer=nil;s.root=nil;s.reported=false end;";
                if (name == "t7mp/test.lua")
                    prepare += "if m.nativeTest then m.nativeTest.menuVersion=nil end;";
                if (name == "t7mp/lobby_ui.lua")
                    prepare += "if m.lobbyUI then m.lobbyUI.rowsVersion=nil end;";
            }
            prepare += "end";
            const std::string helper = "t7mp/refresh_prepare.lua";
            {
                std::lock_guard lock(state_mutex);
                generated_sources.insert(helper);
            }
            auto path = Mod::Root() / L"lua" / helper;
            f::create_directories(path.parent_path());
            {
                std::ofstream out(path);
                out << prepare;
                if (!out)
                    throw std::runtime_error("Cannot prepare Lua refresh.");
            }
            if (!stage(helper, true))
                return;
            for (auto &name : ready)
                Dvar::Execute(("execlua \"lua/" + name + "\"").c_str());
        }
        if (compiled)
            LuaRuntime::ExecuteSource(
                "if CoD and CoD.T7MPMod and CoD.T7MPMod.refreshUI then CoD.T7MPMod.refreshUI() end",
                "refresh_notify");
        if (changed)
            Mod::QueueLine("^2Lua refresh: " + std::to_string(compiled) + " compiled and queued; " +
                           std::to_string(changed - compiled) +
                           " failed (previous bytecode kept).");
    }

    void request_refresh(bool force)
    {
        if (refresh_busy.exchange(true))
            return;
        enqueue(
            [force]
            {
                struct Guard
                {
                    ~Guard()
                    {
                        refresh_busy = false;
                    }
                } guard;
                if (refresh_enabled)
                    scan_refresh(force);
            });
    }

    RawFile *loaded_asset(const std::shared_ptr<Asset> &a)
    {
        auto name = normalize(a->name);
        LuaLog::Write("[LUA] Loaded Lua File: " +
                      (Mod::Root() / L"lua" / f::path(name)).u8string());
        return &a->raw;
    }

    std::string requested_name(const char *text, size_t limit = 240)
    {
        std::string s;
        if (!text)
            return s;
        for (size_t i = 0; i < limit; ++i)
        {
            char c;
            if (!utils::hook::read(reinterpret_cast<std::uintptr_t>(text) + i, &c, 1))
                return {};
            if (!c)
                return s;
            s += c;
        }
        return {};
    }

    // Read the same top-of-stack string as the beta's error reporter, without
    // converting values or changing stack/VM state. HKS strings start at +0x14.
    std::string vm_error_text(void *state)
    {
        auto base = reinterpret_cast<std::uintptr_t>(state);
        std::uintptr_t top = 0, bottom = 0, string = 0;
        unsigned type = 0;
        if (!base || !utils::hook::read(base + 0x48, &top, 8) ||
            !utils::hook::read(base + 0x50, &bottom, 8) || top < 16 || top < bottom + 16)
            return {};
        if (!utils::hook::read(top - 16, &type, 4) || (type & 15) != 4 ||
            !utils::hook::read(top - 8, &string, 8) || !string)
            return {};
        std::string text;
        for (std::size_t i = 0; i < 8192; ++i)
        {
            char c;
            if (!utils::hook::read(string + 0x14 + i, &c, 1))
                return {};
            if (!c)
                return text;
            text += c;
        }
        return text;
    }

    void __fastcall report_error(const char *context, void *state)
    {
        auto message = vm_error_text(state);
        if (message.empty())
            message = "<non-string or unavailable Lua error>";
        LuaLog::Write("[LUA] Error: " + message);
        Mod::QueueLine("^1[LUA] Error: ^7" + message);
        error_hook.original<void(__fastcall *)(const char *, void *)>()(context, state);
    }

    void report_execution(const std::string &n, bool ok)
    {
        if (!valid(n))
            return;
        bool loose = false;
        {
            std::lock_guard lock(state_mutex);
            loose = overrides.count(n) != 0;
        }
        if (loose)
            LuaLog::Write(
                std::string(ok ? "[LUA] Executed Lua File: " : "[LUA] Lua execution FAILED: ") +
                (Mod::Root() / L"lua" / f::path(n)).u8string());
    }

    bool __fastcall execute_file(void *state, const char *filename)
    {
        auto name = normalize(requested_name(filename));
        bool ok = exec_hook.original<ExecFile>()(state, filename);
        report_execution(name, ok);
        if (ok && state && !in_autorun)
        {
            std::vector<std::string> ready;
            {
                std::lock_guard lock(state_mutex);
                for (auto &n : autorun_files)
                    if (n != name && overrides.count(n))
                        ready.push_back(n);
            }

            struct Guard
            {
                Guard()
                {
                    in_autorun = true;
                }

                ~Guard()
                {
                    in_autorun = false;
                }
            } guard;

            for (auto &n : ready)
            {
                auto path = "lua/" + n;
                bool loaded = exec_hook.original<ExecFile>()(state, path.c_str());
                report_execution(n, loaded);
            }
        }
        return ok;
    }

    struct LobbyProgress
    {
        unsigned triple = 0, remaining = 0, milestone = 0, kills = 0, claims = 0;
    };

    LobbyProgress read_lobby_progress()
    {
        LobbyProgress p;
        std::ifstream in(Mod::Root() / L"assets/player/lobby-progress.txt");
        if (!(in >> p.triple >> p.remaining >> p.milestone >> p.kills >> p.claims) ||
            p.triple > 100000 || p.remaining > 900 || p.milestone > 6 || p.kills > 100000000 ||
            p.claims > 7)
            return {};
        return p;
    }

    struct Account
    {
        unsigned tokens = 0, seconds = 0;
        bool unlocked = false;
    };

    Account read_account()
    {
        Account a;
        unsigned flag = 0;
        std::ifstream in(Mod::Root() / L"assets/player/account.txt");
        if (in >> a.tokens >> a.seconds >> flag)
        {
            a.tokens = std::min(a.tokens, 100000u);
            a.seconds = std::min(a.seconds, 900u);
            a.unlocked = flag == 1;
        }
        return a;
    }

    void save_account(Account a)
    {
        auto path = Mod::Root() / L"assets/player/account.txt";
        f::create_directories(path.parent_path());
        auto tmp = path;
        tmp += L".tmp";
        {
            std::ofstream out(tmp);
            out << a.tokens << " " << a.seconds << " " << a.unlocked << "\n";
            if (!out)
                throw std::runtime_error("cannot save token account");
        }
        if (!MoveFileExW(tmp.c_str(), path.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("cannot publish token account");
    }

    std::map<unsigned, unsigned> read_weapons()
    {
        std::map<unsigned, unsigned> result;
        std::ifstream in(Mod::Root() / L"assets/player/weapon-progression.txt");
        unsigned item, xp;
        while (in >> item >> xp)
            if (item < 2048 && xp <= 87000 && result.size() < 512)
                result[item] = xp;
        return result;
    }

    constexpr int classCount=12;
    int classWeapon(int slot) {
        auto path=Mod::Root()/L"assets/player/custom-primaries.ini";
        auto key=std::to_wstring(slot);
        auto id=GetPrivateProfileIntW(L"primaries",key.c_str(),0,path.c_str());
        return id<=2?int(id):0;
    }
    void write_progress_profile(unsigned xp)
    {
        auto path = Mod::Root() / L"lua/t7mp/profile.lua";
        f::create_directories(path.parent_path());
        std::ofstream out(path, std::ios::trunc);
        out << "if not CoD then return end\nCoD.T7MPMod = CoD.T7MPMod or {}\nCoD.T7MPMod.savedXP = "
            << xp << "\n";
        out << "CoD.T7MPMod.savedPrimaries = {";
        for(int slot=0;slot<classCount;++slot)
            out << "[" << slot << "]=" << classWeapon(slot) << ",";
        out << "}\n";
        std::string playerName;
        {
            std::ifstream in(Mod::Root() / L"assets/player/name.txt");
            std::getline(in, playerName);
        }
        if (playerName.empty() && Mod::InstanceNumber())
            playerName = "LAN Player " + std::to_string(Mod::InstanceNumber());
        out << "CoD.T7MPMod.localInstance = " << Mod::InstanceNumber() << "\n";
        if (!playerName.empty())
            out << "CoD.T7MPMod.displayName = " << std::quoted(playerName) << "\n";
        std::string style;
        {
            std::ifstream in(Mod::Root() / L"assets/player/xp-style.txt");
            in >> style;
        }
        if (style != "ghosts")
            style = "bo3";
        out << "CoD.T7MPMod.xpStyle = " << std::quoted(style) << "\n";
        if (notes_seen)
            out << "CoD.T7MPMod.patchNotesShown = true\n";
        out << "CoD.T7MPMod.nativeWeaponEvents = "
            << (NativeProgression::WeaponEvents() ? "true" : "false") << "\n";
        auto account = read_account();
        out << "CoD.T7MPMod.account = CoD.T7MPMod.account or { tokens=" << account.tokens
            << ",seconds=" << account.seconds
            << ",unlocked=" << (account.unlocked ? "true" : "false") << "}\n";
        out << "CoD.T7MPMod.account.unlocked = " << (account.unlocked ? "true" : "false") << "\n";
        auto progress = read_lobby_progress();
        try
        {
            auto setup = Bots::ReadSetup();
            out << "CoD.T7MPMod.savedBotSetup = {team=" << (setup.team ? "true" : "false")
                << ",first=" << setup.first << ",second=" << setup.second
                << ",difficulty=" << setup.roster.difficulty << ",names={";
            for (auto &name : setup.roster.names)
                out << std::quoted(name) << ",";
            out << "}}\n";
        }
        catch (const std::exception &e)
        {
            LuaLog::Write(std::string("[LUA] Bot settings: ") + e.what());
        }
        out << "CoD.T7MPMod.savedLobbyProgress = {triple=" << progress.triple
            << ",remaining=" << progress.remaining << ",milestone=" << progress.milestone
            << ",kills=" << progress.kills << ",claims=" << progress.claims << "}\n";
        out << "CoD.T7MPMod.savedWeapons = {\n";
        for (auto [item, value] : read_weapons())
            out << "[" << item << "]=" << value << ",\n";
        out << "}\n";
        if (!out)
            throw std::runtime_error("cannot write progression bootstrap");
    }

    unsigned read_progress()
    {
        unsigned xp = 0;
        std::ifstream in(Mod::Root() / L"assets/player/progression.txt");
        in >> xp;
        return std::min(xp, 885000u);
    }

    void prepare_autorun()
    {
        if (BuildProfiles::IsAug26())
        {
            std::vector<std::string> files{"t7mp/navigation.lua", "t7mp/startup_aug26.lua",
                                           "t7mp/discord.lua"};
            {
                std::lock_guard lock(state_mutex);
                autorun_files = files;
            }
            for (auto &name : files)
                if (f::exists(Mod::Root() / L"lua" / name))
                    stage(name, true);
            return;
        }

        write_progress_profile(read_progress());
        for (const auto *name : {"ui/uieditor/widgets/notifications/notificationqueue.lua",
                                 "ui/uieditor/widgets/mphudwidgets/scorepopup/mpscr.lua"})
            if (f::exists(Mod::Root() / L"lua" / name))
                stage(name, false);
        std::ifstream in(Mod::Root() / L"lua/autorun.txt");
        std::string line;
        std::vector<std::string> files{"t7mp/profile.lua"};
        while (std::getline(in, line) && files.size() < 64)
        {
            auto end = line.find('#');
            if (end != std::string::npos)
                line.erase(end);
            auto first = line.find_first_not_of(" \t\r");
            if (first == std::string::npos)
                continue;
            line = line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
            line = normalize(line);
            if (!valid(line))
            {
                LuaLog::Write("[LUA] Ignored invalid autorun path: " + line);
                continue;
            }
            if (std::find(files.begin(), files.end(), line) == files.end())
                files.push_back(line);
        }
        if (std::find(files.begin(),files.end(),"t7mp/weapons.lua")!=files.end() &&
            std::find(files.begin(),files.end(),"t7mp/class_weapons.lua")==files.end() &&
            f::exists(Mod::Root()/L"lua/t7mp/class_weapons.lua"))
            files.emplace_back("t7mp/class_weapons.lua");
        {
            std::lock_guard lock(state_mutex);
            autorun_files = files;
        }
        for (auto &n : files)
        {
            LuaLog::Write("[LUA] Preparing menu autorun: " +
                          (Mod::Root() / L"lua" / f::path(n)).u8string());
            stage(n, true);
        }
    }

    RawFile *__fastcall lookup(const char *requested)
    {
        std::string name;
        if (requested)
        {
            for (size_t i = 0; i < 240; ++i)
            {
                char c = 0;
                if (!utils::hook::read(reinterpret_cast<std::uintptr_t>(requested) + i, &c, 1))
                    break;
                if (!c)
                    break;
                name += c;
            }
        }
        name = normalize(name);
        if (!valid(name))
            return find_hook.original<Find>()(requested);
        {
            std::lock_guard lock(state_mutex);
            auto it = overrides.find(name);
            if (it != overrides.end())
                return loaded_asset(it->second);
        }
        // Read a previously compiled replacement before native lookup (also permits new files).
        try
        {
            auto source = Mod::Root() / L"lua" / f::path(name),
                 cache = Mod::Root() / L"lua-cache" / f::path(name);
            auto bytes = read_file(source);
            const auto signature = source_signature(bytes);
            if (!bytecode(bytes) && f::exists(cache) && f::exists(source) &&
                f::last_write_time(cache) >= f::last_write_time(source))
                bytes = read_file(cache);
            if (bytecode(bytes))
            {
                auto a = std::make_shared<Asset>();
                a->name = "lua/" + name;
                a->bytes = std::move(bytes);
                a->bind();
                std::lock_guard lock(state_mutex);
                if (retained_bytes + a->bytes.size() <= 128 * 1024 * 1024)
                {
                    retained_bytes += a->bytes.size();
                    retained.push_back(a);
                    overrides[name] = a;
                    source_signatures[name] = refresh_attempts[name] = signature;
                    return loaded_asset(a);
                }
            }
        }
        catch (...)
        {
        }
        auto raw = find_hook.original<Find>()(requested);
        try
        {
            if (raw)
            {
                RawFile snapshot{};
                if (utils::hook::read(reinterpret_cast<std::uintptr_t>(raw), &snapshot,
                                      sizeof(snapshot)) &&
                    snapshot.size > 0 && snapshot.size <= 8 * 1024 * 1024 && snapshot.data)
                {
                    std::string b(snapshot.size, '\0');
                    if (utils::hook::read(reinterpret_cast<std::uintptr_t>(snapshot.data), b.data(),
                                          b.size()))
                    {
                        bool fresh = false;
                        {
                            std::lock_guard lock(state_mutex);
                            if (!originals.count(name) &&
                                original_bytes + b.size() <= 128 * 1024 * 1024)
                            {
                                original_bytes += b.size();
                                originals[name] = b;
                                fresh = true;
                            }
                        }
                        if (fresh && should_dump(name))
                            enqueue([name, b] { dump_asset(name, b); });
                    }
                }
            }
            {
                std::lock_guard lock(state_mutex);
                auto it = overrides.find(name);
                if (it != overrides.end())
                    return loaded_asset(it->second);
            }
            // Compiled files placed in lua/ are accepted at the next normal require, without a
            // command.
            auto b = read_file(Mod::Root() / L"lua" / f::path(name));
            const auto signature = source_signature(b);
            if (bytecode(b))
            {
                auto a = std::make_shared<Asset>();
                a->name = "lua/" + name;
                a->bytes = std::move(b);
                a->bind();
                std::lock_guard lock(state_mutex);
                if (retained_bytes + a->bytes.size() <= 128 * 1024 * 1024)
                {
                    retained_bytes += a->bytes.size();
                    retained.push_back(a);
                    overrides[name] = a;
                    source_signatures[name] = refresh_attempts[name] = signature;
                    return loaded_asset(a);
                }
            }
        }
        catch (const std::exception &e)
        {
            Mod::QueueLine(std::string("^1Lua loader: ") + e.what());
        }
        return raw;
    }
} // namespace

namespace LuaRuntime
{
    static bool primaryAllowed(int id,unsigned xp,bool unlocked) {
        return unlocked || id==0 || (id==1 && xp>=885000) || (id==2 && xp>=742500);
    }
    void SyncClassWeapons() {
        const unsigned xp=read_progress();
        bool unlocked=read_account().unlocked;
        for(int slot=0;slot<classCount;++slot) {
            int id=classWeapon(slot);
            if (!primaryAllowed(id,xp,unlocked)) id=0;
            const char* name=id==1?"t5dw_msmc_mp":id==2?"t5dw_famas_mp":"none";
            Dvar::Execute(("set t7mp_primary_custom"+std::to_string(slot+1)+" "+name).c_str());
        }
    }
    bool HandleCommand(const char *command)
    {
        auto s = requested_name(command, 700);
        if (s == "luarefresh" || s.rfind("luarefresh ", 0) == 0)
        {
            LuaRuntime::Refresh(s.size() > 11 ? s.substr(11) : "");
            return true;
        }
        if (Camo::HandleCommand(s) || DiscordPresence::HandleCommand(s))
            return true;
        if (s == "t7mp_ghost_sound")
        {
            NativeProgression::PlayGhostSound();
            return true;
        }
        if (s.rfind("t7mp_xpstyle ", 0) == 0)
        {
            auto style = s.substr(13);
            if (style != "bo3" && style != "ghosts")
                return true;
            enqueue(
                [style]
                {
                    auto path = Mod::Root() / L"assets/player/xp-style.txt";
                    f::create_directories(path.parent_path());
                    {
                        std::ofstream out(path);
                        out << style;
                        if (!out)
                            throw std::runtime_error("cannot save XP style");
                    }
                    write_progress_profile(read_progress());
                    stage("t7mp/profile.lua", true);
                    LuaLog::Write("[LUA] XP style saved: " + style);
                });
            return true;
        }
        if (s.rfind("t7mp_unlockall ", 0) == 0)
        {
            bool enabled = s.substr(15) == "1";
            NativeProgression::SetUnlocks(enabled);
            enqueue(
                [enabled]
                {
                    auto account = read_account();
                    account.unlocked = enabled;
                    save_account(account);
                    write_progress_profile(read_progress());
                    stage("t7mp/profile.lua", true);
                    auto message = std::string("[LUA] UnlockAll ") + (enabled ? "ON" : "OFF") +
                                   " saved; native item checks updated. Reopen Create-a-Class.";
                    LuaLog::Write(message);
                    Mod::QueueLine("^2" + message);
                });
            return true;
        }
        if (s == "t7mp_poll_native_kills")
        {
            if (BuildProfiles::IsAug21())
                NativeProgression::Pump();
            return true;
        }
        if (s == "t7mp_notes_seen")
        {
            if (!notes_seen.exchange(true))
                enqueue(
                    []
                    {
                        write_progress_profile(read_progress());
                        stage("t7mp/profile.lua", false);
                    });
            return true;
        }
        if (s.rfind("t7mp_name ", 0) == 0)
        {
            auto name = s.substr(10);
            if (name.size() >= 2 && name.front() == '"' && name.back() == '"')
                name = name.substr(1, name.size() - 2);
            if (name.empty() || name.size() > 31 ||
                name.find_first_of("\r\n;\x01\x02") != std::string::npos)
            {
                Mod::QueueLine("^1Usage: name <1-31 character name>");
                return true;
            }
            for (unsigned char c : name)
                if (c < 32)
                    return true;
            enqueue(
                [name]
                {
                    auto path = Mod::Root() / L"assets/player/name.txt";
                    f::create_directories(path.parent_path());
                    {
                        std::ofstream out(path);
                        out << name;
                        if (!out)
                            throw std::runtime_error("cannot save player name");
                    }
                    LuaLog::Write("[LUA] Saved player name: " + name);
                    write_progress_profile(read_progress());
                    stage("t7mp/profile.lua", true);
                });
            return true;
        }
        if (s.rfind("t7mp_lobby_state ", 0) == 0)
        {
            LobbyProgress p;
            std::istringstream input(s.substr(17));
            std::string extra;
            if (!(input >> p.triple >> p.remaining >> p.milestone >> p.kills >> p.claims) ||
                (input >> extra) || p.triple > 100000 || p.remaining > 900 || p.milestone > 6 ||
                p.kills > 100000000 || p.claims > 7)
                return true;
            enqueue(
                [p]
                {
                    auto path = Mod::Root() / L"assets/player/lobby-progress.txt";
                    f::create_directories(path.parent_path());
                    auto temp = path;
                    temp += L".tmp";
                    {
                        std::ofstream out(temp);
                        out << p.triple << " " << p.remaining << " " << p.milestone << " "
                            << p.kills << " " << p.claims << "\n";
                        if (!out)
                            throw std::runtime_error("cannot save lobby progression");
                    }
                    if (!MoveFileExW(temp.c_str(), path.c_str(),
                                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                        throw std::runtime_error("cannot publish lobby progression");
                    write_progress_profile(read_progress());
                    stage("t7mp/profile.lua", false);
                });
            return true;
        }
        if (s.rfind("t7mp_primary ",0)==0) {
            std::istringstream input(s.substr(13));
            int slot,id;
            std::string extra;
            if (!(input>>slot>>id) || input>>extra || slot<0 || slot>=classCount || id<0 || id>2) return true;
            enqueue([slot,id] {
                auto xp=read_progress();
                if (!primaryAllowed(id,xp,read_account().unlocked)) return;
                auto path=Mod::Root()/L"assets/player/custom-primaries.ini";
                f::create_directories(path.parent_path());
                if (!WritePrivateProfileStringW(L"primaries",std::to_wstring(slot).c_str(),std::to_wstring(id).c_str(),path.c_str()))
                    throw std::runtime_error("Cannot save class primary");
            });
            return true;
        }
        if (s.rfind("t7mp_account ", 0) == 0)
        {
            std::istringstream input(s.substr(13));
            unsigned tokens = 0, seconds = 0, unlocked = 0;
            std::string extra;
            if (!(input >> tokens >> seconds >> unlocked) || (input >> extra) || tokens > 100000 ||
                seconds > 900 || unlocked > 1)
                return true;
            enqueue(
                [tokens, seconds, unlocked]
                {
                    save_account({tokens, seconds, unlocked == 1});
                    write_progress_profile(read_progress());
                    stage("t7mp/profile.lua", false);
                });
            return true;
        }
        if (s.rfind("t7mp_weaponxp ", 0) == 0)
        {
            std::istringstream input(s.substr(14));
            unsigned item = 0, xp = 0;
            std::string extra;
            if (!(input >> item >> xp) || (input >> extra) || item >= 2048 || xp > 87000)
                return true;
            enqueue(
                [item, xp]
                {
                    auto values = read_weapons();
                    if (!values.count(item) && values.size() >= 512)
                        throw std::runtime_error("weapon profile full");
                    values[item] = xp;
                    auto path = Mod::Root() / L"assets/player/weapon-progression.txt";
                    f::create_directories(path.parent_path());
                    auto temp = path;
                    temp += L".tmp";
                    {
                        std::ofstream out(temp);
                        for (auto [i, x] : values)
                            out << i << " " << x << "\n";
                        if (!out)
                            throw std::runtime_error("cannot save weapon progression");
                    }
                    if (!MoveFileExW(temp.c_str(), path.c_str(),
                                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                        throw std::runtime_error("cannot publish weapon progression");
                    write_progress_profile(read_progress());
                    stage("t7mp/profile.lua", false);
                });
            return true;
        }
        if (s.rfind("t7mp_progress ", 0) == 0)
        {
            std::istringstream input(s.substr(14));
            unsigned xp = 0;
            std::string extra;
            if (!(input >> xp) || (input >> extra) || xp > 885000u)
                return true;
            enqueue(
                [xp]
                {
                    auto path = Mod::Root() / L"assets/player/progression.txt";
                    f::create_directories(path.parent_path());
                    auto temp = path;
                    temp += L".tmp";
                    {
                        std::ofstream out(temp);
                        out << xp << "\n";
                        if (!out)
                            throw std::runtime_error("cannot save progression");
                    }
                    if (!MoveFileExW(temp.c_str(), path.c_str(),
                                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                        throw std::runtime_error("cannot publish progression");
                    write_progress_profile(xp);
                    stage("t7mp/profile.lua", false);
                });
            return true;
        }
        constexpr const char prefix[] = "t7mp_lualog ";
        if (s.rfind(prefix, 0) != 0)
            return false;
        auto message = s.substr(sizeof(prefix) - 1);
        for (auto &c : message)
            if (c == '\r' || c == '\n')
                c = ' ';
        LuaLog::Write("[LUA] " + message);
        Mod::QueueLine("^5[LUA] ^7" + message);
        return true;
    }

    void Pump()
    {
        if (BuildProfiles::IsAug21())
            NativeProgression::Pump();
        const bool raw = raw_export_requested.exchange(false);
        if (!raw && !enumerate_requested.exchange(false))
            return;
        if (patches::verify(patches::signatures::DB_EnumXAssets))
        {
            using Enum =
                void(__fastcall *)(int, void(__fastcall *)(RawFile *, void *), void *, bool);
            patches::as<Enum>(patches::DB_EnumXAssets)(
                0x2e, capture_loaded, raw ? reinterpret_cast<void *>(1) : nullptr, false);
        }
        else
            Mod::QueueLine("^1Lua asset enumeration signature mismatch; exporting cached loader "
                           "captures only.");
        if (!raw)
        {
            Mod::QueueLine("^2Loaded Lua rawfiles captured; dump/decompile jobs are running.");
            return;
        }
        std::map<std::string, std::string> snapshot;
        {
            std::lock_guard lock(state_mutex);
            snapshot = originals;
        }
        auto task = [snapshot = std::move(snapshot)]
        {
            try
            {
                auto base = Mod::Root() / L"lua-dump";
                f::create_directories(base);
                auto manifest = base / L"raw-export-manifest.txt";
                std::ofstream list(manifest, std::ios::trunc);
                size_t count = 0;
                for (const auto &[name, bytes] : snapshot)
                {
                    auto path = base / f::path(name);
                    path.replace_extension(L".luac");
                    f::create_directories(path.parent_path());
                    std::ofstream out(path, std::ios::binary | std::ios::trunc);
                    out.write(bytes.data(), bytes.size());
                    out.close();
                    if (!out)
                        throw std::runtime_error("cannot write raw Lua file: " + name);
                    list << name << "\t" << bytes.size() << "\n";
                    ++count;
                }
                list << "COMPLETE\t" << count << "\n";
                list.close();
                if (!list)
                    throw std::runtime_error("cannot write raw Lua manifest");
                raw_export_count = count;
                auto message = "[LUA] Raw Lua export complete: " + std::to_string(count) +
                               " files. You can ZIP lua-dump now.";
                LuaLog::Write(message);
                Mod::QueueLine("^2" + message);
            }
            catch (const std::exception &e)
            {
                LuaLog::Write(std::string("[LUA] Raw Lua export FAILED: ") + e.what());
                Mod::QueueLine(std::string("^1Raw Lua export FAILED: ") + e.what());
            }
            raw_export_busy = false;
        };
        {
            std::lock_guard lock(jobs_mutex);
            jobs.push_front(std::move(task));
        }
        jobs_ready.notify_one();
    }

    void Install()
    {
        if (installed || !patches::verify(patches::signatures::Lua_FindRawFile))
            return;
        LuaLog::Initialize(Mod::Root() / L"assets/console/lua-runtime.log");
        if (BuildProfiles::IsAug21())
            NativeProgression::Install();
        installed = find_hook.create(patches::Lua_FindRawFile, reinterpret_cast<void *>(lookup));
        if (installed && patches::verify(patches::signatures::Lua_ReportError))
            error_installed =
                error_hook.create(patches::Lua_ReportError, reinterpret_cast<void *>(report_error));
        if (installed && patches::verify(patches::signatures::Lua_ExecFile))
            exec_installed =
                exec_hook.create(patches::Lua_ExecFile, reinterpret_cast<void *>(execute_file));
        LuaLog::Write(error_installed ? "[LUA] Native Lua error capture installed"
                                      : "[LUA] WARNING: native Lua error capture unavailable");
        LuaLog::Write(exec_installed ? "[LUA] Native file execution/menu autorun hook installed"
                                     : "[LUA] File execution hook unavailable; autorun will use "
                                       "queued file commands only");
        if (installed)
        {
            enqueue(prepare_autorun);
        }
        if (installed)
            std::thread(
                []
                {
                    for (;;)
                    {
                        std::function<void()> job;
                        {
                            std::unique_lock lock(jobs_mutex);
                            jobs_ready.wait(lock, [] { return !jobs.empty(); });
                            job = std::move(jobs.front());
                            jobs.pop_front();
                        }
                        try
                        {
                            job();
                        }
                        catch (const std::exception &e)
                        {
                            Mod::QueueLine(std::string("^1Lua task failed: ") + e.what());
                        }
                    }
                })
                .detach();
    }

    bool Installed()
    {
        return installed.load();
    }

    void Refresh(const std::string &args)
    {
        if (args == "off")
        {
            refresh_enabled = false;
            Console::Print("^8Lua file watching disabled.");
            return;
        }
        if (!args.empty() && args != "on" && args != "force")
        {
            Console::Print("^1Usage: luarefresh [on|off|force]");
            return;
        }
        if (!Installed() || !exec_installed)
        {
            Console::Print("^1Lua refresh needs the native Lua loader and execution hook.");
            return;
        }
        refresh_enabled = true;
        refresh_next = GetTickCount64() + 1000;
        request_refresh(args == "force");
        Console::Print("^2Lua refresh queued; watching loaded source files every second. Use "
                       "luarefresh off to stop.");
    }

    void PollRefresh()
    {
        if (!refresh_enabled || !Installed())
            return;
        const auto now = GetTickCount64();
        if (now < refresh_next.load())
            return;
        refresh_next = now + 1000;
        request_refresh(false);
    }

    void Load(const std::string &args)
    {
        std::istringstream in(args);
        std::string n, extra;
        in >> std::quoted(n);
        in >> extra;
        if (n.empty() || !extra.empty() || !valid(normalize(n)))
        {
            Console::Print("^1Usage: luaload mp/frontend/mplobby[.lua]");
            return;
        }
        if (!Installed())
        {
            Console::Print("^1Lua loader hook unavailable; run lua_status.");
            return;
        }
        n = normalize(n);
        Console::Print("^8Compiling Lua in the background...");
        enqueue([n] { stage(n, true); });
    }

    void Dump(const std::string &args)
    {
        if (args == "raw")
        {
            if (!Installed())
            {
                Console::Print("^1Lua loader hook unavailable.");
                return;
            }
            if (raw_export_busy.exchange(true))
            {
                Console::Print("^8Raw Lua export is already pending/running. Use lua_status.");
                return;
            }
            dumping = false;
            raw_export_count = 0;
            raw_export_requested = true;
            Dvar::Execute("echo T7MP-MOD_RAW_LUA_CAPTURE");
            Console::Print("^8Raw Lua export queued. Wait for [LUA] Raw Lua export complete before "
                           "archiving lua-dump.");
            return;
        }
        if (!Installed())
        {
            Console::Print("^1Lua loader hook unavailable.");
            return;
        }
        if (args == "off")
        {
            dumping = false;
            Console::Print("^8Automatic Lua dumping disabled.");
            return;
        }
        auto name = args.empty() ? std::string{} : normalize(args);
        if (!name.empty() && !valid(name))
        {
            Console::Print("^1Usage: luadump [mp/frontend/mplobby.lua | off]");
            return;
        }
        {
            std::lock_guard lock(state_mutex);
            dump_filter = name;
        }
        dumping = true;
        enumerate_requested = true;
        Dvar::Execute("echo T7MP-MOD_LUA_CAPTURE");
        size_t count = 0;
        {
            std::lock_guard lock(state_mutex);
            for (auto &[n, b] : originals)
                if (name.empty() || name == n)
                {
                    enqueue([n, b] { dump_asset(n, b); });
                    ++count;
                }
        }
        Console::Printf("^8Queued %zu captured Lua asset(s). Future Lua file loads will also be "
                        "dumped. Visit/reopen the menu you want.",
                        count);
    }

    void Status()
    {
        Console::Printf("^7Lua file watching: %s", refresh_enabled ? "^2on" : "off");
        Console::Printf("^7Raw export: %s | last completed file count: %zu",
                        raw_export_busy ? "pending/running" : "idle", raw_export_count.load());
        Console::Printf("^7Lua error capture: %s",
                        error_installed ? "^2installed" : "^1unavailable");
        Console::Printf("^7Lua execution hook: %s | file log: %s",
                        exec_installed ? "^2installed" : "^1unavailable",
                        (Mod::Root() / L"assets/console/lua-runtime.log").u8string().c_str());
        std::lock_guard lock(state_mutex);
        Console::Printf("^7Lua file hook: %s | original assets captured: %zu | replacements: %zu | "
                        "automatic dump: %s",
                        Installed() ? "^2installed" : "^1unavailable", originals.size(),
                        overrides.size(), dumping ? "on" : "off");
    }

    void ExecuteSource(const std::string &source, const std::string &tag)
    {
        if (!Installed())
        {
            Console::Print("^1Lua loader unavailable.");
            return;
        }
        auto n = normalize("t7mp/" + tag);
        if (!valid(n))
            return;
        {
            std::lock_guard lock(state_mutex);
            generated_sources.insert(n);
        }
        enqueue(
            [n, source]
            {
                auto path = Mod::Root() / L"lua" / f::path(n);
                f::create_directories(path.parent_path());
                {
                    std::ofstream out(path, std::ios::binary);
                    out << source;
                }
                stage(n, true);
            });
    }
} // namespace LuaRuntime
