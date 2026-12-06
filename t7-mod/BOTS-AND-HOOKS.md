# BO3 beta bot command and shared offsets — v0.6

This supplement applies to bo3-dump.exe from the Aug 21, 2015 MP prototype. Addresses in patches.cpp are RVAs; the public variables in patches.hpp are resolved VAs using the current executable base. A preferred VA in IDA is 0x140000000 + RVA.

## Add bots
Start a local multiplayer match as host. Then open the mod console:

    bot_status
    addbot
    addbot 5

addbot defaults to one and accepts 1–17. It checks sv_running, server state 2 (active game), a valid client array and client limits. The creator returns null if it cannot create a client; successful results are reported separately, with entity slot numbers when available. Full servers are not expanded.

The command is no longer merely an unrecognized string passed to Cbuf. A guarded Cmd_ExecuteSingleCommand detour registers an actual native client/server command pair. Its client callback uses the engine's existing server-forwarding sentinel. The engine then calls SV_WaitServer and Cmd_ExecuteServerString through its own dispatch path before invoking our server callback. SV_AddTestClient is therefore called in the normal synchronized server-command context, not in Present or an arbitrary worker thread.

The verified creator is SV_AddTestClient at RVA 0x56CA90. The registered GSC addtestclient wrapper at 0x2CC400 calls it without arguments and pushes the returned entity into the VM. It checks free server slots, creates a test-client connection, initializes bot client data and enters the client into the server.

No distinct separately identified SV_AddBot routine was found. patches::SV_AddBot is explicitly a compatibility alias for patches::SV_AddTestClient, not a claim that another symbol was discovered. The new join queue waits 750 game milliseconds, sends a native GSC menuresponse for ChangeTeam/autoassign, waits another 750 ms, and sends ChooseClass_InGame/class_assault. It runs before the server script tick at RVA 0x176030, while the engine owns the VM context. It then checks gclient pm_type (offset +8) for normal (0); after 2.5 seconds it retries once. These menu identifiers are from later BO3 scripts and still require validation against the beta gametype. bot_status reports per-slot state for that purpose.

## patches.cpp / patches.hpp
Edit the numeric RVAs in patches.cpp. Include patches.hpp from any translation unit. Compile patches.cpp exactly once; do not include the .cpp in several files, because that duplicates definitions.

    #include "patches.hpp"
    #include "utils/hook.hpp"

    auto actual_address = patches::SV_AddTestClient;
    auto relative_offset = patches::rva::SV_AddTestClient;

Both CMake and xmake configurations already compile patches.cpp and utils/hook.cpp.

isonline is exposed as patches::isonline and patches::rva::isonline, but both are zero until a real offset is identified and entered. The illustrative 0x323672 value was not used as an address. Helpers reject address zero.

## Lua and join offsets added in 0.4

| Target | RVA | ABI / purpose |
|---|---|---|
| Scr_RunCurrentThreads | 0x176030 | void(int instance); tick hook used for pending bot joins |
| Scr_AddString | 0x173AB0 | void(int instance, const char*); pushes response then menu |
| G_Notify | 0x2F0DB0 | void(entity*, uint32 eventHash, int count); menuresponse hash 0xD2C577ED |
| G_RunFrame | 0x2AE790 | void(int levelTime); statically traced frame entry, not hooked |
| LevelTime | 0x6D39274 | game milliseconds; reset cancels pending bot work |
| Lua_FindRawFile | 0x4DB960 | RawFile*(const char*); rawfile layout name@0, size@8, data@16 |
| DB_EnumXAssets | 0x1D4A20 | void(int, callback(header,userdata), userdata, bool includeOverrides); rawfile type 0x2E |

The related timed enumerator at 0x1D48F0 has an additional timeout parameter; it is not called with the four-argument ABI. Address prologues are checked before installing hooks or enumerating. GSC VM calls are made on the server tick, not a worker or Present. Lua asset enumeration is pumped from the native command dispatcher; disk/tool jobs run on a worker.

## Useful future targets

