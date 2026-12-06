#pragma once
#include <cstddef>
#include <cstdint>

namespace patches
{
    std::uintptr_t image_base() noexcept;
    inline constexpr std::uintptr_t preferred_image_base = 0x140000000ull;

    namespace rva
    {
        extern const std::uintptr_t Lua_ReportError;
        extern const std::uintptr_t Lua_ExecFile;
        extern const std::uintptr_t DB_EnumXAssets;
        extern const std::uintptr_t Lua_FindRawFile;
        extern const std::uintptr_t LevelTime;
        extern const std::uintptr_t G_Notify;
        extern const std::uintptr_t Scr_AddString;
        extern const std::uintptr_t Scr_RunCurrentThreads;
        extern const std::uintptr_t G_RunFrame;
        extern const std::uintptr_t Cbuf_AddText;
        extern const std::uintptr_t Cbuf_Execute;
        extern const std::uintptr_t Cmd_ExecuteSingleCommand;
        extern const std::uintptr_t Cmd_AddCommand;
        extern const std::uintptr_t Cmd_AddServerCommand;
        extern const std::uintptr_t Cmd_ServerForwardStub;
        extern const std::uintptr_t Cmd_ExecuteServerString;
        extern const std::uintptr_t SV_WaitServer;
        extern const std::uintptr_t SV_AddTestClient;
        extern const std::uintptr_t SV_IsTestClient;
        extern const std::uintptr_t SV_DropClient;
        extern const std::uintptr_t Dvar_FindVar;
        extern const std::uintptr_t Dvar_ValueToString;
        extern const std::uintptr_t Dvar_Iterator;
        extern const std::uintptr_t Scr_LinkObject;
        extern const std::uintptr_t GSC_AddTestClient;
        extern const std::uintptr_t GSC_BotSetGoal;
        extern const std::uintptr_t GSC_BotTapButton;
        extern const std::uintptr_t GSC_BotTakeManualControl;
        extern const std::uintptr_t GSC_BotReleaseManualControl;
        extern const std::uintptr_t Execlua_Handler;
        extern const std::uintptr_t DvarPool;
        extern const std::uintptr_t DvarCount;
        extern const std::uintptr_t SessionMode;
        extern const std::uintptr_t ServerCommandArgs;
        extern const std::uintptr_t ClientCommandList;
        extern const std::uintptr_t ServerCommandList;
        extern const std::uintptr_t ServerRunningDvarPointer;
        extern const std::uintptr_t MaxClientsDvarPointer;
        extern const std::uintptr_t ServerClientsPointer;
        extern const std::uintptr_t EntitiesPointer;
        extern const std::uintptr_t EntityStride;
        extern const std::uintptr_t ServerState;
        extern const std::uintptr_t isonline;
    } // namespace rva

