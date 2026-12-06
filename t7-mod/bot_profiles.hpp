#pragma once
#include <string>
#include <vector>
#include <stdexcept>
#include <cctype>

namespace BotProfiles
{
    struct Config
    {
        std::vector<std::string> names;
        int minLevel = 1, maxLevel = 55;
        int difficulty = 1;
    };

    struct Profile
    {
        std::string name;
        int level = 1;
    };

    class Parser
    {
        const std::string &s;
        size_t p = 0;

        void ws()
        {
            while (p < s.size() && std::isspace(static_cast<unsigned char>(s[p])))
                ++p;
        }

        bool take(char c)
        {
            ws();
            if (p < s.size() && s[p] == c)
            {
                ++p;
                return true;
            }
            return false;
        }

        void need(char c)
        {
            if (!take(c))
                throw std::runtime_error("invalid bots.json syntax");
        }

        std::string str()
        {
            need('"');
            std::string out;
            while (p < s.size())
            {
                unsigned char c = s[p++];
                if (c == '"')
                    return out;
                if (c == '\\')
                {
                    if (p >= s.size())
                        break;
                    c = s[p++];
                    if (c != '"' && c != '\\' && c != '/')
                        throw std::runtime_error("bots.json: use plain display names");
                }
                if (c < 32)
                    throw std::runtime_error("bots.json: control character");
                out += static_cast<char>(c);
            }
            throw std::runtime_error("bots.json: unterminated string");
        }

        int number()
        {
            ws();
            int n = 0;
            size_t start = p;
            while (p < s.size() && s[p] >= '0' && s[p] <= '9')
            {
                n = n * 10 + s[p++] - '0';
                if (n > 1000)
                    throw std::runtime_error("bots.json: invalid level");
            }
            if (start == p)
                throw std::runtime_error("bots.json: expected level");
            return n;
        }

      public:
        explicit Parser(const std::string &input) : s(input)
        {
        }

        Config parse()
        {
            if (s.size() > 16384)
                throw std::runtime_error("bots.json exceeds 16KB");
            Config c;
            bool names = false, lo = false, hi = false, difficulty = false;
            need('{');
            if (!take('}'))
                for (;;)
                {
                    auto key = str();
                    need(':');
                    if (key == "names" && !names)
                    {
                        names = true;
                        need('[');
                        if (!take(']'))
                            for (;;)
                            {
                                auto name = str();
                                if (name.empty() || name.size() > 31 ||
                                    name.find_first_of("\\;\"") != std::string::npos)
                                    throw std::runtime_error(
                                        "bots.json: names must be 1-31 bytes without quotes, "
                                        "backslashes or semicolons");
                                c.names.push_back(name);
                                if (c.names.size() > 64)
                                    throw std::runtime_error("bots.json: maximum 64 names");
                                if (take(']'))
                                    break;
                                need(',');
                            }
                    }
                    else if (key == "minLevel" && !lo)
                    {
                        lo = true;
                        c.minLevel = number();
                    }
                    else if (key == "maxLevel" && !hi)
                    {
                        hi = true;
                        c.maxLevel = number();
                    }
                    else if (key == "difficulty" && !difficulty)
                    {
                        difficulty = true;
                        c.difficulty = number();
                    }
                    else
                        throw std::runtime_error("bots.json: unknown or duplicate field");
                    if (take('}'))
                        break;
                    need(',');
                }
            ws();
            if (p != s.size() || c.names.empty() || c.minLevel < 1 || c.maxLevel > 55 ||
                c.minLevel > c.maxLevel || c.difficulty < 0 || c.difficulty > 3)
                throw std::runtime_error("bots.json: names required; level range must be 1-55");
            return c;
        }
    };
} // namespace BotProfiles
