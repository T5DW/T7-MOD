#include "build_profiles.hpp"
#include "patches.hpp"
#include "offsets/gsc.hpp"
#include <Windows.h>
#include <cstring>

namespace patches
{
    std::uintptr_t image_base() noexcept
    {
        return reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    }

    const std::uintptr_t rva::G_RunFrame = 0x2ae790;
    const std::uintptr_t G_RunFrame = BuildProfiles::Address(rva::G_RunFrame);
    const std::uintptr_t rva::Scr_RunCurrentThreads = 0x176030;
    const std::uintptr_t Scr_RunCurrentThreads = BuildProfiles::Address(rva::Scr_RunCurrentThreads);
    const std::uintptr_t rva::Scr_AddString = 0x173ab0;
    const std::uintptr_t Scr_AddString = BuildProfiles::Address(rva::Scr_AddString);
    const std::uintptr_t rva::G_Notify = 0x2f0db0;
    const std::uintptr_t G_Notify = BuildProfiles::Address(rva::G_Notify);
    const std::uintptr_t rva::LevelTime = 0x6d39274;
    const std::uintptr_t LevelTime = BuildProfiles::Address(rva::LevelTime);
    const std::uintptr_t rva::Lua_FindRawFile = 0x4db960;
    const std::uintptr_t Lua_FindRawFile = BuildProfiles::Address(rva::Lua_FindRawFile);
    const std::uintptr_t rva::DB_EnumXAssets = 0x1d4a20;
    const std::uintptr_t DB_EnumXAssets = BuildProfiles::Address(rva::DB_EnumXAssets);
    const std::uintptr_t rva::Lua_ExecFile = 0x4d4db0;
    const std::uintptr_t Lua_ExecFile = BuildProfiles::Address(rva::Lua_ExecFile);
    const std::uintptr_t rva::Lua_ReportError = 0x4dd7e0;
    const std::uintptr_t Lua_ReportError = BuildProfiles::Address(rva::Lua_ReportError);
    // RVAs from the uploaded Aug 21, 2015 BO3 MP beta dump. Edit offsets here, not in individual
    // modules.
    const std::uintptr_t rva::Cbuf_AddText = 0x53e420;
    const std::uintptr_t Cbuf_AddText = BuildProfiles::Address(rva::Cbuf_AddText);
    const std::uintptr_t rva::Cbuf_Execute = 0x53e4f0;
    const std::uintptr_t Cbuf_Execute = BuildProfiles::Address(rva::Cbuf_Execute);
    const std::uintptr_t rva::Cmd_ExecuteSingleCommand = 0x53f320;
    const std::uintptr_t Cmd_ExecuteSingleCommand =
        BuildProfiles::Address(rva::Cmd_ExecuteSingleCommand);
    const std::uintptr_t rva::Cmd_AddCommand = 0x53ed00;
    const std::uintptr_t Cmd_AddCommand = BuildProfiles::Address(rva::Cmd_AddCommand);
    const std::uintptr_t rva::Cmd_AddServerCommand = 0x53ed70;
    const std::uintptr_t Cmd_AddServerCommand = BuildProfiles::Address(rva::Cmd_AddServerCommand);
    const std::uintptr_t rva::Cmd_ServerForwardStub = 0x53e410;
    const std::uintptr_t Cmd_ServerForwardStub = BuildProfiles::Address(rva::Cmd_ServerForwardStub);
    const std::uintptr_t rva::Cmd_ExecuteServerString = 0x53f1a0;
    const std::uintptr_t Cmd_ExecuteServerString =
        BuildProfiles::Address(rva::Cmd_ExecuteServerString);
    const std::uintptr_t rva::SV_WaitServer = 0x5768e0;
    const std::uintptr_t SV_WaitServer = BuildProfiles::Address(rva::SV_WaitServer);
    const std::uintptr_t rva::SV_AddTestClient = 0x56ca90;
    const std::uintptr_t SV_AddTestClient = BuildProfiles::Address(rva::SV_AddTestClient);
    const std::uintptr_t rva::SV_IsTestClient = 0x56e410;
    const std::uintptr_t SV_IsTestClient = BuildProfiles::Address(rva::SV_IsTestClient);
    const std::uintptr_t rva::SV_DropClient = 0x56d930;
    const std::uintptr_t SV_DropClient = BuildProfiles::Address(rva::SV_DropClient);
    const std::uintptr_t rva::Dvar_FindVar = 0x5be920;
    const std::uintptr_t Dvar_FindVar = BuildProfiles::Address(rva::Dvar_FindVar);
    const std::uintptr_t rva::Dvar_ValueToString = 0x5be330;
    const std::uintptr_t Dvar_ValueToString = BuildProfiles::Address(rva::Dvar_ValueToString);
    const std::uintptr_t rva::Dvar_Iterator = 0x5be950;
    const std::uintptr_t Dvar_Iterator = BuildProfiles::Address(rva::Dvar_Iterator);
    const std::uintptr_t rva::Scr_LinkObject = offsets::aug21::Scr_LinkObject;
    const std::uintptr_t Scr_LinkObject = BuildProfiles::Address(rva::Scr_LinkObject);
    const std::uintptr_t rva::GSC_AddTestClient = 0x2cc400;
    const std::uintptr_t GSC_AddTestClient = BuildProfiles::Address(rva::GSC_AddTestClient);
    const std::uintptr_t rva::GSC_BotSetGoal = 0x241a20;
    const std::uintptr_t GSC_BotSetGoal = BuildProfiles::Address(rva::GSC_BotSetGoal);
    const std::uintptr_t rva::GSC_BotTapButton = 0x242120;
    const std::uintptr_t GSC_BotTapButton = BuildProfiles::Address(rva::GSC_BotTapButton);
    const std::uintptr_t rva::GSC_BotTakeManualControl = 0x2420a0;
    const std::uintptr_t GSC_BotTakeManualControl =
        BuildProfiles::Address(rva::GSC_BotTakeManualControl);
    const std::uintptr_t rva::GSC_BotReleaseManualControl = 0x241930;
    const std::uintptr_t GSC_BotReleaseManualControl =
        BuildProfiles::Address(rva::GSC_BotReleaseManualControl);
    const std::uintptr_t rva::Execlua_Handler = 0x4d4680;
    const std::uintptr_t Execlua_Handler = BuildProfiles::Address(rva::Execlua_Handler);
    const std::uintptr_t rva::DvarPool = 0xc4b7030;
    const std::uintptr_t DvarPool = BuildProfiles::Address(rva::DvarPool);
    const std::uintptr_t rva::DvarCount = 0xc4b6fc4;
    const std::uintptr_t DvarCount = BuildProfiles::Address(rva::DvarCount);
    const std::uintptr_t rva::SessionMode = 0xb3b7720;
    const std::uintptr_t SessionMode = BuildProfiles::Address(rva::SessionMode);
    const std::uintptr_t rva::ServerCommandArgs = 0xb373c30;
    const std::uintptr_t ServerCommandArgs = BuildProfiles::Address(rva::ServerCommandArgs);
    const std::uintptr_t rva::ClientCommandList = 0xb3a6d60;
    const std::uintptr_t ClientCommandList = BuildProfiles::Address(rva::ClientCommandList);
    const std::uintptr_t rva::ServerCommandList = 0xb3a6d68;
    const std::uintptr_t ServerCommandList = BuildProfiles::Address(rva::ServerCommandList);
    const std::uintptr_t rva::ServerRunningDvarPointer = 0xb3b7770;
    const std::uintptr_t ServerRunningDvarPointer =
        BuildProfiles::Address(rva::ServerRunningDvarPointer);
    const std::uintptr_t rva::MaxClientsDvarPointer = 0xb3b7778;
    const std::uintptr_t MaxClientsDvarPointer = BuildProfiles::Address(rva::MaxClientsDvarPointer);
    const std::uintptr_t rva::ServerClientsPointer = 0xc06f298;
    const std::uintptr_t ServerClientsPointer = BuildProfiles::Address(rva::ServerClientsPointer);
    const std::uintptr_t rva::EntitiesPointer = 0xc083400;
    const std::uintptr_t EntitiesPointer = BuildProfiles::Address(rva::EntitiesPointer);
    const std::uintptr_t rva::EntityStride = 0xc083408;
    const std::uintptr_t EntityStride = BuildProfiles::Address(rva::EntityStride);
    const std::uintptr_t rva::ServerState = 0xc06fb00;
    const std::uintptr_t ServerState = BuildProfiles::Address(rva::ServerState);
    const std::uintptr_t rva::isonline = 0x0;
    const std::uintptr_t isonline = BuildProfiles::Address(rva::isonline);
    const std::uintptr_t SV_AddBot = SV_AddTestClient;

