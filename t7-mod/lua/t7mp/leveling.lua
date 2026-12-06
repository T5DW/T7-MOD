-- T7MP-MOD 0.8: native popup presentation and local per-weapon progression.
if not CoD or not Engine or not LUI then
    return
end
CoD.T7MPMod = CoD.T7MPMod or {
}
local mod = CoD.T7MPMod
local s = mod.leveling or {
    xp = mod.savedXP or 0
}
mod.leveling = s
local XP_PER_KILL, MAX_RANK = 100, 60
s.weapons = s.weapons or mod.savedWeapons or {
}
s.weaponKills = s.weaponKills or {
}
s.pending = s.pending or {
}

local function threshold(rank)
    return 250 * (rank - 1) * rank
end

local function rankFor(xp)
    local rank = 1
    while rank < MAX_RANK and xp >= threshold(rank + 1) do
        rank = rank + 1
    end
    return rank
end

local function controller()
    return Engine.GetPrimaryController and Engine.GetPrimaryController() or 0
end

local function kills(c)
    if not Engine.GetScoreboardColumnHeader or not Engine.GetScoreboardPlayerData or
    not Engine.GetScoreboardTeamClientCount or not Engine.GetClientNum or
    not Enum or not Enum.scoreBoardColumns_e then
        return nil
    end
    local columns = Enum.scoreBoardColumns_e
    local killColumn
    for i = 0, 4 do
        local header = Engine.GetScoreboardColumnHeader(c, i)
        local text = string.lower(tostring(header or ""))
        local localized = Engine.Localize and string.lower(tostring(Engine.Localize(header or ""))) or ""
        if text == "kills" or text == "mpui_kills" or text == "menu_kills" or localized == "kills" then
            killColumn = columns["SCOREBOARD_COLUMN_" .. (i + 1)]
            break
        end
    end
    if not killColumn then
        return nil
    end
    local teams = {
        0,
        1,
        2
    }
    if Engine.GetTeamPositions and Engine.GetCurrentTeamCount then
        local positions = Engine.GetTeamPositions(c, Engine.GetCurrentTeamCount())
        if type(positions) == "table" then
            for _, position in ipairs(positions) do
                if position.team ~= nil then
                    teams[#teams + 1] = position.team
                end
            end
        end
    end
    local own = Engine.GetClientNum(c)
    local visited = {
    }
    for _, team in ipairs(teams) do
        if not visited[team] then
            visited[team] = true
            local count = tonumber(Engine.GetScoreboardTeamClientCount(team)) or 0
            for row = 0, math.min(count, 64) - 1 do
                local client = tonumber(Engine.GetScoreboardPlayerData(row, team, columns.SCOREBOARD_COLUMN_CLIENTNUM))
                if client == own then
                    return tonumber(Engine.GetScoreboardPlayerData(row, team, killColumn))
                end
            end
        end
    end
end

local function notify(c, notification)
    local queue = mod.queues and mod.queues[c]
    if queue and queue.t7mpEnqueue then
        queue:t7mpEnqueue(notification)
    elseif #s.pending < 32 then
        s.pending[#s.pending + 1] = notification
    end
end

local function weaponRank(xp, item)
    if item and mod.weaponRankForXP then
        return mod.weaponRankForXP(item, xp)
    end
    local rank = 1
    while rank < 30 and xp >= 100 * rank * (rank + 1) do
        rank = rank + 1
    end
    return rank
end

local function weaponTick(c)
    if mod.nativeWeaponEvents then
        Engine.Exec(c, "t7mp_poll_native_kills");
        return
    end
    if not Engine.GetItemCount or not Engine.GetItemGroup or not Engine.GetDStat then
        return
    end
    local count = math.min(tonumber(Engine.GetItemCount()) or 0, 512)
    local readAny = false
    for item = 0, count - 1 do
        local group = tostring(Engine.GetItemGroup(item, 1) or "")
        if string.sub(group, 1, 7) == "weapon_" then
            local ok, value = pcall(Engine.GetDStat, c, "itemstats", item, "stats", "kills", "statvalue")
            value = ok and tonumber(value) or nil
            if value and value >= 0 then
                readAny = true
                local previous = s.weaponKills[item]
                s.weaponKills[item] = value
                if previous and value > previous then
                    local oldXP = s.weapons[item] or 0
                    local oldRank = weaponRank(oldXP, item)
                    local xp = math.min(87000, oldXP + (value - previous) * XP_PER_KILL)
                    s.weapons[item] = xp
                    if mod.syncWeaponXP then
                        mod.syncWeaponXP(c, item, xp)
                    end
                    if weaponRank(xp, item) > oldRank then
                        -- Native queue expects the completed zero-based rank; it displays rank + 2.
                        notify(c, {
                            type = "WeaponLevelUp",
                            rank = weaponRank(xp, item) - 2,
                            itemIndex = item,
                            attachmentIndex = 0,
                            rewardXP = 0
                        })
                    end
                    Engine.Exec(c, "t7mp_weaponxp " .. item .. " " .. math.floor(xp))
                end
            end
        end
    end
    if not readAny and not s.weaponWarning then
        s.weaponWarning = true
        Engine.Exec(c, "t7mp_lualog Weapon leveling: native per-weapon kill counters unavailable; no guessed weapon XP awarded")
    end
end
-- Native obituary events carry the actual killing weapon, including delayed kills.
s.awardNativeWeapon = function(reference, count)
    if not Engine.GetItemIndexFromReference or not Engine.GetItemGroup then
        return
    end
    -- Reserve local progression IDs outside the prototype stock item catalog.
    local custom = {t5dw_msmc_mp=2001, t5dw_famas_mp=2002}
    local localItem = custom[reference]
    if localItem then
        count = tonumber(count) or 0
        if count < 1 or count > 256 then return end
        local before = s.weapons[localItem] or 0
        local applied = math.min(87000,before + XP_PER_KILL * math.floor(count))
        s.weapons[localItem]=applied
        local c = controller()
        Engine.Exec(c,"t7mp_weaponxp "..localItem.." "..applied)
        local newRank = weaponRank(applied)
        if newRank > weaponRank(before) then
            notify(c,{type="WeaponLevelUp",rank=newRank-2,customWeaponName=localItem==2001 and "MSMC" or "FAMAS",rewardXP=0})
        end
        return
    end
    local ok, value = pcall(Engine.GetItemIndexFromReference, reference, 1)
    local item = ok and tonumber(value) or nil
    if not item or item <= 0 then
        local short = string.gsub(reference, "_mp$", "")
        local found, result = pcall(Engine.GetItemIndexFromReference, short, 1)
        if found and tonumber(result) and tonumber(result) > 0 then
            item = tonumber(result)
        end
    end
    if ( not item or item <= 0) and Engine.GetItemCount and Engine.GetItemRef then
        local short = string.gsub(reference, "_mp$", "")
        for index = 1, math.min(tonumber(Engine.GetItemCount(0, 1)) or 0, 512) - 1 do
            local ref = tostring(Engine.GetItemRef(index) or "")
            if ref == reference or ref == short then
                item = index;
                break
            end
        end
    end
    if not item or item <= 0 then
        s.unmapped = s.unmapped or {
        };
        if not s.unmapped[reference] then
            s.unmapped[reference] = true;
            Engine.Exec(controller(), "t7mp_lualog Native weapon reference not in item table: " .. tostring(reference))
        end
        return
    end
    local group = tostring(Engine.GetItemGroup(item) or "")
    local guns = {
        weapon_smg = true,
        weapon_assault = true,
        weapon_cqb = true,
        weapon_lmg = true,
        weapon_sniper = true,
        weapon_pistol = true,
        weapon_launcher = true,
        weapon_special = true,
        weapon_shotgun = true
    }
    if not guns[group] then
        return
    end
    count = tonumber(count) or 0;
    if count < 1 or count > 256 then
        return
    end
    local c = controller()
    local old = s.weapons[item] or 0
    local oldRank = weaponRank(old, item)
    local xp = math.min(87000, old + math.floor(count) * XP_PER_KILL)
    s.weapons[item] = xp
    if mod.syncWeaponXP then
        mod.syncWeaponXP(c, item, xp)
    end
    s.nativeAwardLogged = s.nativeAwardLogged or {
    }
    if not s.nativeAwardLogged[item] then
        s.nativeAwardLogged[item] = true;
        Engine.Exec(c, "t7mp_lualog Native weapon XP awarded: " .. reference .. " item " .. item)
    end
    if weaponRank(xp, item) > oldRank then
        notify(c, {
            type = "WeaponLevelUp",
            rank = weaponRank(xp, item) - 2,
            itemIndex = item,
            attachmentIndex = 0,
            rewardXP = 0
        })
    end
    Engine.Exec(c, "t7mp_weaponxp " .. item .. " " .. math.floor(xp))
end

local function ghostsPopup(earned, c)
    local score = mod.scoreWidgets and mod.scoreWidgets[c]
    local root = (score and score.getParent and score:getParent()) or (LUI.roots and (LUI.roots.UIRootFull or LUI.roots.UIRoot0))
    if not root then
        return
    end
    if not s.ghosts or s.ghostRoot ~= root then
        if s.ghosts then
            pcall(function()
                s.ghosts:close()
            end)
        end
        local holder = LUI.UIElement.new()
        holder:setLeftRight(false, false, - 70, 210);
        holder:setTopBottom(false, false, - 92, - 18)

        local function line(left, top, bottom, value, r, g, b)
            local e = LUI.UIText.new();
            e:setLeftRight(true, true, left, left);
            e:setTopBottom(true, false, top, bottom)
            e:setTTF("fonts/UnitedSansSmCdBd_0.ttf");
            e:setRGB(r, g, b);
            e:setText(value)
            if Enum.LUIAlignment then
                e:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_CENTER)
            end
            holder:addElement(e);
            return e
        end
        s.ghostShadow = line(1, 2, 34, "", 0, 0, 0)
        s.ghostNumber = line(0, 0, 32, "", 0.95, 0.96, 0.98)
        line(1, 37, 56, "KILL", 0, 0, 0);
        line(0, 35, 54, "KILL", 0.92, 0.94, 0.96)
        holder:registerEventHandler("transition_complete_ghosts_hold", function(element, event)
            if not event.interrupted then
                element:beginAnimation("ghosts_fade", 220, false, false);
                element:setAlpha(0)
            end
        end)
        holder:setAlpha(0);
        root:addElement(holder);
        s.ghosts = holder;
        s.ghostRoot = root
    end
    s.ghosts:completeAnimation();
    s.ghostNumber:setText("+" .. earned);
    s.ghostShadow:setText("+" .. earned)
    s.ghosts:setAlpha(1);
    s.ghosts:beginAnimation("ghosts_hold", 650, false, false);
    s.ghosts:setAlpha(1)
    Engine.Exec(c, "t7mp_ghost_sound")
end

local function tick()
    local c = controller()
    if mod.lobbyProgressTick then
        mod.lobbyProgressTick(c)
    end
    if mod.accountTick then
        mod.accountTick(c)
    end
    if not Engine.IsInGame or not Engine.IsInGame() then
        if s.ghosts then
            s.ghosts:completeAnimation();
            s.ghosts:setAlpha(0)
        end
        s.lastKills = nil;
        s.match = nil;
        s.weaponKills = {
        };
        s.pending = {
        };
        return
    end
    local map = Engine.GetCurrentMap and Engine.GetCurrentMap() or ""
    local identity = tostring(c) .. ":" .. tostring(map)
    if s.match ~= identity then
        s.weaponKills = {
        }
    end
    local current = kills(c)
    if current and current >= 0 then
        if s.match ~= identity or s.lastKills == nil or current < s.lastKills then
            s.lastKills = current
        elseif current > s.lastKills then
            local earned = (current - s.lastKills) * XP_PER_KILL * (mod.playerXPMultiplier and mod.playerXPMultiplier() or ((mod.account and mod.account.seconds > 0) and 2 or 1))
            if mod.recordChallengeKills then
                mod.recordChallengeKills(current - s.lastKills, c)
            end
            local oldRank = rankFor(s.xp)
            s.xp = math.min(threshold(MAX_RANK), s.xp + earned)
            s.lastKills = current
            local score = mod.scoreWidgets and mod.scoreWidgets[c]
            if mod.xpStyle == "ghosts" then
                ghostsPopup(earned, c)
            elseif score and score.AddScoreFeed then
                score:AddScoreFeed("+" .. earned .. " XP")
            end
            if rankFor(s.xp) > oldRank then
                if mod.rewardRank then
                    mod.rewardRank(rankFor(s.xp) - oldRank, c)
                end
                notify(c, {
                    type = "RankUp",
                    rank = rankFor(s.xp) - 1,
                    prestige = 0,
                    unlockTokensAdded = 0
                })
            end
            Engine.Exec(c, "t7mp_progress " .. math.floor(s.xp))
        end
    end
    s.match = identity
    s.weaponTicks = (s.weaponTicks or 0) + 1
    if s.weaponTicks >= 5 then
        s.weaponTicks = 0;
        weaponTick(c)
    end
    local queue = mod.queues and mod.queues[c]
    if queue and queue.t7mpEnqueue then
        local pending = s.pending;
        s.pending = {
        }
        for _, notification in ipairs(pending) do
            queue:t7mpEnqueue(notification)
        end
    end
end
if s.version ~= 12 then
    if s.timer then
        pcall(function()
            s.timer:close()
        end)
    end
    if s.ghosts then
        pcall(function()
            s.ghosts:close()
        end);
        s.ghosts = nil
    end
    if s.panel then
        pcall(function()
            s.panel:close()
        end);
        s.panel = nil
    end
    s.timer = nil;
    s.root = nil;
    s.version = 12
end
if LUI.UITimer and LUI.UITimer.newElementTimer and LUI.roots then
    local root = LUI.roots.UIRootFull or LUI.roots.UIRoot0
    if root and s.root ~= root then
        if s.timer then
            pcall(function()
                s.timer:close()
            end)
        end
        s.root = root
        s.timer = LUI.UITimer.newElementTimer(200, false, function()
            local ok, err = pcall(tick)
            if not ok and not s.reported then
                s.reported = true;
                Engine.Exec(controller(), "t7mp_lualog Leveling: " .. tostring(err))
            end
        end)
        root:addElement(s.timer)
    end
end
s.rankFor, s.threshold, s.readKills, s.weaponRank, s.weaponTick = rankFor, threshold, kills, weaponRank, weaponTick
