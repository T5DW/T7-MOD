local file = assert(arg[1])
local screen = 0;
local calls = {
};
local logs = {
};
local network = 0
local owner = {
    id = 'Lobby',
    menuName = 'Lobby',
    getNextSibling = function()
    end
}
local root = {
    getFirstChild = function()
        return owner
    end,
    addElement = function()
    end
}
CoD = {
};
LUI = {
    roots = {
        UIRootFull = root
    },
    UITimer = {
        newElementTimer = function(ms, repeating, fn)
            return {
                tick = fn,
                close = function(self)
                    self.closed = true
                end
            }
        end
    }
}
Enum = {
    LobbyNetworkMode = {
        LOBBY_NETWORKMODE_INVALID = 0,
        LOBBY_NETWORKMODE_LAN = 1
    }
}
LobbyData = {
    UITargets = {
        UI_MAIN = {
            id = 0,
            name = 'Main',
            networkMode = 0
        },
        UI_MODESELECT = {
            id = 1,
            name = 'ModeSelect',
            networkMode = 0
        },
        UI_MPLOBBYLANGAME = {
            id = 310,
            name = 'MPLobbyLANGame',
            networkMode = 1
        }
    }
}
Engine = {
    Exec = function(c, text)
        logs[#logs + 1] = text
    end,
    GetLobbyUIScreen = function()
        return screen
    end,
    SetLobbyNetworkMode = function(mode)
        network = mode
    end,
    GetCurrentMap = function()
        return 'core_frontend'
    end,
    IsInGame = function()
        return false
    end
}
NavigateToLobby = function(menu, name, popup, controller)
    assert(menu == owner and not popup and controller == 0);
    calls[#calls + 1] = name
end
dofile(file);
local s = CoD.T7MPMod.navigation
assert(s.open('MPLobbyLANGame', 0));
assert(calls[1] == 'ModeSelect' and network == 1)
assert(s.open('MPLobbyLANGame', 0));
s.tick();
assert(#calls == 1, 'must wait for private lobby creation without duplicate requests')
screen = 1;
s.tick();
assert(calls[2] == 'MPLobbyLANGame')
s.tick();
assert(#calls == 2, 'duplicate game lobby request')
screen = 310;
s.tick();
assert( not s.pending)
assert(s.open('UI_MPLOBBYLANGAME', 0));
assert(#calls == 2 and not s.pending, 'already selected target should be a no-op')
screen = 0;
owner = nil;
assert(s.open('MPLobbyLANGame', 0));
assert(#calls == 2, 'no owning Lobby menu')
for i = 1, 85 do
    s.tick()
end;
assert( not s.pending, 'missing owner timed out')
owner = {
    id = 'Lobby',
    menuName = 'Lobby',
    getNextSibling = function()
    end
};
screen = 0
NavigateToLobby = function()
    error('native navigation failure')
end
assert( not s.open('MPLobbyLANGame', 0));
assert( not s.pending, 'caught navigation failure')
Engine.GetCurrentMap = function()
    return 'mp_hunted'
end;
Engine.IsInGame = function()
    return true
end
assert( not s.open('MPLobbyLANGame', 0), 'no lobby navigation during a match')
print('PASS lobby navigation: target vs factory, LAN setup, Main -> ModeSelect -> LAN game, no duplicates, missing owner, timeout, caught error and match guard')
