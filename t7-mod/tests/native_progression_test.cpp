#include "../native_progression.cpp"
#include <cassert>
#include <cstring>
#include <iostream>

namespace test
{
    alignas(8) unsigned char clients[0xd69b0 * 4]{}, limit[128]{}, state[0x1c0]{};
    std::uintptr_t clientsPtr = reinterpret_cast<std::uintptr_t>(clients),
                   limitPtr = reinterpret_cast<std::uintptr_t>(limit);
    std::uintptr_t weapons[512]{}, complete[8]{};
    int levelClock = 1000, calls = 0;
    std::string source;
    std::filesystem::path root;

    void __fastcall original(void *client, char *)
    {
        ++calls;
        strcpy_s(reinterpret_cast<char *>(client) + 0x5310, 32, "Unknown Soldier 0");
    }

    template <class T> void put(unsigned char *p, size_t offset, T value)
    {
        memcpy(p + offset, &value, sizeof(value));
    }
} // namespace test

namespace patches
{
    const uintptr_t ServerState = reinterpret_cast<uintptr_t>(&test::levelClock);
    const uintptr_t ServerClientsPointer = reinterpret_cast<uintptr_t>(&test::clientsPtr),
                    MaxClientsDvarPointer = reinterpret_cast<uintptr_t>(&test::limitPtr),
                    LevelTime = reinterpret_cast<uintptr_t>(&test::levelClock);

    uintptr_t image_base() noexcept
    {
        return reinterpret_cast<uintptr_t>(test::weapons) - rva::WeaponCompleteDefTable;
    }

    bool verify(const signature &) noexcept
    {
        return false;
    }
} // namespace patches

namespace Mod
{
    int InstanceNumber()
    {
        return 0;
    }

    std::filesystem::path Root()
    {
        return test::root;
    }
} // namespace Mod

namespace LuaLog
{
    void Write(const std::string &)
    {
    }
} // namespace LuaLog

namespace LuaRuntime
{
    void ExecuteSource(const std::string &s, const std::string &tag)
    {
        if (tag == "native_bot_profiles")
            return;
        assert(tag.rfind("native_weapon_kills_", 0) == 0);
        test::source = s;
    }
} // namespace LuaRuntime

int main(int argc, char **argv)
{
    using namespace test;
    assert(argc == 2);
    alignas(8) unsigned char identityState[0x1200]{};
    auto identityAddress = reinterpret_cast<uintptr_t>(identityState);
    auto first = NativeProgression::assignIdentity(identityAddress, 123, 1, 0);
    auto second = NativeProgression::assignIdentity(identityAddress, 123, 2, 0);
    assert(first != second);
    assert(first != NativeProgression::instanceId(1, 1));
    assert(NativeProgression::assignIdentity(identityAddress, 123, 0, 0) == 123);
    assert(NativeProgression::assignIdentity(identityAddress, 0, 2, 0) == 0);
    alignas(8) unsigned char vm[0x80]{}, stack[64]{};
    uintptr_t top = reinterpret_cast<uintptr_t>(stack);
    memcpy(vm + 0x48, &top, 8);
    NativeProgression::SetUnlocks(true);
    assert(NativeProgression::locked(vm) == 1);
    assert(stack[0] == 1 && stack[8] == 0);
    assert(NativeProgression::purchased(vm) == 1);
    assert(stack[16] == 1 && stack[24] == 1);
    assert(NativeProgression::attachment(vm) == 1);
    assert(stack[32] == 1 && stack[40] == 0);
    NativeProgression::SetUnlocks(false);
    root = argv[1];
    std::filesystem::create_directories(root / "assets/player");
    put<int>(limit, 32, 4);
    put<int>(clients, 0x34, 2);
    put<int>(clients, 0xc2ad0, 0);
    assert(NativeProgression::localClient(reinterpret_cast<uintptr_t>(clients)));
    put<int>(clients, 0xc2ad0, 1);
    assert(!NativeProgression::localClient(reinterpret_cast<uintptr_t>(clients)));
    put<int>(clients, 0xc2ad0, 0);
    put<int>(clients + 0xd69b0, 0x34, 4);
    assert(!NativeProgression::localClient(reinterpret_cast<uintptr_t>(clients + 0xd69b0)));
    {
        std::ofstream out(root / "assets/player/name.txt");
        out << "Bob";
    }
    assert(
        NativeProgression::nameHook.create(reinterpret_cast<uintptr_t>(original),
                                           reinterpret_cast<void *>(NativeProgression::userinfo)));
    char info[1024] = "name";
    NativeProgression::userinfo(clients, info);
    assert(calls == 1 && std::string(reinterpret_cast<char *>(clients) + 0x5310) == "Bob");
    NativeProgression::userinfo(clients + 0xd69b0, info);
    assert(calls == 2 && std::string(reinterpret_cast<char *>(clients + 0xd69b0) + 0x5310) ==
                             "Unknown Soldier 0");
    NativeProgression::nameHook.clear();
    complete[0] = reinterpret_cast<uintptr_t>("smg_test_mp");
    weapons[1] = reinterpret_cast<uintptr_t>(complete);
    put<short>(state, 0x1ae, 1);
    put<short>(state, 0x1b0, 0);
    put<unsigned long long>(state, 0x1b8, 1);
    NativeProgression::capture(state);
    NativeProgression::capture(state);
    NativeProgression::Pump();
    assert(source.find("f('smg_test_mp',1)") != std::string::npos);
    source.clear();
    NativeProgression::Pump();
    assert(source.empty());
    put<short>(state, 0x1ae, 0);
    NativeProgression::capture(state);
    NativeProgression::Pump();
    assert(source.empty());
    put<short>(state, 0x1ae, 1);
    put<short>(state, 0x1b0, 1);
    NativeProgression::capture(state);
    NativeProgression::Pump();
    assert(source.empty());
    put<short>(state, 0x1b0, 0);
    levelClock = 2000;
    NativeProgression::capture(state);
    levelClock = 500;
    NativeProgression::capture(state);
    NativeProgression::Pump();
    assert(source.find("f('smg_test_mp',2)") != std::string::npos);
    std::cout
        << "PASS native identity/kill events: local-only name, short name, preserved original, "
           "weapon attribution, dedup, suicide/remote rejection, clock reset, batch delivery\n";
}

namespace Bots
{
    BotProfiles::Profile Profile(int)
    {
        return {};
    }

    std::map<int, BotProfiles::Profile> Profiles()
    {
        return {};
    }
} // namespace Bots
