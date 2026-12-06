#pragma once
#include <cstdint>

namespace offsets::aug21
{
    // bo3-dump(2).exe, PE timestamp 0x55D6EDBA. Relative to the game image.
    inline constexpr std::uintptr_t Scr_LinkObject = 0x160430;
    inline constexpr unsigned char Scr_LinkObjectEntry[] = {
        0x40, 0x53, 0x56, 0x48, 0x81, 0xec, 0x78, 0x01, 0x00, 0x00
    };
    inline constexpr std::uintptr_t Scr_RunAutoexec = 0x15ff30;
    inline constexpr unsigned char AutoexecEntry[] = {
        0x40, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
        0x41, 0x57, 0x48, 0x83, 0xec, 0x30, 0x4c, 0x63, 0xf1
    };
    inline constexpr std::uintptr_t ServerLinkedObjects = 0x32c7bd0;
    inline constexpr std::uintptr_t ServerLinkedCount = 0x32cba50;
    inline constexpr unsigned LinkedCapacity = 500;
}
