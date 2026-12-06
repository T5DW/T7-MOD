Current update: see UPDATE-0.23.txt for red Lua XP menus, mouse input, Add Bots and luarefresh.

# T7MP-MOD 0.6 — Aug 21, 2015 BO3 multiplayer beta

Close the game, then extract d3d11.dll and the entire .t7mp-mod folder beside BlackOps3.exe. Keep your existing .t7mp-mod files: the archive contains tools and examples, not a replacement settings profile. The startup marker must say build 0.6 / live registry only.

## 0.6 frontend and working bot-setup bridge

Install the new d3d11.dll AND .t7mp-mod/lua/t7mp/test.lua from this update while the game is closed. Keep the existing tools. lua/autorun.txt contains t7mp/test.lua. Restart the game; if reloading manually, use luaload t7mp/test. This is an update for 0.5/0.5.1, not a standalone game or replacement tool distribution.

Campaign, Nightmares/Campaign-Zombies and Zombies button rows are removed from the native lobby list. The main title's existing text label displays T7MP-MOD, including subsequent title-model updates. Other lobby titles such as Multiplayer are preserved.

Open Game Setup → ADD BOTS. The button is restored in the beta's existing flyout data source, including flyouts loaded later. The popup uses the beta's stock List1ButtonLarge_PH widget, native menu ownership, keyboard/controller actions and menu stack.

- TDM/team modes: ALLIES BOTS and AXIS BOTS are separate count controls.
- FFA (dm): one BOT COUNT control.
- Select a control, choose its count, and go back. The total is limited to 17 bots; existing server client limits still apply. Counts start at zero and remain in the current frontend state; no configuration files are overwritten.
- Start a local match as host. The DLL waits for the running server and 2 seconds of game time, then creates the requested bots through the verified native creator. Team bots are sent explicit allies/axis join responses; FFA bots use the game script's normal autoassignment. Class selection and alive-state verification use the existing join queue.
- Repeated identical configuration and server ticks do not add duplicates. Map/client-array changes and time resets re-arm the plan. The server's g_gametype DVAR overrides stale frontend TDM/FFA selection.
- Existing manually added bots count toward the total and occupy capacity. Existing clients are not kicked when a count is lowered; use a fresh match for reductions/exact new team distributions. This does not continuously refill killed/disconnected bots or replace the game's AI scripts.

bot_status displays the stored plan, revision, application status and per-bot movement/session states. The internal bridge is t7mp_bots team <allies> <axis> or t7mp_bots ffa <count> 0; the Lua UI sends it automatically. Counts are applied only by a running local host server.

Tests cover strict globals, removed buttons, title updates, setup-menu insertion/late loading, TDM/FFA control counts and selections, total limit, count-to-command mapping, match-start delay, explicit team join events, mode authority and duplicate prevention. Actual beta visual behavior and live spawning still need an in-game session test. Lua errors are captured by the 0.5.1 error hook retained in this build.

## Native TEST button and Lua log window (0.5)

The included .t7mp-mod/lua/t7mp/test.lua adds TEST through this beta's existing CoD.LobbyMenus.AddButtonsForTarget / LobbyButtons data source. It uses the same stock list widget, navigation, focus, animation and menu lifetime as the surrounding entries. It appears in the main/mode-selection and MP online/LAN front menus, immediately before Quit where present. Other lobbies keep their original rows. The old root-level TEST overlay is closed when this script runs.

No stock game Lua asset is replaced. The integration was derived from the actual dumped ui/t6/lobby/lobbymenus.lua, ui/uieditor/datasources.lua and lobby selection-list widgets. The real UI factory here is LUI.createMenu.Lobby; mp/frontend/mplobby.lua is not assumed to be the build's stock main-menu asset.

lua/autorun.txt lists t7mp/test.lua. The DLL compiles listed files at startup, queues their initial execution, and retries ready autoruns after successful native Lua file execution on the same Lua state/thread. The script tolerates early startup and installs its native hooks only when the lobby definitions are ready. Repeated execution does not append duplicate TEST entries. Stock Lua table recreation is detected and hooked again. Lobby target changes and factory recreation report menu loads.

