# Third-party software

- The console port is based on the source supplied by the user.
- ImGui 1.91.8 and MinHook 1.3.4: vendored source and licenses are in source/T7MP-MOD/vendor/.
- Atian Tools 3.3.0: unmodified acts.exe and acts-common.dll from https://github.com/ate47/atian-cod-tools/releases/tag/3.3.0 . Its license overview, MIT and GPL-3 texts are beside the compiler. Source for this exact release: https://github.com/ate47/atian-cod-tools/tree/3.3.0 . Dependency notices and upstream license links are listed in its LICENSE.md.
- Windows fonts are loaded from the user’s installed Fonts directory; no Windows font files are included.

- HKSC: https://github.com/Jake-NotTheMuss/hksc at afa5ace (full source in source/hksc-t7). Built for LUA_CODT6 + LUA_CODT7, 64-bit Windows target, UI64 enabled, float numbers, no structures/global memoization. MIT license in tools/lua/HKSC-COPYRIGHT.txt. The Windows lua_str2ui64 macro was corrected to accept its third (length) argument. No IW6 DVAR data is imported from this compiler.
- CoDLuaDecompiler 2.4.2: unmodified executable from https://github.com/JariKCoding/CoDLuaDecompiler/releases/tag/2.4.2 . MIT license in tools/lua/CoDLuaDecompiler-LICENSE.txt. Its source is available from the upstream repository. Decompilation may need manual repair and beta bytecode support is not guaranteed.
- BO3 menu identifier reference (later mod-tool scripts): https://github.com/zeroy99/bo3_modtools/blob/master/scripts/shared/shared.gsh and scripts/mp/bots/_bot_loadout.gsc. Those identifiers still need an actual beta gametype test.

- Native Game Setup API reference: https://github.com/Ezz-lol/boiii-free/blob/main/data/ui_scripts/frontend_menus/datasources_gamesettingsflyout_buttons.lua . The 0.6 popup, controls and backend bridge are implemented here; the beta schema itself was checked against the user-dumped DataSourceHelpers/ListSetup and LobbyButtons source.
