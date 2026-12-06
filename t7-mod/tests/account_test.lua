local file = assert(arg[1])
local calls, equips, opened = {
}, 0, 0
local inGame = false
local nav = {
    value = 1
}

local function element()
    local e = {
        children = {
        },
        handlers = {
        },
        callbacks = {
        }
    }
    for _, key in ipairs({
        "setOwner",
        "setLeftRight",
        "setTopBottom",
        "setTTF",
        "setAlignment",
        "setAlpha",
        "makeFocusable",
        "close"
    }) do
        e[key] = function()
        end
    end

    function e:setRGB(r, g, b)
        self.rgb = {
            r,
            g,
            b
        }
    end

    function e:setText(s)
        self.text = s
    end

    function e:addElement(child)
        self.children[#self.children + 1] = child
    end

    function e:registerEventHandler(name, fn)
        self.handlers[name] = fn
    end

    function e:processEvent(event)
        if self.handlers[event.name] then
            return self.handlers[event.name](self, event)
        end
    end

    function e:AddButtonCallbackFunction(owner, c, key, pc, fn)
        self.callbacks[key] = fn
    end
    return e
end
Engine = {
    Exec = function(c, s)
        calls[#calls + 1] = s
    end,
    GetPrimaryController = function()
        return 0
    end,
    GetItemUnlockLevel = function(item)
        return item == 1 and 0 or item == 2 and 4 or 1000
    end,
    IsItemLocked = function()
        return true
    end,
    IsItemPurchased = function()
        return false
    end,
    IsItemAttachmentLocked = function()
        return true
    end,
    GetClientNum = function()
        return 7
    end,
    GetPlayerNameForClientNum = function(c, i)
        return "bot"
    end,
    GetGamertagForClient = function()
        return "bot"
    end,
    GetRankStringForClient = function()
        return "original"
    end,
    GetRankIconForClient = function()
        return "originalIcon"
    end,
    GetRankIcon = function(rank)
        return "icon" .. rank
    end,
    GetDvarString = function()
        return "ConsoleName"
    end,
    GetScoreboardPlayerData = function(row, team, column)
        if column == 10 then
            return row == 0 and 7 or 8
        end;
        return "original"
    end,
    IsInGame = function()
        return inGame
    end,
    GetGlobalModel = function()
        return {
        }
    end,
    GetModel = function()
        return nav
    end,
    GetModelValue = function(m)
        return m.value
    end
}
Enum = {
    scoreBoardColumns_e = {
        SCOREBOARD_COLUMN_CLIENTNUM = 10,
        SCOREBOARD_COLUMN_NAME = 11,
        SCOREBOARD_COLUMN_RANK = 12,
        SCOREBOARD_COLUMN_RANK_ICON = 13
    }
}
IsProgressionEnabled = function()
    return false
end
IsMultiplayer = function()
    return true
end
CoD = {
    SetClassItem = function()
        equips = equips + 1;
        return true
    end,
    T7MPMod = {
        nativeTest = {
            buildMenu = function()
                return {
                    Options = {
                        updateDataSource = function()
                        end
                    }
                }
            end
        },
        leveling = {
            xp = 0
        }
    }
}
DataSources = {
};
DataSourceHelpers = {
    ListSetup = function(name, fn)
        return {
            generator = fn
        }
    end
}
CoD.Menu = {
    NewForUIEditor = element
}
Engine.CreateModel = function()
    return {
    }
end;
Engine.GetModelForController = function()
    return {
    }
end;
Engine.UnsubscribeAndFreeModel = function()
end
Enum.LUIButton = {
    LUI_KEY_XBA_PSCROSS = 1,
    LUI_KEY_XBB_PSCIRCLE = 2
};
Enum.LUIAlignment = {
    LUI_ALIGNMENT_LEFT = 0
}
LUI = {
    createMenu = {
    },
    roots = {
        UIRootFull = {
            id = "Lobby"
        }
    },
    UIImage = {
        new = element
    },
    UIText = {
        new = element
    },
    UIButton = {
        new = element,
        gainFocus = function(e)
            e.focused = true
        end,
        loseFocus = function(e)
            e.focused = false
        end
    },
    OverrideFunction_CallOriginalSecond = function()
    end
}
LobbyData = {
    UITargets = {
        UI_MAIN = {
            id = 1
        },
        UI_MODESELECT = {
            id = 2
        }
    }
}
OpenPopup = function(menu, name, c)
    opened = opened + 1;
    return {
    }
end
GoBack = function()
end
setmetatable(_G, {
    __newindex = function(t, k, v)
        error("blocked global " .. k)
    end
})
dofile(file)
local m = CoD.T7MPMod
assert( not Engine.IsItemLocked(0, 1) and Engine.IsItemLocked(0, 2))
assert( not CoD.SetClassItem(0, 0, "primary", 2) and equips == 0)
m.leveling.xp = 5000 -- Rank 5.
assert(CoD.SetClassItem(0, 0, "primary", 2) and equips == 1)
assert(IsProgressionEnabled())
m.rewardRank(2, 0);
assert(m.account.tokens == 2)
assert(m.activateToken(0));
assert(m.account.tokens == 1 and m.account.seconds == 900)
assert( not m.activateToken(0) and m.account.tokens == 1)
for i = 1, 10 do
    m.accountTick(0)
end
assert(m.account.seconds == 900 and opened == 1, "frontend drained timer or duplicated launch popup")
inGame = true
for i = 1, 5 do
    m.accountTick(0)
end
assert(m.account.seconds == 899)
assert(Engine.GetPlayerNameForClientNum(0, 7) == "ConsoleName")
assert(Engine.GetPlayerNameForClientNum(0, 8) == "bot")
assert(Engine.GetScoreboardPlayerData(0, 1, 11) == "ConsoleName")
assert(Engine.GetScoreboardPlayerData(1, 1, 11) == "original")
assert(Engine.GetRankStringForClient(0, 7) == "5")
assert(Engine.GetRankStringForClient(0, "team: 1 client: 0 123456") == "5")
assert(Engine.GetRankStringForClient(0, "team: 1 client: 1 123456") == "original")
assert(Engine.GetGamertagForClient(0, "team: 1 client: 0 123456") == "ConsoleName")
assert(Engine.GetScoreboardPlayerData(0, 1, 12) == 4)
m.account.unlocked = true;
assert( not Engine.IsItemLocked(0, 3) and not Engine.IsItemAttachmentLocked())
assert(CoD.SetClassItem(0, 0, "primary", 3))
local styles = DataSources.T7MPXPStyleOptions.generator(0)
assert(styles[1].properties.selectIndex)
styles[2].properties.action();
assert(m.xpStyle == "ghosts" and calls[#calls] == "t7mp_xpstyle ghosts")
styles = DataSources.T7MPXPStyleOptions.generator(0);
assert(styles[2].properties.selectIndex)
styles[1].properties.action();
assert(m.xpStyle == "bo3")
local before = Engine.GetPlayerNameForClientNum;
dofile(file);
assert(Engine.GetPlayerNameForClientNum == before)
local notes = LUI.createMenu.T7MP_PatchNotes(0)
local close = notes.ContinueButton
assert(close.focused and close.children[1].rgb[1] == 1)
close:processEvent({
    name = "lose_focus",
    controller = 0
});
assert( not close.focused and close.children[2].rgb[1] == 1)
close:processEvent({
    name = "gain_focus",
    controller = 0
});
assert(close.focused and close.children[1].rgb[1] == 1)
assert(notes.callbacks[1]())
print("PASS account: token rewards/consumption, match-only timer, launch popup once, rank gates, local names/ranks, UnlockAll and reload")
CoD.T7MPMod.bots = {
    [8] = {
        level = 42
    }
}
assert(Engine.GetScoreboardPlayerData(1, 2, 12) == 41)
assert(Engine.GetScoreboardPlayerData(1, 2, 13) == 'icon41')
assert(Engine.GetRankStringForClient(0, 8) == '42')
assert(Engine.GetRankIconForClient(0, 8) == 'icon41')
assert(Engine.GetRankStringForClient(0, 'team: 2 client: 1') == '42')
print('PASS bot scoreboard levels and native client-reference rank/icon callbacks')
