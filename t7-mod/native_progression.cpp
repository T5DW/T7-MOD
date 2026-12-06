#include "bots.hpp"
#include "native_progression.hpp"
#include "lua_runtime.hpp"
#include "lua_log.hpp"
#include "patches.hpp"
#include "utils/hook.hpp"
#include "dvar.h"
#include <Windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <atomic>
#include <array>
#include <cstring>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#include <string>

namespace NativeProgression
{
    namespace
    {
        utils::hook::detour nameHook, killHook, lockedHook, purchasedHook, attachmentHook;
        utils::hook::detour localIdHook, networkModeHook;
        std::atomic<bool> unlocks = false;
        bool gameNameReady = false;
        bool nameReady = false, killReady = false;
        std::atomic<unsigned> batches = 0, namesApplied = 0, killsCaptured = 0;
        std::mutex mutex;
        std::deque<std::string> events;

        struct Seen
        {
            int time, attacker, victim;
        };

        std::deque<Seen> seen;
        std::string cachedName;
        ULONGLONG nameChecked = 0;
        using Userinfo = void(__fastcall *)(void *, char *);
        using Obituary = void(__fastcall *)(int, const void *);

        template <class T> T read(std::uintptr_t p)
        {
            T v{};
            utils::hook::read(p, &v, sizeof(v));
            return v;
        }

        std::string text(std::uintptr_t p, size_t limit)
        {
            std::string s;
            for (size_t i = 0; i < limit; ++i)
            {
                char c = 0;
                if (!utils::hook::read(p + i, &c, 1))
                    return {};
                if (!c)
                    return s;
                s += c;
            }
            return {};
        }

        bool localClient(std::uintptr_t client)
        {
            auto base = read<std::uintptr_t>(patches::ServerClientsPointer);
            if (!base || client < base)
                return false;
            auto difference = client - base;
            auto slot = difference / 0xd69b0;
            auto maxvar = read<std::uintptr_t>(patches::MaxClientsDvarPointer);
            int max = maxvar ? read<int>(maxvar + 32) : 0;
            return max > 0 && max <= 64 && slot < static_cast<unsigned>(max) &&
                   difference % 0xd69b0 == 0 && read<int>(client + 0x34) == 2 &&
                   read<int>(client + 0xc2ad0) == 0;
        }

        std::string playerName()
        {
            std::lock_guard lock(mutex);
            auto now = GetTickCount64();
            if (now - nameChecked >= 500 || nameChecked == 0)
            {
                nameChecked = now;
                std::ifstream in(Mod::Root() / L"assets/player/name.txt");
                std::getline(in, cachedName);
                if (cachedName.empty())
                {
                    std::ifstream settings(Mod::Root() / L"assets/player/settings.ini");
                    std::string line;
                    while (std::getline(settings, line))
                        if (line.rfind("name=", 0) == 0)
                        {
                            cachedName = line.substr(5);
                            if (!cachedName.empty() && cachedName.back() == '\r')
                                cachedName.pop_back();
                            break;
                        }
                }
                if (cachedName.empty() && Mod::InstanceNumber())
                    cachedName = "LAN Player " + std::to_string(Mod::InstanceNumber());
                if (cachedName.size() > 31)
                    cachedName.resize(31);
                if (cachedName.find_first_of("\\;\"\r\n") != std::string::npos)
                    cachedName.clear();
            }
            return cachedName;
        }

        bool setInfo(char *info, const char *name)
        {
            using Set = void(__fastcall *)(char *, const char *, const char *);
            __try
            {
                patches::as<Set>(patches::image_base() +
                                 patches::rva::Info_SetValueForKey)(info, "name", name);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return false;
            }
        }

        void __fastcall userinfo(void *raw, char *info)
        {
            auto client = reinterpret_cast<std::uintptr_t>(raw);
            auto name = localClient(client) ? playerName() : std::string{};
            auto base = read<std::uintptr_t>(patches::ServerClientsPointer);
            if (base && client >= base && (client - base) % 0xd69b0 == 0 &&
                (client - base) / 0xd69b0 < 64 && read<int>(client + 0xc2ad0) == 1)
                name = Bots::Profile(static_cast<int>((client - base) / 0xd69b0)).name;
            if (!name.empty())
                setInfo(info, name.c_str());
            nameHook.original<Userinfo>()(raw, info);
            // The native sanitizer requires four letters. Restore approved short display names too.
            if (!name.empty())
            {
                setInfo(info, name.c_str());
                std::array<char, 32> buffer{};
                std::copy(name.begin(), name.end(), buffer.begin());
                if (utils::hook::write(client + 0x5310, buffer.data(), buffer.size()) &&
                    namesApplied.fetch_add(1) == 0)
                    LuaLog::Write("[LUA] Native server player name applied: " + name);
            }
        }

