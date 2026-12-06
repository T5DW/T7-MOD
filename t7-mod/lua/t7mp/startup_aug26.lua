-- Aug 26 beta: use the stock main-menu event after the frontend is ready.
if not CoD or not Engine or not LUI then
    return
end
CoD.T7MPMod = CoD.T7MPMod or {
}
local mod = CoD.T7MPMod
mod.startup26 = mod.startup26 or {
    tries = 0,
    attempts = 0
}
local s = mod.startup26
if s.done then
    return
end
local root = LUI.roots and (LUI.roots.UIRootFull or LUI.roots.UIRoot0)
if not root or not LUI.UITimer or not LUI.UITimer.newElementTimer then
    return
end

local function visible(element, depth, connecting)
    if not element or depth > 5 then
        return false
    end
    local id = string.lower(tostring(element.id or element.menuName or ''))
    if connecting and string.find(id, 'connecting', 1, true) then
        return true
    end
    if not connecting and (element.id == 'Lobby' or element.menuName == 'Lobby') then
        return true
    end
    if not element.getFirstChild then
        return false
    end
    local child = element:getFirstChild();
    local count = 0
    while child and count < 64 do
        if visible(child, depth + 1, connecting) then
            return true
        end
        child = child.getNextSibling and child:getNextSibling();
        count = count + 1
    end
    return false
end

local function stop(message)
    s.done = true
    if s.timer then
        s.timer:close();
        s.timer = nil
    end
    Engine.Exec(0, 't7mp_lualog ' .. message)
end

local function tick()
    if s.done then
        return
    end
    s.tries = s.tries + 1
    local map = Engine.GetCurrentMap and Engine.GetCurrentMap()
    if Engine.IsInGame and Engine.IsInGame() and map and map ~= '' and map ~= 'core_frontend' then
        stop('Aug 26 startup cancelled: already in a match');
        return
    end
    local main = LobbyData and LobbyData.UITargets and LobbyData.UITargets.UI_MAIN
    local global = Engine.GetGlobalModel and Engine.GetGlobalModel()
    local nav = global and Engine.GetModel and Engine.GetModel(global, 'lobbyRoot.lobbyNav')
    local navigation = nav and Engine.GetModelValue and Engine.GetModelValue(nav)
    local nativeScreen = Engine.GetLobbyUIScreen and Engine.GetLobbyUIScreen()
    -- The Lobby container is shared by UI_MAIN and MP lobbies; its presence is not evidence.
    local atMain = main and nativeScreen == main.id and navigation == main.id
    if atMain and not visible(root, 0, true) then
        local lan = Enum and Enum.LobbyNetworkMode and Enum.LobbyNetworkMode.LOBBY_NETWORKMODE_LAN
        if lan and Engine.SetLobbyNetworkMode then
            Engine.SetLobbyNetworkMode(lan)
        end
        stop('Main menu detected: UI_MAIN (' .. main.id .. ')');
        return
    end
    if s.tries > 180 then
        stop('Aug 26 main-menu startup timed out - check lua-runtime.log');
        return
    end
    local target = LobbyData and LobbyData.UITargets and LobbyData.UITargets.UI_MAIN
    if not target or not Engine.ForceLobbyUIScreen or not Engine.LuiVM_Event then
        return
    end
    if s.tries % 4 ~= 0 or s.attempts >= 5 then
        return
    end
    s.attempts = s.attempts + 1
    local network = Enum and Enum.LobbyNetworkMode and Enum.LobbyNetworkMode.LOBBY_NETWORKMODE_LAN
    if network and Engine.SetLobbyNetworkMode then
        Engine.SetLobbyNetworkMode(network)
    end
    Engine.LuiVM_Event('close_popup', {
        popupName = 'popup_connectingdw',
        controller = 0
    })
    Engine.ForceLobbyUIScreen(target.id)
    Engine.LuiVM_Event('open_main', {
    })
    Engine.Exec(0, 't7mp_lualog Aug 26 requested native main menu (attempt ' .. s.attempts .. ')')
end
s.tick = tick
if root ~= s.root then
    if s.timer then
        pcall(function()
            s.timer:close()
        end)
    end
    s.root = root
    s.timer = LUI.UITimer.newElementTimer(250, false, function()
        local ok, err = pcall(tick)
        if not ok then
            stop('Aug 26 startup error: ' .. tostring(err))
        end
    end)
    root:addElement(s.timer)
end
