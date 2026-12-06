local file = assert(arg[1])
local commands, events = {
}, {
}
local child = {
    id = "Lobby",
    getNextSibling = function()
    end
};
local screen = 4;
local navigation = 4
local root = {
    addElement = function()
    end,
    getFirstChild = function()
        return child
    end
}
Engine = {
    Exec = function(c, s)
        commands[#commands + 1] = s
    end,
    IsInGame = function()
        return false
    end,
    GetCurrentMap = function()
        return 'core_frontend'
    end,
    GetGlobalModel = function()
        return {
        }
    end,
    GetModel = function()
        return {
        }
    end,
    GetModelValue = function()
        return navigation
    end,
    SetLobbyNetworkMode = function(n)
        assert(n == 1)
    end,
    ForceLobbyUIScreen = function(n)
        screen = n
    end,
    GetLobbyUIScreen = function()
        return screen
    end,
    LuiVM_Event = function(name, args)
        events[#events + 1] = name;
        if name == 'open_main' then
            navigation = 0;
            child = {
                id = 'Lobby',
                getNextSibling = function()
                end
            }
        end
    end
}
CoD = {
};
Enum = {
    LobbyNetworkMode = {
        LOBBY_NETWORKMODE_LAN = 1
    }
};
LobbyData = {
    UITargets = {
        UI_MAIN = {
            id = 0
        }
    }
}
LUI = {
    roots = {
        UIRootFull = root
    },
    UITimer = {
        newElementTimer = function(ms, repeat_, fn)
            return {
                tick = fn,
                close = function(self)
                    self.closed = true
                end
            }
        end
    }
}
dofile(file);
local s = CoD.T7MPMod.startup26;
local timer = s.timer
for i = 1, 3 do
    timer.tick();
    assert( not s.done, "MP lobby falsely detected as main menu")
end
timer.tick();
timer.tick()
assert(s.done and timer.closed and events[1] == 'close_popup' and events[2] == 'open_main' and screen == 0)
local count = #events;
dofile(file);
assert(#events == count, 'autorun repeated navigation')
CoD.T7MPMod.startup26 = nil;
child = nil;
screen = 4;
navigation = 4
Engine.LuiVM_Event = function(name)
    events[#events + 1] = name
end
dofile(file);
s = CoD.T7MPMod.startup26;
timer = s.timer
for i = 1, 185 do
    timer.tick()
end
assert(s.done and s.attempts == 5 and timer.closed, 'startup must stop retrying')
print('PASS Aug26 startup: stock main event, connecting popup close, readiness, one-shot completion and bounded retries')
