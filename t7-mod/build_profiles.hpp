#pragma once
#include <cstdint>

namespace BuildProfiles
{
    enum class Kind
    {
        Unknown,
        Aug21,
        Aug26
    };
    Kind Identify(std::uint32_t timestamp, std::uint32_t imageSize) noexcept;
    std::uintptr_t Rva(Kind, std::uintptr_t aug21Rva) noexcept;
    Kind Current() noexcept;
    bool Verified() noexcept;
    const char *Name() noexcept;
    std::uintptr_t Address(std::uintptr_t aug21Rva) noexcept;

    inline bool IsAug21()
    {
        return Current() == Kind::Aug21;
    }

    inline bool IsAug26()
    {
        return Current() == Kind::Aug26;
    }
} // namespace BuildProfiles
