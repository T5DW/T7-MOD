#include "native_progression.hpp"
#include "lua_runtime.hpp"
#include "bots.hpp"
#include "weapondef.hpp"
#include "patches.hpp"
#include "utils/hook.hpp"
#include "dvar.h"
#include "console.h"
#include <Windows.h>
#include <atomic>
#include <cerrno>
#include <cstddef>
#include <cstdlib>
#include <mutex>
#include <sstream>
#include <string>
#include <cstring>
#include <vector>
#include <algorithm>
#include <fstream>
#include <random>
#include <map>
#include <iomanip>

namespace
{
    using Dispatch = void(__fastcall *)(int, int, const char *, bool);
    using Callback = void (*)();

    struct command_node
    {
        command_node *next;
        const char *name;
        void *completion;
        void *completionFile;
        Callback function;
    };

    static_assert(sizeof(command_node) == 40);
    command_node client_node{}, server_node{};
    utils::hook::detour dispatch_detour, script_tick_detour;
    std::atomic<bool> join_installed = false;

    struct pending_bot
    {
        std::uintptr_t entity, clients;
        int slot, due, stage = 0, retries = 0, team = 0;
    };

    std::vector<pending_bot> pending;
    std::mutex pending_mutex;
    std::atomic<unsigned> spawned = 0, failed = 0;

    struct bot_plan
    {
        bool team = true;
        int first = 0, second = 0;
        unsigned revision = 0;
    };

    bot_plan plan;
    std::mutex plan_mutex;
    std::atomic<unsigned> applied_revision = 0;
    bool plan_server_seen = false;
    int plan_last_time = -1;
    std::uintptr_t plan_clients = 0;

    std::atomic<bool> installed = false, registered = false;
    std::atomic<bool> setup_visible = false;
    std::atomic<unsigned> total_created = 0;
    std::mutex registration_mutex;

    template <class T> T read(std::uintptr_t p)
    {
        T v{};
        utils::hook::read(p, &v, sizeof(v));
        return v;
    }

    bool host_running()
    {
        auto p = read<std::uintptr_t>(patches::ServerRunningDvarPointer);
        if (!p)
            return false;
        return read<int>(patches::ServerState) == 2 && read<int>(p + 20) == 1 &&
               read<unsigned char>(p + 32) != 0 &&
               read<std::uintptr_t>(patches::ServerClientsPointer) != 0;
    }

    int max_clients()
    {
        auto p = read<std::uintptr_t>(patches::MaxClientsDvarPointer);
        auto count = p ? read<int>(p + 32) : 0;
        return count > 0 && count <= 64 ? count : 0;
    }

    bool parse_count(const std::string &args, int &value)
    {
        if (args.empty())
        {
            value = 1;
            return true;
        }
        char *end = nullptr;
        errno = 0;
        long n = strtol(args.c_str(), &end, 10);
        while (end && *end == ' ')
            ++end;
        if (errno || !end || *end || n < 1 || n > 17)
            return false;
        value = static_cast<int>(n);
        return true;
    }

    std::string server_argument(int argument)
    {
        int top = read<int>(patches::ServerCommandArgs);
        if (top < 0 || top >= 8)
            return {};
        int count = read<int>(patches::ServerCommandArgs + 0x64 + top * 4);
        if (argument < 0 || argument >= count || count > 512)
            return {};
        auto argv = read<std::uintptr_t>(patches::ServerCommandArgs + 0x88 + top * 8);
        auto p = read<std::uintptr_t>(argv + argument * 8);
        if (!p)
            return {};
        std::string s;
        for (int i = 0; i < 64; ++i)
        {
            char c;
            if (!utils::hook::read(p + i, &c, 1))
                return {};
            if (!c)
                return s;
            s += c;
        }
        return {};
    }

    void *create_one(bool *fault)
    {
        using Add = void *(__fastcall *)();
        __try
        {
            return patches::as<Add>(patches::SV_AddTestClient)();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            *fault = true;
            return nullptr;
        }
    }

