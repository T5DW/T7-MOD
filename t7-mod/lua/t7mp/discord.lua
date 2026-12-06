-- T7MP-MOD Discord state bridge. Engine reads stay on the LUI timer thread.
if not CoD or not Engine or not LUI then
    return
end
CoD.T7MPMod = CoD.T7MPMod or {
}
local mod = CoD.T7MPMod
local s = mod.discord or {
};
mod.discord = s

local function call(fn, ...)
    if type(fn) ~= 'function' then
        return nil
    end
    local ok, value = pcall(fn, ...);
    if ok then
        return value
    end
end

local function dvar(name)
    local v = call(Engine.GetDvarString, name);
    return v ~= '' and v or nil
end

local function ref(value)
    value = tostring(value or 'unknown')
    if #value > 64 or string.find(value, '[^%w_]') then
        return 'unknown'
    end
    return value
end

local function hex(value)
    value = tostring(value or '')
    if #value > 96 then
        return '-'
    end
    value = string.gsub(value, '[%c]', ' ')
    if value == '' then
        return '-'
    end
    return (string.gsub(value, '.', function(c)
        return string.format('%02x', string.byte(c))
    end))
end
local modes = {
    tdm = 'Team Deathmatch',
    dm = 'Free-for-All',
    ffa = 'Free-for-All',
    dom = 'Domination',
    sd = 'Search and Destroy',
    dem = 'Demolition',
    ctf = 'Capture the Flag',
    conf = 'Kill Confirmed',
    hardpoint = 'Hardpoint',
    koth = 'Hardpoint',
    gun = 'Gun Game'
}

local function label(value)
    local text = call(Engine.Localize, value)
    return text and text ~= '' and text or value
end

local function inLobby()
    local global = call(Engine.GetGlobalModel)
    local model = global and call(Engine.GetModel, global, 'lobbyRoot.lobbyNav')
    local nav = model and call(Engine.GetModelValue, model)
    for _, target in pairs(LobbyData and LobbyData.UITargets or {
    }) do
        if type(target) == 'table' and target.id == nav then
            return string.find(string.lower(target.name or ''), 'lobby', 1, true) ~= nil
        end
    end
    return false
end

local function tick()
    local active = call(Engine.IsInGame)
    local ingame = (active == true or active == 1) and call(Engine.GetCurrentMap) ~= 'core_frontend'
    local phase = ingame and 2 or inLobby() and 1 or 0
    local lobby = Enum and Enum.LobbyType and Enum.LobbyType.LOBBY_TYPE_GAME
    local map = ref(ingame and call(Engine.GetCurrentMap) or dvar('ui_mapname'))
    local mode = ref(ingame and (dvar('g_gametype') or call(Engine.GetCurrentGameType)) or dvar('ui_gametype'))
    local players = 0
    if ingame then
        local teams, seen = {
            0,
            1,
            2
        }, {
        }
        if Enum and Enum.team_t then
            teams = {
                Enum.team_t.TEAM_FREE or 0,
                Enum.team_t.TEAM_ALLIES or 1,
                Enum.team_t.TEAM_AXIS or 2
            }
        end
        for _, team in ipairs(teams) do
            if not seen[team] then
                seen[team] = true;
                players = players + math.max(0, tonumber(call(Engine.GetScoreboardTeamClientCount, team)) or 0)
            end
        end
    elseif phase == 1 and lobby then
        players = tonumber(call(Engine.GetLobbyClientCount, lobby)) or 0
    end
    local maximum = ingame and tonumber(call(Engine.GetDvarInt, 'sv_maxclients')) or nil
    if ( not maximum or maximum <= 0) and lobby then
        maximum = tonumber(call(Engine.GetLobbyMaxClients, lobby))
    end
    maximum = math.floor(math.max(0, math.min(64, maximum or 0)))
    players = math.floor(math.max(0, math.min(64, players)))
    if phase == 0 then
        players = 0;
        maximum = 0;
        map = 'unknown';
        mode = 'unknown'
    end
    local info = CoD.mapsTable and CoD.mapsTable[map]
    local mapName = info and label(info.mapName or map) or map
    local modeName = modes[mode] or mode
    local c = call(Engine.GetPrimaryController) or 0
    Engine.Exec(c, 't7mp_presence ' .. phase .. ' ' .. players .. ' ' .. maximum .. ' ' .. map .. ' ' .. mode .. ' ' .. hex(mapName) .. ' ' .. hex(modeName))
end
s.tick = tick
local root = LUI.roots and (LUI.roots.UIRootFull or LUI.roots.UIRoot0)
if root and root ~= s.root and LUI.UITimer and LUI.UITimer.newElementTimer then
    if s.timer then
        pcall(function()
            s.timer:close()
        end)
    end
    s.root = root
    s.timer = LUI.UITimer.newElementTimer(2000, false, function()
        local ok, err = pcall(tick)
        if not ok and not s.warned then
            s.warned = true;
            Engine.Exec(0, 't7mp_lualog Discord game-state bridge failed')
        end
    end)
    root:addElement(s.timer)
    pcall(tick)
end
