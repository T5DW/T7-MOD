#pragma once
#include <string>
#include <vector>

namespace game_console
{
    void print(int type, const std::string &data);
    bool console_char_event(int local_client_num, int key);
    bool console_key_event(int local_client_num, int key, int down);
    bool match_compare(const std::string &input, const std::string &text, bool exact);
    void find_matches(std::string input, std::vector<std::string> &suggestions, bool exact);
    void initialize();
    void begin_frame();
    int toggle_key();
    void draw();
    bool is_open();
} // namespace game_console
