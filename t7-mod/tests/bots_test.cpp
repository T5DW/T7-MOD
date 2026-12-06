#include "../bots.cpp"
namespace WeaponDef { void ServerFrame(bool) {} }
#include <cassert>
#include <cstring>
#include <cstdio>
#include <vector>

namespace test
{
    alignas(8) unsigned char running[128]{}, limit[128]{}, args[512]{}, entities[0x4f0 * 18]{},
        clients[0xd69b0 * 18]{}, gclients[0x17f70 * 18]{};
    uintptr_t runningPtr = reinterpret_cast<uintptr_t>(running),
              limitPtr = reinterpret_cast<uintptr_t>(limit),
              clientsPtr = reinterpret_cast<uintptr_t>(clients),
              entitiesPtr = reinterpret_cast<uintptr_t>(entities);
    unsigned char mode_dvar[128]{}, mode_child[128]{};
    int dvar_count = 1;
    const char *mode_text = "tdm";
    int stride = 0x4f0, state = 2, time = 0;
    std::vector<std::string> pushed, notifications;

    void push(int, const char *s)
    {
        pushed.push_back(s);
    }

    void notify(void *, unsigned h, int n)
    {
        assert(h == 0xd2c577ed && n == 2);
        notifications.push_back(pushed[pushed.size() - 1] + ":" + pushed[pushed.size() - 2]);
    }

    const char *argv[2] = {"addbot", "2"};
    int calls = 0, capacity = 2;
    bool signaturesOK = true;
    std::string queued;
    std::vector<std::string> messages;

    void client_register(const char *name, Callback fn, command_node *node)
    {
        node->name = name;
        node->function = fn;
    }

    void server_register(const char *name, Callback fn, command_node *node)
    {
        node->name = name;
        node->function = fn;
    }

    void forward()
    {
    }

    void *create()
    {
        if (calls >= capacity)
            return nullptr;
        auto e = entities + 0x4f0 * calls;
        auto c = clients + 0xd69b0 * calls;
        auto g = gclients + 0x17f70 * calls;
        int five = 5, one = 1;
        memcpy(c, &five, 4);
        memcpy(c + 0xc2ad0, &one, 4);
        uintptr_t ep = reinterpret_cast<uintptr_t>(e), gp = reinterpret_cast<uintptr_t>(g);
        memcpy(c + 0x5308, &ep, 8);
        memcpy(e + 0x250, &gp, 8);
        memcpy(g + 8, &five, 4);
        ++calls;
        return e;
    }

    void setup()
    {
        int type = 1;
        memcpy(running + 20, &type, 4);
        running[32] = 1;
        type = 6;
        memcpy(limit + 20, &type, 4);
        int max = 18;
        memcpy(limit + 32, &max, 4);
        int top = 0, argc = 2;
        memcpy(args, &top, 4);
        memcpy(args + 0x64, &argc, 4);
        auto p = reinterpret_cast<uintptr_t>(argv);
        memcpy(args + 0x88, &p, 8);
    }
} // namespace test

namespace patches
{
    const uintptr_t DvarPool = reinterpret_cast<uintptr_t>(test::mode_dvar),
                    DvarCount = reinterpret_cast<uintptr_t>(&test::dvar_count);
    const uintptr_t Scr_RunCurrentThreads = 1,
                    Scr_AddString = reinterpret_cast<uintptr_t>(test::push),
                    G_Notify = reinterpret_cast<uintptr_t>(test::notify),
                    LevelTime = reinterpret_cast<uintptr_t>(&test::time);
    const uintptr_t ServerRunningDvarPointer = reinterpret_cast<uintptr_t>(&test::runningPtr),
                    MaxClientsDvarPointer = reinterpret_cast<uintptr_t>(&test::limitPtr),
                    ServerClientsPointer = reinterpret_cast<uintptr_t>(&test::clientsPtr),
                    ServerState = reinterpret_cast<uintptr_t>(&test::state),
                    ServerCommandArgs = reinterpret_cast<uintptr_t>(test::args),
                    EntitiesPointer = reinterpret_cast<uintptr_t>(&test::entitiesPtr),
                    EntityStride = reinterpret_cast<uintptr_t>(&test::stride),
                    SV_AddTestClient = reinterpret_cast<uintptr_t>(test::create),
                    Cmd_AddCommand = reinterpret_cast<uintptr_t>(test::client_register),
                    Cmd_AddServerCommand = reinterpret_cast<uintptr_t>(test::server_register),
                    Cmd_ServerForwardStub = reinterpret_cast<uintptr_t>(test::forward),
                    Cmd_ExecuteSingleCommand = 1;

    namespace signatures
    {
        const signature SV_AddTestClient{}, Cmd_AddCommand{}, Cmd_AddServerCommand{},
            Cmd_ExecuteSingleCommand{};
    }

    bool verify(const signature &) noexcept
    {
        return test::signaturesOK;
    }
} // namespace patches

namespace LuaRuntime
{
    void ExecuteSource(const std::string &, const std::string &)
    {
    }

