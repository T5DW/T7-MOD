-- The v0.6 frontend regression suite supersedes the v0.5 TEST-only checks.
local directory = assert(arg[0]:match("^(.*[/\\])"), "run using the tests/menu_test.lua path")
dofile(directory .. "frontend_test.lua")
