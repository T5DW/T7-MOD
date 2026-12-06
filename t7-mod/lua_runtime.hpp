#pragma once
#include <string>

namespace LuaRuntime
{
    void Install();
    void SyncClassWeapons();
    bool HandleCommand(const char *);
    void Pump();
    bool Installed();
    void Refresh(const std::string &);
    void PollRefresh();
    void Load(const std::string &);
    void Dump(const std::string &);
    void Status();
    void ExecuteSource(const std::string &, const std::string &tag);
} // namespace LuaRuntime
