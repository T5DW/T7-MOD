local path = assert(arg[1])
local commands, inGame = {
}, false
CoD = {
    T7MPMod = {
        savedXP = 250 * 19 * 20,
        account = {
            seconds = 0
        }
    }
}
Engine = {
    Exec = function(c, cmd)
        commands[#commands + 1] = cmd
    end,
    IsInGame = function()
        return inGame
    end
}
dofile(path)
local m = CoD.T7MPMod
local p = m.lobbyProgress
m.checkTripleMilestones(0)
assert(p.triple == 2 and p.milestone == 2)
m.checkTripleMilestones(0)
dofile(path)
m.checkTripleMilestones(0)
assert(p.triple == 2, "Milestone rewarded twice after reload")
assert(m.activateTripleToken(0) and p.triple == 1 and p.remaining == 900)
assert( not m.activateTripleToken(0) and m.playerXPMultiplier() == 3)
for i = 1, 10 do
    m.lobbyProgressTick(0)
end
assert(p.remaining == 900, "Menu consumed token time")
inGame = true
for i = 1, 5 do
    m.lobbyProgressTick(0)
end
assert(p.remaining == 899)
for i = 1, 899 * 5 do
    m.lobbyProgressTick(0)
end
assert(p.remaining == 0 and m.playerXPMultiplier() == 1)
m.account.seconds = 100
assert( not m.activateTripleToken(0) and m.playerXPMultiplier() == 2)
m.account.seconds = 0
m.leveling = {
    xp = m.savedXP
}
m.recordChallengeKills(25, 0)
local value, claimed, ready = m.challengeStatus(m.challengeDefinitions[1])
assert(value == 25 and not claimed and ready)
local before = m.leveling.xp
assert(m.claimChallenge(1, 0))
assert(m.leveling.xp == before + 500)
assert( not m.claimChallenge(1, 0), "Challenge reward duplicated")
assert( not m.claimChallenge(2, 0), "Incomplete challenge paid")
assert(m.claimChallenge(3, 0))
assert(p.claims == 5)
assert(commands[#commands]:find("t7mp_progress", 1, true))
local now = 1000
Engine.milliseconds = function()
    return now
end
p.remaining = 900
m.lobbyProgressTick(0)
now = now + 1750
m.lobbyProgressTick(0)
assert(p.remaining == 899)
inGame = false
now = now + 1000
m.lobbyProgressTick(0)
now = now + 120000
m.lobbyProgressTick(0)
assert(p.remaining == 899, "Menu wall time consumed a token")
inGame = true
m.lobbyProgressTick(0)
now = now + 899000
m.lobbyProgressTick(0)
assert(p.remaining == 0)
print("PASS milestones, reload deduplication, 900 match seconds, no stacking, challenges and claim guards")
