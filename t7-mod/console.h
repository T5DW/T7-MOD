#pragma once
#include <string>

namespace Console
{
    void Setup();
    void Toggle();
    void ToggleOutput();
    bool IsOpen();
    int ToggleVk();
    void BeginFrame();
    void AddName(const std::string &);
    void Print(const std::string &);
    void Printf(const char *, ...);
    void Draw();
    void ExecuteLine(const std::string &);
} // namespace Console
