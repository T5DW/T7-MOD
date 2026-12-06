#include "discord_presence.hpp"
#include "discord_protocol.hpp"
#include "dvar.h"
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <mutex>
#include <thread>
#include <ctime>
#include <atomic>
#include <cctype>

namespace DiscordPresence
{
    namespace
    {
        std::mutex mutex;
        DiscordProtocol::Snapshot snapshot;
        ULONGLONG updated = 0;
        std::string status = "Not started";

        void setStatus(const std::string &s)
        {
            std::lock_guard lock(mutex);
            if (status != s)
            {
                status = s;
                Mod::QueueLine("^8[Discord] " + s);
            }
        }

        std::filesystem::path configPath()
        {
            wchar_t exe[32768]{};
            GetModuleFileNameW(nullptr, exe, 32768);
            return std::filesystem::path(exe).parent_path() / L".t7mp-mod/discord.ini";
        }

        struct Config
        {
            bool enabled = true;
            std::string id;
        };

        Config config()
        {
            auto path = configPath();
            std::error_code ec;
            if (!std::filesystem::exists(path, ec))
            {
                std::filesystem::create_directories(path.parent_path(), ec);
                std::ofstream out(path);
                out << "[Discord]\nenabled=1\napplication_id=\n";
            }
            wchar_t value[80]{};
            GetPrivateProfileStringW(L"Discord", L"application_id", L"", value, 80, path.c_str());
            Config c;
            c.enabled = GetPrivateProfileIntW(L"Discord", L"enabled", 1, path.c_str()) != 0;
            for (wchar_t w : value)
            {
                if (w < '0' || w > '9')
                {
                    c.id.clear();
                    return c;
                }
                c.id += static_cast<char>(w);
            }
            if (c.id.size() < 17 || c.id.size() > 20)
                c.id.clear();
            return c;
        }

        class Session
        {
            HANDLE pipe = INVALID_HANDLE_VALUE;
            std::vector<unsigned char> rx;

            bool transfer(bool write, void *bytes, DWORD n)
            {
                OVERLAPPED ov{};
                ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
                if (!ov.hEvent)
                    return false;
                DWORD done = 0;
                BOOL ok = write ? WriteFile(pipe, bytes, n, &done, &ov)
                                : ReadFile(pipe, bytes, n, &done, &ov);
                if (!ok && GetLastError() == ERROR_IO_PENDING)
                {
                    if (WaitForSingleObject(ov.hEvent, 1000) != WAIT_OBJECT_0)
                    {
                        CancelIoEx(pipe, &ov);
                        GetOverlappedResult(pipe, &ov, &done, TRUE);
                        ok = FALSE;
                    }
                    else
                        ok = GetOverlappedResult(pipe, &ov, &done, FALSE);
                }
                CloseHandle(ov.hEvent);
                return ok && done == n;
            }

          public:
            bool ready = false, waiting = false;
            ULONGLONG connectedAt = 0, sentAt = 0;
            std::string nonce;

            ~Session()
            {
                close();
            }

            void close()
            {
                if (pipe != INVALID_HANDLE_VALUE)
                {
                    CloseHandle(pipe);
                    pipe = INVALID_HANDLE_VALUE;
                }
                ready = false;
                waiting = false;
                rx.clear();
            }

            bool connected() const
            {
                return pipe != INVALID_HANDLE_VALUE;
            }

            bool send(uint32_t opcode, const std::string &data)
            {
                auto bytes = DiscordProtocol::encode(opcode, data);
                return transfer(true, bytes.data(), static_cast<DWORD>(bytes.size()));
            }

            bool open(const std::wstring &name, const std::string &id)
            {
                pipe = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                   OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
                if (pipe == INVALID_HANDLE_VALUE)
                    return false;
                connectedAt = GetTickCount64();
                if (send(0, "{\"v\":1,\"client_id\":" + DiscordProtocol::quote(id) + "}"))
                    return true;
                close();
                return false;
            }

            bool connect(const std::string &id)
            {
                for (int i = 0; i < 10; ++i)
                    if (open(L"\\\\?\\pipe\\discord-ipc-" + std::to_wstring(i), id))
                        return true;
                return false;
            }

            bool poll()
            {
                DWORD available = 0;
                if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr))
                    return false;
                if (available)
                {
                    if (available > 131088)
                        return false;
                    std::vector<unsigned char> data(available);
                    if (!transfer(false, data.data(), available))
                        return false;
                    rx.insert(rx.end(), data.begin(), data.end());
                }
                std::vector<DiscordProtocol::Frame> frames;
                if (!DiscordProtocol::decode(rx, frames))
                    return false;
                for (auto &f : frames)
                {
                    if (f.opcode == 2)
                        return false;
                    if (f.opcode == 3)
                    {
                        if (!send(4, f.data))
                            return false;
                        continue;
                    }
                    if (f.opcode != 1)
                        continue;
                    auto event = DiscordProtocol::field(f.data, "evt");
                    if (event == "ERROR")
                    {
                        setStatus("Discord rejected the RPC request; check Application ID / "
                                  "application access");
                        return false;
                    }
                    if (event == "READY")
                    {
                        ready = true;
                        setStatus("Connected; preparing presence");
                    }
                    if (waiting && DiscordProtocol::field(f.data, "nonce") == nonce &&
                        DiscordProtocol::field(f.data, "cmd") == "SET_ACTIVITY")
                    {
                        waiting = false;
                        setStatus("Rich Presence accepted by Discord");
                    }
                }
                auto now = GetTickCount64();
                return (ready || now - connectedAt < 10000) && (!waiting || now - sentAt < 10000);
            }

