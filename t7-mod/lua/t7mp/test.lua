-- T7MP-MOD 0.9: native frontend, Patch Notes, XP-Tokens, and bot setup.
-- Load: luaload t7mp/test. Requires the 0.9 DLL and t7mp/account.lua.
if not CoD or not CoD.LobbyMenus or
type(CoD.LobbyMenus.AddButtonsForTarget) ~= "function" or
not LobbyData or not LobbyData.UITargets then
    return
end

CoD.T7MPMod = CoD.T7MPMod or {
}
local state = CoD.T7MPMod.nativeTest or {
    lastTargets = {
    }
}
CoD.T7MPMod.nativeTest = state
state.counts = state.counts or {
    allies = CoD.T7MPMod.savedBotSetup and CoD.T7MPMod.savedBotSetup.first or 0,
    axis = CoD.T7MPMod.savedBotSetup and CoD.T7MPMod.savedBotSetup.second or 0,
    ffa = CoD.T7MPMod.savedBotSetup and CoD.T7MPMod.savedBotSetup.first or 0
}
state.titleHooks = state.titleHooks or setmetatable({
}, {
    __mode = "k"
})
state.counts.allies = math.min(6, math.max(0, state.counts.allies))
state.counts.axis = math.min(6, math.max(0, state.counts.axis))
local fresh = state.menuVersion ~= 14
local targets = LobbyData.UITargets

local function controllerId(controller)
    if controller ~= nil then
        return controller
    end
    if Engine.GetPrimaryController then
        return Engine.GetPrimaryController()
    end
    return 0
end

local function report(message, controller)
    print("[LUA] " .. message)
    if Engine.Exec then
        Engine.Exec(controllerId(controller), "t7mp_lualog " .. message)
    end
end
local legacy = rawget(_G, "t7mp_test_button")
if legacy then
    pcall(function()
        legacy:close()
    end);
    _G.t7mp_test_button = nil
end

local function targetName(id)
    for _, name in ipairs({
        "UI_MAIN",
        "UI_MODESELECT",
        "UI_MPLOBBYONLINE",
        "UI_MPLOBBYLANGAME",
        "UI_MPLOBBYONLINECUSTOMGAME"
    }) do
        if targets[name] and targets[name].id == id then
            return name
        end
    end
end

local function mainTarget(id)
    return (targets.UI_MAIN and targets.UI_MAIN.id == id) or
    (targets.UI_MODESELECT and targets.UI_MODESELECT.id == id)
end

local function currentNav()
    local model = Engine.GetModel(Engine.GetGlobalModel(), "lobbyRoot.lobbyNav")
    return model and Engine.GetModelValue(model)
end

local function teamMode()
    local mode = Engine.GetCurrentGameType and Engine.GetCurrentGameType() or ""
    if mode == "tdm" then
        return true
    end
    if mode == "dm" or mode == "ffa" then
        return false
    end
    if Engine.GetGametypeSetting then
        local count = Engine.GetGametypeSetting("teamCount")
        if type(count) == "number" then
            return count >= 2
        end
    end
    return true
end

local function syncPlan(controller)
    -- A fresh in-match Lua state must not overwrite the frontend's saved plan.
    if Engine.GetCurrentMap then
        local map = Engine.GetCurrentMap()
        if map and map ~= "" and map ~= "core_frontend" and map ~= "frontend" then
            return
        end
    end
    local team = teamMode()
    local command = team and ("t7mp_bots team " .. state.counts.allies .. " " .. state.counts.axis)
    or ("t7mp_bots ffa " .. state.counts.ffa .. " 0")
    if command ~= state.lastPlan and Engine.Exec then
        Engine.Exec(controllerId(controller), command)
        state.lastPlan = command
    end
end
state.syncPlan = syncPlan
state.onAction = nil

