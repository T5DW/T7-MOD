local file = assert(arg[1])

local function elem()
    local e = {
        handlers = {
        },
        fadingOffQueue = false,
        timeUp = false,
        timeUpClip = false
    }

    function e:registerEventHandler(name, fn)
        self.handlers[name] = fn
    end

    function e:hasClip(name)
        return self.timeUpClip == true
    end

    function e:close()
        self.closed = true;
        self.model = nil
    end

    function e:setModel(m)
        self.model = m
    end

    function e:getModel()
        return self.model
    end

    function e:getLocalSize()
        return 348, 250
    end
    setmetatable(e, {
        __index = function(t, k)
            return function()
            end
        end
    })
    return e
end
local controllerModel = {
}
Engine = {
    GetModelForController = function()
        return controllerModel
    end,
    CreateModel = function(p, n)
        p[n] = p[n] or {
        };
        return p[n]
    end,
    SetModelValue = function(m, v)
        m.value = v
    end,
    IsVisibilityBitSet = function()
        return false
    end,
    Localize = function(v, n)
        return n and (v .. n) or v
    end,
    GetRankName = function(r)
        return "rank" .. r
    end,
    GetRankIcon = function(r, p)
        return "icon" .. r
    end,
    GetUnlockedItemsForLevel = function()
        return {
        }
    end,
    GetItemName = function(i)
        return "gun" .. i
    end,
    GetItemImage = function(i)
        return "image" .. i
    end
}
Enum = {
    UIVisibilityBit = {
        BIT_GAME_ENDED = 1
    }
}
LUI = {
    UIElement = {
        new = elem
    },
    UITimer = {
        new = elem
    },
    OverrideFunction_CallOriginalSecond = function()
    end
}
CoD = {
    NotificationRewardQueue = {
        new = elem
    },
    RankUpNotification = {
        new = elem
    },
    WeaponLevelUpNotification = {
        new = elem
    }
}
InheritFrom = function()
    return {
    }
end
IsMultiplayer = function()
    return false
end
require = function()
end
setmetatable(_G, {
    __newindex = function(t, k, v)
        error("blocked global " .. k)
    end
})
dofile(file)
local queue = CoD.NotificationQueue.new({
}, 0)
assert(CoD.T7MPMod.queues[0] == queue)
queue:t7mpEnqueue({
    type = "RankUp",
    rank = 1,
    prestige = 0,
    unlockTokensAdded = 0
})
assert(#queue.notificationWidgetsBeingShown == 1)
local model = queue.notificationWidgetsBeingShown[1].widget:getModel()
assert(model.subtitle.value == "MPUI_LEVEL_N2")
queue:t7mpEnqueue({
    type = "WeaponLevelUp",
    rank = 0,
    itemIndex = 20,
    attachmentIndex = 0,
    rewardXP = 0
})
assert(queue.notificationQueue[1].itemIndex == 20)
local first = queue.notificationWidgetsBeingShown[1]
first.widget.timeUpClip = true
local released = first.widget:getModel()
queue.handlers.notification_time_up(queue, {
    notificationContainer = first
})
local expire = assert(first.widget.handlers.clip_over)
expire(first.widget, {
})
assert(first.closed and #queue.notificationWidgetsBeingShown == 1)
assert(queue.notificationWidgetsBeingShown[1].notification.type == "WeaponLevelUp")
local afterCount = #queue.availableNotificationModels
expire(first.widget, {
})
assert(#queue.availableNotificationModels == afterCount, "duplicate expiry recycled a model twice")
local second = queue.notificationWidgetsBeingShown[1]
queue.handlers.notification_time_up(queue, {
    notificationContainer = second
})
assert(second.handlers.transition_complete_time_up)
second.handlers.transition_complete_time_up(second, {
})
assert(#queue.notificationWidgetsBeingShown == 0 and #queue.availableNotificationModels == 4)
-- Stacked medals can expire out of order. Remove the container that actually expired.
CoD.BO2Medal = {
    new = elem
}
Engine.TableLookupGetColumnValueForRow = function(t, r, col)
    return col == 2 and "medal" or "icon"
end
Engine.GetMedalInfo = function()
    return nil
end
queue:t7mpEnqueue({
    type = "Medal",
    scoreInfoIndex = 1
})
queue.handlers.queue_done_animating(queue, {
})
queue.queueAnimating = false -- mock missing fields return method stubs; real LUI returns nil
queue:t7mpEnqueue({
    type = "Medal",
    scoreInfoIndex = 2
})
local a, b = queue.notificationWidgetsBeingShown[1], queue.notificationWidgetsBeingShown[2]
assert(a and b)
queue.handlers.notification_time_up(queue, {
    notificationContainer = b
})
b.handlers.transition_complete_time_up(b, {
})
assert(#queue.notificationWidgetsBeingShown == 1 and queue.notificationWidgetsBeingShown[1] == a)
print("PASS beta native queue: strict globals, registry, native rank model and weapon queue")