A Windows console titled T7MP-MOD - Lua log opens automatically. Minimize it to keep it available. Its lines include:

    [LUA] Loaded Lua File: D:\...\.t7mp-mod\lua\t7mp\test.lua
    [LUA] Executed Lua File: D:\...\.t7mp-mod\lua\t7mp\test.lua
    [LUA] Menu loaded: UI_MPLOBBYONLINE - native TEST button added
    [LUA] TEST button pressed

Loaded means the file hook supplied the bytes. Executed is printed only after the beta's native file executor returns success. Lua execution FAILED is printed on a false result; the game's own logger still owns detailed Lua VM errors. The same log-window text is appended to .t7mp-mod/assets/console/lua-runtime.log.

When already at a main menu, you can reload the helper manually:

    luaload t7mp/test

Installing the integration refreshes the native list through the beta's lobbyRoot.lobbyNav subscription. The callback logs TEST button pressed; edit state.onAction in test.lua to implement its behavior. t7mp_lualog is an internal command used to relay script messages to the log window.

Tool launches now write a header, Windows launch-error number and exit code to the tool logs. Missing hksc.exe/CoDLuaDecompiler.exe can no longer leave an unexplained empty log when the log itself is writable.

The native Lua helper compiles with T7 HKSC and passed mocked lifecycle/action/filter/reload tests in Lua 5.1. The DLL execution/autorun/logging integration and proxy smoke tests passed. The visual result and initial startup timing still need an actual beta session test.

## Bot joining
Start a local multiplayer match as host, select your team/class, then use:

    addbot 3
    bot_status

The native server command still creates test clients through SV_AddTestClient. New in 0.4: a delayed server VM tick sequence sends ChangeTeam / autoassign, then ChooseClass_InGame / class_assault, and checks the returned client's player movement state. It retries the join once and reports a timeout rather than falsely reporting a live spawn. It cancels stale clients and map-time resets. No health-only patch is used.

These BO3 menu identifiers come from later BO3 mod-tool scripts; the function addresses and VM notification ABI come from your beta dump. The join sequence passed mocked timing/state checks, but spawning in this beta's actual gametype has not been tested here. If a bot remains dead, bot_status prints each bot's connection, pm_type and session state. Creation alone does not mean a bot has joined a team or acquired a valid class.

## Lua: dump → edit → compile/load

    luadump

This enumerates currently loaded rawfile assets on the engine command thread, captures .lua assets, and decompiles them in a background worker. It also enables dumping when additional Lua assets are requested, so visit/open the relevant menu if its files have not loaded yet. It cannot dump assets which are absent or have never been loaded. Use lua_status for counts.

Original bytes: .t7mp-mod/lua-dump/mp/frontend/mplobby.luac
Editable output: .t7mp-mod/lua/mp/frontend/mplobby.lua

Existing editable files are preserved. Subsequent decompiler output is still available beside the original bytecode as mplobby.dec.lua. Decompilation reconstructs code; comments and original local variable names may be lost, and some control flow may need manual repair.

To dump one file, or stop automatic dumping:

    luadump mp/frontend/mplobby
    luadump off

Edit the file, then run:

    luaload mp/frontend/mplobby

The .lua extension is optional. lua/mp/frontend/mplobby.lua and .t7mp-mod/lua/mp/frontend/mplobby.lua are accepted too. The command reads exactly .t7mp-mod/lua/mp/frontend/mplobby.lua, compiles it with the bundled T7 HavokScript compiler, validates its bytecode header, stages a retained rawfile replacement, and queues the beta's native execlua file command. Compilation failure keeps the previous replacement. Successful command queueing is not a claim that the game's Lua execution succeeded; engine Lua errors still go to the game's logger.

Reopen the main/lobby menu to recreate visible elements after changing its definitions. Running a chunk does not automatically destroy existing menu instances or rebuild the screen. The internal asset must actually be lua/mp/frontend/mplobby.lua; follow the paths produced by luadump if this build names it differently.

Compiled replacements are cached under .t7mp-mod/lua-cache with the same relative path and used on later file requests/restarts when the editable file is not newer. Edit then run luaload again to refresh a cached replacement. New source files require luaload before they can be used as replacements; arbitrary uncompiled Lua is not handed to the game as bytecode.

    lua_status

Compiler/decompiler logs: .t7mp-mod/assets/console/lua-compile.log and lua-decompile.log. Tools are under .t7mp-mod/tools/lua/. This uses HavokScript T7, not stock luac or LuaJIT. The compiler → decompiler → compiler round trip was tested. Actual beta UI execution and bytecode acceptance remain untested in-game.