    std::mutex profiles_mutex;
    std::map<int, BotProfiles::Profile> bot_profiles;
    BotProfiles::Config bot_config;
    std::mt19937 bot_random{std::random_device{}()};
    std::uintptr_t roster_clients = 0;
    int roster_time = -1;
    unsigned roster_index = 0;

    void assign_profile(int slot)
    {
        auto clients = read<std::uintptr_t>(patches::ServerClientsPointer);
        int now = read<int>(patches::LevelTime);
        std::lock_guard lock(profiles_mutex);
        if (bot_profiles.empty() || clients != roster_clients || now < roster_time)
        {
            bot_profiles.clear();
            roster_clients = clients;
            roster_index = 0;
            try
            {
                auto path = Mod::Root() / L"bots.json";
                if (!std::filesystem::exists(path))
                {
                    std::filesystem::create_directories(path.parent_path());
                    std::ofstream out(path);
                    out << R"({"names":["Viper","Ghost","Raven","Reaper","Nomad","Spectre","Outrider","Prophet","Battery","Ruin","Seraph","Firebreak","Scout","Hunter","Echo","Blitz","Frost"],"minLevel":1,"maxLevel":55})";
                }
                std::ifstream in(path);
                std::string json((std::istreambuf_iterator<char>(in)), {});
                bot_config = BotProfiles::Parser(json).parse();
            }
            catch (const std::exception &e)
            {
                Mod::QueueLine(std::string("^1Bot roster: ") + e.what() + ". Using default names.");
                bot_config = {{"Viper", "Ghost", "Raven", "Reaper", "Nomad", "Spectre", "Outrider",
                               "Prophet", "Battery", "Ruin", "Seraph", "Firebreak", "Scout",
                               "Hunter", "Echo", "Blitz", "Frost"},
                              1,
                              55};
            }
        }
        roster_time = now;
        auto name = bot_config.names[roster_index % bot_config.names.size()];
        unsigned cycle = roster_index++ / static_cast<unsigned>(bot_config.names.size());
        if (cycle)
        {
            auto suffix = " " + std::to_string(cycle + 1);
            name = name.substr(0, 31 - suffix.size()) + suffix;
        }
        bot_profiles[slot] = {name, std::uniform_int_distribution<int>(
                                        bot_config.minLevel, bot_config.maxLevel)(bot_random)};
    }

