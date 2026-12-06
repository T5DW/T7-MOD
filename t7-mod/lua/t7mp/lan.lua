-- Native BO3 beta System Link / LAN browser integration.
if not CoD or not Engine or not LobbyData or not LobbyData.UITargets or not LUI then
    return
end
CoD.T7MPMod = CoD.T7MPMod or {
}
local mod = CoD.T7MPMod
local state = mod.nativeTest
if not state then
    return
end
mod.lan = mod.lan or {
}
local lan = mod.lan
local targets = LobbyData.UITargets

local function controller(c)
    return c or (Engine.GetPrimaryController and Engine.GetPrimaryController()) or 0
end

local function log(message, c)
    Engine.Exec(controller(c), "t7mp_lualog LAN: " .. message)
end

local function isLan(id)
    return targets.UI_MPLOBBYLANGAME and id == targets.UI_MPLOBBYLANGAME.id
end

local function isMP(id)
    for _, name in ipairs({
        "UI_MPLOBBYLANGAME",
        "UI_MPLOBBYONLINE",
        "UI_MPLOBBYONLINECUSTOMGAME"
    })do
        if targets[name] and targets[name].id == id then
            return true
        end
    end
    return false
end

local function nav()
    local model = Engine.GetModel(Engine.GetGlobalModel(), "lobbyRoot.lobbyNav")
    return model and Engine.GetModelValue(model)
end

function lan.ensure(c)
    if Engine.IsInGame and Engine.IsInGame() then
        log("Return to the lobby before changing network mode", c);
        return false
    end
    local mode = Enum and Enum.LobbyNetworkMode and Enum.LobbyNetworkMode.LOBBY_NETWORKMODE_LAN
    if mode == nil or not Engine.SetLobbyNetworkMode then
        log("Native LAN network-mode API unavailable", c);
        return false
    end
    if Engine.GetLobbyNetworkMode == nil or Engine.GetLobbyNetworkMode() ~= mode then
        Engine.SetLobbyNetworkMode(mode)
    end
    if Engine.SessionModeSetSystemLink then
        Engine.SessionModeSetSystemLink(true)
    end
    return true
end

local function filter()
    if Engine.LobbyServerListSetMainModeFilter and Enum.LobbyMainMode then
        Engine.LobbyServerListSetMainModeFilter(Enum.LobbyMainMode.LOBBY_MAINMODE_MP)
    end
end

local function installBrowser()
    if not LUI.createMenu or type(LUI.createMenu.LobbyServerBrowserOverlay) ~= "function" then
        return false
    end
    if LUI.createMenu.LobbyServerBrowserOverlay == lan.browserWrapper then
        return true
    end
    local original = LUI.createMenu.LobbyServerBrowserOverlay
    lan.browserWrapper = function(c)
        if not lan.ensure(c) then
            return
        end
        filter()
        local menu = original(c);
        lan.browser = menu
        filter()
        if Engine.LobbyServerRefreshLocalServers then
            Engine.LobbyServerRefreshLocalServers(controller(c), true)
        end
        LUI.OverrideFunction_CallOriginalSecond(menu, "close", function()
            if lan.browser == menu then
                lan.browser = nil
            end
        end)
        log("Native server browser opened; waiting for LAN host replies", c)
        return menu
    end
    LUI.createMenu.LobbyServerBrowserOverlay = lan.browserWrapper
    return true
end

local function browserReady(c)
    if installBrowser() then
        return true
    end
    local ok, err = pcall(require, "ui.uieditor.menus.Lobby.Common.Overlays.LobbyServerBrowserOverlay")
    if not ok then
        log("Cannot load native browser: " .. tostring(err), c);
        return false
    end
    if not installBrowser() then
        log("Native server browser factory is unavailable", c);
        return false
    end
    return true
end

function lan.host(menu, c)
    c = controller(c);
    menu = menu or state.lastLobby
    if not menu or not NavigateToLobby or not targets.UI_MPLOBBYLANGAME then
        log("Host menu is not ready", c);
        return false
    end
    if not lan.ensure(c) then
        return false
    end
    if not isLan(nav()) then
        NavigateToLobby(menu, targets.UI_MPLOBBYLANGAME.name or "MPLobbyLANGame", false, c)
    end
    log("LAN lobby selected. Configure the match and leave a free human slot before starting", c)
    return true
end

function lan.open(menu, c)
    c = controller(c);
    menu = menu or state.lastLobby
    if not menu then
        log("Open the multiplayer lobby first", c);
        return false
    end
    if not isLan(nav()) then
        lan.pendingBrowser = true;
        lan.pendingController = c
        if not lan.host(menu, c) then
            lan.pendingBrowser = false;
            return false
        end
        return true
    end
    if not lan.ensure(c) or not browserReady(c) then
        return false
    end
    local popup = OpenPopup(menu, "LobbyServerBrowserOverlay", c)
    return popup ~= nil