-- Preserve the beta's original target dispatch and native list rendering.
local menus = CoD.LobbyMenus
local changed = false
if fresh or menus.AddButtonsForTarget ~= state.addWrapper then
    local original = menus.AddButtonsForTarget
    state.addWrapper = function(controller, target)
        local rows = original(controller, target)
        if type(rows) ~= "table" then
            return rows
        end
        for index = #rows, 1, - 1 do
            local id = rows[index].customId
            if id == "btnInventoryTest" or id == "t7mp_botsetup" or id == "btnCP" or id == "btnCPZM" or id == "btnZM" or id == "t7mp_test" or id == "t7mp_patchnotes" or id == "t7mp_tokens" or id == "t7mp_xpstuff" then
                table.remove(rows, index)
            end
        end
        local name = targetName(target)
        if name then
            local insertAt = #rows + 1
            for index, row in ipairs(rows) do
                if row.customId == "btnQuit" then
                    insertAt = index;
                    break
                end
            end
            local main = mainTarget(target)
            table.insert(rows, insertAt, {
                optionDisplay = main and "PATCH NOTES" or "XP-TOKENS",
                customId = main and "t7mp_patchnotes" or "t7mp_tokens",
                isLargeButton = true,
                isLastButtonInGroup = true,
                disabled = false,
                selected = false,
                action = function(menu, element, ctrl)
                    OpenPopup(menu, main and "T7MP_PatchNotes" or "T7MP_XPTokens", controllerId(ctrl))
                end
            })
            if not main then
                table.insert(rows, insertAt + 1, {
                    optionDisplay = "XP-STUFF",
                    customId = "t7mp_xpstuff",
                    isLargeButton = true,
                    isLastButtonInGroup = true,
                    disabled = false,
                    selected = false,
                    action = function(menu, element, ctrl)
                        OpenPopup(menu, "T7MP_XPStuff", controllerId(ctrl))
                    end
                })
            end
            if state.lastTargets[controller or 0] ~= target then
                state.lastTargets[controller or 0] = target
                report("Menu loaded: " .. name, controller)
            end
        end
        if state.lanRows then
            rows = state.lanRows(controller, target, rows)
        end
        return rows
    end
    menus.AddButtonsForTarget = state.addWrapper
    changed = true
end

-- Change the existing stock title label, including later model updates.

local function patchTitle(menu)
    if menu and menu.LeftContainer then
        state.lastLobby = menu
    end
    local left = menu and menu.LeftContainer
    local container = left and left.MenuTitleContainer
    local title = container and container.MenuTitle
    local box = title and title.TextBox1
    local label = box and box.Label0
    if not label or type(label.setText) ~= "function" then
        return
    end
    local hook = state.titleHooks[label]
    if not hook or label.setText ~= hook then
        local original = label.setText
        hook = function(element, text, ...)
            local lower = string.lower(tostring(text or ""))
            if mainTarget(currentNav()) or (string.find(lower, "black", 1, true) and string.find(lower, "ops", 1, true)) then
                text = "T7MP-MOD"
            end
            return original(element, text, ...)
        end
        state.titleHooks[label] = hook
        label.setText = hook
    end
    if mainTarget(currentNav()) then
        label:setText("T7MP-MOD")
    end
end
if LUI and LUI.createMenu and type(LUI.createMenu.Lobby) == "function" and
(fresh or LUI.createMenu.Lobby ~= state.lobbyWrapper) then
    local original = LUI.createMenu.Lobby
    state.lobbyWrapper = function(controller)
        state.lastTargets[controller or 0] = nil
        local menu = original(controller)
        patchTitle(menu)
        report("Menu opened: Lobby", controller)
        return menu
    end
    LUI.createMenu.Lobby = state.lobbyWrapper
    changed = true
end

local function patchExistingTitles()
    local visited, count = {
    }, 0

    local function visit(element, depth)
        if not element or (type(element) ~= "table" and type(element) ~= "userdata") or visited[element] or depth > 14 or count >= 512 then
            return
        end
        visited[element] = true;
        count = count + 1
        patchTitle(element)
        if element.getFirstChild then
            local child = element:getFirstChild()
            while child and not visited[child] do
                local next = child.getNextSibling and child:getNextSibling()
                visit(child, depth + 1)
                child = next
            end
        end
    end
    if LUI and LUI.roots then
        for _, root in pairs(LUI.roots) do
            visit(root, 0)
        end
    end
end

local function openBots(self, element, controller, param, menu)
    OpenPopup(menu or self, "T7MP_Bots", controllerId(controller))
end
state.openBots = openBots

