#include "beta_startup.hpp"
#include "build_profiles.hpp"
#include "patches.hpp"
#include "utils/hook.hpp"
#include "lua_runtime.hpp"
#include "dvar.h"
#include <mutex>
#include <string>

namespace BetaStartup
{
    namespace
    {
        utils::hook::detour dispatch;
        std::mutex mutex;
        std::string pending;
        int controller = 0;
        using Command = void(__fastcall *)(int, int, const char *, bool);

        void __fastcall command(int local, int control, const char *text, bool buffered)
        {
            if (LuaRuntime::HandleCommand(text))
                return;
            LuaRuntime::Pump();
            dispatch.original<Command>()(local, control, text, buffered);
            std::string name;
            int owner;
            {
                std::lock_guard lock(mutex);
                name.swap(pending);
                owner = controller;
            }
            if (name.empty())
                return;
            // Use the same native addmenu event builder and root-name provider as UI_SetActiveMenu.
            using Root = const char *(__fastcall *)(int);
            using Open = void(__fastcall *)(const char *, const char *, int);
            const char *root = patches::as<Root>(patches::image_base() +
                                                 patches::rva::aug26::LUI_GetRootName)(owner);
            if (root)
                patches::as<Open>(patches::image_base() +
                                  patches::rva::aug26::LUI_OpenMenu)(root, name.c_str(), owner);
        }
    } // namespace

    void Install()
    {
        if (!BuildProfiles::IsAug26())
            return;
        const unsigned char cmd[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c,
                                     0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
        const unsigned char menu[] = {0x40, 0x57, 0x48, 0x81, 0xec, 0xa0, 0,    0,    0,
                                      0x48, 0xc7, 0x44, 0x24, 0x20, 0xfe, 0xff, 0xff, 0xff};
        const unsigned char root[] = {0x80, 0x3d, 0x4d, 0x94, 0xd2, 0,
                                      0,    0x75, 0x25, 0x48, 0x63, 0xc1};
        if (!patches::verify({patches::image_base() + patches::rva::aug26::LUI_GetRootName, root,
                              sizeof(root)}) ||
            !patches::verify({patches::Cmd_ExecuteSingleCommand, cmd, sizeof(cmd)}) ||
            !patches::verify(
                {patches::image_base() + patches::rva::aug26::LUI_OpenMenu, menu, sizeof(menu)}))
        {
            Mod::QueueLine(
                "^1Aug 26 menu bridge signature mismatch; no native menu calls enabled.");
            return;
        }
        if (dispatch.create(patches::Cmd_ExecuteSingleCommand, reinterpret_cast<void *>(command)))
            Mod::QueueLine(
                "^2Aug 26 command/LUI menu bridge installed; Aug 21 gameplay hooks disabled.");
    }

    bool OpenMenu(const std::string &name, int owner)
    {
        if (!BuildProfiles::IsAug26() || !dispatch.valid())
            return false;
        {
            std::lock_guard lock(mutex);
            pending = name;
            controller = owner;
        }
        return Dvar::Execute("echo T7MP_NATIVE_MENU_REQUEST");
    }
} // namespace BetaStartup
