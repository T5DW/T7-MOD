#pragma once
#include <string>
#include <map>
#include "bot_profiles.hpp"

namespace Bots
{
    struct Setup
    {
        BotProfiles::Config roster;
        bool team = true;
        int first = 0, second = 0;
    };

    Setup ReadSetup();
    bool SaveSetup(const Setup &, std::string &error);
    bool SetupVisible();
    void CloseSetup();
    void DrawSetup();
    BotProfiles::Profile Profile(int slot);
    std::map<int, BotProfiles::Profile> Profiles();
    void Install();
    bool WeaponMatchActive();
    bool ServerTickInstalled();
    bool Installed();
    void Request(const std::string &args);
    void Status();
} // namespace Bots
