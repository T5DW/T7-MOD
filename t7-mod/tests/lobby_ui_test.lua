local path = assert(arg[1])
local toggle, timer, latest = "", nil, nil

local function element()
    local e = {
        children = {
        },
        handlers = {
        },
        models = {
        },
        clipsPerState = {
        }
    }
    for _, method in ipairs({
        "makeFocusable",
        "setClass",
        "setTTF",
        "setAlignment",
        "completeAnimation"
    }) do
        e[method] = function()
        end
    end

    function e:setLeftRight(a, b, l, r)
        self.left, self.right = l, r
    end

    function e:setTopBottom(a, b, t, v)
        self.top, self.bottom = t, v
    end

    function e:setRGB(r, g, b)
        self.rgb = {
            r,
            g,
            b
        }
    end

    function e:setAlpha(a)
        self.alpha = a
    end

    function e:setText(t)
        self.text = t
    end

    function e:setImage(i)
        self.image = i
    end

    function e:addElement(child)
        self.children[#self.children + 1] = child
    end

    function e:close()
        self.closed = true
    end

    function e:linkToElementModel(owner, key, a, callback)
        self.models[key] = callback
    end

    function e:registerEventHandler(key, fn)
        self.handlers[key] = fn
    end

    function e:setWidgetType(w)
        self.widget = w
    end

    function e:setVerticalCount(c)
        self.count = c
    end

    function e:setSpacing(v)
        self.spacing = v
    end

    function e:updateDataSource()
        self.refresh = (self.refresh or 0) + 1
    end
    return e
end
local root, list, selection, menu = element(), element(), element(), element()
selection.selectionList = list
menu.LeftContainer = {
    selectionList = selection
}
menu.MapVote = element()
menu.ClientList = {
    lobbyList = element()
}
local native = {
    lastLobby = menu,
    buildMenu = function()
        return {
            Options = list
        }
    end
}
CoD = {
    T7MPMod = {
        nativeTest = native,
        displayName = "Wyatt",
        leveling = {
            xp = 43900
        },
        playerRank = function()
            return 13
        end,
        lobbyProgress = {
            triple = 2,
            remaining = 0
        },
        challengeDefinitions = {
            {
                title = "KILLS",
                goal = 25,
                xp = 500
            }
        },
        challengeStatus = function()
            return 12, false, false
        end
    },
    List1ButtonLarge_PH = {
    },
    LobbyMenus = {
        AddButtonsForTarget = function()
            return {
                {
                    customId = "start",
                    action = function()
                        latest = "start"
                    end
                }
            }
        end
    }
}
InheritFrom = function()
    return {
    }
end
RegisterImage = function(name)
    return name
end
LobbyData = {
    UITargets = {
        UI_MPLOBBYLANGAME = {
            id = 310
        }
    }
}
DataSources = {
}
DataSourceHelpers = {
    ListSetup = function(name, callback)
        return callback
    end
}
LUI = {
    UIElement = {
        new = element
    },
    UIImage = {
        new = element
    },
    UIText = {
        new = element
    },
    roots = {
        UIRootFull = root
    },
    createMenu = {
    },
    UITimer = {
        newElementTimer = function(ms, repeat_, cb)
            timer = element();
            timer.tick = cb;
            return timer
        end
    },
    OverrideFunction_CallOriginalSecond = function(e, key, callback)
        local original = e[key]
        e[key] = function(...)
            if original then
                original(...)
            end;
            callback(...)
        end
    end
}
Engine = {
    GetPrimaryController = function()
        return 0
    end,
    GetDvarString = function()
        return toggle
    end,
    Exec = function(c, command)
        if command == "seta ws_coolmenu 1" then
            toggle = "1"
        else
            latest = command
        end
    end,
    GetGlobalModel = function()
        return {
        }
    end,
    GetModel = function()
        return {
            value = 310
        }
    end,
    GetModelValue = function(m)
        return m.value
    end,
    Localize = function(v)
        return v
    end,
    GetRankIcon = function()
        return "rank_icon"
    end
}
dofile(path:gsub("lobby_ui.lua$", "buttons.lua"))
dofile(path)
timer.tick()
assert( not CoD.T7MPMod.lobbyUI.error, tostring(latest))
assert(toggle == "1" and list.widget == CoD.T7MPPlaylistButton and list.count == 9)
assert(selection.bottom < menu.MapVote.top, "Buttons overlap map")
assert(menu.t7mpPlayerCard.level.text == "LEVEL 13")
assert(menu.t7mpPlayerCard.icon.image == "rank_icon")
assert(menu.ClientList.lobbyList.count == 9)
assert(menu.ClientList.lobbyList.bottom + 36 < menu.t7mpPlayerCard.root.top)
local rows = CoD.LobbyMenus.AddButtonsForTarget(0, 310)
assert(#rows == 3 and rows[2].customId == "t7mp_addbots" and rows[3].customId == "t7mp_challenges")
rows[1].action()
assert(latest == "start", "Native action changed")
toggle = "0"
timer.tick()
assert(list.widget == CoD.List1ButtonLarge_PH and list.count == 7)
assert(menu.t7mpPlayerCard.root.alpha == 1, "Toggle hid player card")
local widget = CoD.T7MPPlaylistButton.new(menu, 0)
widget.models.displayText({
    value = "START GAME"
})
assert(widget.children[3].text == "START GAME")
widget.handlers.gain_focus(widget, {
})
assert(widget.children[2].alpha == 1)
widget.handlers.lose_focus(widget, {
})
assert(widget.children[2].alpha == 0)
local previous = timer
dofile(path)
assert(previous.closed, "Timer leaked on reload")
menu:close()
assert(CoD.T7MPMod.nativeTest.lastLobby == nil)
print("PASS lobby card, icon, theme toggle, native actions, compact layout, focus highlight and lifecycle")
