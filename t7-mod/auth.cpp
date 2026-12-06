#include "auth.hpp"
#include "build_profiles.hpp"
#include "patches.hpp"
#include "utils/hook.hpp"
#include "dvar.h"
#include <Windows.h>
#include <atomic>
#include <mutex>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <random>

namespace Auth
{
    namespace
    {
        utils::hook::detour signHook, idHook, nameHook;
        std::atomic<bool> ready = false, enabled = true;
        std::mutex mutex;
        std::string playerName = "T7MP Player";
        unsigned long long localId = 0;
        using Sign = bool(__fastcall *)(int);
        using Id = unsigned long long(__fastcall *)(int);
        using Name = const char *(__fastcall *)(int);

        std::filesystem::path path()
        {
            return Mod::Root() / L"auth.ini";
        }

        bool validName(const std::string &s)
        {
            if (s.empty() || s.size() > 31 || s.find_first_of("\\;\"\r\n") != std::string::npos)
                return false;
            for (unsigned char c : s)
                if (c < 32)
                    return false;
            return true;
        }

        int mode()
        {
            using Get = int(__fastcall *)();
            return patches::as<Get>(patches::image_base() +
                                    patches::rva::aug26::GetLobbyNetworkMode)();
        }

        bool use(int controller)
        {
            if (!ready || !enabled || controller != 0)
                return false;
            std::uintptr_t state = 0;
            utils::hook::read(patches::image_base() + patches::rva::aug26::ControllerStates, &state,
                              sizeof(state));
            return OfflinePolicy(enabled, controller, mode(), state != 0);
        }

        bool __fastcall signedIn(int controller)
        {
            return use(controller) ? true : signHook.original<Sign>()(controller);
        }

        unsigned long long __fastcall userId(int controller)
        {
            if (use(controller))
            {
                std::lock_guard lock(mutex);
                return localId;
            }
            return idHook.original<Id>()(controller);
        }

        const char *__fastcall gamertag(int controller)
        {
            if (use(controller))
            {
                thread_local std::string copy;
                {
                    std::lock_guard lock(mutex);
                    copy = playerName;
                }
                return copy.c_str();
            }
            return nameHook.original<Name>()(controller);
        }

        void load()
        {
            std::error_code ec;
            std::filesystem::create_directories(Mod::Root(), ec);
            auto file = path();
            if (!std::filesystem::exists(file, ec))
            {
                std::ofstream out(file);
                out << "[OfflineAccount]\nenabled=1\nname=T7MP Player\nlocal_id=\n";
            }
            enabled = GetPrivateProfileIntW(L"OfflineAccount", L"enabled", 1, file.c_str()) != 0;
            wchar_t name[128]{}, identifier[64]{};
            GetPrivateProfileStringW(L"OfflineAccount", L"name", L"T7MP Player", name, 128,
                                     file.c_str());
            GetPrivateProfileStringW(L"OfflineAccount", L"local_id", L"", identifier, 64,
                                     file.c_str());
            char utf[256]{};
            WideCharToMultiByte(CP_UTF8, 0, name, -1, utf, 256, nullptr, nullptr);
            std::string value = utf;
            if (!validName(value))
                value = "T7MP Player";
            std::ifstream saved(Mod::Root() / L"assets/player/name.txt");
            std::string previous;
            std::getline(saved, previous);
            if (validName(previous))
                value = previous;
            wchar_t *end = nullptr;
            auto id = wcstoull(identifier, &end, 16);
            if (!*identifier || !end || *end || !id)
            {
                std::random_device random;
                id = 0x74676d7000000000ull | static_cast<unsigned long long>(random());
                std::wostringstream text;
                text << std::hex << id;
                WritePrivateProfileStringW(L"OfflineAccount", L"local_id", text.str().c_str(),
                                           file.c_str());
            }
            std::lock_guard lock(mutex);
            playerName = value;
            localId = id;
        }
    } // namespace

    bool OfflinePolicy(bool on, int controller, int networkMode, bool stateExists)
    {
        return on && controller == 0 && networkMode == 1 && stateExists;
    }

    void Install()
    {
        if (!BuildProfiles::IsAug26() || !BuildProfiles::Verified())
            return;
        try
        {
            load();
        }
        catch (...)
        {
            Mod::QueueLine("^1Could not initialize offline profile; original identity retained.");
            return;
        }
        const unsigned char sign[] = {0x48, 0x63, 0xc1, 0x48, 0x8d, 0xd,  0xe,  0xfd, 0xd5,
                                      0x0,  0x48, 0x8b, 0xc,  0xc1, 0x33, 0xc0, 0x39};
        // Exact arrays are generated from the supplied Aug26 dump below.
        const unsigned char id[] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x8b,
                                    0xd9, 0xe8, 0x43, 0xfd, 0xff, 0xff};
        const unsigned char name[] = {0x48, 0x83, 0xec, 0x28, 0xe8, 0x77, 0xfc,
                                      0xff, 0xff, 0x48, 0x5,  0x23, 0x11};
        const unsigned char network[] = {0x8b, 0x5, 0x16, 0x71, 0xcb, 0x9, 0xc3};
        auto base = patches::image_base();
        if (!patches::verify({base + patches::rva::aug26::LocalSignedIn, sign, sizeof(sign)}) ||
            !patches::verify({base + patches::rva::aug26::LocalUserId, id, sizeof(id)}) ||
            !patches::verify({base + patches::rva::aug26::LocalGamertag, name, sizeof(name)}) ||
            !patches::verify(
                {base + patches::rva::aug26::GetLobbyNetworkMode, network, sizeof(network)}))
        {
            Mod::QueueLine("^1Offline account signatures do not match; auth hooks disabled.");
            return;
        }
        if (!signHook.create(base + patches::rva::aug26::LocalSignedIn,
                             reinterpret_cast<void *>(signedIn), false) ||
            !idHook.create(base + patches::rva::aug26::LocalUserId,
                           reinterpret_cast<void *>(userId), false) ||
            !nameHook.create(base + patches::rva::aug26::LocalGamertag,
                             reinterpret_cast<void *>(gamertag), false))
        {
            signHook.clear();
            idHook.clear();
            nameHook.clear();
            Mod::QueueLine("^1Offline account hooks unavailable.");
            return;
        }
        if (!nameHook.enable() || !idHook.enable() || !signHook.enable())
        {
            signHook.clear();
            idHook.clear();
            nameHook.clear();
            return;
        }
        ready = true;
        Mod::QueueLine("^2Offline account shim installed for controller 0 in LAN mode.");
    }

    void Status()
    {
        Mod::QueueLine(std::string("^7Offline account: ") +
                       (ready ? "hooks installed" : "unavailable") +
                       " | enabled=" + (enabled ? "1" : "0"));
        if (ready)
            Mod::QueueLine(std::string("^7Offline identity active: ") +
                           (use(0) ? "yes (LAN)" : "no (original account APIs)"));
    }

    bool SetName(std::string value)
    {
        if (value.size() > 1 && value.front() == '"' && value.back() == '"')
            value = value.substr(1, value.size() - 2);
        if (!validName(value))
            return false;
        wchar_t wide[128]{};
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(), -1, wide, 128))
            return false;
        if (!WritePrivateProfileStringW(L"OfflineAccount", L"name", wide, path().c_str()))
            return false;
        {
            std::lock_guard lock(mutex);
            playerName = value;
        }
        std::error_code ec;
        std::filesystem::create_directories(Mod::Root() / L"assets/player", ec);
        std::ofstream out(Mod::Root() / L"assets/player/name.txt");
        out << value;
        return static_cast<bool>(out);
    }
} // namespace Auth