end

function lan.refresh(c)
    if not lan.ensure(c) then
        return
    end
    filter()
    if Engine.LobbyServerRefreshLocalServers then
        Engine.LobbyServerRefreshLocalServers(controller(c), true);
        log("Native LAN discovery refresh requested", c)
    end
end
if (mod.localInstance or 0) > 0 and CoD.LobbyBase and type(CoD.LobbyBase.BeginLANPlay) == "function" then
    if CoD.LobbyBase.BeginLivePlay ~= lan.beginWrapper then
        lan.beginWrapper = function(menu, c)
            return CoD.LobbyBase.BeginLANPlay(menu, c)
        end;
        CoD.LobbyBase.BeginLivePlay = lan.beginWrapper
    end
end

function lan.status(c)
    local root = Engine.GetModel(Engine.GetGlobalModel(), "serverListRoot")
    local count = root and Engine.GetModel(root, "count")
    local actual = count and Engine.GetModelValue(count) or 0
    local mode = Engine.GetLobbyNetworkMode and Engine.GetLobbyNetworkMode() or "unavailable"
    log("network mode=" .. tostring(mode), c)
    log("native discovered servers=" .. tostring(actual), c)
    log("LAN lobby=" .. tostring(isLan(nav())) .. ", local instance=" .. tostring(mod.localInstance or 0), c)
end

function state.lanRows(c, target, rows)
    if not isMP(target) then
        return rows
    end
    for i = #rows, 1, - 1 do
        local id = rows[i].customId
        if id == "btnFindGame" or id == "btnFindMatch" or id == "t7mp_lan_find" or id == "t7mp_lan_host" then
            table.remove(rows, i)
        end
    end

    local function insert(label, id, action)
        local at = #rows + 1;
        for i, row in ipairs(rows)do
            if row.customId == "btnQuit"then
                at = i;
                break
            end
        end
        table.insert(rows, at, {
            optionDisplay = label,
            customId = id,
            isLargeButton = true,
            isLastButtonInGroup = true,
            disabled = false,
            selected = false,
            action = action
        })
    end
    insert("FIND GAME / LAN", "t7mp_lan_find", function(menu, element, ctrl)
        return lan.open(menu, ctrl)
    end)
    if not isLan(target) then
        insert("HOST LAN GAME", "t7mp_lan_host", function(menu, element, ctrl)
            return lan.host(menu, ctrl)
        end)
    end
    if isLan(target) and lan.preparedTarget ~= target then
        lan.preparedTarget = target;
        lan.ensure(c)
    elseif not isLan(target) then
        lan.preparedTarget = nil
    end
    return rows
end
-- Preserve all stock join/reservation/session handling; validate the row index first.
if type(JoinSystemLinkServer) == "function" and JoinSystemLinkServer ~= lan.joinWrapper then
    lan.joinWrapper = function(menu, element, c)
        local index = element and element.gridInfoTable and element.gridInfoTable.zeroBasedIndex
        if type(index) ~= "number" or index < 0 or index ~= math.floor(index) then
            log("Select a valid server row", c);
            return false
        end
        if not Engine.LobbyServerListJoinServer then
            log("Native server join API unavailable", c);
            return false
        end
        local result = Engine.LobbyServerListJoinServer(controller(c), index)
        log(result and "Native LAN join request accepted" or "Native LAN join request rejected", c)
        return result
    end
    JoinSystemLinkServer = lan.joinWrapper
end
installBrowser()
if type(mod.accountTick) == "function" and mod.accountTick ~= lan.tickWrapper then
    local original = mod.accountTick
    lan.tickWrapper = function(c)
        original(c)
        if isLan(nav()) and not (Engine.IsInGame and Engine.IsInGame()) and Engine.GetLobbyNetworkMode and Engine.GetLobbyNetworkMode() ~= Enum.LobbyNetworkMode.LOBBY_NETWORKMODE_LAN then
            lan.ensure(c)
        end
        if lan.pendingBrowser and isLan(nav()) then
            lan.pendingBrowser = false;
            lan.open(state.lastLobby, lan.pendingController or c)
        end
    end
    mod.accountTick = lan.tickWrapper
end
if not lan.installed then
    lan.installed = true
    local model = Engine.GetModel(Engine.GetGlobalModel(), "lobbyRoot.lobbyNav")
    if model and Engine.ForceNotifyModelSubscriptions then
        Engine.ForceNotifyModelSubscriptions(model)
    end
    log("Native LAN lobby, Find Game browser and System Link join actions installed")
end