-- Native stock-style popup lists, owned/closed by the menu stack.
if DataSources and DataSourceHelpers and DataSourceHelpers.ListSetup and LUI and LUI.createMenu then
    if fresh or not state.botSources then
        DataSources.T7MPBotOptions = DataSourceHelpers.ListSetup("T7MPBotOptions", function(controller)
            syncPlan(controller)
            local rows = {
            }

            local function slot(label, key)
                table.insert(rows, {
                    models = {
                        displayText = label .. ": " .. state.counts[key],
                        customId = "t7mp_count_" .. key,
                        disabled = false
                    },
                    properties = {
                        disabled = false,
                        action = function()
                            state.editKey = key
                            OpenPopup(state.botMenu, "T7MP_BotCount", controllerId(controller))
                        end
                    }
                })
            end
            if teamMode() then
                slot("ALLIES BOTS", "allies");
                slot("AXIS BOTS", "axis")
            else
                slot("BOT COUNT", "ffa")
            end
            table.insert(rows, {
                models = {
                    displayText = "BACK",
                    customId = "t7mp_bots_back",
                    disabled = false
                },
                properties = {
                    action = function()
                        GoBack(state.botMenu, controllerId(controller))
                    end
                }
            })
            return rows
        end, true)
        DataSources.T7MPBotCountOptions = DataSourceHelpers.ListSetup("T7MPBotCountOptions", function(controller)
            local key = state.editKey or "ffa"
            local max = 17
            if key == "allies" then
                max = 6
            elseif key == "axis" then
                max = 6
            end
            local rows = {
            }
            for value = 0, max do
                local selected = value
                table.insert(rows, {
                    models = {
                        displayText = tostring(selected),
                        customId = "t7mp_number_" .. selected,
                        disabled = false
                    },
                    properties = {
                        selectIndex = state.counts[key] == selected,
                        disabled = false,
                        action = function()
                            state.counts[key] = selected
                            syncPlan(controller)
                            GoBack(state.countMenu, controllerId(controller))
                            if state.botMenu and state.botMenu.Options then
                                state.botMenu.Options:updateDataSource()
                            end
                        end
                    }
                })
            end
            return rows
        end, true)
        state.botSources = true
    end

    local function buildMenu(name, source, controller, titleText)
        local menu = CoD.Menu.NewForUIEditor(name)
        menu:setOwner(controller);
        menu:setLeftRight(true, true, 0, 0);
        menu:setTopBottom(true, true, 0, 0)
        menu.soundSet = "default";
        menu.anyChildUsesUpdateState = true;
        menu.onlyChildrenFocusable = true
        menu.disableBlur = true;
        menu.disablePopupOpenCloseAnim = true
        menu.buttonModel = Engine.CreateModel(Engine.GetModelForController(controller), name .. ".buttonPrompts")
        local title = LUI.UIText.new()
        title:setLeftRight(true, false, 200, 700);
        title:setTopBottom(true, false, 145, 175)
        title:setTTF("fonts/escom.ttf");
        title:setText(titleText or (name == "T7MP_Bots" and "ADD BOTS - T7MP-MOD" or "SELECT BOT COUNT"))
        menu:addElement(title)
        local options = LUI.UIList.new(menu, controller, - 2, 0, nil, false, false, 0, 0, false, false)
        options:setLeftRight(true, false, 200, 480);
        options:setTopBottom(true, false, 190, 510)
        local xpMenu = name == "T7MP_XPStuff" or name == "T7MP_XPTokens" or name == "T7MP_Challenges"
        options:setWidgetType((xpMenu and CoD.T7MPXPButton) or CoD.T7MPPlaylistButton or CoD.List1ButtonLarge_PH);
        if menu.setHandleMouse then
            menu:setHandleMouse(true)
        end
        if options.setHandleMouse then
            options:setHandleMouse(true)
        end
        options:setVerticalCount(name == "T7MP_Bots" and 3 or 9);
        options:setSpacing( - 2)
        options:setDataSource(source);
        options:makeFocusable();
        options.id = "Options"
        menu:addElement(options);
        menu.Options = options
        menu:AddButtonCallbackFunction(options, controller, Enum.LUIButton.LUI_KEY_XBA_PSCROSS, "ENTER", function(element, owner, ctrl)
            ProcessListAction(menu, element, ctrl);
            return true
        end, function(element, owner)
            CoD.Menu.SetButtonLabel(owner, Enum.LUIButton.LUI_KEY_XBA_PSCROSS, "MENU_SELECT");
            return true
        end, false)
        menu:AddButtonCallbackFunction(menu, controller, Enum.LUIButton.LUI_KEY_XBB_PSCIRCLE, nil, function()
            GoBack(menu, controller);
            return true
        end, function()
            return false
        end, false)
        menu:processEvent({
            name = "menu_loaded",
            controller = controller
        })
        menu:processEvent({
            name = "update_state",
            menu = menu
        })
        options:processEvent({
            name = "gain_focus",
            controller = controller
        })
        LUI.OverrideFunction_CallOriginalSecond(menu, "close", function(element)
            element.Options:close();
            title:close()
            Engine.UnsubscribeAndFreeModel(element.buttonModel)
            if state.botMenu == element then
                state.botMenu = nil
            end
            if state.countMenu == element then
                state.countMenu = nil
            end
        end)
        return menu
    end
    state.buildMenu = buildMenu
    LUI.createMenu.T7MP_Bots = function(controller)
        local menu = buildMenu("T7MP_Bots", "T7MPBotOptions", controller)
        state.botMenu = menu;
        return menu
    end
    LUI.createMenu.T7MP_BotCount = function(controller)
        local menu = buildMenu("T7MP_BotCount", "T7MPBotCountOptions", controller)
        state.countMenu = menu;
        return menu
    end

    -- Restore ADD BOTS inside the existing Game Setup flyout, preserving stock rows.

    local function hookSource(source)
        if type(source) ~= "table" or type(source.prepare) ~= "function" or source.t7mpBotPrepare == source.prepare then
            return
        end
        local original = source.prepare
        local wrapper = function(controller, list, filter)
            original(controller, list, filter)
            local helper = list.customDataSourceHelper
            local rows = helper and list[helper]
            if type(rows) ~= "table" then
                return
            end
            local row
            for _, entry in ipairs(rows) do
                local idModel = Engine.GetModel(entry.model, "customId")
                local id = idModel and Engine.GetModelValue(idModel)
                if id == "btnSetupBots" or id == "btnSettingUpBots" or id == "t7mp_setup_bots" then
                    row = entry;
                    break
                end
            end
            if not row then
                local base = Engine.CreateModel(Engine.GetModelForController(controller), helper)
                row = {
                    model = Engine.CreateModel(base, "t7mp_setup_bots"),
                    properties = {
                    }
                }
                table.insert(rows, row)
            end
            row.properties = row.properties or {
            };
            row.properties.action = openBots;
            row.properties.disabled = false;
            row.properties.title = "ADD BOTS"
            Engine.SetModelValue(Engine.CreateModel(row.model, "displayText"), "ADD BOTS")
            Engine.SetModelValue(Engine.CreateModel(row.model, "customId"), "t7mp_setup_bots")
            Engine.SetModelValue(Engine.CreateModel(row.model, "disabled"), false)
            if list.setVerticalCount then
                list:setVerticalCount(math.min(#rows, 8))
            end
        end
        source.prepare = wrapper;
        source.t7mpBotPrepare = wrapper
    end
    for name, source in pairs(DataSources) do
        if string.find(string.lower(tostring(name)), "gamesettingsflyout", 1, true) then
            hookSource(source)
        end
    end
    if fresh or DataSourceHelpers.ListSetup ~= state.listSetupWrapper then
        local original = DataSourceHelpers.ListSetup
        state.listSetupWrapper = function(name, ...)
            local source = original(name, ...)
            if string.find(string.lower(tostring(name)), "gamesettingsflyout", 1, true) then
                hookSource(source)
            end
            return source
        end
        DataSourceHelpers.ListSetup = state.listSetupWrapper
    end
end
state.menuVersion = 14
patchExistingTitles()
syncPlan()
if changed and Engine.ForceNotifyModelSubscriptions then
    local nav = Engine.GetModel(Engine.GetGlobalModel(), "lobbyRoot.lobbyNav")
    if nav then
        Engine.ForceNotifyModelSubscriptions(nav)
    end
    report("T7MP-MOD frontend installed: Campaign/Zombies hidden; native bot setup ready")
end
