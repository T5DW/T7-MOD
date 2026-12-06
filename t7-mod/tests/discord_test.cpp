#include "../discord_presence.cpp"
#include <cassert>
#include <iostream>

namespace Mod
{
    void QueueLine(const std::string &)
    {
    }
} // namespace Mod

static DiscordProtocol::Frame receive(HANDLE pipe)
{
    unsigned char head[8];
    DWORD n = 0;
    assert(ReadFile(pipe, head, 8, &n, nullptr) && n == 8);
    uint32_t op, size;
    memcpy(&op, head, 4);
    memcpy(&size, head + 4, 4);
    assert(size < 65536);
    std::string data(size, '\0');
    assert(ReadFile(pipe, data.data(), size, &n, nullptr) && n == size);
    return {op, data};
}

static void sendFrame(HANDLE pipe, uint32_t op, const std::string &data, bool split = false)
{
    auto bytes = DiscordProtocol::encode(op, data);
    DWORD n = 0;
    if (split)
    {
        assert(WriteFile(pipe, bytes.data(), 3, &n, nullptr));
        Sleep(10);
        assert(
            WriteFile(pipe, bytes.data() + 3, static_cast<DWORD>(bytes.size() - 3), &n, nullptr));
    }
    else
        assert(WriteFile(pipe, bytes.data(), static_cast<DWORD>(bytes.size()), &n, nullptr));
}

int main()
{
    using namespace DiscordProtocol;
    assert(quote("a\"\\\n") == "\"a\\\"\\\\\\u000a\"");
    assert(field("{\"data\":{\"evt\":\"WRONG\"}, \"evt\" : \"READY\"}", "evt") == "READY");
    std::vector<unsigned char> buffer;
    std::vector<Frame> frames;
    auto bytes = encode(1, "{\"evt\":\"READY\"}");
    buffer.insert(buffer.end(), bytes.begin(), bytes.begin() + 5);
    assert(decode(buffer, frames) && frames.empty());
    buffer.insert(buffer.end(), bytes.begin() + 5, bytes.end());
    assert(decode(buffer, frames) && frames.size() == 1 && buffer.empty());
    auto bad = encode(1, "");
    uint32_t tooBig = 100000;
    memcpy(bad.data() + 4, &tooBig, 4);
    frames.clear();
    assert(!decode(bad, frames));
    Snapshot state;
    state.phase = 2;
    state.players = 9;
    state.maximum = 18;
    state.modeName = "Team Deathmatch";
    state.mapName = "Hunted";
    auto act = activity(state, 123);
    assert(act.find("Hunted | 9/18 players") != std::string::npos &&
           act.find("[9,18]") != std::string::npos);
    state.phase = 0;
    state.players = 0;
    state.maximum = 0;
    auto menu = activity(state, 0);
    assert(menu.find("Main menu") != std::string::npos && menu.find("party") == std::string::npos &&
           menu.find("timestamps") == std::string::npos);
    assert(
        DiscordPresence::HandleCommand("t7mp_presence 2 9 18 mp_hunted tdm 48756e746564 54444d"));
    assert(DiscordPresence::snapshot.players == 9 && DiscordPresence::snapshot.mapName == "Hunted");
    DiscordPresence::HandleCommand("t7mp_presence 2 100 18 mp_hunted tdm 00 00");
    assert(DiscordPresence::snapshot.players == 9);
    const auto name = L"\\\\.\\pipe\\t7mp-rpc-test-" + std::to_wstring(GetCurrentProcessId());
    HANDLE server = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_WAIT,
                                     1, 65536, 65536, 1000, nullptr);
    assert(server != INVALID_HANDLE_VALUE);
    std::thread peer(
        [&]
        {
            BOOL connected = ConnectNamedPipe(server, nullptr);
            assert(connected || GetLastError() == ERROR_PIPE_CONNECTED);
            auto hello = receive(server);
            assert(hello.opcode == 0 && field(hello.data, "client_id") == "123456789012345678");
            sendFrame(server, 1, "{\"evt\":\"READY\"}", true);
            sendFrame(server, 3, "ping");
            auto pong = receive(server);
            assert(pong.opcode == 4 && pong.data == "ping");
            auto activity = receive(server);
            assert(activity.opcode == 1 && field(activity.data, "cmd") == "SET_ACTIVITY");
            auto nonce = field(activity.data, "nonce");
            sendFrame(server, 1,
                      "{\"cmd\":\"SET_ACTIVITY\",\"nonce\":" + quote(nonce) + ",\"evt\":null}");
            Sleep(50);
            sendFrame(server, 2, "{}");
            FlushFileBuffers(server);
            DisconnectNamedPipe(server);
            CloseHandle(server);
        });
    DiscordPresence::Session client;
    assert(client.open(name, "123456789012345678"));
    auto deadline = GetTickCount64() + 3000;
    while (!client.ready && GetTickCount64() < deadline)
    {
        assert(client.poll());
        Sleep(5);
    }
    assert(client.ready);
    // Drain the ping before publishing so the mock can check its response first.
    for (int i = 0; i < 10; ++i)
    {
        assert(client.poll());
        Sleep(5);
    }
    assert(client.publish(act));
    while (client.waiting && GetTickCount64() < deadline)
    {
        assert(client.poll());
        Sleep(5);
    }
    assert(!client.waiting);
    bool closed = false;
    while (GetTickCount64() < deadline)
    {
        if (!client.poll())
        {
            closed = true;
            break;
        }
        Sleep(5);
    }
    assert(closed);
    client.close();
    peer.join();
    assert(client.open(name, "123456789012345678") == false);
    std::cout << "PASS Discord IPC: handshake, fragmented frames, ping/pong, activity, "
                 "acknowledgement, remote close, reconnect failure, validation and menu clearing\n";
}
