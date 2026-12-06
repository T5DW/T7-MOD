-- Bridge saved local progression into the beta's normal weapon level/attachment queries.
-- Required weapon ranks are zero based; GetItemAttachmentRank is completed rank,
-- so the stock UI describes its requirement as rank + 2.
if not CoD or not Engine then
    return
end
CoD.T7MPMod = CoD.T7MPMod or {
}
local mod = CoD.T7MPMod
local bridges = mod.weaponBridges or {
}
mod.weaponBridges = bridges

local function xp(item)
    item = tonumber(item)
    if not item or item <= 0 then
        return nil
    end
    if Engine.GetItemGroup then
        local group = tostring(Engine.GetItemGroup(item, 1) or "")
        if string.sub(group, 1, 7) ~= "weapon_" then
            return nil
        end
    end
    local weapons = mod.leveling and mod.leveling.weapons or mod.savedWeapons or {
    }
    return tonumber(weapons[item]) or 0
end
mod.weaponNativeRanks = mod.weaponNativeRanks or {
}

local function rank(item)
    local value = xp(item);
    if value == nil then
        return nil
    end
    local native = mod.weaponNativeRanks[tonumber(item)]
    if native and native.xp == value then
        return native.rank
    end
    local r = 1;
    while r < 30 and value >= 100 * r * (r + 1) do
        r = r + 1
    end
    return r - 1
end

local function hook(key, make)
    local current = Engine[key]
    if type(current) ~= "function" or current == bridges[key] then
        return
    end
    bridges.originals = bridges.originals or {
    }
    bridges.originals[key] = bridges.originals[key] or current
    local wrapper = make(bridges.originals[key])
    local ok = pcall(function()
        Engine[key] = wrapper
    end)
    if ok then
        bridges[key] = wrapper
    else
        mod.weaponBridgeWarnings = mod.weaponBridgeWarnings or {
        }
        if not mod.weaponBridgeWarnings[key] then
            mod.weaponBridgeWarnings[key] = true;
            Engine.Exec(0, "t7mp_lualog Could not install weapon progression query: " .. key)
        end
    end
end
hook("GetGunCurrentRank", function(original)
    return function(c, item, ...)
        local r = rank(item);
        if r ~= nil then
            return r
        end;
        return original(c, item, ...)
    end
end)
hook("GetGunStableRank", function(original)
    return function(c, item, ...)
        local r = rank(item);
        if r ~= nil then
            return r
        end;
        return original(c, item, ...)
    end
end)
hook("GetGunPrevRankXP", function(original)
    return function(c, item, ...)
        local native = mod.weaponNativeRanks[tonumber(item)];
        if native and native.xp == xp(item) then
            return original(c, item, ...)
        end
        local r = rank(item);
        if r ~= nil then
            return 100 * r * (r + 1)
        end;
        return original(c, item, ...)
    end
end)
hook("GetGunNextRank", function(original)
    return function(c, item, ...)
        local native = mod.weaponNativeRanks[tonumber(item)];
        if native and native.xp == xp(item) then
            return original(c, item, ...)
        end
        local r = rank(item);
        if r ~= nil then
            return math.min(29, r + 1)
        end;
        return original(c, item, ...)
    end
end)
hook("GetGunCurrentRankXP", function(original)
    return function(c, item, ...)
        local native = mod.weaponNativeRanks[tonumber(item)];
        if native and native.xp == xp(item) then
            return original(c, item, ...)
        end
        local r = rank(item);
        if r ~= nil then
            return 100 * (r + 1) * (r + 2)
        end;
        return original(c, item, ...)
    end
end)
hook("GetDStat", function(original)
    return function(c, group, item, key, ...)
        if type(group) == "string" and string.lower(group) == "itemstats" and key == "xp" then
            local value = xp(item);
            if value ~= nil then
                return value
            end
        end
        return original(c, group, item, key, ...)
    end
end)
-- This callback is also used by account.lua; retain the original for items
-- whose requirement cannot be read from this build.
mod.weaponAttachmentLocked = function(c, item, attachment, original, ...)
    if mod.account and mod.account.unlocked then
        return false
    end
    local r = rank(item)
    if r ~= nil and Engine.GetItemAttachmentRank then
        local ok, required = pcall(Engine.GetItemAttachmentRank, tonumber(item), attachment)
        required = ok and tonumber(required) or nil
        if required and required >= 0 then
            return r < required + 1
        end
    end
    return original(c, item, attachment, ...)
end
hook("IsItemAttachmentLocked", function(original)
    return function(c, item, attachment, ...)
        return mod.weaponAttachmentLocked(c, item, attachment, original, ...)
    end
end)

-- Write the exposed native multiplayer DDL XP node as well as the mod save.
-- Missing/read-only beta schemas are reported once; never write raw stat memory.
mod.syncWeaponXP = function(c, item, value)
    if item == 2001 or item == 2002 then return false end
    if not Engine.GetPlayerStats then
        return false
    end
    local ok, result = pcall(function()
        local stats = Engine.GetPlayerStats(c, CoD.STATS_LOCATION_NORMAL or 0, 1)
        local node = stats and stats.ItemStats and stats.ItemStats[item] and stats.ItemStats[item].xp
        if not node or not node.set or not node.get then
            return false
        end
        node:set(value)
        if tonumber(node:get()) ~= value then
            return false
        end
        local getRank = bridges.originals and bridges.originals.GetGunCurrentRank
        if getRank then
            local nativeRank = tonumber(getRank(c, item))
            if nativeRank and nativeRank >= 0 and nativeRank < 100 then
                mod.weaponNativeRanks[item] = {
                    xp = value,
                    rank = nativeRank
                }
            end
        end
        return true
    end)
    if not ok or not result then
        if not mod.weaponStatWarning then
            mod.weaponStatWarning = true;
            Engine.Exec(c, "t7mp_lualog Native weapon stat write unavailable in this beta profile - local progression queries remain active")
        end
        return false
    end
    return true
end
local c = Engine.GetPrimaryController and Engine.GetPrimaryController() or 0
for item, value in pairs(mod.leveling and mod.leveling.weapons or mod.savedWeapons or {
}) do
    mod.syncWeaponXP(c, item, value)
end

mod.weaponRankForXP = function(item, value)
    local native = mod.weaponNativeRanks[tonumber(item)]
    if native and native.xp == value then
        return native.rank + 1
    end
    local r = 1;
    while r < 30 and value >= 100 * r * (r + 1) do
        r = r + 1
    end;
    return r
end
