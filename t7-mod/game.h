#include "build_profiles.hpp"
#pragma once

struct GameProfile
{
    const char *displayName;
    const char *version;
    const wchar_t *baseFolder;
    float titleColor[4];
    float inboxColor[4];
    float outboxColor[4];
};

namespace Game
{
    inline const GameProfile &Current()
    {
        static const GameProfile p = {"T7MP-MOD",           "0.24",
                                      L"\\.t7mp-mod",       {0, .7f, 1, 1},
                                      {.2f, .2f, .2f, .9f}, {0, .7f, 1, 1}};
        return p;
    }

    inline const char *ExeName()
    {
        return BuildProfiles::Name();
    }
} // namespace Game