| Function/target | RVA | Role / evidence |
|---|---|---|
| Cbuf_AddText | 0x53E420 | Appends text to the client command buffer; already runtime-tested by the user |
| Cmd_ExecuteSingleCommand | 0x53F320 | Tokenizes client command text, searches the native command list and invokes callbacks |
| Cmd_AddCommand | 0x53ED00 | Registers a client command in a caller-owned 40-byte command node |
| Cmd_AddServerCommand | 0x53ED70 | Same registration pattern for the server command list |
| Cmd_ServerForwardStub | 0x53E410 | Sentinel recognized by client dispatcher; do not call it expecting forwarding by itself |
| Cmd_ExecuteServerString | 0x53F1A0 | Tokenizes a string and invokes a registered server command |
| SV_WaitServer | 0x5768E0 | Server synchronization used by the native command dispatcher |
| SV_AddTestClient | 0x56CA90 | Native creation path behind GSC addtestclient; inferred void*() signature |
| SV_IsTestClient | 0x56E410 | Checks the test-client flag for a client index; inferred bool(int) signature |
| SV_DropClient | 0x56D930 | Disconnect routine called with client, reason, and flags; verify the full ABI before calling |
| Dvar_FindVar | 0x5BE920 | Name/hash lookup |
| Dvar_ValueToString | 0x5BE330 | Formats current DVAR value |
| Scr_LinkObject | 0x160430 | Compiled VM 1A object linker used by the script replacement integration |
| GSC_BotSetGoal | 0x241A20 | Registered GSC bot navigation wrapper |
| GSC_BotTapButton | 0x242120 | Registered GSC bot action wrapper |
| GSC_BotTakeManualControl | 0x2420A0 | Registered GSC bot manual-control wrapper |
| GSC_BotReleaseManualControl | 0x241930 | Registered GSC bot release-control wrapper |

The GSC entries require a valid script VM context and entity reference; they are not simple native functions taking a position/button directly. They are useful hook/research targets. Hooking them can reveal the native implementations they call.

## utils::hook

The spelling is utils::hook, with two colons. Provided helpers:

- read(address, buffer, size): checked reads from the current process.
- set<T>(address, value): writes a trivially copyable value.
- write(address, bytes, size) and nop(address, count): checked local-memory patches with protection restoration and instruction-cache flush.
- call(address, destination) and jump(address, destination): five-byte relative branches; reject out-of-range destinations. Verify instruction boundaries and overwritten bytes first.
- detour: MinHook-backed function hook with a relocated original trampoline. Check create/enable/disable/clear return values. Keep the object alive while its hook is installed. Explicitly clear it when you want to remove it; there is no automatic unload-time teardown.

Do not patch instruction bytes until the target, expected bytes, overwrite length and execution context are understood. A central name does not establish a function's full signature.

Example forwarding detour on the DVAR lookup (does not alter values):

    #include "patches.hpp"
    #include "utils/hook.hpp"

    namespace {
        utils::hook::detour lookup_hook;
        using find_t = void*(__fastcall*)(const char*);

        void* __fastcall lookup_stub(const char* name)
        {
            return lookup_hook.original<find_t>()(name);
        }
    }

    bool install_lookup_hook()
    {
        if (!patches::verify(patches::signatures::Dvar_FindVar))
            return false;
        return lookup_hook.create(patches::Dvar_FindVar,
                                  reinterpret_cast<void*>(lookup_stub));
    }

## Verification and limits
The Release x64 proxy compiled and passed the standalone D3D11 forwarding/toggle/resize smoke test. Mock tests verified native client/server registration, deferred requests, argument validation, inactive-host/signature guards, and partial-capacity failure. Hook helper tests verified cross-region memory protection restoration and a live local detour/trampoline/restore cycle.

The addbot integration has not been exercised inside the actual beta game. Its creator and dispatch path were statically traced from the uploaded binary. This build does not claim the bots menu is unlocked or that missing game-script team/spawn logic has been repaired.

Reproduce tests with CMake -DT7MP_BUILD_TESTS=ON, build, then ctest --test-dir build -C Release --output-on-failure.

## 0.5 Lua execution and native menu lifecycle

Lua_ExecFile at RVA 0x4D4DB0 is bool(void* luaState, const char* filename). Its loadfile/pcall status and boolean return were traced in this dump. The hook preserves that result, logs loose-file success/failure and runs prepared autoruns through the original executor on the same calling thread/state. It never invokes the VM from the compiler worker. Direct execute results are distinct from rawfile lookups in the log.

Native TEST inserts one row in the beta LobbyButtons source by wrapping CoD.LobbyMenus.AddButtonsForTarget. It preserves the stock target mapping, actions and surrounding rows. Lobby factory recreation, target changes, stock-table reassignment and duplicate-free script reloads are handled in lua/t7mp/test.lua.

## 0.6 frontend bot plan

The native command dispatcher recognizes t7mp_bots team <allies> <axis> and t7mp_bots ffa <count> 0. It validates counts (0-17 total) and stores a revisioned plan. Scr_RunCurrentThreads dispatch runs join processing before plan application; after 2 seconds of a local match, a new plan creates clients and queues explicit allies/axis or FFA autoassignment. Identical revisions are applied once per server epoch. Client-array changes, inactive server observations and game-time rollback reset the epoch. The verified g_gametype session DVAR hash 0xDBC1DECD is read from the beta pool (MP child) to recognize live tdm/dm instead of trusting stale UI state. No new offsets or guessed engine function prototypes were added.
