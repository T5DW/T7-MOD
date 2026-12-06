#include "../utils/hook.hpp"
#include <Windows.h>
#include <cassert>
#include <cstdio>
#include <cstring>

int replacement()
{
    return 19;
}

int main()
{
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    auto page = info.dwPageSize;
    auto p = static_cast<unsigned char *>(
        VirtualAlloc(nullptr, page * 2, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    assert(p);
    memset(p, 0x90, page * 2);
    DWORD old;
    assert(VirtualProtect(p, page, PAGE_READONLY, &old));
    assert(VirtualProtect(p + page, page, PAGE_EXECUTE_READ, &old));
    unsigned char bytes[4] = {1, 2, 3, 4};
    assert(utils::hook::write(reinterpret_cast<uintptr_t>(p + page - 2), bytes, 4));
    assert(!memcmp(p + page - 2, bytes, 4));
    MEMORY_BASIC_INFORMATION a{}, b{};
    VirtualQuery(p, &a, sizeof(a));
    VirtualQuery(p + page, &b, sizeof(b));
    assert(a.Protect == PAGE_READONLY && b.Protect == PAGE_EXECUTE_READ);
    assert(!utils::hook::set<int>(0, 1));
    assert(!utils::hook::jump(
        reinterpret_cast<uintptr_t>(p),
        reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(p) + 0x90000000ull)));
    auto code = static_cast<unsigned char *>(
        VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    assert(code);
    memset(code, 0x90, 64);
    unsigned char func[] = {0xb8, 7, 0, 0, 0, 0xc3};
    memcpy(code, func, sizeof(func));
    FlushInstructionCache(GetCurrentProcess(), code, 64);
    using Fn = int (*)();
    auto f = reinterpret_cast<Fn>(code);
    assert(f() == 7);
    utils::hook::detour d;
    assert(d.create(reinterpret_cast<uintptr_t>(code), reinterpret_cast<void *>(replacement)));
    assert(f() == 19);
    assert(d.original<Fn>()() == 7);
    assert(d.disable() && f() == 7);
    assert(d.enable() && f() == 19);
    assert(d.clear() && f() == 7);
    VirtualFree(code, 0, MEM_RELEASE);
    VirtualFree(p, 0, MEM_RELEASE);
    puts("PASS cross-region protection restoration, invalid addresses, rel32 range, "
         "detour/trampoline/restore");
}
