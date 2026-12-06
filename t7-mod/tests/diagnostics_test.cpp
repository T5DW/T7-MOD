#include "../diagnostics.cpp"
#include <cassert>
#include <vector>
#include <iostream>

namespace test
{
    constexpr std::uintptr_t base = 0x7ff600000000ull;
    BuildProfiles::Kind kind = BuildProfiles::Kind::Aug26;
    bool verified = true;
    std::vector<std::string> lines;
} // namespace test

namespace BuildProfiles
{
    Kind Current() noexcept
    {
        return test::kind;
    }

    bool Verified() noexcept
    {
        return test::verified;
    }

    const char *Name() noexcept
    {
        return "mock profile";
    }
} // namespace BuildProfiles

namespace patches
{
    std::uintptr_t image_base() noexcept
    {
        return test::base;
    }

    const std::uintptr_t G_RunFrame = 0;
    const std::uintptr_t Scr_RunCurrentThreads = 0;
    const std::uintptr_t Scr_AddString = 0;
    const std::uintptr_t G_Notify = 0;
    const std::uintptr_t LevelTime = 0;
    const std::uintptr_t Lua_FindRawFile = 0;
    const std::uintptr_t DB_EnumXAssets = 0;
    const std::uintptr_t Lua_ExecFile = 0;
    const std::uintptr_t Lua_ReportError = 0;
    const std::uintptr_t Cbuf_AddText = test::base + 0x53e4a0;
    const std::uintptr_t Cbuf_Execute = 0;
    const std::uintptr_t Cmd_ExecuteSingleCommand = 0;
    const std::uintptr_t Cmd_AddCommand = 0;
    const std::uintptr_t Cmd_AddServerCommand = 0;
    const std::uintptr_t Cmd_ServerForwardStub = 0;
    const std::uintptr_t Cmd_ExecuteServerString = 0;
    const std::uintptr_t SV_WaitServer = 0;
    const std::uintptr_t SV_AddTestClient = 0;
    const std::uintptr_t SV_IsTestClient = 0;
    const std::uintptr_t SV_DropClient = 0;
    const std::uintptr_t Dvar_FindVar = 0;
    const std::uintptr_t Dvar_ValueToString = 0;
    const std::uintptr_t Dvar_Iterator = 0;
    const std::uintptr_t Scr_LinkObject = 0;
    const std::uintptr_t GSC_AddTestClient = 0;
    const std::uintptr_t GSC_BotSetGoal = 0;
    const std::uintptr_t GSC_BotTapButton = 0;
    const std::uintptr_t GSC_BotTakeManualControl = 0;
    const std::uintptr_t GSC_BotReleaseManualControl = 0;
    const std::uintptr_t Execlua_Handler = 0;
    const std::uintptr_t DvarPool = 0;
    const std::uintptr_t DvarCount = 0;
    const std::uintptr_t SessionMode = 0;
    const std::uintptr_t ServerCommandArgs = 0;
    const std::uintptr_t ClientCommandList = 0;
    const std::uintptr_t ServerCommandList = 0;
    const std::uintptr_t ServerRunningDvarPointer = 0;
    const std::uintptr_t MaxClientsDvarPointer = 0;
    const std::uintptr_t ServerClientsPointer = 0;
    const std::uintptr_t EntitiesPointer = 0;
    const std::uintptr_t EntityStride = 0;
    const std::uintptr_t ServerState = 0;
    const std::uintptr_t isonline = 0;
    const std::uintptr_t SV_AddBot = 0;
} // namespace patches

namespace LuaLog
{
    void Write(const std::string &s)
    {
        test::lines.push_back(s);
    }
} // namespace LuaLog

int main()
{
    auto version = std::string(Game::Current().version);
    assert(Diagnostics::ConsoleTitle() ==
           "T7MP-MOD V" + version + " (Black Ops 3 V: Aug 26, 2015)");
    test::kind = BuildProfiles::Kind::Aug21;
    assert(Diagnostics::ConsoleTitle().find("Aug 21, 2015") != std::string::npos);
    test::kind = BuildProfiles::Kind::Aug26;
    Diagnostics::PrintAddresses();
    bool correct = false, unavailable = false;
    for (const auto &line : test::lines)
    {
        if (line.find("Cbuf_AddText") != std::string::npos)
            correct = line.find("0x0053E4A0") != std::string::npos &&
                      line.find("0x00007FF60053E4A0") != std::string::npos;
        if (line.find("SV_AddTestClient") != std::string::npos)
            unavailable = line.find("UNAVAILABLE") != std::string::npos;
    }
    assert(correct && unavailable);
    test::verified = false;
    test::kind = BuildProfiles::Kind::Unknown;
    test::lines.clear();
    Diagnostics::PrintAddresses();
    assert(Diagnostics::ConsoleTitle().find("Unknown build") != std::string::npos);
    for (const auto &line : test::lines)
        if (line.find("Cbuf_AddText") != std::string::npos)
            assert(line.find("UNAVAILABLE") != std::string::npos &&
                   line.find(" RVA ") == std::string::npos);
    std::cout << "PASS diagnostics: mod/game title, ASLR VA, active RVA, unported/unknown address "
                 "withholding\n";
}
