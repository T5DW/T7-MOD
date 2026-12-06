#pragma once
#include <string>

namespace ScriptRuntime
{
    void Install();
    bool Installed();
    void Compile(const std::string &);
    void Load(const std::string &);
    void List();
} // namespace ScriptRuntime
