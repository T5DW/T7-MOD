#pragma once
#include <string>

namespace Auth
{
    void Install();
    void Status();
    bool SetName(std::string);
    bool OfflinePolicy(bool enabled, int controller, int networkMode, bool stateExists);
} // namespace Auth
