local file = assert(arg[1])
local writes, raw = {
}, {
    xp = 0
}
local factor = 100
Engine = {
    GetPrimaryController = function()
        return 0
    end,
    GetItemGroup = function(i)
        return i == 9 and 'equipment' or 'weapon_smg'
    end,
    GetGunCurrentRank = function()
        local r = 0;
        while r < 29 and raw.xp >= factor * (r + 1) * (r + 2) do
            r = r + 1
        end;
        return r
    end,
    GetGunStableRank = function()
        return 0
    end,
    GetGunNextRank = function()
        return 1
    end,
    GetGunCurrentRankXP = function()
        return 200
    end,
    GetGunPrevRankXP = function()
        return 0
    end,
    GetDStat = function()
        return 'original'
    end,
    GetItemAttachmentRank = function(i, a)
        if a == 99 then
            return nil
        end;
        return a
    end,
    IsItemAttachmentLocked = function()
        return true
    end,
    Exec = function()
    end,
    GetPlayerStats = function()
        return {
            ItemStats = {
                [1] = {
                    xp = {
                        get = function()
                            return raw.xp
                        end,
                        set = function(self, x)
                            raw.xp = x;
                            writes[#writes + 1] = x
                        end
                    }
                }
            }
        }
    end
}
CoD = {
    T7MPMod = {
        savedWeapons = {
            [1] = 600
        },
        account = {
            unlocked = false
        }
    }
}
dofile(file)
local mod = CoD.T7MPMod
assert(Engine.GetGunCurrentRank(0, 1) == 2)
-- Native next-rank/XP queries are preserved when native stats are writable.
assert(Engine.GetGunNextRank(0, 1) == 1)
assert(Engine.GetGunStableRank(0, 1) == 2)
assert(Engine.GetDStat(0, 'itemstats', 1, 'xp') == 600)
assert(Engine.GetDStat(0, 'itemstats', 1, 'stats', 'kills') == 'original')
assert(Engine.GetDStat(0, 'itemstats', 9, 'xp') == 'original')
assert(raw.xp == 600, 'native XP node was not updated')
assert( not Engine.IsItemAttachmentLocked(0, 1, 1), 'level 3 attachment should unlock at level 3')
assert(Engine.IsItemAttachmentLocked(0, 1, 2), 'level 4 attachment unlocked early')
assert(Engine.IsItemAttachmentLocked(0, 1, 99), 'missing metadata must preserve native lock')
mod.account.unlocked = true;
assert( not Engine.IsItemAttachmentLocked(0, 1, 99));
mod.account.unlocked = false
mod.leveling = {
    weapons = {
        [1] = 1200
    }
}
assert(Engine.GetGunCurrentRank(0, 1) == 3)
assert( not Engine.IsItemAttachmentLocked(0, 1, 2))
assert(mod.syncWeaponXP(0, 1, 1200) and raw.xp == 1200)
local before = Engine.GetGunCurrentRank;
dofile(file);
assert(Engine.GetGunCurrentRank == before, 'reload duplicated hooks')
assert(Engine.GetGunCurrentRank(0, 1) == 3)
print('PASS weapon levels, native XP writes, attachment thresholds, missing metadata, UnlockAll, live updates, reload idempotence')

factor = 500;
assert(mod.syncWeaponXP(0, 1, 1200));
assert(Engine.GetGunCurrentRank(0, 1) == 1);
assert(mod.weaponRankForXP(1, 1200) == 2, 'popup rank must follow native curve');
print('PASS native rank differs from fallback curve and popup rank agrees')
