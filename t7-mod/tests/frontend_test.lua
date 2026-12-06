local file = assert(arg[1])
dofile(file) -- Safe before the frontend exists; no globals are created.
local commands, refreshes, mode, teams, currentMap = {
}, 0, "tdm", 2, "core_frontend"
local global = {
    children = {
    }
}
local controllerModel = {
    children = {
    }
}

local function model(parent, name)
    parent.children = parent.children or {
    };
    if not parent.children[name] then
        parent.children[name] = {
            children = {
            },
            name = name
        }
    end
    return parent.children[name]
end
local nav = model(global, "lobbyRoot.lobbyNav");
nav.value = 1
Engine = {
    GetCurrentMap = function()
        return currentMap
    end,
    GetPrimaryController = function()
        return 0
    end,
    GetCurrentGameType = function()
        return mode
    end,
    GetGametypeSetting = function(key)
        assert(key == "teamCount");
        return teams
    end,
    Exec = function(c, s)
        assert(c == 0);
        commands[#commands + 1] = s
    end,
    GetGlobalModel = function()
        return global
    end,
    GetModelForController = function(c)
        assert(c == 0);
        return controllerModel
    end,
    GetModel = function(parent, name)
        return model(parent, name)
    end,
    CreateModel = model,
    GetModelValue = function(m)
        return m.value
    end,
    SetModelValue = function(m, v)
        m.value = v
    end,
    ForceNotifyModelSubscriptions = function(m)
        assert(m == nav);
        refreshes = refreshes + 1
    end,
    UnsubscribeAndFreeModel = function(m)
        m.freed = true
    end
}
print = function()
end
LobbyData = {
    UITargets = {
        UI_MAIN = {
            id = 1
        },
        UI_MODESELECT = {
            id = 2
        },
        UI_MPLOBBYONLINE = {
            id = 3
        },
        UI_MPLOBBYLANGAME = {
            id = 4
        },
        UI_MPLOBBYONLINECUSTOMGAME = {
            id = 5
        }
    }
}

local function baseRows(c, id)
    return {
        {
            customId = "btnCP"
        },
        {
            customId = "btnZM"
        },
        {
            customId = "btnCPZM"
        },
        {
            customId = "btnMP",
            action = function()
                return "original"
            end
        },
        {
            customId = "btnQuit"
        }
    }
end

local function element()
    local e = {
        children = {
        }
    }
    for _, name in ipairs({
        "setOwner",
        "setLeftRight",
        "setTopBottom",
        "setTTF",
        "makeFocusable",
        "setSpacing",
        "setVerticalCount",
        "processEvent"
    }) do
        e[name] = function()
        end
    end
    e.setText = function(self, text)
        self.text = text
    end
    e.addElement = function(self, child)
        self.children[#self.children + 1] = child;
        child.parent = self
    end
    e.getFirstChild = function(self)
        return self.children[1]
    end
    e.getNextSibling = function(self)
        if self.parent then
            for i, c in ipairs(self.parent.children) do
                if c == self then
                    return self.parent.children[i + 1]
                end
            end
        end
    end
    e.close = function(self)
        self.closed = true
    end
    e.AddButtonCallbackFunction = function(self, owner, c, key, pc, fn)
        self.callbacks = self.callbacks or {
        };
        self.callbacks[key] = fn
    end
    return e
end
local title = element()
local lobby = element();
lobby.LeftContainer = {
    MenuTitleContainer = {
        MenuTitle = {
            TextBox1 = {
                Label0 = title
            }
        }
    }
}
local root = element();
root:addElement(lobby)

local function listSetup(name, generator)
    local source = {
        generator = generator
    }
    source.prepare = function(c, list)
        list.customDataSourceHelper = name;
        list[name] = {
        };
        list.rendered = generator(c)
        local base = model(controllerModel, name)
        for i, row in ipairs(list.rendered) do
            local item = model(base, tostring(i));
            for key, v in pairs(row.models) do
                model(item, key).value = v
            end
            table.insert(list[name], {
                model = item,
                properties = row.properties
            })
        end
    end
    return source
end
DataSourceHelpers = {
    ListSetup = listSetup
}
DataSources = {
    GameSettingsFlyoutButtons = listSetup("GameSettingsFlyoutButtons", function()
        return {
            {
                models = {
                    displayText = "MAP",
                    customId = "btnMap"
                },
                properties = {
                }
            },
            {
                models = {
                    displayText = "MODE",
                    customId = "btnMode"
                },
                properties = {
                }
            },
            {
                models = {
                    displayText = "RULES",
                    customId = "btnRules"
                },
                properties = {
                }
            }
        }
    end)
}
CoD = {
    LobbyMenus = {
        AddButtonsForTarget = baseRows
    },
    List1ButtonLarge_PH = {
    },
    Menu = {
        NewForUIEditor = function(name)
            local m = element();
            m.menuName = name;
            return m
        end,
        SetButtonLabel = function()
        end
    }
}
Enum = {
    LUIButton = {
        LUI_KEY_XBA_PSCROSS = 1,
        LUI_KEY_XBB_PSCIRCLE = 2
    }
}
LUI = {
    roots = {
        UIRootFull = root
    },
    createMenu = {
        Lobby = function()
            return lobby
        end
    },
    UIText = {
        new = element
    },
    UIList = {
        new = function(menu, c)
            local list = element();
            list.setWidgetType = function(self, widget)
                assert(widget == CoD.List1ButtonLarge_PH)
            end
            list.setDataSource = function(self, name)
                self.source = name;
                DataSources[name].prepare(c, self)
            end
            list.updateDataSource = function(self)
                DataSources[self.source].prepare(c, self)
            end
            return list
        end
    },
    OverrideFunction_CallOriginalSecond = function(object, name, fn)
        local old = object[name];
        object[name] = function(self, ...)
            old(self, ...);
            fn(self, ...)
        end
    end
}
OpenPopup = function(owner, name, c)
    return LUI.createMenu[name](c)
end
GoBack = function(menu, c)
    assert(menu);
    menu:close()
end
ProcessListAction = function()
end
setmetatable(_G, {
    __newindex = function(_, key)
        error("Tried to create global variable " .. key)
    end
})
dofile(file)
assert(title.text == "T7MP-MOD")
title:setText("BLACK OPS III");
assert(title.text == "T7MP-MOD")
nav.value = 3;
title:setText("MULTIPLAYER");
assert(title.text == "MULTIPLAYER")
local rows = CoD.LobbyMenus.AddButtonsForTarget(0, 1)
assert(#rows == 3 and rows[1].customId == "btnMP" and rows[1].action() == "original" and rows[2].customId == "t7mp_patchnotes" and rows[3].customId == "btnQuit")
local flyout = element();
DataSources.GameSettingsFlyoutButtons.prepare(0, flyout)
assert(#flyout.GameSettingsFlyoutButtons == 4)
local button = flyout.GameSettingsFlyoutButtons[4]
assert(model(button.model, "displayText").value == "ADD BOTS" and model(button.model, "disabled").value == false)
button.properties.action(lobby, {
}, 0, nil, lobby)
local state = CoD.T7MPMod.nativeTest
assert(state.botMenu, "Game Setup did not open Lua Add Bots")
assert(state.botMenu and #state.botMenu.Options.rendered == 3)
assert(state.botMenu.Options.rendered[1].models.displayText == "ALLIES BOTS: 0")
assert(state.botMenu.Options.rendered[2].models.displayText == "AXIS BOTS: 0")
state.botMenu.Options.rendered[1].properties.action();
assert(state.countMenu)
state.countMenu.Options.rendered[4].properties.action();
assert(state.counts.allies == 3)
state.botMenu.Options.rendered[2].properties.action();
assert(#state.countMenu.Options.rendered == 7)
state.countMenu.Options.rendered[3].properties.action();
assert(state.counts.axis == 2)

local function lastPlan()
    for i = #commands, 1, - 1 do
        if string.sub(commands[i], 1, 10) == "t7mp_bots " then
            return commands[i]
        end
    end
end
assert(lastPlan() == "t7mp_bots team 3 2")
mode = "dm";
teams = 1;
state.botMenu.Options:updateDataSource()
assert(#state.botMenu.Options.rendered == 2 and state.botMenu.Options.rendered[1].models.displayText == "BOT COUNT: 0")
state.botMenu.Options.rendered[1].properties.action();
state.countMenu.Options.rendered[5].properties.action()
assert(state.counts.ffa == 4 and lastPlan() == "t7mp_bots ffa 4 0")
local wrapped = CoD.LobbyMenus.AddButtonsForTarget
dofile(file);
assert(CoD.LobbyMenus.AddButtonsForTarget == wrapped)
DataSources.GameSettingsFlyoutButtons.prepare(0, flyout);
assert(#flyout.GameSettingsFlyoutButtons == 4)
local late = DataSourceHelpers.ListSetup("GameSettingsFlyoutButtonsLate", function()
    return {
    }
end)
local list = element();
late.prepare(0, list);
assert(#list.GameSettingsFlyoutButtonsLate == 1)
local before = #commands;
currentMap = "mp_test";
state.counts.ffa = 7;
state.syncPlan(0);
assert(#commands == before)
for _, id in ipairs({
    3,
    4,
    5
}) do
    local entries = CoD.LobbyMenus.AddButtonsForTarget(0, id)
    local token, style = false, false
    for _, row in ipairs(entries) do
        assert(row.customId ~= "t7mp_test" and row.customId ~= "t7mp_patchnotes");
        if row.customId == "t7mp_tokens" then
            token = true
        end;
        if row.customId == "t7mp_xpstuff" then
            style = true
        end
    end
    assert(token and style)
end
assert(rawget(_G, "t7mp_native_test") == nil)
io.write("PASS: strict globals, Campaign/Zombies filtering, stock action/order, main title and updates, native setup insertion, TDM two controls, FFA one control, count selection/cap, backend commands, late datasource loading, duplicate-free reload\n")