    extern const std::uintptr_t Cbuf_AddText;
    extern const std::uintptr_t Cbuf_Execute;
    extern const std::uintptr_t Cmd_ExecuteSingleCommand;
    extern const std::uintptr_t Cmd_AddCommand;
    extern const std::uintptr_t Cmd_AddServerCommand;
    extern const std::uintptr_t Cmd_ServerForwardStub;
    extern const std::uintptr_t Cmd_ExecuteServerString;
    extern const std::uintptr_t SV_WaitServer;
    extern const std::uintptr_t SV_AddTestClient;
    extern const std::uintptr_t SV_IsTestClient;
    extern const std::uintptr_t SV_DropClient;
    extern const std::uintptr_t Dvar_FindVar;
    extern const std::uintptr_t Dvar_ValueToString;
    extern const std::uintptr_t Dvar_Iterator;
    extern const std::uintptr_t Scr_LinkObject;
    extern const std::uintptr_t GSC_AddTestClient;
    extern const std::uintptr_t GSC_BotSetGoal;
    extern const std::uintptr_t GSC_BotTapButton;
    extern const std::uintptr_t GSC_BotTakeManualControl;
    extern const std::uintptr_t GSC_BotReleaseManualControl;
    extern const std::uintptr_t Execlua_Handler;
    extern const std::uintptr_t DvarPool;
    extern const std::uintptr_t DvarCount;
    extern const std::uintptr_t SessionMode;
    extern const std::uintptr_t ServerCommandArgs;
    extern const std::uintptr_t ClientCommandList;
    extern const std::uintptr_t ServerCommandList;
    extern const std::uintptr_t ServerRunningDvarPointer;
    extern const std::uintptr_t MaxClientsDvarPointer;
    extern const std::uintptr_t ServerClientsPointer;
    extern const std::uintptr_t EntitiesPointer;
    extern const std::uintptr_t EntityStride;
    extern const std::uintptr_t ServerState;
    extern const std::uintptr_t isonline;
    extern const std::uintptr_t G_RunFrame;
    extern const std::uintptr_t Scr_RunCurrentThreads;
    extern const std::uintptr_t Scr_AddString;
    extern const std::uintptr_t G_Notify;
    extern const std::uintptr_t LevelTime;
    extern const std::uintptr_t Lua_FindRawFile;
    extern const std::uintptr_t DB_EnumXAssets;
    extern const std::uintptr_t Lua_ExecFile;
    extern const std::uintptr_t Lua_ReportError;
    // Compatibility alias: this points to the verified test-client creator; a distinct SV_AddBot is
    // not identified.
    extern const std::uintptr_t SV_AddBot;

    struct signature
    {
        std::uintptr_t address;
        const unsigned char *bytes;
        std::size_t size;
    };

    bool verify(const signature &) noexcept;

    namespace signatures
    {
        extern const signature Lua_ReportError;
        extern const signature Lua_ExecFile;
        extern const signature DB_EnumXAssets;
        extern const signature Lua_FindRawFile;
        extern const signature G_Notify;
        extern const signature Scr_AddString;
        extern const signature Scr_RunCurrentThreads;
        extern const signature G_RunFrame;
        extern const signature Cbuf_AddText;
        extern const signature Cmd_ExecuteSingleCommand;
        extern const signature Cmd_AddCommand;
        extern const signature Cmd_AddServerCommand;
        extern const signature SV_AddTestClient;
        extern const signature SV_IsTestClient;
        extern const signature Scr_LinkObject;
        extern const signature Dvar_FindVar;
        extern const signature Dvar_Iterator;
    } // namespace signatures

    template <class T> T as(std::uintptr_t address) noexcept
    {
        return reinterpret_cast<T>(address);
    }
} // namespace patches

namespace patches::rva
{
    inline constexpr std::uintptr_t SV_UpdateUserinfo = 0x56f230, Info_SetValueForKey = 0x5c91b0,
                                    CG_Obituary = 0xd06c0, WeaponCompleteDefTable = 0xe13a5f0;
}

namespace patches::rva
{
    inline constexpr std::uintptr_t G_ClientUserinfoChanged = 0x281700, Lua_IsItemLocked = 0x5083f0,
                                    Lua_IsItemPurchased = 0x508770,
                                    Lua_IsItemAttachmentLocked = 0x5081f0;
}

namespace patches::rva
{
    inline constexpr std::uintptr_t Live_GetLocalXuid = 0x4ac960, ControllerStates = 0x120c448,
                                    SetLobbyNetworkMode = 0x4c36a0;
}

// Only use after BuildProfiles::IsAug26() and signature verification.
namespace patches::rva::aug26
{
    inline constexpr std::uintptr_t LUI_OpenMenu = 0x7369e0, LUI_GetRootName = 0x4e5a20;
}

namespace patches::rva::aug26
{
    inline constexpr std::uintptr_t LocalSignedIn = 0x4ac730, LocalUserId = 0x4ac9e0,
                                    LocalGamertag = 0x4ac9c0, GetLobbyNetworkMode = 0x4c35c0,
                                    ControllerStates = 0x120c448;
}
