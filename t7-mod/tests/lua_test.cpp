#include "../lua_runtime.cpp"
#include <cassert>
#include <cstdio>

namespace Camo
{
    bool HandleCommand(const std::string &)
    {
        return false;
    }
} // namespace Camo

namespace test
{
    int error_calls = 0;

    void __fastcall error(const char *, void *)
    {
        ++error_calls;
    }

    std::filesystem::path root;
    std::vector<std::string> messages;
    std::string queued;
    std::vector<std::string> command_history;
    RawFile raw{};

    void __fastcall enumerate(int type, void(__fastcall *cb)(RawFile *, void *), void *user,
                              bool overridden)
    {
        assert(type == 0x2e && !overridden);
        cb(&raw, user);
    }

    std::vector<std::string> executed;

    bool __fastcall exec(void *, const char *name)
    {
        executed.push_back(name);
        return std::string(name).find("fail") == std::string::npos;
    }

    RawFile *__fastcall original(const char *)
    {
        return &raw;
    }
} // namespace test

namespace patches
{
    const uintptr_t Lua_ReportError = reinterpret_cast<uintptr_t>(test::error);
    const uintptr_t Lua_ExecFile = reinterpret_cast<uintptr_t>(test::exec);
    const uintptr_t DB_EnumXAssets = reinterpret_cast<uintptr_t>(test::enumerate);
    const uintptr_t Lua_FindRawFile = reinterpret_cast<uintptr_t>(test::original);

    namespace signatures
    {
        const signature Lua_ReportError{}, Lua_ExecFile{}, DB_EnumXAssets{}, Lua_FindRawFile{};
    }

    bool verify(const signature &) noexcept
    {
        return true;
    }
} // namespace patches

namespace Mod
{
    std::filesystem::path Root()
    {
        return test::root;
    }

    void QueueLine(const std::string &s)
    {
        test::messages.push_back(s);
    }
} // namespace Mod

namespace Console
{
    void Print(const std::string &s)
    {
        test::messages.push_back(s);
    }

    void Printf(const char *, ...)
    {
    }
} // namespace Console

namespace Dvar
{
    bool Execute(const char *s)
    {
        test::queued = s;
        test::command_history.emplace_back(s);
        return true;
    }
} // namespace Dvar