    bool menu_response(std::uintptr_t entity, const char *menu, const char *response)
    {
        using Push = void(__fastcall *)(int, const char *);
        using Notify = void(__fastcall *)(void *, unsigned, int);
        __try
        {
            patches::as<Push>(patches::Scr_AddString)(0, response);
            patches::as<Push>(patches::Scr_AddString)(0, menu);
            patches::as<Notify>(patches::G_Notify)(reinterpret_cast<void *>(entity), 0xd2c577ed, 2);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    void process_joins()
    {
        std::lock_guard lock(pending_mutex);
        if (!host_running())
        {
            pending.clear();
            return;
        }
        const int now = read<int>(patches::LevelTime);
        static int last = now;
        if (now < last)
        {
            pending.clear();
            last = now;
            return;
        }
        last = now;
        for (auto it = pending.begin(); it != pending.end();)
        {
            auto &p = *it;
            auto client = p.clients + static_cast<std::uintptr_t>(p.slot) * 0xd69b0;
            if (p.clients != read<std::uintptr_t>(patches::ServerClientsPointer) ||
                read<int>(client) != 5 || read<int>(client + 0xc2ad0) != 1 ||
                read<std::uintptr_t>(client + 0x5308) != p.entity)
            {
                it = pending.erase(it);
                continue;
            }
            if (now < p.due)
            {
                ++it;
                continue;
            }
            auto gc = read<std::uintptr_t>(p.entity + 0x250);
            if (gc && read<int>(gc + 8) == 0 && read<int>(gc + 0x17a40) == 0 && p.stage >= 2)
            {
                ++spawned;
                Mod::QueueLine("^2Bot slot " + std::to_string(p.slot) + " is alive.");
                it = pending.erase(it);
                continue;
            }
            bool ok = true;
            if (p.stage == 0)
            {
                if (p.team == 0)
                {
                    // FFA assigns its free team on connect. Team changes may be disabled;
                    // select a class directly instead of waiting for an ignored team menu.
                    ok = menu_response(p.entity, "ChooseClass_InGame", "class_assault");
                    p.stage = 2;
                    p.due = now + 2500;
                }
                else
                {
                    ok = menu_response(p.entity, "ChangeTeam",
                                       p.team == 1   ? "allies"
                                       : p.team == 2 ? "axis"
                                                     : "autoassign");
                    p.stage = 1;
                    p.due = now + 750;
                }
            }
            else if (p.stage == 1)
            {
                ok = menu_response(p.entity, "ChooseClass_InGame", "class_assault");
                p.stage = 2;
                p.due = now + 2500;
            }
            else if (p.retries++ < 1)
            {
                p.stage = 1;
                p.due = now + 500;
            }
            else
            {
                ++failed;
                Mod::QueueLine("^1Bot slot " + std::to_string(p.slot) +
                               " is still not alive after team/class selection. Check bot_status; "
                               "this gametype may reject the join response.");
                it = pending.erase(it);
                continue;
            }
            if (!ok)
            {
                ++failed;
                Mod::QueueLine(
                    "^1Bot join VM notification failed; stopped this bot's join sequence.");
                it = pending.erase(it);
            }
            else
                ++it;
        }
    }

    int queue_join(void *entity, int team)
    {
        auto entities = read<std::uintptr_t>(patches::EntitiesPointer);
        int stride = read<int>(patches::EntityStride);
        auto address = reinterpret_cast<std::uintptr_t>(entity);
        if (!entities || stride <= 0 || stride >= 65536 || address < entities ||
            (address - entities) % stride)
            return -1;
        auto slot = (address - entities) / stride;
        if (slot >= static_cast<unsigned>(max_clients()))
            return -1;
        assign_profile(static_cast<int>(slot));
        std::lock_guard lock(pending_mutex);
        pending.push_back({address, read<std::uintptr_t>(patches::ServerClientsPointer),
                           static_cast<int>(slot), read<int>(patches::LevelTime) + 750, 0, 0,
                           team});
        return static_cast<int>(slot);
    }

    // The server's session DVAR overrides stale frontend mode selection when known.
    bool server_team_mode(bool fallback)
    {
        int n = read<int>(patches::DvarCount);
        if (n <= 0 || n > 8192)
            return fallback;
        std::vector<unsigned char> snapshot(static_cast<size_t>(n) * 128);
        if (!utils::hook::read(patches::DvarPool, snapshot.data(), snapshot.size()))
            return fallback;
        for (int i = 0; i < n; ++i)
        {
            uint32_t h;
            memcpy(&h, snapshot.data() + i * 128, 4);
            if (h != 0xdbc1decd)
                continue;
            auto p = patches::DvarPool + i * 128;
            int type = read<int>(p + 20);
            if (type == 15)
            {
                p = read<std::uintptr_t>(p + 40);
                type = read<int>(p + 20);
            }
            if (type != 8)
                return fallback;
            auto text = read<std::uintptr_t>(p + 32);
            std::string mode;
            for (int j = 0; j < 32; ++j)
            {
                char c;
                if (!utils::hook::read(text + j, &c, 1))
                    return fallback;
                if (!c)
                    break;
                mode += c;
            }
            if (mode == "tdm")
                return true;
            if (mode == "dm" || mode == "ffa" || mode == "gun" || mode == "oic" || mode == "sas")
                return false;
            return fallback;
        }
        return fallback;
    }

    bool config_command(const char *text)
    {
        if (!text)
            return false;
        std::string command(text);
        while (!command.empty() && std::isspace(static_cast<unsigned char>(command.back())))
            command.pop_back();
        if (command == "t7mp_botsetup")
        {
            if (installed)
                setup_visible = true;
            else
                Mod::QueueLine("^1Bot setup is unavailable for this build.");
            return true;
        }
        if (command == "t7mp_botinfo")
        {
            try
            {
                auto s = Bots::ReadSetup();
                std::ostringstream source;
                source << "if CoD and CoD.T7MPMod then local m=CoD.T7MPMod;m.savedBotSetup={team="
                       << (s.team ? "true" : "false") << ",first=" << s.first
                       << ",second=" << s.second << ",difficulty=" << s.roster.difficulty
                       << ",names={";
                for (auto &name : s.roster.names)
                    source << std::quoted(name) << ",";
                source << "}};if m.quickPlay then m.quickPlay.refreshPreview() end end";
                LuaRuntime::ExecuteSource(source.str(), "bot_setup_snapshot");
            }
            catch (const std::exception &e)
            {
                Mod::QueueLine(std::string("^1Bot settings: ") + e.what());
            }
            return true;
        }
        constexpr const char prefix[] = "t7mp_bots ";
        if (command.rfind(prefix, 0) != 0)
            return false;
        std::istringstream in(command.substr(sizeof(prefix) - 1));
        std::string mode, extra;
        int a = -1, c = -1;
        in >> mode >> a >> c;
        if (!in || in >> extra || (mode != "team" && mode != "ffa") || a < 0 || c < 0 || a > 17 ||
            c > 17 || a + c > 17 || (mode == "ffa" && c != 0) ||
            (mode == "team" && (a > 6 || c > 6)))
        {
            Mod::QueueLine("^1Usage: t7mp_bots team <allies> <axis>, or t7mp_bots ffa <count> 0; "
                           "max 6 per team, FFA 0-17.");
            return true;
        }
        {
            std::lock_guard lock(plan_mutex);
            if (plan.revision == 0 || plan.team != (mode == "team") || plan.first != a ||
                plan.second != c)
            {
                plan.team = mode == "team";
                plan.first = a;
                plan.second = c;
                ++plan.revision;
            }
        }
        Mod::QueueLine("^2Bot setup saved: ^7" + mode + " " + std::to_string(a) +
                       (mode == "team" ? " / " + std::to_string(c) : "") +
                       "^8. Applied by the local server after match start.");
        return true;
    }

    void process_plan()
    {
        if (!host_running())
        {
            {
                std::lock_guard lock(profiles_mutex);
                bot_profiles.clear();
            }
            plan_server_seen = false;
            applied_revision = 0;
            plan_last_time = -1;
            return;
        }
        auto clients = read<std::uintptr_t>(patches::ServerClientsPointer);
        int now = read<int>(patches::LevelTime);
        if (!plan_server_seen || clients != plan_clients || now < plan_last_time)
        {
            {
                std::lock_guard lock(profiles_mutex);
                bot_profiles.clear();
            }
            applied_revision = 0;
            plan_clients = clients;
            plan_server_seen = true;
        }
        plan_last_time = now;
        bot_plan wanted;
        {
            std::lock_guard lock(plan_mutex);
            wanted = plan;
        }
        if (!wanted.revision || wanted.revision == applied_revision || now < 2000)
            return;
        if (!join_installed || !patches::verify(patches::signatures::SV_AddTestClient))
            return;
        bool team = server_team_mode(wanted.team);
        int first = team ? std::min(6, wanted.first) : wanted.first + wanted.second;
        int second = team ? std::min(6, wanted.second) : 0;
        int total = first + second;
        int existing = 0;
        for (int i = 0; i < max_clients(); ++i)
        {
            auto c = clients + static_cast<std::uintptr_t>(i) * 0xd69b0;
            if (read<int>(c) >= 3 && read<int>(c + 0xc2ad0) == 1)
                ++existing;
        }
        int added = 0;
        for (int i = existing; i < total; ++i)
        {
            bool fault = false;
            auto entity = create_one(&fault);
            if (!entity)
            {
                Mod::QueueLine(fault ? "^1Bot setup: engine exception; stopped."
                                     : "^1Bot setup: no free client slot; stopped.");
                break;
            }
            ++total_created;
            ++added;
            int destination = team ? (i < first ? 1 : 2) : 0;
            int slot = queue_join(entity, destination);
            Mod::QueueLine("^2Bot setup created slot " + std::to_string(slot) + "^7 (" +
                           (destination == 1   ? "allies"
                            : destination == 2 ? "axis"
                                               : "FFA") +
                           ").");
        }
        applied_revision = wanted.revision;
        Mod::QueueLine("^7Bot setup applied: " + std::to_string(added) + " added; " +
                       std::to_string(existing) + " already connected; target " +
                       std::to_string(total) + ".");
        if (existing > total)
            Mod::QueueLine(
                "^8Lower bot counts apply to the next match; existing clients were not kicked.");
    }

    void __fastcall script_tick_hook(int instance)
    {
        if (instance == 0)
        {
            process_joins();
            process_plan();
            NativeProgression::ServerPump();
            WeaponDef::ServerFrame(host_running());
        }
        script_tick_detour.original<void(__fastcall *)(int)>()(instance);
    }

    void addbot_server()
    {
        if (!join_installed)
        {
            Mod::QueueLine(
                "^1addbot: spawn/join hook unavailable; no dead test client was created.");
            return;
        }
        if (!host_running())
        {
            Mod::QueueLine("^1addbot: no running local host server. Start a local match first.");
            return;
        }
        if (!patches::verify(patches::signatures::SV_AddTestClient))
        {
            Mod::QueueLine("^1addbot: bot-creator signature mismatch; no engine call made.");
            return;
        }
        int wanted = 1;
        auto arg = server_argument(1);
        if (!parse_count(arg, wanted))
        {
            Mod::QueueLine("^1Usage: addbot [1-17]");
            return;
        }
        if (!max_clients())
        {
            Mod::QueueLine("^1addbot: server client limits are not ready.");
            return;
        }
        int added = 0;
        for (int i = 0; i < wanted; ++i)
        {
            bool fault = false;
            void *entity = create_one(&fault);
            if (!entity)
            {
                Mod::QueueLine(
                    fault ? "^1addbot: the engine raised an exception; stopped adding clients."
                          : "^1addbot: the engine returned no entity. Check free slots and "
                            "local-match readiness.");
                break;
            }
            ++added;
            ++total_created;
            auto entities = read<std::uintptr_t>(patches::EntitiesPointer);
            int stride = read<int>(patches::EntityStride);
            int slot = -1;
            auto address = reinterpret_cast<std::uintptr_t>(entity);
            if (entities && stride > 0 && stride < 65536 && address >= entities &&
                (address - entities) % stride == 0)
            {
                auto candidate = (address - entities) / stride;
                if (candidate < static_cast<unsigned>(max_clients()))
                    slot = static_cast<int>(candidate);
            }
            std::ostringstream line;
            line << "^2addbot: created server test-client entity";
            if (slot >= 0)
                line << " in slot " << slot;
            line << ".^8 Team/class join queued on the server script tick.";
            if (slot >= 0)
                queue_join(entity, server_team_mode(true) ? -1 : 0);
            Mod::QueueLine(line.str());
        }
        Mod::QueueLine("^7addbot result: ^5" + std::to_string(added) + "^7 / " +
                       std::to_string(wanted) + " entity creation(s) succeeded.");
    }

    void register_commands()
    {
        if (registered)
            return;
        std::lock_guard lock(registration_mutex);
        if (registered)
            return;
        if (!patches::verify(patches::signatures::Cmd_AddCommand) ||
            !patches::verify(patches::signatures::Cmd_AddServerCommand))
            return;
        using Register = void(__fastcall *)(const char *, Callback, command_node *);
        patches::as<Register>(patches::Cmd_AddServerCommand)("addbot", addbot_server, &server_node);
        patches::as<Register>(patches::Cmd_AddCommand)(
            "addbot", patches::as<Callback>(patches::Cmd_ServerForwardStub), &client_node);
        if (server_node.function == addbot_server &&
            client_node.function == patches::as<Callback>(patches::Cmd_ServerForwardStub))
        {
            registered = true;
            Mod::QueueLine("^2addbot registered through the beta's client/server command lists.");
        }
        else
            Mod::QueueLine(
                "^1addbot: command name already exists or registration did not complete.");
    }

    void __fastcall dispatch_hook(int localClient, int controller, const char *text, bool buffered)
    {
        if (config_command(text) || LuaRuntime::HandleCommand(text))
            return;
        register_commands();
        LuaRuntime::Pump();
        dispatch_detour.original<Dispatch>()(localClient, controller, text, buffered);
    }
} // namespace

namespace Bots
{
    bool SetupVisible()
    {
        return setup_visible.load();
    }

    void CloseSetup()
    {
        setup_visible = false;
    }

    Setup ReadSetup()
    {
        Setup s;
        s.roster.names = {"Viper",    "Ghost",   "Raven",   "Reaper", "Nomad",  "Spectre",
                          "Outrider", "Prophet", "Battery", "Ruin",   "Seraph", "Firebreak",
                          "Scout",    "Hunter",  "Echo",    "Blitz",  "Frost"};
        auto path = Mod::Root() / L"bots.json";
        if (std::filesystem::exists(path))
        {
            std::ifstream in(path);
            std::string json((std::istreambuf_iterator<char>(in)), {});
            s.roster = BotProfiles::Parser(json).parse();
        }
        int team = 1, first = 0, second = 0;
        std::ifstream in(Mod::Root() / L"assets/player/bot-setup.txt");
        if (in >> team >> first >> second && (team == 0 || team == 1) && first >= 0 &&
            second >= 0 && first + second <= 17 && (team || second == 0))
        {
            s.team = team == 1;
            s.first = team ? std::min(6, first) : first;
            s.second = team ? std::min(6, second) : 0;
        }
        return s;
    }

    bool SaveSetup(const Setup &s, std::string &error)
    {
        try
        {
            if (s.first < 0 || s.second < 0 || s.first + s.second > 17 || (!s.team && s.second) ||
                (s.team && (s.first > 6 || s.second > 6)))
                throw std::runtime_error("Choose up to 6 bots per team; FFA supports 0-17.");
            std::ostringstream json;
            json << "{\n  \"names\": [";
            for (size_t i = 0; i < s.roster.names.size(); ++i)
                json << (i ? ", " : "") << std::quoted(s.roster.names[i]);
            json << "],\n  \"minLevel\": " << s.roster.minLevel
                 << ",\n  \"maxLevel\": " << s.roster.maxLevel
                 << ",\n  \"difficulty\": " << s.roster.difficulty << "\n}\n";
            auto validated = BotProfiles::Parser(json.str()).parse();
            auto publish = [](const std::filesystem::path &path, const std::string &value)
            {
                std::filesystem::create_directories(path.parent_path());
                auto temp = path;
                temp += L".tmp";
                {
                    std::ofstream out(temp);
                    out << value;
                    if (!out)
                        throw std::runtime_error("Cannot save bot settings.");
                }
                if (!MoveFileExW(temp.c_str(), path.c_str(),
                                 MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                    throw std::runtime_error("Cannot publish bot settings (Windows error " +
                                             std::to_string(GetLastError()) + ").");
            };
            publish(Mod::Root() / L"bots.json", json.str());
            publish(Mod::Root() / L"assets/player/bot-setup.txt",
                    std::to_string(s.team ? 1 : 0) + " " + std::to_string(s.first) + " " +
                        std::to_string(s.second) + "\n");
            {
                std::lock_guard lock(profiles_mutex);
                bot_config = validated;
                size_t index = 0;
                for (auto &[slot, profile] : bot_profiles)
                {
                    auto name = validated.names[index % validated.names.size()];
                    auto cycle = index++ / validated.names.size();
                    if (cycle)
                    {
                        auto suffix = " " + std::to_string(cycle + 1);
                        name = name.substr(0, 31 - suffix.size()) + suffix;
                    }
                    profile.name = name;
                }
            }
            error.clear();
            return true;
        }
        catch (const std::exception &e)
        {
            error = e.what();
            return false;
        }
    }

    BotProfiles::Profile Profile(int slot)
    {
        std::lock_guard lock(profiles_mutex);
        auto it = bot_profiles.find(slot);
        return it == bot_profiles.end() ? BotProfiles::Profile{} : it->second;
    }

    std::map<int, BotProfiles::Profile> Profiles()
    {
        std::lock_guard lock(profiles_mutex);
        return bot_profiles;
    }

    void Install()
    {
        if (installed)
            return;
        if (!patches::verify(patches::signatures::Cmd_ExecuteSingleCommand) ||
            !patches::verify(patches::signatures::Cmd_AddCommand) ||
            !patches::verify(patches::signatures::Cmd_AddServerCommand))
            return;
        if (patches::verify(patches::signatures::Scr_RunCurrentThreads) &&
            patches::verify(patches::signatures::Scr_AddString) &&
            patches::verify(patches::signatures::G_Notify))
            join_installed = script_tick_detour.create(patches::Scr_RunCurrentThreads,
                                                       reinterpret_cast<void *>(script_tick_hook));
        installed = dispatch_detour.create(patches::Cmd_ExecuteSingleCommand,
                                           reinterpret_cast<void *>(dispatch_hook));
    }

    bool WeaponMatchActive() { return host_running(); }
    bool ServerTickInstalled() { return join_installed.load(); }

    bool Installed()
    {
        return installed.load();
    }

    void Request(const std::string &args)
    {
        int count;
        if (!parse_count(args, count))
        {
            Console::Print("^1Usage: addbot [1-17]");
            return;
        }
        if (!Installed())
        {
            Console::Print(
                "^1addbot is unavailable: native hook/signature check failed. Run bot_status.");
            return;
        }
        if (!host_running())
        {
            Console::Print("^1Start a local match as host before adding bots.");
            return;
        }
        if (Dvar::Execute(("addbot " + std::to_string(count)).c_str()))
            Console::Print("^8Queued addbot through the native server-command path.");
    }

    void Status()
    {
        {
            std::lock_guard lock(plan_mutex);
            Console::Printf("^7Bot plan: %s | %d / %d | revision %u | applied %u",
                            plan.team ? "team" : "FFA", plan.first, plan.second, plan.revision,
                            applied_revision.load());
        }
        auto clients = read<std::uintptr_t>(patches::ServerClientsPointer);
        if (host_running())
            for (int i = 0; i < max_clients(); ++i)
            {
                auto c = clients + static_cast<std::uintptr_t>(i) * 0xd69b0;
                if (read<int>(c + 0xc2ad0) != 1)
                    continue;
                auto e = read<std::uintptr_t>(c + 0x5308),
                     gc = e ? read<std::uintptr_t>(e + 0x250) : 0;
                Console::Printf("^7Bot slot %d | connection %d | pm_type %d | session state %d", i,
                                read<int>(c), gc ? read<int>(gc + 8) : -1,
                                gc ? read<int>(gc + 0x17a40) : -1);
            }
        Console::Printf("^7Bot join hook: %s | confirmed alive: %u | join failures: %u",
                        join_installed ? "^2installed" : "^1unavailable", spawned.load(),
                        failed.load());
        Console::Printf("^7addbot hook: %s ^7| native command registered: %s",
                        Installed() ? "^2installed" : "^1unavailable",
                        registered ? "^2yes"
                                   : "^8not yet (registration occurs on the next engine command)");
        Console::Printf("^7Local server running: %s ^7| max clients: %d | created this run: %u",
                        host_running() ? "^2yes" : "^1no", max_clients(), total_created.load());
        Console::Printf("^7Native creator VA: ^50x%llX ^7(RVA 0x56CA90; verified SV_AddTestClient, "
                        "SV_AddBot compatibility alias)",
                        static_cast<unsigned long long>(patches::SV_AddTestClient));
    }
} // namespace Bots