    void Pump()
    {
    }

    bool HandleCommand(const char *)
    {
        return false;
    }
} // namespace LuaRuntime

namespace Dvar
{
    bool Execute(const char *s)
    {
        test::queued = s;
        return true;
    }
} // namespace Dvar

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

namespace Mod
{
    std::filesystem::path Root()
    {
        return std::filesystem::current_path() / "bot-settings-test-fixture";
    }

    void QueueLine(const std::string &s)
    {
        test::messages.push_back(s);
    }
} // namespace Mod

int main()
{
    auto tick = []()
    {
        process_joins();
        process_plan();
    };
    test::setup();
    register_commands();
    assert(registered && client_node.function == test::forward &&
           server_node.function == addbot_server);
    installed = true;
    join_installed = true;
    Bots::Request("2");
    assert(test::queued == "addbot 2" && test::calls == 0);
    server_node.function();
    assert(test::calls == 2 && total_created == 2);
    test::time = 750;
    process_joins();
    assert(test::notifications.size() == 2 && test::notifications[0] == "ChangeTeam:autoassign");
    test::time = 1500;
    process_joins();
    assert(test::notifications.size() == 4 &&
           test::notifications[2] == "ChooseClass_InGame:class_assault");
    int normal = 0;
    memcpy(test::gclients + 8, &normal, 4);
    memcpy(test::gclients + 0x17f70 + 8, &normal, 4);
    test::time = 4000;
    process_joins();
    assert(pending.empty() && spawned == 2);
    test::notifications.clear();
    test::pushed.clear();
    test::state = 0;
    server_node.function();
    assert(test::calls == 2);
    test::state = 2;
    test::signaturesOK = false;
    server_node.function();
    assert(test::calls == 2);
    test::signaturesOK = true;
    test::queued.clear();
    Bots::Request("2 garbage");
    assert(test::queued.empty());
    Bots::Request("18");
    assert(test::queued.empty());
    test::argv[1] = "3";
    test::calls = 0;
    server_node.function();
    assert(test::calls == 2);
    menu_response(reinterpret_cast<uintptr_t>(test::entities), "ChangeTeam", "autoassign");
    menu_response(reinterpret_cast<uintptr_t>(test::entities), "ChooseClass_InGame",
                  "class_assault");
    assert(test::notifications[0] == "ChangeTeam:autoassign" &&
           test::notifications[1] == "ChooseClass_InGame:class_assault");
    pending.clear();
    memset(test::clients, 0, sizeof(test::clients));
    test::calls = 0;
    test::capacity = 8;
    test::time = 0;
    test::notifications.clear();
    test::pushed.clear();
    assert(config_command("t7mp_bots team 2 1"));
    auto revision = plan.revision;
    assert(config_command("t7mp_bots team 2 1") && plan.revision == revision);
    tick();
    assert(test::calls == 0);
    test::time = 2000;
    tick();
    assert(test::calls == 3 && pending.size() == 3 && pending[0].team == 1 &&
           pending[1].team == 1 && pending[2].team == 2);
    tick();
    assert(test::calls == 3);
    test::time = 2750;
    process_joins();
    assert(std::find(test::notifications.begin(), test::notifications.end(), "ChangeTeam:allies") !=
               test::notifications.end() &&
           std::find(test::notifications.begin(), test::notifications.end(), "ChangeTeam:axis") !=
               test::notifications.end());
    pending.clear();
    memset(test::clients, 0, sizeof(test::clients));
    test::calls = 0;
    test::state = 0;
    tick();
    test::state = 2;
    assert(config_command("t7mp_bots ffa 4 0"));
    test::time = 2000;
    tick();
    assert(test::calls == 4);
    for (auto &bot : pending)
        assert(bot.team == 0);
    auto current = plan.revision;
    config_command("t7mp_bots ffa 4 1");
    config_command("t7mp_bots team 17 17");
    config_command("t7mp_bots team -1 2");
    config_command("t7mp_bots team 7 0");
    config_command("t7mp_bots team 0 7");
    assert(plan.revision == current);
    // A live FFA server ignores a stale frontend Axis count.
    pending.clear();
    memset(test::clients, 0, sizeof(test::clients));
    test::calls = 0;
    test::state = 0;
    tick();
    test::state = 2;
    unsigned hash = 0xdbc1decd;
    memcpy(test::mode_dvar, &hash, 4);
    int session = 15, stringtype = 8;
    memcpy(test::mode_dvar + 20, &session, 4);
    auto child = reinterpret_cast<uintptr_t>(test::mode_child);
    memcpy(test::mode_dvar + 40, &child, 8);
    memcpy(test::mode_child + 20, &stringtype, 4);
    test::mode_text = "dm";
    auto modeptr = reinterpret_cast<uintptr_t>(test::mode_text);
    memcpy(test::mode_child + 32, &modeptr, 8);
    assert(config_command("t7mp_bots team 2 3"));
    tick();
    assert(test::calls == 5);
    for (auto &bot : pending)
        assert(bot.team == 0);

    // A stalled bot may retry class selection, but must never change team twice.
    pending.clear();
    test::notifications.clear();
    test::time = 5000;
    int dead = 5;
    memcpy(test::gclients + 8, &dead, 4);
    assert(queue_join(test::entities, 1) == 0);
    test::time = 5750;
    process_joins();
    test::time = 6500;
    process_joins();
    test::time = 9000;
    process_joins();
    test::time = 9500;
    process_joins();
    assert(std::count(test::notifications.begin(), test::notifications.end(),
                      "ChangeTeam:allies") == 1);
    assert(std::count(test::notifications.begin(), test::notifications.end(),
                      "ChooseClass_InGame:class_assault") == 2);
    // If a slot becomes human, remove the pending bot without sending any menu response.
    pending.clear();
    test::notifications.clear();
    assert(queue_join(test::entities, 1) == 0);
    int human = 0;
    memcpy(test::clients + 0xc2ad0, &human, 4);
    test::time = 11000;
    process_joins();
    assert(pending.empty() && test::notifications.empty());
    auto profile = Bots::Profile(0);
    assert(!profile.name.empty() && profile.level >= 1 && profile.level <= 55);
    auto valid = BotProfiles::Parser(
                     std::string(R"({"names":["Alpha","Bravo"],"minLevel":12,"maxLevel":12})"))
                     .parse();
    assert(valid.names.size() == 2 && valid.minLevel == 12);
    for (auto bad :
         {R"({"names":[]})", R"({"names":["x"],"minLevel":56})", R"({"names":["x"],"maxLevel":0})",
          R"({"names":["x"],"oops":1})", R"({"names":["bad;cmd"]})"})
    {
        bool rejected = false;
        try
        {
            BotProfiles::Parser(std::string(bad)).parse();
        }
        catch (...)
        {
            rejected = true;
        }
        assert(rejected);
    }
    // Quick Play: one real human plus 16 server bots; FFA goes straight to class selection.
    pending.clear();
    memset(test::clients, 0, sizeof(test::clients));
    test::calls = 0;
    test::capacity = 17;
    test::state = 0;
    tick();
    test::state = 2;
    test::time = 12000;
    test::create();
    memcpy(test::clients + 0xc2ad0, &human, 4);
    assert(config_command("t7mp_bots ffa 16 0"));
    tick();
    assert(test::calls == 17 && pending.size() == 16);
    int spectator = 2;
    for (int i = 1; i <= 16; ++i)
    {
        memcpy(test::gclients + 0x17f70 * i + 8, &normal, 4);
        memcpy(test::gclients + 0x17f70 * i + 0x17a40, &spectator, 4);
    }
    test::notifications.clear();
    test::time = 12750;
    process_joins();
    assert(test::notifications.size() == 16);
    for (auto &response : test::notifications)
        assert(response == "ChooseClass_InGame:class_assault");
    for (auto &bot : pending)
        assert(bot.team == 0 && bot.stage == 2);
    const auto previousSpawned = spawned.load();
    for (int i = 1; i <= 16; ++i)
        memcpy(test::gclients + 0x17f70 * i + 0x17a40, &normal, 4);
    test::time = 15250;
    process_joins();
    assert(pending.empty() && spawned == previousSpawned + 16);
    // Persistence validates names, levels, difficulty and count caps before replacing files.
    auto setup = Bots::ReadSetup();
    setup.team = false;
    setup.first = 16;
    setup.second = 0;
    setup.roster = {{"Alpha", "Bravo"}, 12, 30, 3};
    std::string error;
    const bool saved = Bots::SaveSetup(setup, error);
    if (!saved)
        fprintf(stderr, "Bot setup save failed: %s\n", error.c_str());
    assert(saved);
    auto restored = Bots::ReadSetup();
    assert(!restored.team && restored.first == 16 && restored.roster.names[1] == "Bravo" &&
           restored.roster.difficulty == 3);
    setup.roster.difficulty = 4;
    assert(!Bots::SaveSetup(setup, error) && Bots::ReadSetup().roster.difficulty == 3);
    setup.roster.difficulty = 3;
    setup.first = 18;
    assert(!Bots::SaveSetup(setup, error));
    setup.team = true;
    setup.first = 7;
    setup.second = 0;
    assert(!Bots::SaveSetup(setup, error));
    setup.first = 6;
    setup.second = 6;
    assert(Bots::SaveSetup(setup, error));
    restored = Bots::ReadSetup();
    assert(restored.first == 6 && restored.second == 6);
    assert(config_command("t7mp_botsetup") && Bots::SetupVisible());
    Bots::CloseSetup();
    assert(!Bots::SetupVisible());
    puts("PASS unified bot settings persistence, 16-bot FFA class selection, mode-aware plans, "
         "delayed match-start spawn, explicit team/FFA joins, duplicate "
         "prevention, mode authority, validation; client/server registration, deferred request, "
         "count parsing, host/signature guards, partial-capacity failure");
}

namespace NativeProgression
{
    void ServerPump()
    {
    }
} // namespace NativeProgression