int main(int argc, char **argv)
{
    assert(argc == 2);
    test::root = std::filesystem::path(argv[1]);
    LuaLog::Initialize(test::root / "assets/console/lua-runtime.log", false);
    assert(normalize(".t7mp-mod/lua/mp/frontend/mplobby") == "mp/frontend/mplobby.lua");
    assert(!valid(normalize("../bad")));
    assert(!valid(normalize("C:/bad")));
    assert(!valid(normalize("bad;quit")));
    auto path = test::root / "lua/mp/frontend/mplobby.lua";
    f::create_directories(path.parent_path());
    {
        std::ofstream o(path);
        o << "local menu = {}\nmenu.title = 'T7MP-MOD'\nreturn menu\n";
    }
    stage("mp/frontend/mplobby.lua", true);
    assert(test::queued == "execlua \"lua/mp/frontend/mplobby.lua\"");
    auto a = lookup("lua/mp/frontend/mplobby.lua");
    assert(a && bytecode(std::string(a->data, a->size)));
    auto previous = a;
    {
        std::ofstream o(path);
        o << "local = broken";
    }
    stage("mp/frontend/mplobby.lua", false);
    assert(lookup("lua/mp/frontend/mplobby.lua") == previous);
    std::string bytes(previous->data, previous->size);
    f::remove(test::root / "lua/mp/frontend/roundtrip.lua");
    dump_asset("mp/frontend/roundtrip.lua", bytes);
    assert(f::exists(test::root / "lua/mp/frontend/roundtrip.lua"));
    stage("mp/frontend/roundtrip.lua", false);
    assert(overrides.count("mp/frontend/roundtrip.lua"));
    auto edited = test::root / "lua/mp/frontend/roundtrip.lua";
    {
        std::ofstream o(edited);
        o << "-- preserve edits";
    }
    dump_asset("mp/frontend/roundtrip.lua", bytes);
    assert(read_file(edited) == "-- preserve edits");
    assert(find_hook.create(patches::Lua_FindRawFile, reinterpret_cast<void *>(lookup)));
    test::raw = {"lua/test.lua", static_cast<int>(bytes.size()), 0, bytes.data()};
    auto found = lookup("lua/test.lua");
    assert(found == &test::raw && originals.count("test.lua"));
    test::raw.name = "lua/mp/frontend/enumerated.lua";
    enumerate_requested = true;
    LuaRuntime::Pump();
    assert(originals.count("mp/frontend/enumerated.lua"));
    assert(exec_hook.create(patches::Lua_ExecFile, reinterpret_cast<void *>(execute_file)));
    assert(execute_file(reinterpret_cast<void *>(1), "lua/mp/frontend/roundtrip.lua"));
    autorun_files = {"mp/frontend/roundtrip.lua"};
    test::executed.clear();
    assert(execute_file(reinterpret_cast<void *>(1), "ui/bootstrap.lua"));
    assert(test::executed.size() == 2 && test::executed[1] == "lua/mp/frontend/roundtrip.lua" &&
           !in_autorun);
    test::executed.clear();
    assert(execute_file(reinterpret_cast<void *>(1), "lua/mp/frontend/roundtrip.lua"));
    assert(test::executed.size() == 1);
    test::executed.clear();
    assert(!execute_file(reinterpret_cast<void *>(1), "lua/fail.lua"));
    assert(test::executed.size() == 1);
    exec_hook.clear();
    assert(LuaRuntime::HandleCommand("t7mp_lualog Menu loaded: Lobby"));
    assert(!LuaRuntime::HandleCommand("quit"));
    auto log = read_file(test::root / "assets/console/lua-runtime.log");
    assert(log.find("[LUA] Loaded Lua File: ") != std::string::npos &&
           log.find("[LUA] Executed Lua File: ") != std::string::npos &&
           log.find("[LUA] Menu loaded: Lobby") != std::string::npos);
    assert(!run(test::root / "missing.exe", {}, test::root / "assets/console/missing-tool.log"));
    assert(read_file(test::root / "assets/console/missing-tool.log").find("Windows error 2") !=
           std::string::npos);
    alignas(8) unsigned char state[0x80]{}, value[16]{}, text[128]{};
    const char *detail = "t7mp/test.lua: simulated native VM error";
    memcpy(text + 0x14, detail, strlen(detail) + 1);
    uintptr_t top = reinterpret_cast<uintptr_t>(value) + 16,
              bottom = reinterpret_cast<uintptr_t>(value), str = reinterpret_cast<uintptr_t>(text);
    memcpy(state + 0x48, &top, 8);
    memcpy(state + 0x50, &bottom, 8);
    unsigned tag = 4;
    memcpy(value, &tag, 4);
    memcpy(value + 8, &str, 8);
    assert(vm_error_text(state) == detail);
    auto oldtop = top;
    assert(error_hook.create(patches::Lua_ReportError, reinterpret_cast<void *>(report_error)));
    report_error("execution", state);
    assert(test::error_calls == 1);
    memcpy(&top, state + 0x48, 8);
    assert(top == oldtop);
    error_hook.clear();
    assert(read_file(test::root / "assets/console/lua-runtime.log").find(detail) !=
           std::string::npos);
    tag = 3;
    memcpy(value, &tag, 4);
    assert(vm_error_text(state).empty());
    jobs.clear();
    assert(LuaRuntime::HandleCommand("t7mp_progress 600"));
    assert(jobs.size() == 1);
    auto save = std::move(jobs.front());
    jobs.pop_front();
    save();
    assert(read_progress() == 600);
    assert(read_file(test::root / "lua/t7mp/profile.lua").find("savedXP = 600") !=
           std::string::npos);
    assert(overrides.count("t7mp/profile.lua"));
    assert(LuaRuntime::HandleCommand("t7mp_progress -1"));
    assert(jobs.empty());
    assert(LuaRuntime::HandleCommand("t7mp_progress 100 extra"));
    assert(jobs.empty());
    jobs.clear();
    assert(LuaRuntime::HandleCommand("t7mp_xpstyle ghosts"));
    {
        auto styleSave = std::move(jobs.front());
        jobs.pop_front();
        styleSave();
    }
    assert(read_file(test::root / "assets/player/xp-style.txt") == "ghosts");
    assert(read_file(test::root / "lua/t7mp/profile.lua").find("xpStyle = \"ghosts\"") !=
           std::string::npos);
    assert(LuaRuntime::HandleCommand("t7mp_xpstyle invalid"));
    assert(jobs.empty());
    jobs.clear();
    assert(LuaRuntime::HandleCommand("t7mp_unlockall 1"));
    {
        auto job = std::move(jobs.front());
        jobs.pop_front();
        job();
    }
    assert(read_account().unlocked);
    assert(read_file(test::root / "lua/t7mp/profile.lua").find("account.unlocked = true") !=
           std::string::npos);
    assert(LuaRuntime::HandleCommand("t7mp_unlockall 0"));
    {
        auto job = std::move(jobs.front());
        jobs.pop_front();
        job();
    }
    assert(!read_account().unlocked);
    save_account({2, 900, false});
    assert(read_account().tokens == 2 && read_account().seconds == 900 && !read_account().unlocked);
    assert(LuaRuntime::HandleCommand("t7mp_account 1 899 1"));
    {
        auto accountSave = std::move(jobs.front());
        jobs.pop_front();
        accountSave();
    }
    assert(read_account().tokens == 1 && read_account().seconds == 899 && read_account().unlocked);
    assert(LuaRuntime::HandleCommand("t7mp_account 1 901 1"));
    assert(jobs.empty());
    assert(LuaRuntime::HandleCommand("t7mp_lobby_state 2 900 3 125 5"));
    assert(jobs.size() == 1);
    {
        auto job = std::move(jobs.front());
        jobs.pop_front();
        job();
    }
    auto lobby = read_lobby_progress();
    assert(lobby.triple == 2 && lobby.remaining == 900 && lobby.milestone == 3 &&
           lobby.kills == 125 && lobby.claims == 5);
    assert(read_file(test::root / "lua/t7mp/profile.lua")
               .find("savedLobbyProgress = {triple=2,remaining=900") != std::string::npos);
    for (auto command : {"t7mp_lobby_state 2 901 3 125 5", "t7mp_lobby_state -1 0 0 0 0",
                         "t7mp_lobby_state 2 0 6 0 0", "t7mp_lobby_state 2 0 0 0 8",
                         "t7mp_lobby_state 2 0 0 0 0 extra", "t7mp_lobby_state 2 0"})
        assert(LuaRuntime::HandleCommand(command) && jobs.empty());
    assert(LuaRuntime::HandleCommand("t7mp_name Test Player"));
    {
        auto nameSave = std::move(jobs.front());
        jobs.pop_front();
        nameSave();
    }
    assert(read_file(test::root / "assets/player/name.txt") == "Test Player");
    assert(read_file(test::root / "lua/t7mp/profile.lua").find("Test Player") != std::string::npos);
    jobs.clear();
    assert(LuaRuntime::HandleCommand("t7mp_weaponxp 20 200"));
    assert(jobs.size() == 1);
    auto weaponSave = std::move(jobs.front());
    jobs.pop_front();
    weaponSave();
    assert(read_weapons()[20] == 200);
    assert(read_file(test::root / "lua/t7mp/profile.lua").find("[20]=200") != std::string::npos);
    assert(LuaRuntime::HandleCommand("t7mp_weaponxp 2048 200"));
    assert(jobs.empty());
    assert(LuaRuntime::HandleCommand("t7mp_weaponxp 20 87001"));
    assert(jobs.empty());
    jobs.clear();
    originals["ui/uieditor/widgets/notifications/test.lua"] = "raw-hud-test";
    installed = true;
    LuaRuntime::Dump("raw");
    assert(raw_export_busy && raw_export_requested);
    LuaRuntime::Dump("raw");
    LuaRuntime::Pump();
    assert(jobs.size() == 1);
    auto rawjob = std::move(jobs.front());
    jobs.pop_front();
    rawjob();
    assert(!raw_export_busy && raw_export_count == originals.size());
    assert(read_file(test::root / "lua-dump/ui/uieditor/widgets/notifications/test.luac") ==
           "raw-hud-test");
    assert(read_file(test::root / "lua-dump/raw-export-manifest.txt").find("COMPLETE") !=
           std::string::npos);
    // Changed-source reload runs off the render thread, preserves bad-compile rollback,
    // ignores generated callbacks and coalesces repeated frame polls.
    jobs.clear();
    source_signatures.clear();
    refresh_attempts.clear();
    const std::string watched = "t7mp/leveling.lua";
    auto watchedPath = test::root / "lua" / watched;
    {
        std::ofstream out(watchedPath);
        out << "return 1\n";
    }
    assert(stage(watched, false));
    auto previousAsset = overrides[watched];
    exec_installed = true;
    LuaRuntime::Refresh("");
    assert(refresh_enabled && refresh_busy && jobs.size() == 1);
    auto runNext = []
    {
        auto job = std::move(jobs.front());
        jobs.pop_front();
        job();
    };
    runNext();
    assert(!refresh_busy && overrides[watched] == previousAsset && jobs.empty());
    {
        std::ofstream out(watchedPath);
        out << "return 2\n";
    }
    test::command_history.clear();
    refresh_next = 0;
    LuaRuntime::PollRefresh();
    LuaRuntime::PollRefresh();
    assert(jobs.size() == 1);
    runNext();
    assert(overrides[watched] != previousAsset && !refresh_busy);
    assert(source_signatures[watched] == source_signature(read_file(watchedPath)));
    assert(test::command_history.size() == 2 &&
           test::command_history[0].find("refresh_prepare") != std::string::npos &&
           test::command_history[1].find(watched) != std::string::npos);
    assert(read_file(test::root / "lua/t7mp/refresh_prepare.lua").find("s.root=nil") !=
           std::string::npos);
    while (!jobs.empty())
        runNext();
    assert(!refreshable("t7mp/profile.lua") && !refreshable("t7mp/online.lua") &&
           !refreshable("t7mp/refresh_prepare.lua") && !refreshable("t7mp/refresh_notify.lua"));
    previousAsset = overrides[watched];
    {
        std::ofstream out(watchedPath);
        out << "this is invalid lua @@@\n";
    }
    scan_refresh(false);
    assert(overrides[watched] == previousAsset && jobs.empty());
    auto messageCount = test::messages.size();
    scan_refresh(false);
    assert(test::messages.size() == messageCount && "Unchanged bad source was retried repeatedly");
    LuaRuntime::Refresh("off");
    refresh_next = 0;
    LuaRuntime::PollRefresh();
    assert(!refresh_enabled && jobs.empty());
    {
        std::ofstream out(watchedPath);
        out << "return 3\n";
    }
    assert(stage(watched, false));
    previousAsset = overrides[watched];
    LuaRuntime::Refresh("force");
    while (!jobs.empty())
        runNext();
    assert(overrides[watched] != previousAsset);
    LuaRuntime::Refresh("off");
    exec_installed = false;
    installed = false;
    find_hook.clear();
    puts("PASS: Lua paths, compile/execute queue, runtime replacement, failed compile rollback, "
         "dump/decompile/recompile, preserved edits, original capture");
}

namespace Bots
{
    Setup ReadSetup()
    {
        return {};
    }
} // namespace Bots

namespace NativeProgression
{
    void PlayGhostSound()
    {
    }

    void SetUnlocks(bool)
    {
    }

    void Install()
    {
    }

    void Pump()
    {
    }

    bool WeaponEvents()
    {
        return false;
    }
} // namespace NativeProgression

namespace Mod
{
    int InstanceNumber()
    {
        return 0;
    }
} // namespace Mod

namespace DiscordPresence
{
    bool HandleCommand(const std::string &)
    {
        return false;
    }
} // namespace DiscordPresence

namespace BuildProfiles
{
    Kind Current() noexcept
    {
        return Kind::Aug21;
    }
} // namespace BuildProfiles
