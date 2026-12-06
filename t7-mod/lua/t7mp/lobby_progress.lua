-- Local progression extension. Native storage is provided by T7MP-MOD 0.21.
if not CoD or not Engine then
    return
end
CoD.T7MPMod = CoD.T7MPMod or {
}
local mod = CoD.T7MPMod
local p = mod.lobbyProgress or mod.savedLobbyProgress or {
    triple = 0,
    remaining = 0,
    milestone = 0,
    kills = 0,
    claims = 0
}
mod.lobbyProgress = p

local function controller(c)
    return c or (Engine.GetPrimaryController and Engine.GetPrimaryController()) or 0
end

local function rank()
    local s = mod.leveling
    local xp = s and s.xp or mod.savedXP or 0
    if s and s.rankFor then
        return s.rankFor(xp)
    end
    local r = 1
    while r < 60 and xp >= 250 * r * (r + 1) do
        r = r + 1
    end
    return r
end
mod.playerRank = rank

function mod.saveLobbyProgress(c)
    Engine.Exec(controller(c), string.format("t7mp_lobby_state %d %d %d %d %d",
    p.triple, p.remaining, p.milestone, p.kills, p.claims))
end

function mod.checkTripleMilestones(c)
    local reached = math.floor(rank() / 10)
    if reached <= p.milestone then
        return
    end
    p.triple = math.min(100000, p.triple + reached - p.milestone)
    p.milestone = reached
    mod.saveLobbyProgress(c)
end

function mod.playerXPMultiplier()
    if p.remaining > 0 then
        return 3
    end
    return mod.account and mod.account.seconds > 0 and 2 or 1
end

function mod.activateTripleToken(c)
    if p.triple < 1 or p.remaining > 0 or (mod.account and mod.account.seconds > 0) then
        return false
    end
    p.triple = p.triple - 1
    p.remaining = 900
    mod.saveLobbyProgress(c)
    return true
end

function mod.recordChallengeKills(count, c)
    p.kills = math.min(100000000, p.kills + math.max(0, math.floor(count)))
    mod.saveLobbyProgress(c)
end
mod.challengeDefinitions = {
    {
        title = "GET 25 KILLS",
        goal = 25,
        xp = 500,
        bit = 1
    },
    {
        title = "GET 100 KILLS",
        goal = 100,
        xp = 1500,
        bit = 2
    },
    {
        title = "REACH LEVEL 20",
        goal = 20,
        xp = 1000,
        bit = 4,
        rank = true
    }
}

function mod.challengeStatus(d)
    local value = d.rank and rank() or p.kills
    local claimed = math.floor(p.claims / d.bit) % 2 == 1
    return math.min(value, d.goal), claimed, value >= d.goal and not claimed
end

function mod.claimChallenge(index, c)
    local d = mod.challengeDefinitions[index]
    if not d or not mod.leveling then
        return false
    end
    local _, _, ready = mod.challengeStatus(d)
    if not ready then
        return false
    end
    local oldRank = rank()
    p.claims = p.claims + d.bit
    mod.leveling.xp = math.min(885000, mod.leveling.xp + d.xp)
    mod.saveLobbyProgress(c)
    Engine.Exec(controller(c), "t7mp_progress " .. math.floor(mod.leveling.xp))
    if rank() > oldRank and mod.rewardRank then
        mod.rewardRank(rank() - oldRank, c)
    end
    mod.checkTripleMilestones(c)
    return true
end
-- Runs on the existing 200 ms progression tick; menu time never consumes tokens.

function mod.lobbyProgressTick(c)
    mod.checkTripleMilestones(c)
    if Engine.milliseconds then
        local now = Engine.milliseconds()
        local inGame = Engine.IsInGame and Engine.IsInGame()
        if p.clock and p.wasInGame and inGame and p.remaining > 0 then
            p.fraction = (p.fraction or 0) + math.max(0, now - p.clock)
            local elapsed = math.floor(p.fraction / 1000)
            p.fraction = p.fraction % 1000
            if elapsed > 0 then
                local previous = p.remaining
                p.remaining = math.max(0, p.remaining - elapsed)
                if p.remaining == 0 or math.floor(previous / 5) ~= math.floor(p.remaining / 5) then
                    mod.saveLobbyProgress(c)
                end
            end
        end
        p.clock, p.wasInGame = now, inGame
        return
    end
    p.ticks = (p.ticks or 0) + 1
    if p.ticks < 5 then
        return
    end
    p.ticks = 0
    if Engine.IsInGame and Engine.IsInGame() and p.remaining > 0 then
        p.remaining = p.remaining - 1
        if p.remaining == 0 or p.remaining % 5 == 0 then
            mod.saveLobbyProgress(c)
        end
    end
end
