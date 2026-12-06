#include "../auth.cpp"
#include <cassert>
#include <iostream>

namespace test
{
    std::uintptr_t base = 0;
    std::filesystem::path root;
    int network = 1;
    bool originalSign = false;
    unsigned long long originalId = 123;
} // namespace test

namespace patches
{
    std::uintptr_t image_base() noexcept
    {
        return test::base;
    }

    bool verify(const signature &) noexcept
    {
        return false;
    }
} // namespace patches

namespace BuildProfiles
{
    Kind Current() noexcept
    {
        return Kind::Unknown;
    }

    bool Verified() noexcept
    {
        return false;
    }
} // namespace BuildProfiles

namespace Mod
{
    std::filesystem::path Root()
    {
        return test::root;
    }

    void QueueLine(const std::string &)
    {
    }
} // namespace Mod

__declspec(noinline) bool originalSigned(int)
{
    return test::originalSign;
}

__declspec(noinline) unsigned long long originalIdentity(int)
{
    return test::originalId;
}

__declspec(noinline) const char *originalName(int)
{
    return "Original Account";
}

int main()
{
    using namespace Auth;
    assert(OfflinePolicy(true, 0, 1, true));
    assert(!OfflinePolicy(true, 0, 2, true));
    assert(!OfflinePolicy(true, 1, 1, true));
    assert(!OfflinePolicy(false, 0, 1, true));
    assert(!OfflinePolicy(true, 0, 1, false));
    Install();
    assert(!ready && "unknown build must not install authentication hooks");
    test::root = std::filesystem::temp_directory_path() /
                 ("t7mp-auth-" + std::to_string(GetCurrentProcessId()));
    std::filesystem::create_directories(test::root);
    load();
    auto id = localId;
    assert(id != 0);
    load();
    assert(localId == id && "local ID must persist");
    assert(SetName("Offline Test"));
    assert(playerName == "Offline Test");
    assert(!SetName("bad;command"));
    assert(!SetName(""));
    test::base = reinterpret_cast<std::uintptr_t>(
        VirtualAlloc(nullptr, 0x1210000, MEM_RESERVE, PAGE_NOACCESS));
    assert(test::base);
    auto table = test::base + patches::rva::aug26::ControllerStates;
    auto code = test::base + patches::rva::aug26::GetLobbyNetworkMode;
    assert(VirtualAlloc(reinterpret_cast<void *>(table & ~0xfffull), 4096, MEM_COMMIT,
                        PAGE_READWRITE));
    assert(
        VirtualAlloc(reinterpret_cast<void *>(code & ~0xfffull), 4096, MEM_COMMIT, PAGE_READWRITE));
    std::uintptr_t state = 1;
    memcpy(reinterpret_cast<void *>(table), &state, 8);
    unsigned char machine[] = {0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0x8b, 0x00, 0xc3};
    auto pointer = reinterpret_cast<std::uintptr_t>(&test::network);
    memcpy(machine + 2, &pointer, 8);
    memcpy(reinterpret_cast<void *>(code), machine, sizeof(machine));
    DWORD old;
    VirtualProtect(reinterpret_cast<void *>(code & ~0xfffull), 4096, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void *>(code), sizeof(machine));
    assert(signHook.create(reinterpret_cast<std::uintptr_t>(originalSigned),
                           reinterpret_cast<void *>(signedIn), false));
    assert(idHook.create(reinterpret_cast<std::uintptr_t>(originalIdentity),
                         reinterpret_cast<void *>(userId), false));
    assert(nameHook.create(reinterpret_cast<std::uintptr_t>(originalName),
                           reinterpret_cast<void *>(gamertag), false));
    ready = true;
    enabled = true;
    assert(signedIn(0) && userId(0) == id && std::string(gamertag(0)) == "Offline Test");
    test::network = 2;
    assert(!signedIn(0) && userId(0) == 123 && std::string(gamertag(0)) == "Original Account");
    test::network = 1;
    assert(!signedIn(1) && userId(1) == 123);
    enabled = false;
    assert(!signedIn(0) && userId(0) == 123);
    enabled = true;
    state = 0;
    memcpy(reinterpret_cast<void *>(table), &state, 8);
    assert(!signedIn(0) && userId(0) == 123);
    ready = false;
    signHook.clear();
    idHook.clear();
    nameHook.clear();
    VirtualFree(reinterpret_cast<void *>(test::base), 0, MEM_RELEASE);
    std::cout
        << "PASS offline auth: stable local profile, LAN-only controller 0 identity, original APIs "
           "outside LAN, missing-state rejection, disabled/unknown-build guards\n";
}
