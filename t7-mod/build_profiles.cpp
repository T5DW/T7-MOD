#include "build_profiles.hpp"
#include <Windows.h>
#include <cstring>
#include <atomic>

namespace BuildProfiles
{
    namespace
    {
        bool copy(std::uintptr_t p, void *out, size_t n)
        {
            SIZE_T got = 0;
            return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(p), out, n,
                                     &got) &&
                   got == n;
        }

        bool marker(std::uintptr_t base, std::uintptr_t rva, const unsigned char *expected,
                    size_t n)
        {
            unsigned char b[32]{};
            return n <= 32 && copy(base + rva, b, n) && memcmp(b, expected, n) == 0;
        }

        Kind detect()
        {
            auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
            IMAGE_DOS_HEADER dos{};
            if (!copy(base, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
                dos.e_lfanew < 64 || dos.e_lfanew > 0x100000)
                return Kind::Unknown;
            IMAGE_NT_HEADERS64 pe{};
            if (!copy(base + dos.e_lfanew, &pe, sizeof(pe)) || pe.Signature != IMAGE_NT_SIGNATURE ||
                pe.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
                pe.OptionalHeader.SizeOfImage < 0xeda0000 ||
                pe.OptionalHeader.SizeOfImage > 0x10000000)
                return Kind::Unknown;
            return Identify(pe.FileHeader.TimeDateStamp, pe.OptionalHeader.SizeOfImage);
        }
    } // namespace

    Kind Identify(std::uint32_t stamp, std::uint32_t size) noexcept
    {
        if (size < 0xeda0000 || size > 0x10000000)
            return Kind::Unknown;
        if (stamp == 0x55d6edba)
            return Kind::Aug21;
        if (stamp == 0x55de9142)
            return Kind::Aug26;
        return Kind::Unknown;
    }

    Kind Current() noexcept
    {
        static Kind kind = detect();
        return kind;
    }

    bool Verified() noexcept
    {
        static std::atomic<bool> verified = false;
        if (verified)
            return true;
        auto kind = Current();
        if (kind == Kind::Unknown)
            return false;
        const unsigned char code[] = {0x40, 0x57, 0x48, 0x83, 0xec, 0x40, 0x48, 0xc7,
                                      0x44, 0x24, 0x20, 0xfe, 0xff, 0xff, 0xff, 0x48};
        auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        bool ok = marker(base, kind == Kind::Aug21 ? 0x53e420 : 0x53e4a0, code, sizeof(code)) &&
                  marker(base, kind == Kind::Aug21 ? 0x4d4db0 : 0x4d4e30, code, sizeof(code));
        if (ok)
            verified = true;
        return ok;
    }

    const char *Name() noexcept
    {
        return IsAug21()   ? "BO3 beta Aug 21, 2015"
               : IsAug26() ? "BO3 beta Aug 26 / live_pc_tu1"
                           : "Unknown executable (game hooks disabled)";
    }

    std::uintptr_t Rva(Kind kind, std::uintptr_t rva) noexcept
    {
        if (!rva)
            return 0;
        if (kind == Kind::Aug21)
            return rva;
        if (kind == Kind::Aug26)
            switch (rva)
            {
            case 0x3a4230:
                return 0x3a4220;
            case 0x3a4060:
                return 0x3a4050;
            case 0x3a4080:
                return 0x3a4070;
            case 0x53e420:
                return 0x53e4a0;
            case 0x53e4f0:
                return 0x53e570;
            case 0x53f320:
                return 0x53f3a0;
            case 0x4db960:
                return 0x4db9e0;
            case 0x4d4db0:
                return 0x4d4e30;
            case 0x4dd7e0:
                return 0x4dd860;
            case 0x1d4a20:
                return 0x1d4a20;
            case 0x4d4680:
                return 0x4d4700;
            default:
                return 0;
            }
        return 0;
    }

    std::uintptr_t Address(std::uintptr_t old) noexcept
    {
        auto rva = Rva(Current(), old);
        return rva ? reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)) + rva : 0;
    }
} // namespace BuildProfiles
