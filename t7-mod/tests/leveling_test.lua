local file = assert(arg[1])
CoD = {
    fonts = {
        Default = "font"
    }
}
local count, score, map, ingame, commands = 0, 0, "mp_test", true, {
}
local columns = {
    SCOREBOARD_COLUMN_CLIENTNUM = 10,
    SCOREBOARD_COLUMN_1 = 11,
    SCOREBOARD_COLUMN_2 = 12
}
Enum = {
    scoreBoardColumns_e = columns
}
Engine = {
    GetPrimaryController = function()
        return 0
    end,
    GetClientNum = function()
        return 7
    end,
    GetScoreboardColumnHeader = function(c, i)
        return i == 0 and "SCORE" or i == 1 and "MPUI_KILLS" or "DEATHS"
    end,
    Localize = function(x)
        return x
    end,
    GetScoreboardTeamClientCount = function(team)
        return team == 2 and 2 or 0
    end,
    GetScoreboardPlayerData = function(row, team, col)
        if col == 10 then
            return row == 1 and 7 or 8
        end;
        if row == 0 then
            return 90
        end;
        return col == 12 and count or score
    end,
    IsInGame = function()
        return ingame
    end,
    GetCurrentMap = function()
        return map
    end,
    Exec = function(c, s)
        commands[#commands + 1] = s
    end
}

local function element()
    return {
        setLeftRight = function()
        end,
        setTopBottom = function()
        end,
        setText = function(self, t)
            self.text = t
        end,
        setRGB = function()
        end,
        setAlpha = function()
        end,
        setFont = function()
        end,
        setTTF = function()
        end,
        setAlignment = function()
        end,
        completeAnimation = function()
        end,
        beginAnimation = function()
        end,
        registerEventHandler = function()
        end,
        addElement = function()
        end,
        close = function()
        end
    }
end
LUI = {
    UIElement = {
        new = element
    },
    UIText = {
        new = element
    },
    UITimer = {
        newElementTimer = function(ms, repeat_, fn)
            return {
                tick = fn,
                close = function()
                end
            }
        end
    },
    roots = {
        UIRootFull = element()
    }
}
dofile(file)
local s = CoD.T7MPMod.leveling
local notices, feed = {
}, {
}
CoD.T7MPMod.queues = {
    [0] = {
        t7mpEnqueue = function(self, n)
            notices[#notices + 1] = n
        end
    }
}
CoD.T7MPMod.scoreWidgets = {
    [0] = {
        AddScoreFeed = function(self, t)
            feed[#feed + 1] = t
        end
    }
}
s.timer.tick();
assert(s.xp == 0)
score = 1000;
s.timer.tick();
assert(s.xp == 0, "score awarded XP")
count = 1;
s.timer.tick();
assert(s.xp == 100 and commands[#commands] == "t7mp_progress 100")
s.timer.tick();
assert(s.xp == 100, "duplicate kill")
count = 6;
s.timer.tick();
assert(s.xp == 600 and s.rankFor(s.xp) == 2)
count = 0;
s.timer.tick();
assert(s.xp == 600, "reset awarded XP")
count = 1;
s.timer.tick();
assert(s.xp == 700)
ingame = false;
s.timer.tick();
ingame = true;
count = 20;
s.timer.tick();
assert(s.xp == 700, "new match retroactive XP")
assert(s.rankFor(742500) == 55)
local timer = s.timer;
dofile(file);
assert(s.timer == timer, "duplicate timer")
assert(#notices == 1 and notices[1].type == "RankUp" and notices[1].rank == 1)
assert(feed[1] == "+100 XP")
local gunKills = {
    [0] = 0,
    [1] = 0
}
Engine.GetItemCount = function()
    return 3
end
Engine.GetItemGroup = function(i)
    return i < 2 and "weapon_smg" or "lethal"
end
Engine.GetDStat = function(c, table_, i, a, b, d)
    assert(table_ == "itemstats" and a == "stats" and b == "kills" and d == "statvalue");
    return gunKills[i]
end
s.weaponTick(0);
gunKills[0] = 2;
s.weaponTick(0)
assert(s.weapons[0] == 200 and not s.weapons[1])
assert(notices[#notices].type == "WeaponLevelUp" and notices[#notices].itemIndex == 0 and notices[#notices].rank == 0)
s.weaponTick(0);
assert(s.weapons[0] == 200)
gunKills[0] = 0;
s.weaponTick(0);
assert(s.weapons[0] == 200)
Engine.GetDStat = function()
    error("unavailable")
end
s.weaponTick(0);
assert(s.weapons[0] == 200)
assert(s.weaponRank(87000) == 30)
CoD.T7MPMod.account = {
    seconds = 60
};
count = 21;
s.timer.tick();
assert(s.xp == 900, "Double XP token multiplier missing");
s.timer.tick();
assert(s.xp == 900, "Double XP duplicate award")
Engine.GetItemIndexFromReference = function(ref, mode)
    assert(mode == 1);
    return ref == "smg_test_mp" and 5 or 6
end
Engine.GetItemGroup = function(item)
    return item == 5 and "weapon_smg" or "lethal"
end
s.awardNativeWeapon("smg_test_mp", 1);
assert(s.weapons[5] == 100)
s.awardNativeWeapon("smg_test_mp", 1);
assert(s.weapons[5] == 200 and notices[#notices].type == "WeaponLevelUp" and notices[#notices].itemIndex == 5)
s.awardNativeWeapon("frag_grenade_mp", 10);
assert(s.weapons[6] == nil)
CoD.T7MPMod.nativeWeaponEvents = true
local prior = #commands;
s.weaponTick(0);
assert(commands[#commands] == "t7mp_poll_native_kills")
local xpBefore = s.xp
CoD.T7MPMod.xpStyle = "ghosts";
count = 22;
s.timer.tick();
assert(s.xp == xpBefore + 200, "Ghosts style changed progression")
assert(s.ghostNumber.text == "+200" and s.ghostShadow.text == "+200")
local sound = 0;
for _, cmd in ipairs(commands)do
    if cmd == "t7mp_ghost_sound"then
        sound = sound + 1
    end
end
s.timer.tick();
local after = 0;
for _, cmd in ipairs(commands)do
    if cmd == "t7mp_ghost_sound"then
        after = after + 1
    end
end;
assert(after == sound and sound == 1, "Ghost sound repeated without a new kill")
print("PASS leveling: own player, kills only, deduplication, rank, reset, reload")
-- Integration: the token multiplier applies to the real scoreboard kill-delta path.
dofile(file:gsub("leveling.lua$", "lobby_progress.lua"))
local mod = CoD.T7MPMod
mod.account = mod.account or {
}
mod.account.seconds = 0
mod.lobbyProgress.remaining = 900
local beforeTriple = s.xp
count = count + 1
s.timer.tick()
assert(s.xp == beforeTriple + 300, "3X token did not multiply player kill XP")
assert(mod.lobbyProgress.kills == 1, "Challenge did not record the same kill")
s.timer.tick()
assert(mod.lobbyProgress.kills == 1, "Challenge counted the same kill twice")
print("PASS 3X token and challenge integration with native scoreboard kill tracking")