## DVAR completion: beta registry only
Completion is rebuilt from the running beta's DVAR pool and implemented mod commands. The old static list is no longer inserted into completion, and external AddName calls cannot add a DVAR missing from the live registry. Copied cheat maintenance code was removed. Previously saved completion lists are not imported.

The reference dump contains 3,444 DVAR hashes. All catalog hashes were checked against that exact pool; all 280 recovered names reproduce their stored beta hashes. Names shared with other CoD games can still appear if registered in this beta. Unknown names use native 0xHASH identifiers. dvars.json remains a reference snapshot; dumpdvars exports the running registry to .t7mp-mod/assets/dvars.tsv.

## Console controls and menus
Grave/backtick toggles input; Shift + grave toggles expanded output. Enter submits, Tab completes, Up/Down browse history, Escape closes. help lists commands. con_theme accepts reference, dark, light, amber, purple. Font controls include con_fontface Consolas, con_fontsize 16, con_fontweight 600. Font files come from Windows; the built-in font is the fallback.

Settings stay in assets/console/console.json and assets/player/settings.ini. fov sets the verified cg_fovScale; fps controls the mod's counter. A saved console title containing IW6 is migrated to T7MP-MOD.

    lui_openmenu MenuName 0
    lui_closemenu

These now compile a small Lua helper and execute its file through the Lua loader. Available LUI factories still need the right menu dependencies/context. Mainmenu editing through luaload is separate from instantiating an arbitrary LUI factory.

## Weapon definitions (August 21)

The mod creates `.t7mp-mod/assets/weapondef/weapondef.json` and adds names from the live weapon registry as zones load. Edit a weapon's base damage, fireRateRPM or magSize, save, and enter `loadef` in the mod console during a local hosted match. A null rate leaves special weapons with no normal firing interval alone. RPM is rounded to the nearest whole millisecond of firing delay. Attachments and range-based damage can still affect actual gameplay. File changes are detected during matches and applied on command. Use loadef again after a map change to reapply saved settings to fresh assets.

## GSC
On the Aug 21 prototype, place a standalone server script directly in `.t7mp-mod/gsc/`. Spaces and Unicode are supported in filenames. At server map startup the mod compiles each file with the bundled ACTS compiler, links it under a private script name, and lets the game run its zero-argument autoexec functions. Edits take effect on the next fresh map load. Example:

```gsc
function autoexec init()
{
    level.t7mp_mod_loaded = 1;
}
```

Use `gsc_list` to check whether standalone autorun is installed. The console reports each filename at link time. Compiler logs for standalone scripts are in `.t7mp-mod/gsc-cache/scripts/t7mp/`. A plain function without the autoexec flag does not start on its own. A standalone script can use stock dependencies already linked by the current map.

For optional replacements, keep the source in `.t7mp-mod/source/` so it only runs as a replacement. Existing manually compiled and staged replacements are still used at the next matching stock link. Preserve exports the game requires.

    gsc_compile myscript.gsc scripts/mp/existing_script.gsc
    gsc_load existing_file.gscc scripts/mp/existing_script.gsc

## Source and validation
Full proxy source: source/T7MP-MOD. Include patches.hpp from other files; compile patches.cpp once. See BOTS-AND-HOOKS.md for address evidence and utils::hook helpers. Vendored dependencies and their licenses are included. See THIRD-PARTY.md for tool provenance.

Build with MSVC x64, Windows SDK, CMake 3.24+:

    cmake -S . -B build -A x64
    cmake --build build --config Release

Tests: configure T7MP_BUILD_TESTS=ON. hook_test and bots_test cover protected writes/detours, command dispatch guards, staged team/class timing and live-state confirmation. lua_test takes a disposable fixture directory containing tools/lua/hksc.exe, CoDLuaDecompiler.exe and assets/console; it tests compile failures, replacements, loaded-asset enumeration, decompilation/recompilation and preservation of edits. T7MP_LUA_TEST_ROOT registers that fixture with CTest.

Release build, native helper tests, Lua integration tests and a D3D11 host with 160 presents, console toggle and resize passed. These are host/mocked tests, not an in-game beta test. The DLL remains pinned until process exit. Hot unloading and full D3D device replacement are unsupported.