            bool publish(const std::string &activity)
            {
                static unsigned sequence = 0;
                nonce = std::to_string(GetCurrentProcessId()) + "-" + std::to_string(++sequence);
                std::string body = "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" +
                                   std::to_string(GetCurrentProcessId()) +
                                   ",\"activity\":" + activity +
                                   "},\"nonce\":" + DiscordProtocol::quote(nonce) + "}";
                if (!send(1, body))
                    return false;
                waiting = true;
                sentAt = GetTickCount64();
                return true;
            }
        };

        void run()
        {
            Session session;
            Config cfg;
            ULONGLONG nextConfig = 0, retry = 0, nextSend = 0;
            std::string last, match;
            long long matchStart = 0;
            for (;;)
            {
                auto now = GetTickCount64();
                if (now >= nextConfig)
                {
                    nextConfig = now + 5000;
                    auto next = config();
                    if (cfg.id != next.id || cfg.enabled != next.enabled)
                    {
                        if (session.ready)
                            session.publish("null");
                        session.close();
                        last.clear();
                        retry = 0;
                    }
                    cfg = next;
                }
                if (!cfg.enabled || cfg.id.empty())
                {
                    setStatus(
                        !cfg.enabled
                            ? "Disabled in discord.ini"
                            : "Set application_id in .t7mp-mod/discord.ini (app name: T7MP-MOD)");
                    Sleep(500);
                    continue;
                }
                if (!session.connected())
                {
                    if (now >= retry)
                    {
                        retry = now + 5000;
                        if (session.connect(cfg.id))
                        {
                            last.clear();
                            nextSend = 0;
                            setStatus("Waiting for Discord handshake");
                        }
                        else
                            setStatus("Waiting for desktop Discord");
                    }
                    Sleep(250);
                    continue;
                }
                if (!session.poll())
                {
                    session.close();
                    retry = now + 5000;
                    last.clear();
                    Sleep(250);
                    continue;
                }
                DiscordProtocol::Snapshot current;
                {
                    std::lock_guard lock(mutex);
                    if (updated && now - updated < 15000)
                        current = snapshot;
                    else
                        current.phase = 3;
                }
                auto key = current.phase == 2 ? current.map + ":" + current.mode : std::string{};
                if (key != match)
                {
                    match = key;
                    matchStart = key.empty() ? 0 : std::time(nullptr);
                }
                auto activity = DiscordProtocol::activity(current, matchStart);
                if (session.ready && !session.waiting && now >= nextSend && activity != last)
                {
                    if (session.publish(activity))
                    {
                        last = activity;
                        nextSend = now + 5000;
                    }
                    else
                    {
                        session.close();
                        retry = now + 5000;
                        last.clear();
                    }
                }
                Sleep(250);
            }
        }

        bool token(const std::string &s)
        {
            return !s.empty() && s.size() <= 64 &&
                   s.find_first_not_of(
                       "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") ==
                       std::string::npos;
        }

        bool unhex(const std::string &value, std::string &out)
        {
            if (value == "-")
            {
                out.clear();
                return true;
            }
            if (value.size() > 192 || value.size() % 2)
                return false;
            auto digit = [](char c)
            {
                return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
            };
            for (size_t i = 0; i < value.size(); i += 2)
            {
                int a = digit(value[i]), b = digit(value[i + 1]);
                if (a < 0 || b < 0)
                    return false;
                char c = static_cast<char>(a * 16 + b);
                if (static_cast<unsigned char>(c) < 32)
                    return false;
                out += c;
            }
            return true;
        }
    } // namespace

    void Start()
    {
        static std::once_flag once;
        std::call_once(once,
                       []
                       {
                           std::thread(
                               []
                               {
                                   try
                                   {
                                       run();
                                   }
                                   catch (...)
                                   {
                                       setStatus("RPC stopped after an internal error");
                                   }
                               })
                               .detach();
                       });
    }

    bool HandleCommand(const std::string &command)
    {
        if (command == "discord_status")
        {
            std::lock_guard lock(mutex);
            Mod::QueueLine("^7[Discord] " + status);
            Mod::QueueLine("^7[Discord] Config: " + configPath().u8string());
            return true;
        }
        if (command.rfind("t7mp_presence ", 0) != 0)
            return false;
        if (command.size() > 650)
            return true;
        std::istringstream in(command.substr(14));
        DiscordProtocol::Snapshot s;
        std::string mapLabel, modeLabel, extra;
        if (!(in >> s.phase >> s.players >> s.maximum >> s.map >> s.mode >> mapLabel >>
              modeLabel) ||
            (in >> extra) || s.phase < 0 || s.phase > 2 || s.players < 0 || s.players > 64 ||
            s.maximum < 0 || s.maximum > 64 || !token(s.map) || !token(s.mode) ||
            !unhex(mapLabel, s.mapName) || !unhex(modeLabel, s.modeName))
            return true;
        if (s.mapName.empty())
            s.mapName = s.map;
        if (s.modeName.empty())
            s.modeName = s.mode;
        if (s.maximum && s.players > s.maximum)
            s.maximum = s.players;
        std::lock_guard lock(mutex);
        snapshot = std::move(s);
        updated = GetTickCount64();
        return true;
    }
} // namespace DiscordPresence
