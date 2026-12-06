#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <cstring>
#include <cctype>
#include <algorithm>

namespace DiscordProtocol
{
    inline std::string quote(const std::string &s)
    {
        std::string r = "\"";
        const char *hex = "0123456789abcdef";
        for (unsigned char c : s)
        {
            if (c == '"' || c == '\\')
            {
                r += '\\';
                r += c;
            }
            else if (c < 32)
            {
                r += "\\u00";
                r += hex[c >> 4];
                r += hex[c & 15];
            }
            else
                r += c;
        }
        return r + '"';
    }

    inline std::string field(const std::string &json, const std::string &key)
    {
        // Read top-level string fields only; do not confuse nested data or escaped strings with
        // events.
        int depth = 0;
        for (size_t i = 0; i < json.size(); ++i)
        {
            char c = json[i];
            if (c == '{' || c == '[')
            {
                ++depth;
                continue;
            }
            if (c == '}' || c == ']')
            {
                --depth;
                continue;
            }
            if (c != '"')
                continue;
            std::string value;
            bool escaped = false;
            size_t j = i + 1;
            for (; j < json.size(); ++j)
            {
                char v = json[j];
                if (escaped)
                {
                    value += v;
                    escaped = false;
                }
                else if (v == '\\')
                    escaped = true;
                else if (v == '"')
                    break;
                else
                    value += v;
            }
            if (j == json.size())
                return {};
            i = j;
            if (depth != 1 || value != key)
                continue;
            size_t p = j + 1;
            while (p < json.size() && isspace(static_cast<unsigned char>(json[p])))
                ++p;
            if (p == json.size() || json[p++] != ':')
                continue;
            while (p < json.size() && isspace(static_cast<unsigned char>(json[p])))
                ++p;
            if (p == json.size() || json[p++] != '"')
                continue;
            std::string out;
            while (p < json.size() && json[p] != '"')
            {
                if (json[p] == '\\')
                    return {};
                out += json[p++];
            }
            return p < json.size() ? out : std::string{};
        }
        return {};
    }

    struct Frame
    {
        uint32_t opcode;
        std::string data;
    };

    inline std::vector<unsigned char> encode(uint32_t opcode, const std::string &json)
    {
        uint32_t n = static_cast<uint32_t>(json.size());
        std::vector<unsigned char> out(8 + n);
        memcpy(out.data(), &opcode, 4);
        memcpy(out.data() + 4, &n, 4);
        memcpy(out.data() + 8, json.data(), n);
        return out;
    }

    inline bool decode(std::vector<unsigned char> &buffer, std::vector<Frame> &frames)
    {
        size_t p = 0;
        while (buffer.size() - p >= 8)
        {
            uint32_t op, n;
            memcpy(&op, buffer.data() + p, 4);
            memcpy(&n, buffer.data() + p + 4, 4);
            if (n > 65536 || op > 4)
                return false;
            if (buffer.size() - p < 8ull + n)
                break;
            frames.push_back({op, std::string(reinterpret_cast<char *>(buffer.data() + p + 8), n)});
            p += 8 + n;
        }
        buffer.erase(buffer.begin(), buffer.begin() + p);
        return buffer.size() <= 65544;
    }

    struct Snapshot
    {
        int phase = 0, players = 0, maximum = 0;
        std::string map, mode, mapName, modeName;
    };

    inline std::string activity(const Snapshot &s, long long start)
    {
        std::string details = s.phase == 2   ? "In match | " + s.modeName
                              : s.phase == 1 ? "In multiplayer lobby"
                              : s.phase == 3 ? "Loading / changing menus"
                                             : "Main menu";
        std::string state = s.phase == 2   ? s.mapName
                            : s.phase == 1 ? "Choosing a match"
                                           : "T7MP-MOD";
        if (s.phase && s.maximum > 0)
            state +=
                " | " + std::to_string(s.players) + "/" + std::to_string(s.maximum) + " players";
        std::string out =
            "{\"type\":0,\"details\":" + quote(details) + ",\"state\":" + quote(state);
        if (s.phase == 2 && start > 0)
            out += ",\"timestamps\":{\"start\":" + std::to_string(start) + "}";
        if (s.phase && s.maximum > 0 && s.players > 0)
            out += ",\"party\":{\"size\":[" + std::to_string(s.players) + "," +
                   std::to_string(std::max(s.maximum, s.players)) + "]}";
        return out + "}";
    }
} // namespace DiscordProtocol
