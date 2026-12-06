#pragma once
#include <filesystem>
#include <string>

namespace LuaLog
{
    void Initialize(const std::filesystem::path &file, bool showWindow = true);
    void Write(const std::string &line);
} // namespace LuaLog