        bool validRef(const std::string &s)
        {
            return !s.empty() && s.size() < 96 &&
                   s.find_first_not_of(
                       "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") ==
                       std::string::npos;
        }

        void capture(const void *raw)
        {
            auto state = reinterpret_cast<std::uintptr_t>(raw);
            const int victim = read<short>(state + 0x1ae), attacker = read<short>(state + 0x1b0);
            if (victim < 0 || victim >= 64 || attacker < 0 || attacker >= 64 || victim == attacker)
                return;
            auto clients = read<std::uintptr_t>(patches::ServerClientsPointer);
            if (!clients || !localClient(clients + attacker * 0xd69b0ull))
                return;
            auto weapon = read<unsigned long long>(state + 0x1b8);
            unsigned index = static_cast<unsigned>(weapon) & 0x1ff;
            if (!index)
                return;
            auto complete = read<std::uintptr_t>(
                patches::image_base() + patches::rva::WeaponCompleteDefTable + index * 8ull);
            auto name = text(read<std::uintptr_t>(complete), 96);
            if (!validRef(name))
                return;
            const int time = read<int>(patches::LevelTime);
            std::lock_guard lock(mutex);
            if (!seen.empty() && time < seen.back().time)
                seen.clear();
            for (auto entry : seen)
                if (entry.time == time && entry.attacker == attacker && entry.victim == victim)
                    return;
            seen.push_back({time, attacker, victim});
            while (seen.size() > 128)
                seen.pop_front();
            if (events.size() < 256)
            {
                events.push_back(name);
                if (killsCaptured.fetch_add(1) == 0)
                    LuaLog::Write("[LUA] Native weapon event captured: " + name);
            }
        }

        void __fastcall obituary(int client, const void *state)
        {
            // Client event calls retain the original event and killfeed behavior.
            capture(state);
            killHook.original<Obituary>()(client, state);
        }

        using Binding = int(__fastcall *)(void *);

        int pushBool(void *state, bool value)
        {
            auto p = reinterpret_cast<std::uintptr_t>(state);
            auto top = read<std::uintptr_t>(p + 0x48);
            if (!top)
                return 0;
            std::array<unsigned char, 16> v{};
            unsigned tag = 1;
            memcpy(v.data(), &tag, 4);
            v[8] = value ? 1 : 0;
            if (!utils::hook::write(top, v.data(), v.size()))
                return 0;
            auto next = top + 16;
            utils::hook::write(p + 0x48, &next, sizeof(next));
            return 1;
        }

        int __fastcall locked(void *s)
        {
            return unlocks ? pushBool(s, false) : lockedHook.original<Binding>()(s);
        }

        int __fastcall purchased(void *s)
        {
            return unlocks ? pushBool(s, true) : purchasedHook.original<Binding>()(s);
        }

        int __fastcall attachment(void *s)
        {
            return unlocks ? pushBool(s, false) : attachmentHook.original<Binding>()(s);
        }

        bool refresh(int slot)
        {
            using Fn = void(__fastcall *)(int);
            __try
            {
                patches::as<Fn>(patches::image_base() +
                                patches::rva::G_ClientUserinfoChanged)(slot);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return false;
            }
        }

        using LocalId = unsigned long long(__fastcall *)(int);
        using NetworkMode = void(__fastcall *)(int);

        unsigned long long instanceId(int instance, int controller)
        {
            return 0x11000017f000000ull + static_cast<unsigned>(instance) * 4u +
                   static_cast<unsigned>(controller);
        }

        unsigned long long assignIdentity(std::uintptr_t state, unsigned long long original,
                                          int instance, int controller)
        {
            if (!original || !state || instance < 1 || instance > 16 || controller < 0 ||
                controller > 1)
                return original;
            auto value = instanceId(instance, controller);
            if (original == value)
                return value;
            return utils::hook::write(state + 0x1148, &value, sizeof(value)) ? value : original;
        }