    // isonline is deliberately unresolved (zero). 0x323672 was an example, not an identified
    // address.
    namespace
    {
        const unsigned char sig_Lua_ReportError[] = {0x48, 0x8b, 0xc4, 0x57, 0x48, 0x83,
                                                     0xec, 0x60, 0x48, 0xc7, 0x40, 0xd8,
                                                     0xfe, 0xff, 0xff, 0xff};
        const unsigned char sig_Lua_ExecFile[] = {0x40, 0x57, 0x48, 0x83, 0xec, 0x40, 0x48, 0xc7,
                                                  0x44, 0x24, 0x20, 0xfe, 0xff, 0xff, 0xff};
        const unsigned char sig_DB_EnumXAssets[] = {0x48, 0x8b, 0xc4, 0x89, 0x48, 0x8,
                                                    0x57, 0x41, 0x54, 0x41, 0x55, 0x41};
        const unsigned char sig_Lua_FindRawFile[] = {0x4c, 0x8b, 0xdc, 0x56, 0x41, 0x56,
                                                     0x48, 0x81, 0xec, 0x48, 0x8,  0x0};
        const unsigned char sig_G_Notify[] = {0x8b, 0x9,  0xe9, 0xb9, 0x57, 0xe8,
                                              0xff, 0x48, 0x8d, 0x64, 0x24, 0x8};
        const unsigned char sig_Scr_AddString[] = {0x48, 0x89, 0x5c, 0x24, 0x8,  0x48,
                                                   0x89, 0x74, 0x24, 0x10, 0x57, 0x48};
        const unsigned char sig_Scr_RunCurrentThreads[] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20,
                                                           0x48, 0x63, 0xd9, 0x8b, 0xcb, 0xe8};
        const unsigned char sig_G_RunFrame[] = {0x4c, 0x8b, 0xdc, 0x41, 0x56, 0x48,
                                                0x81, 0xec, 0x70, 0x8,  0x0,  0x0};
        const unsigned char sig_Cbuf_AddText[] = {
            0x40, 0x57, 0x48, 0x83, 0xec, 0x40, 0x48, 0xc7, 0x44, 0x24, 0x20, 0xfe, 0xff,
            0xff, 0xff, 0x48, 0x89, 0x5c, 0x24, 0x50, 0x48, 0x8b, 0xda, 0x48, 0x63, 0xf9};
        const unsigned char sig_Cmd_ExecuteSingleCommand[] = {
            0x48, 0x89, 0x5c, 0x24, 0x8,  0x48, 0x89, 0x6c, 0x24, 0x10, 0x48,
            0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7c, 0x24, 0x20, 0x41, 0x56};
        const unsigned char sig_Cmd_AddCommand[] = {0x48, 0x89, 0x5c, 0x24, 0x8,  0x4c,
                                                    0x8b, 0x15, 0x54, 0x80, 0xe6, 0xa};
        const unsigned char sig_Cmd_AddServerCommand[] = {0x48, 0x89, 0x5c, 0x24, 0x8,  0x4c,
                                                          0x8b, 0x15, 0xec, 0x7f, 0xe6, 0xa};
        const unsigned char sig_SV_AddTestClient[] = {
            0x40, 0x55, 0x53, 0x57, 0x41, 0x55, 0x41, 0x57, 0x48, 0x8d, 0xac, 0x24,
            0x70, 0xfb, 0xff, 0xff, 0x48, 0x81, 0xec, 0x90, 0x5,  0x0,  0x0};
        const unsigned char sig_SV_IsTestClient[] = {0x48, 0x8b, 0x5, 0x81, 0xe, 0xb0, 0xb};
        constexpr auto &sig_Scr_LinkObject = offsets::aug21::Scr_LinkObjectEntry;
        const unsigned char sig_Dvar_FindVar[] = {0x48, 0x83, 0xec, 0x28, 0x48, 0x85, 0xc9,
                                                  0x74, 0x15, 0x80, 0x39, 0x0,  0x74};
        const unsigned char sig_Dvar_Iterator[] = {0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74,
                                                   0x24, 0x18, 0x57, 0x48, 0x83, 0xec, 0x20};
    } // namespace

    namespace signatures
    {
        const signature Lua_ReportError{patches::Lua_ReportError, sig_Lua_ReportError,
                                        sizeof(sig_Lua_ReportError)};
        const signature Lua_ExecFile{patches::Lua_ExecFile, sig_Lua_ExecFile,
                                     sizeof(sig_Lua_ExecFile)};
        const signature DB_EnumXAssets{patches::DB_EnumXAssets, sig_DB_EnumXAssets,
                                       sizeof(sig_DB_EnumXAssets)};
        const signature Lua_FindRawFile{patches::Lua_FindRawFile, sig_Lua_FindRawFile,
                                        sizeof(sig_Lua_FindRawFile)};
        const signature G_Notify{patches::G_Notify, sig_G_Notify, sizeof(sig_G_Notify)};
        const signature Scr_AddString{patches::Scr_AddString, sig_Scr_AddString,
                                      sizeof(sig_Scr_AddString)};
        const signature Scr_RunCurrentThreads{patches::Scr_RunCurrentThreads,
                                              sig_Scr_RunCurrentThreads,
                                              sizeof(sig_Scr_RunCurrentThreads)};
        const signature G_RunFrame{patches::G_RunFrame, sig_G_RunFrame, sizeof(sig_G_RunFrame)};
        const signature Cbuf_AddText{patches::Cbuf_AddText, sig_Cbuf_AddText,
                                     sizeof(sig_Cbuf_AddText)};
        const signature Cmd_ExecuteSingleCommand{patches::Cmd_ExecuteSingleCommand,
                                                 sig_Cmd_ExecuteSingleCommand,
                                                 sizeof(sig_Cmd_ExecuteSingleCommand)};
        const signature Cmd_AddCommand{patches::Cmd_AddCommand, sig_Cmd_AddCommand,
                                       sizeof(sig_Cmd_AddCommand)};
        const signature Cmd_AddServerCommand{patches::Cmd_AddServerCommand,
                                             sig_Cmd_AddServerCommand,
                                             sizeof(sig_Cmd_AddServerCommand)};
        const signature SV_AddTestClient{patches::SV_AddTestClient, sig_SV_AddTestClient,
                                         sizeof(sig_SV_AddTestClient)};
        const signature SV_IsTestClient{patches::SV_IsTestClient, sig_SV_IsTestClient,
                                        sizeof(sig_SV_IsTestClient)};
        const signature Scr_LinkObject{patches::Scr_LinkObject, sig_Scr_LinkObject,
                                       sizeof(sig_Scr_LinkObject)};
        const signature Dvar_FindVar{patches::Dvar_FindVar, sig_Dvar_FindVar,
                                     sizeof(sig_Dvar_FindVar)};
        const signature Dvar_Iterator{patches::Dvar_Iterator, sig_Dvar_Iterator,
                                      sizeof(sig_Dvar_Iterator)};
    } // namespace signatures

    bool verify(const signature &s) noexcept
    {
        if (!BuildProfiles::Verified() || !s.address || !s.bytes || !s.size || s.size > 64)
            return false;
        unsigned char bytes[64]{};
        SIZE_T n = 0;
        return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(s.address), bytes,
                                 s.size, &n) &&
               n == s.size && memcmp(bytes, s.bytes, s.size) == 0;
    }
} // namespace patches
