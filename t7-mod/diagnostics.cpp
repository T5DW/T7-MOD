#include "diagnostics.hpp"
#include "lua_log.hpp"
#include "patches.hpp"
#include <iomanip>
#include <sstream>
#include <cstdint>

namespace Diagnostics
{
    namespace
    {
        std::string hex(std::uintptr_t value, int width)
        {
            std::ostringstream out;
            out << "0x" << std::uppercase << std::hex << std::setfill('0') << std::setw(width)
                << value;
            return out.str();
        }

        void row(const char *name, std::uintptr_t address, bool verified)
        {
            const auto base = patches::image_base();
            std::ostringstream out;
            out << "[ADDR] " << std::left << std::setw(30) << name;
            if (!verified || !address)
            {
                out << " UNAVAILABLE for active build";
            }
            else
            {
                out << " RVA " << hex(address - base, 8) << " | VA " << hex(address, 16);
            }
            LuaLog::Write(out.str());
        }
    } // namespace

    void PrintAddresses()
    {
        const bool verified = BuildProfiles::Verified();
        const auto base = patches::image_base();
        LuaLog::Write("[ADDR] ================================================================");
        LuaLog::Write(std::string("[ADDR] Build: ") + BuildProfiles::Name());
        LuaLog::Write("[ADDR] Module base: " + hex(base, 16));
        LuaLog::Write(std::string("[ADDR] Code fingerprints verified: ") +
                      (verified ? "YES" : "NO - game addresses withheld"));
        LuaLog::Write("[ADDR] Mapped addresses below do not imply that every hook is installed.");

        struct Entry
        {
            const char *name;
            std::uintptr_t address;
        };

        const Entry entries[] = {
            {"G_RunFrame", patches::G_RunFrame},
            {"Scr_RunCurrentThreads", patches::Scr_RunCurrentThreads},
            {"Scr_AddString", patches::Scr_AddString},
            {"G_Notify", patches::G_Notify},
            {"LevelTime", patches::LevelTime},
            {"Lua_FindRawFile", patches::Lua_FindRawFile},
            {"DB_EnumXAssets", patches::DB_EnumXAssets},
            {"Lua_ExecFile", patches::Lua_ExecFile},
            {"Lua_ReportError", patches::Lua_ReportError},
            {"Cbuf_AddText", patches::Cbuf_AddText},
            {"Cbuf_Execute", patches::Cbuf_Execute},
            {"Cmd_ExecuteSingleCommand", patches::Cmd_ExecuteSingleCommand},
            {"Cmd_AddCommand", patches::Cmd_AddCommand},
            {"Cmd_AddServerCommand", patches::Cmd_AddServerCommand},
            {"Cmd_ServerForwardStub", patches::Cmd_ServerForwardStub},
            {"Cmd_ExecuteServerString", patches::Cmd_ExecuteServerString},
            {"SV_WaitServer", patches::SV_WaitServer},
            {"SV_AddTestClient", patches::SV_AddTestClient},
            {"SV_IsTestClient", patches::SV_IsTestClient},
            {"SV_DropClient", patches::SV_DropClient},
            {"Dvar_FindVar", patches::Dvar_FindVar},
            {"Dvar_ValueToString", patches::Dvar_ValueToString},
            {"Dvar_Iterator", patches::Dvar_Iterator},
            {"Scr_LinkObject", patches::Scr_LinkObject},
            {"GSC_AddTestClient", patches::GSC_AddTestClient},
            {"GSC_BotSetGoal", patches::GSC_BotSetGoal},
            {"GSC_BotTapButton", patches::GSC_BotTapButton},
            {"GSC_BotTakeManualControl", patches::GSC_BotTakeManualControl},
            {"GSC_BotReleaseManualControl", patches::GSC_BotReleaseManualControl},
            {"Execlua_Handler", patches::Execlua_Handler},
            {"DvarPool", patches::DvarPool},
            {"DvarCount", patches::DvarCount},
            {"SessionMode", patches::SessionMode},
            {"ServerCommandArgs", patches::ServerCommandArgs},
            {"ClientCommandList", patches::ClientCommandList},
            {"ServerCommandList", patches::ServerCommandList},
            {"ServerRunningDvarPointer", patches::ServerRunningDvarPointer},
            {"MaxClientsDvarPointer", patches::MaxClientsDvarPointer},
            {"ServerClientsPointer", patches::ServerClientsPointer},
            {"EntitiesPointer", patches::EntitiesPointer},
            {"EntityStride", patches::EntityStride},
            {"ServerState", patches::ServerState},
            {"isonline", patches::isonline},
            {"SV_AddBot", patches::SV_AddBot},
        };
        for (const auto &entry : entries)
            row(entry.name, entry.address, verified);
        const bool aug21 = verified && BuildProfiles::IsAug21();
        const bool aug26 = verified && BuildProfiles::IsAug26();
        row("SV_UpdateUserinfo", aug21 ? base + patches::rva::SV_UpdateUserinfo : 0, verified);
        row("G_ClientUserinfoChanged", aug21 ? base + patches::rva::G_ClientUserinfoChanged : 0,
            verified);
        row("CG_Obituary", aug21 ? base + patches::rva::CG_Obituary : 0, verified);
        row("WeaponCompleteDefTable", aug21 ? base + patches::rva::WeaponCompleteDefTable : 0,
            verified);
        row("Live_GetLocalXuid", aug21 ? base + patches::rva::Live_GetLocalXuid : 0, verified);
        row("LUI_OpenMenu (Aug26)", aug26 ? base + patches::rva::aug26::LUI_OpenMenu : 0, verified);
        row("LUI_GetRootName (Aug26)", aug26 ? base + patches::rva::aug26::LUI_GetRootName : 0,
            verified);
        row("LocalSignedIn (Aug26)", aug26 ? base + patches::rva::aug26::LocalSignedIn : 0,
            verified);
        row("LocalUserId (Aug26)", aug26 ? base + patches::rva::aug26::LocalUserId : 0, verified);
        row("LocalGamertag (Aug26)", aug26 ? base + patches::rva::aug26::LocalGamertag : 0,
            verified);
        row("GetLobbyNetworkMode (Aug26)",
            aug26 ? base + patches::rva::aug26::GetLobbyNetworkMode : 0, verified);
        row("ControllerStates (Aug26)", aug26 ? base + patches::rva::aug26::ControllerStates : 0,
            verified);
        LuaLog::Write("[ADDR] ================================================================");
    }

    void PrintStartup()
    {
        LuaLog::Write("[MOD] " + ConsoleTitle());
        PrintAddresses();
    }
} // namespace Diagnostics