        unsigned long long __fastcall localId(int controller)
        {
            auto original = localIdHook.original<LocalId>()(controller);
            if (controller < 0 || controller > 1)
                return original;
            auto state = read<std::uintptr_t>(patches::image_base() +
                                              patches::rva::ControllerStates + controller * 8ull);
            return assignIdentity(state, original, Mod::InstanceNumber(), controller);
        }

        void __fastcall networkMode(int mode)
        {
            networkModeHook.original<NetworkMode>()(Mod::InstanceNumber() ? 1 : mode);
        }

        bool verify(std::uintptr_t rva, const unsigned char *bytes, size_t n)
        {
            return patches::verify({patches::image_base() + rva, bytes, n});
        }
    } // namespace

    void Install()
    {
        if (Mod::InstanceNumber())
        {
            const unsigned char idBytes[] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20,
                                             0x8b, 0xd9, 0xe8, 0x43, 0xfd, 0xff};
            const unsigned char modeBytes[] = {0x40, 0x53, 0x48, 0x83, 0xec,
                                               0x20, 0x8b, 0xd9, 0x89, 0x0d};
            bool valid = verify(patches::rva::Live_GetLocalXuid, idBytes, sizeof(idBytes)) &&
                         verify(patches::rva::SetLobbyNetworkMode, modeBytes, sizeof(modeBytes));
            if (valid &&
                localIdHook.create(patches::image_base() + patches::rva::Live_GetLocalXuid,
                                   reinterpret_cast<void *>(localId), false) &&
                networkModeHook.create(patches::image_base() + patches::rva::SetLobbyNetworkMode,
                                       reinterpret_cast<void *>(networkMode), false))
            {
                bool enabled = networkModeHook.enable() && localIdHook.enable();
                if (!enabled)
                {
                    localIdHook.clear();
                    networkModeHook.clear();
                }
                LuaLog::Write(
                    enabled ? "[LUA] Isolated LAN instance identity and LAN-only mode installed"
                            : "[LUA] LAN instance identity hooks could not be enabled");
            }
            else
            {
                localIdHook.clear();
                networkModeHook.clear();
                LuaLog::Write("[LUA] LAN instance identity signature/hook mismatch; local instance "
                              "test is unavailable");
            }
        }
        {
            unsigned tokens = 0, seconds = 0, flag = 0;
            std::ifstream in(Mod::Root() / L"assets/player/account.txt");
            if (in >> tokens >> seconds >> flag)
                unlocks = flag == 1;
        }
        const unsigned char nameBytes[] = {0x40, 0x55, 0x56, 0x57, 0x41, 0x54,
                                           0x41, 0x55, 0x41, 0x56, 0x41, 0x57};
        const unsigned char infoBytes[] = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48,
                                           0x89, 0x74, 0x24, 0x20, 0x57};
        const unsigned char killBytes[] = {0x40, 0x55, 0x53, 0x57, 0x41, 0x54,
                                           0x41, 0x55, 0x41, 0x56, 0x48, 0x8d};
        if (!nameReady && verify(patches::rva::SV_UpdateUserinfo, nameBytes, sizeof(nameBytes)) &&
            verify(patches::rva::Info_SetValueForKey, infoBytes, sizeof(infoBytes)))
            nameReady = nameHook.create(patches::image_base() + patches::rva::SV_UpdateUserinfo,
                                        reinterpret_cast<void *>(userinfo));
        if (!killReady && verify(patches::rva::CG_Obituary, killBytes, sizeof(killBytes)))
            killReady = killHook.create(patches::image_base() + patches::rva::CG_Obituary,
                                        reinterpret_cast<void *>(obituary));
        const unsigned char gameNameBytes[] = {0x48, 0x89, 0x6c, 0x24, 0x10, 0x48,
                                               0x89, 0x74, 0x24, 0x18, 0x57, 0x41};
        gameNameReady =
            verify(patches::rva::G_ClientUserinfoChanged, gameNameBytes, sizeof(gameNameBytes));
        const unsigned char lockedBytes[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48,
                                             0x89, 0x6c, 0x24, 0x10, 0x48, 0x89};
        if (verify(patches::rva::Lua_IsItemLocked, lockedBytes, sizeof(lockedBytes)))
            lockedHook.create(patches::image_base() + patches::rva::Lua_IsItemLocked,
                              reinterpret_cast<void *>(locked));
        if (verify(patches::rva::Lua_IsItemPurchased, lockedBytes, sizeof(lockedBytes)))
            purchasedHook.create(patches::image_base() + patches::rva::Lua_IsItemPurchased,
                                 reinterpret_cast<void *>(purchased));
        if (verify(patches::rva::Lua_IsItemAttachmentLocked, lockedBytes, sizeof(lockedBytes)))
            attachmentHook.create(patches::image_base() + patches::rva::Lua_IsItemAttachmentLocked,
                                  reinterpret_cast<void *>(attachment));
        LuaLog::Write(lockedHook.valid() && purchasedHook.valid() && attachmentHook.valid()
                          ? "[LUA] Native UnlockAll checks installed"
                          : "[LUA] Native UnlockAll checks incomplete: signature mismatch");
        LuaLog::Write(nameReady ? "[LUA] Native local userinfo name hook installed"
                                : "[LUA] Native userinfo signature mismatch; name hook disabled");
        LuaLog::Write(killReady
                          ? "[LUA] Native weapon kill-event hook installed"
                          : "[LUA] Native obituary signature mismatch; weapon event hook disabled");
    }

    void PlayGhostSound()
    {
        auto path = Mod::Root() / L"assets/audio/ghosts_hitmarker.wav";
        if (!PlaySoundW(path.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT))
        {
            static bool reported = false;
            if (!reported)
            {
                reported = true;
                LuaLog::Write("[LUA] Ghost hitmarker WAV could not be played: " + path.u8string());
            }
        }
    }

    void SetUnlocks(bool value)
    {
        unlocks = value;
    }

    void ServerPump()
    {
        if (!gameNameReady || read<int>(patches::ServerState) != 2)
            return;
        auto humanName = playerName();
        auto base = read<std::uintptr_t>(patches::ServerClientsPointer);
        auto maxvar = read<std::uintptr_t>(patches::MaxClientsDvarPointer);
        auto count = maxvar ? read<int>(maxvar + 32) : 0;
        if (!base || count < 1 || count > 64)
            return;
        for (int i = 0; i < count; ++i)
        {
            auto client = base + i * 0xd69b0ull;
            if (read<int>(client) < 3)
                continue;
            auto name = read<int>(client + 0xc2ad0) == 1 ? Bots::Profile(i).name
                        : localClient(client)            ? humanName
                                                         : std::string{};
            if (name.empty())
                continue;
            auto entity = read<std::uintptr_t>(client + 0x5308);
            if (!entity || !read<std::uintptr_t>(entity + 0x250) ||
                text(client + 0x5310, 32) == name)
                continue;
            std::array<char, 32> buffer{};
            std::copy(name.begin(), name.end(), buffer.begin());
            if (utils::hook::write(client + 0x5310, buffer.data(), buffer.size()) && refresh(i))
                LuaLog::Write("[LUA] In-game player name refreshed: " + name);
        }
    }

    bool WeaponEvents()
    {
        return killReady;
    }

    void Pump()
    {
        static ULONGLONG nextBots = 0;
        static std::string previousBots;
        if (GetTickCount64() >= nextBots)
        {
            nextBots = GetTickCount64() + 500;
            std::string source = "if CoD and CoD.T7MPMod then CoD.T7MPMod.bots={";
            for (auto &[slot, profile] : Bots::Profiles())
            {
                source +=
                    "[" + std::to_string(slot) + "]={level=" + std::to_string(profile.level) + "},";
            }
            source += "} end";
            if (source != previousBots)
            {
                previousBots = source;
                LuaRuntime::ExecuteSource(source, "native_bot_profiles");
            }
        }

        std::deque<std::string> batch;
        {
            std::lock_guard lock(mutex);
            batch.swap(events);
        }
        if (batch.empty())
            return;
        std::map<std::string, unsigned> counts;
        for (auto &name : batch)
            ++counts[name];
        const auto batchId = ++batches;
        std::string source =
            "if CoD and CoD.T7MPMod and CoD.T7MPMod.leveling and "
            "CoD.T7MPMod.leveling.awardNativeWeapon then local "
            "s=CoD.T7MPMod.leveling;s.nativeBatches=s.nativeBatches or {};if not s.nativeBatches[" +
            std::to_string(batchId) + "] then s.nativeBatches[" + std::to_string(batchId) +
            "]=true;local f=s.awardNativeWeapon;";
        for (auto &[name, count] : counts)
            source += "f('" + name + "'," + std::to_string(count) + ");";
        source += "end end";
        LuaRuntime::ExecuteSource(source, "native_weapon_kills_" + std::to_string(batchId));
    }
} // namespace NativeProgression
