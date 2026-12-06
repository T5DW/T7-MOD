#include "game_console.hpp"
#include "console.h"
#include "dvar.h"
#include <Windows.h>
#include <imgui.h>
#include <algorithm>
#include <cctype>

namespace game_console
{
    void initialize()
    {
        Console::Setup();
    }

    void begin_frame()
    {
        Console::BeginFrame();
    }

    int toggle_key()
    {
        return Console::ToggleVk();
    }

    void print(int type, const std::string &data)
    {
        Console::Print(type ? "^1" + data : data);
    }

    bool is_open()
    {
        return Console::IsOpen();
    }

    void draw()
    {
        Console::Draw();
    }

    bool console_char_event(int, int key)
    {
        if (!is_open())
            return true;
        if (Console::ToggleVk() == VK_OEM_3 && (key == 96 || key == 126))
            return false;
        if (key >= 32 && key <= 0xffff)
            ImGui::GetIO().AddInputCharacter(static_cast<unsigned>(key));
        return false;
    }

    bool console_key_event(int, int key, int down)
    {
        if (key == Console::ToggleVk())
        {
            if (down)
            {
                if (GetKeyState(VK_SHIFT) & 0x8000)
                    Console::ToggleOutput();
                else
                    Console::Toggle();
            }
            return false;
        }
        if (is_open() && key == VK_ESCAPE && down)
        {
            Console::Toggle();
            return false;
        }
        return !is_open();
    }

    bool match_compare(const std::string &input, const std::string &text, bool exact)
    {
        auto lower = [](std::string s)
        {
            for (auto &c : s)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return s;
        };
        auto a = lower(input), b = lower(text);
        return exact ? a == b : b.find(a) != std::string::npos;
    }

    void find_matches(std::string input, std::vector<std::string> &suggestions, bool exact)
    {
        suggestions.clear();
        if (!Dvar::TableReady())
            return;
        const int count = Dvar::Count();
        for (int i = 0; i < count; ++i)
        {
            const auto *name = Dvar::NameAt(i);
            if (name && match_compare(input, name, exact))
                suggestions.emplace_back(name);
        }
        std::sort(suggestions.begin(), suggestions.end());
        suggestions.erase(std::unique(suggestions.begin(), suggestions.end()), suggestions.end());
    }
} // namespace game_console
