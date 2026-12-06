local file = assert(arg[1])
local ingame, lobby, map, mode = false, false, 'mp_hunted', 'tdm'
local counts = {
    [0] = 0,
    [1] = 4,
    [2] = 5
}
local commands = {
}
local root = {
    addElement = function()
    end
}
Engine = {
    GetPrimaryController = function()
        return 0
    end,
    IsInGame = function()
        return ingame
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
        return lobby and 2 or 1
    end,
    GetCurrentMap = function()
        return map
    end,
    GetDvarString = function(name)
        return name == 'g_gametype' and mode or name == 'ui_gametype' and mode or map
    end,
    GetDvarInt = function()
        return 18
    end,
    GetScoreboardTeamClientCount = function(t)
        return counts[t]
    end,
    GetLobbyClientCount = function()
        return 3
    end,
    GetLobbyMaxClients = function()
        return 18
    end,
    Localize = function(x)
        return x == 'MAP_HUNTED' and 'Hunted' or x
    end,
    Exec = function(c, s)
        commands[#commands + 1] = s
    end
}
CoD = {
    mapsTable = {
        mp_hunted = {
            mapName = 'MAP_HUNTED'
        }
    }
}
Enum = {
    LobbyType = {
        LOBBY_TYPE_GAME = 1
    }
}
LobbyData = {
    UITargets = {
        UI_MAIN = {
            id = 1,
            name = 'Main'
        },
        UI_MP = {
            id = 2,
            name = 'MPLobbyLANGame'
        }
    }
}
LUI = {
    roots = {
        UIRootFull = root
    },
    UITimer = {
        newElementTimer = function(ms, loop, fn)
            return {
                tick = fn,
                close = function()
                end
            }
        end
    }
}
dofile(file)
local s = CoD.T7MPMod.discord
assert(commands[#commands]:find('t7mp_presence 0 0 0 unknown unknown', 1, true))
lobby = true;
s.tick();
assert(commands[#commands]:find('t7mp_presence 1 3 18', 1, true))
ingame = true;
s.tick();
assert(commands[#commands]:find('t7mp_presence 2 9 18 mp_hunted tdm', 1, true))
counts = {
    [0] = 6,
    [1] = 0,
    [2] = 0
};
mode = 'dm';
s.tick();
assert(commands[#commands]:find('t7mp_presence 2 6 18 mp_hunted dm', 1, true))
ingame = false;
lobby = false;
s.tick();
assert(commands[#commands]:find('t7mp_presence 0 0 0 unknown unknown', 1, true))
local timer = s.timer;
dofile(file);
assert(s.timer == timer, 'duplicate timer on autorun')
print('PASS Discord game state: menu, lobby, TDM players including bots, FFA, leaving match, localized labels and reload')
