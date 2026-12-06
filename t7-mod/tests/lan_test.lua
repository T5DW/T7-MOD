local file = assert(arg[1])
local nav = {
    value = 2
};
local count = {
    value = 2
};
local serverRoot = {
};
local global = {
}
local calls, opened, joinCalls, accountCalls = {
}, 0, 0, 0
local network = 0
Engine = {
    GetPrimaryController = function()
        return 0
    end,
    Exec = function(c, s)
        calls[#calls + 1] = s
    end,
    GetGlobalModel = function()
        return global
    end,
    GetModel = function(parent, name)
        if name == "lobbyRoot.lobbyNav"then
            return nav
        elseif name == "serverListRoot"then
            return serverRoot
        elseif name == "count"then
            return count
        end
    end,
    GetModelValue = function(m)
        return m.value
    end,
    SetLobbyNetworkMode = function(mode)
        network = mode
    end,
    GetLobbyNetworkMode = function()
        return network
    end,
    SessionModeSetSystemLink = function(on)
        assert(on == true)
    end,
    IsInGame = function()
        return false
    end,
    LobbyServerListSetMainModeFilter = function(mode)
        assert(mode == 7)
    end,
    LobbyServerRefreshLocalServers = function(c, clear)
        assert(c == 0 and clear == true);
        calls[#calls + 1] = "refresh"
    end,
    LobbyServerListJoinServer = function(c, index)
        assert(c == 0 and index == 1);
        joinCalls = joinCalls + 1;
        return true
    end,
    ForceNotifyModelSubscriptions = function()
    end
}
Enum = {
    LobbyNetworkMode = {
        LOBBY_NETWORKMODE_LAN = 5
    },
    LobbyMainMode = {
        LOBBY_MAINMODE_MP = 7
    }
}
LobbyData = {
    UITargets = {
        UI_MAIN = {
            id = 1
        },
        UI_MPLOBBYONLINE = {
            id = 2
        },
        UI_MPLOBBYLANGAME = {
            id = 3,
            name = "MPLobbyLANGame"
        },
        UI_MPLOBBYONLINECUSTOMGAME = {
            id = 4
        }
    }
}
CoD = {
    T7MPMod = {
        nativeTest = {
            lastLobby = {
            }
        },
        accountTick = function()
            accountCalls = accountCalls + 1
        end
    }
}
LUI = {
    createMenu = {
        LobbyServerBrowserOverlay = function(c)
            return {
            }
        end
    },
    OverrideFunction_CallOriginalSecond = function()
    end
}
NavigateToLobby = function(menu, name, close, c)
    assert(name == "MPLobbyLANGame" and close == false and c == 0);
    calls[#calls + 1] = "navigate"
end
OpenPopup = function(menu, name, c)
    assert(name == "LobbyServerBrowserOverlay");
    opened = opened + 1;
    return LUI.createMenu[name](c)
end
JoinSystemLinkServer = function()
    error("old handler unexpectedly called")
end
setmetatable(_G, {
    __newindex = function(t, k, v)
        error("blocked global " .. k)
    end
})
dofile(file)
local m = CoD.T7MPMod;
local lan = m.lan
local rows = m.nativeTest.lanRows(0, 2, {
    {
        customId = "btnFindGame"
    },
    {
        customId = "btnQuit"
    }
})
assert(#rows == 3 and rows[1].customId == "t7mp_lan_find" and rows[2].customId == "t7mp_lan_host")
assert(lan.open(nil, 0));
assert(lan.pendingBrowser and opened == 0 and network == 5)
nav.value = 3;
m.accountTick(0);
assert(opened == 1 and not lan.pendingBrowser and accountCalls == 1)
rows = m.nativeTest.lanRows(0, 3, {
    {
        customId = "btnQuit"
    }
});
assert(#rows == 2 and rows[1].customId == "t7mp_lan_find")
assert( not JoinSystemLinkServer({
}, {
    gridInfoTable = {
        zeroBasedIndex = - 1
    }
}, 0));
assert(joinCalls == 0)
assert(JoinSystemLinkServer({
}, {
    gridInfoTable = {
        zeroBasedIndex = 1
    }
}, 0));
assert(joinCalls == 1)
local main = {
    {
        customId = "main"
    }
};
assert(m.nativeTest.lanRows(0, 1, main) == main and #main == 1)
local wrapper = LUI.createMenu.LobbyServerBrowserOverlay;
dofile(file);
assert(LUI.createMenu.LobbyServerBrowserOverlay == wrapper)
lan.status(0);
local counted = false;
for _, line in ipairs(calls)do
    if string.find(line, "discovered servers=2", 1, true)then
        counted = true
    end
end;
assert(counted)
print("PASS LAN: native mode, deferred lobby transition, browser refresh, native join, negative-index rejection, main-menu preservation and reload")
