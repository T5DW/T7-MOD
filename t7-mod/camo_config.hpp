#pragma once
#include <string>
#include <stdexcept>
#include <cstdlib>
#include <cmath>
#include <cctype>
#include <set>

namespace CamoConfig
{
    struct Config
    {
        std::string name;
        std::string animation = "scroll";
        float x = 1.0f, y = 1.0f;
    };

    // Deliberately strict JSON schema. Reject typos and duplicates instead of silently
    // equipping a differently configured asset. Display names are UTF-8, not Lua code.
    class Parser
    {
        const std::string &s;
        size_t p = 0;

        void ws()
        {
            while (p < s.size() && std::isspace(static_cast<unsigned char>(s[p])))
                ++p;
        }

        bool take(char ch)
        {
            ws();
            if (p < s.size() && s[p] == ch)
            {
                ++p;
                return true;
            }
            return false;
        }

        void need(char ch)
        {
            if (!take(ch))
                throw std::runtime_error("invalid camo.json syntax");
        }

        std::string str()
        {
            need('"');
            std::string result;
            while (p < s.size())
            {
                unsigned char ch = s[p++];
                if (ch == '"')
                    return result;
                if (ch < 32)
                    throw std::runtime_error("control character in camo.json");
                if (ch == '\\')
                {
                    if (p == s.size())
                        break;
                    ch = s[p++];
                    if (ch != '"' && ch != '\\' && ch != '/')
                        throw std::runtime_error("use literal UTF-8 text in camo.json");
                }
                result += static_cast<char>(ch);
            }
            throw std::runtime_error("unterminated camo.json string");
        }

        float speed()
        {
            ws();
            size_t begin = p;
            if (p < s.size() && s[p] == '-')
                ++p;
            if (p == s.size() || s[p] < '0' || s[p] > '9')
                throw std::runtime_error("scroll speed must be a number");
            if (s[p++] != '0')
                while (p < s.size() && std::isdigit(static_cast<unsigned char>(s[p])))
                    ++p;
            if (p < s.size() && s[p] == '.')
            {
                ++p;
                size_t digits = p;
                while (p < s.size() && std::isdigit(static_cast<unsigned char>(s[p])))
                    ++p;
                if (p == digits)
                    throw std::runtime_error("invalid scroll fraction");
            }
            if (p < s.size() && (s[p] == 'e' || s[p] == 'E'))
            {
                ++p;
                if (p < s.size() && (s[p] == '+' || s[p] == '-'))
                    ++p;
                size_t digits = p;
                while (p < s.size() && std::isdigit(static_cast<unsigned char>(s[p])))
                    ++p;
                if (p == digits)
                    throw std::runtime_error("invalid scroll exponent");
            }
            double v = std::strtod(s.substr(begin, p - begin).c_str(), nullptr);
            if (!std::isfinite(v) || v < 1.0 || v > 4.0)
                throw std::runtime_error("scroll.x and scroll.y must be 1.0 through 4.0");
            return static_cast<float>(v);
        }

      public:
        explicit Parser(const std::string &input) : s(input)
        {
        }

        Config parse()
        {
            if (s.size() > 8192)
                throw std::runtime_error("camo.json exceeds 8KB");
            Config cfg;
            std::set<std::string> keys;
            need('{');
            if (!take('}'))
                for (;;)
                {
                    auto key = str();
                    need(':');
                    if (!keys.insert(key).second)
                        throw std::runtime_error("duplicate camo.json key");
                    if (key == "name")
                        cfg.name = str();
                    else if (key == "animation")
                        cfg.animation = str();
                    else if (key == "scroll")
                    {
                        std::set<std::string> axes;
                        need('{');
                        if (!take('}'))
                            for (;;)
                            {
                                auto axis = str();
                                need(':');
                                if (!axes.insert(axis).second)
                                    throw std::runtime_error("duplicate scroll axis");
                                if (axis == "x")
                                    cfg.x = speed();
                                else if (axis == "y")
                                    cfg.y = speed();
                                else
                                    throw std::runtime_error("unknown scroll axis");
                                if (take('}'))
                                    break;
                                need(',');
                            }
                    }
                    else
                        throw std::runtime_error("unknown camo.json key: " + key);
                    if (take('}'))
                        break;
                    need(',');
                }
            ws();
            if (p != s.size())
                throw std::runtime_error("trailing camo.json data");
            if (cfg.name.empty() || cfg.name.size() > 64)
                throw std::runtime_error("name must be 1-64 UTF-8 bytes");
            if (cfg.animation != "scroll")
                throw std::runtime_error("animation must be scroll");
            return cfg;
        }
    };
} // namespace CamoConfig
