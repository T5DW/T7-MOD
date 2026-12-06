# T7MP-MOD 0.6 validation

DLL SHA-256: a1ac273ff812833a3665028ef77209f1de8584b11d9600d443c1623f135b67c7

Passed:
- MSVC x64 Release build.
- Native hook/protection tests and existing command guards.
- Native bot-plan tests: delayed local-match creation; Allies/Axis and FFA destinations; unchanged revisions do not duplicate; live g_gametype overrides stale UI mode; invalid counts rejected.
- Strict-global Lua frontend tests: stock Campaign/Zombies rows removed, stock MP actions/order preserved, main title and later text updates replaced, native flyout row inserted once, late flyout definitions intercepted, two TDM selectors versus one FFA selector, count chooser and total limit, count-to-command mapping, repeated Lua loads, and in-match reloads cannot clear the frontend bot plan.
- T7 HKSC compiles the new Lua file.
- Existing Lua compile/decompile/recompile, error capture and logging integration tests.
- D3D11 smoke host: device creation, 160 presents, console toggle and resize.

Actual beta UI rendering/controller interaction and live bot spawning were not run. The native creator and notification offsets are from the uploaded beta, and the list/data-source/title layout is based on its dumped Lua. Match setup uses a running local host; absent/broken gametype bot scripts or unavailable client/team capacity can still prevent a live join, which bot_status reports.
