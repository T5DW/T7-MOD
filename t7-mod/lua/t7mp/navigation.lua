-- Lobby targets are states of the shared Lobby menu, not LUI.createMenu factories.
if not CoD or not Engine or not LUI then
    return
end
CoD.T7MPMod = CoD.T7MPMod or {
}
local mod = CoD.T7MPMod
local s = mod.navigation or {
};
mod.navigation = s

local function log(text, c)
    text = string.gsub(tostring(text), '[;\r\n]', ' ')
    Engine.Exec(c or 0, 't7mp_lualog Navigation: ' .. text)
end

local function findLobby(element, depth)
    if not element or depth > 6 then
        return nil
    end
    if element.menuName == 'Lobby' or (element.id == 'Lobby' and type(element.menuName) == 'string') then
        return element
    end
    if not element.getFirstChild then
        return nil
    end
    local child = element:getFirstChild();
    local count = 0
    while child and count < 64 do
        local found = findLobby(child, depth + 1);
        if found then
            return found
        end
        child = child.getNextSibling and child:getNextSibling();
        count = count + 1
    end
end

local function resolve(name)
    for key, target in pairs(LobbyData and LobbyData.UITargets or {
    }) do
        if type(target) == 'table' and (string.lower(tostring(target.name or '')) == string.lower(name) or string.lower(tostring(key)) == string.lower(name)) then
            return target
        end
    end
end

local function finish(message)
    local p = s.pending;
    s.pending = nil
    if s.timer then
        s.timer:close();
        s.timer = nil
    end
    if message then
        log(message, p and p.controller)
    end
end

local function tick()
    local p = s.pending;
    if not p then
        return
    end
    p.tries = p.tries + 1
    local target = resolve(p.name)
    if not target then
        if p.tries >= 80 then
            finish('target is unavailable in this build: ' .. p.name)
        end;
        return
    end
    local current = Engine.GetLobbyUIScreen and Engine.GetLobbyUIScreen()
    if current == target.id then
        finish('lobby target selected: ' .. target.name);
        return
    end
    if p.tries >= 80 then
        finish('timed out selecting ' .. target.name .. ' - copy the native Lua error if one was logged');
        return
    end
    if p.sent then
        return
    end
    local select = LobbyData.UITargets.UI_MODESELECT
    if p.viaSent and select and current ~= select.id then
        return
    end
    local root = LUI.roots and (LUI.roots.UIRootFull or LUI.roots.UIRoot0 or LUI.roots.UIRoot)
    local menu = findLobby(root, 0)
    local navigate = NavigateToLobby or (CoD.LobbyBase and CoD.LobbyBase.NavigateToLobby)
    if not menu or type(navigate) ~= 'function' then
        return
    end
    local invalid = Enum and Enum.LobbyNetworkMode and Enum.LobbyNetworkMode.LOBBY_NETWORKMODE_INVALID or 0
    if target.networkMode ~= nil and target.networkMode ~= invalid and Engine.SetLobbyNetworkMode then
        Engine.SetLobbyNetworkMode(target.networkMode)
    end
    if not p.activated and Engine.ActivatePrimaryLocalClient then
        Engine.ActivatePrimaryLocalClient(p.controller);
        p.activated = true
    end
    local main = LobbyData.UITargets.UI_MAIN
    if main and select and current == main.id and target.name == 'MPLobbyLANGame' and not p.viaSent then
        navigate(menu, select.name, false, p.controller);
        p.viaSent = true
        log('preparing private LAN lobby through ' .. select.name, p.controller);
        return
    end
    if main and target.id == main.id and Engine.ForceLobbyUIScreen and Engine.LuiVM_Event then
        Engine.ForceLobbyUIScreen(main.id);
        Engine.LuiVM_Event('open_main', {
        })
    else
        navigate(menu, target.name, false, p.controller)
    end
    p.sent = true;
    log('requested ' .. target.name .. ' through the native lobby navigation flow', p.controller)
end
s.tick = tick

function s.open(name, controller)
    local map = Engine.GetCurrentMap and Engine.GetCurrentMap()
    if Engine.IsInGame and Engine.IsInGame() and map and map ~= 'core_frontend' and map ~= '' then
        log('return to the frontend before opening a lobby', controller);
        return false
    end
    if s.pending and string.lower(s.pending.name) == string.lower(name) and s.pending.controller == (controller or 0) then
        return true
    end
    finish()
    local boot = mod.startup26
    if boot and not boot.done then
        boot.done = true;
        if boot.timer then
            boot.timer:close();
            boot.timer = nil
        end
    end
    s.pending = {
        name = name,
        controller = controller or 0,
        tries = 0,
        sent = false
    }
    local root = LUI.roots and (LUI.roots.UIRootFull or LUI.roots.UIRoot0 or LUI.roots.UIRoot)
    if not root or not LUI.UITimer or not LUI.UITimer.newElementTimer then
        finish('frontend timer is not ready');
        return false
    end
    s.timer = LUI.UITimer.newElementTimer(250, false, function()
        local ok, err = pcall(tick);
        if not ok then
            finish('failed: ' .. tostring(err))
        end
    end)
    root:addElement(s.timer)
    local ok, err = pcall(tick);
    if not ok then
        finish('failed: ' .. tostring(err));
        return false
    end
    return true
end
