#pragma once
#include "build_profiles.hpp"
#include "game.h"
#include <string>

namespace Diagnostics
{
    inline const char *GameVersion()
    {
        switch (BuildProfiles::Current())
        {
        case BuildProfiles::Kind::Aug21:
            return "Aug 21, 2015";
        case BuildProfiles::Kind::Aug26:
            return "Aug 26, 2015";
        default:
            return "Unknown build";
        }
    }

    inline std::string ConsoleTitle()
    {
        return std::string("T7MP-MOD V") + Game::Current().version +
               " (Black Ops 3 V: " + GameVersion() + ")";
    }

    void PrintAddresses();
    void PrintStartup();
} // namespace Diagnostics
