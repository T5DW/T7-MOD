-- Native lobby widgets; no fullscreen image or replacement soldier/background.
if not CoD or not Engine or not LUI or not LUI.UIElement then
    return
end
CoD.T7MPMod = CoD.T7MPMod or {
}
local mod = CoD.T7MPMod
local ui = mod.lobbyUI or {
}
mod.lobbyUI = ui

local function cnum()
    return Engine.GetPrimaryController and Engine.GetPrimaryController() or 0
end

local function rect(parent, x, y, w, h, r, g, b, alpha)
    local e = LUI.UIImage.new()
    e:setLeftRight(true, false, x, x + w)
    e:setTopBottom(true, false, y, y + h)
    e:setRGB(r, g, b)
    e:setAlpha(alpha or 1)
    parent:addElement(e)
    return e
end

local function text(parent, x, y, w, h, value)
    local e = LUI.UIText.new()
    e:setLeftRight(true, false, x, x + w)
    e:setTopBottom(true, false, y, y + h)
    e:setTTF("fonts/UnitedSansSmCdBd_0.ttf")
    e:setText(value)
    if Enum and Enum.LUIAlignment then
        e:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    end
    parent:addElement(e)
    return e
end

local function cool()
    if Engine.GetDvarString then
        local value = Engine.GetDvarString("ws_coolmenu")
        if value == "0" then
            return false
        end
    end
    return true
end
if not ui.dvarInitialized and Engine.GetDvarString then
    local value = Engine.GetDvarString("ws_coolmenu")
    if not value or value == "" then
        Engine.Exec(cnum(), "seta ws_coolmenu 1")
    end
    ui.dvarInitialized = true
end
-- List widgets are defined in t7mp/buttons.lua.

local function installChallengeMenu()
    local state = mod.nativeTest
    if ui.challengeMenuReady or not state or not state.buildMenu or not DataSourceHelpers then
        return
    end
    DataSources.T7MPChallenges = DataSourceHelpers.ListSetup("T7MPChallenges", function(controller)
        local rows = {
        }
        for index, d in ipairs(mod.challengeDefinitions or {
        }) do
            local selected = index
            local value, claimed, ready = mod.challengeStatus(d)
            rows[#rows + 1] = {
                models = {
                    displayText = d.title .. "  " .. value .. "/" .. d.goal ..
                    (claimed and " [CLAIMED]" or ready and " [CLAIM XP]" or " - " .. d.xp .. " XP"),
                    customId = "challenge_" .. index,
                    disabled = not ready
                },
                properties = {
                    disabled = not ready,
                    action = function()
                        mod.claimChallenge(selected, controller)
                        if ui.challengeMenu and ui.challengeMenu.Options then
                            ui.challengeMenu.Options:updateDataSource()
                        end
                    end
                }
            }
        end
        rows[#rows + 1] = {
            models = {
                displayText = "BACK",
                customId = "back",
                disabled = false
            },
            properties = {
                action = function()
                    GoBack(ui.challengeMenu, controller)
                end
            }
        }
        return rows
    end, true)
    LUI.createMenu.T7MP_Challenges = function(controller)
        ui.challengeMenu = state.buildMenu("T7MP_Challenges", "T7MPChallenges", controller, "CHALLENGES")
        local menu = ui.challengeMenu
        LUI.OverrideFunction_CallOriginalSecond(menu, "close", function()
            if ui.challengeMenu == menu then
                ui.challengeMenu = nil
            end
        end)
        return ui.challengeMenu
    end
    ui.challengeMenuReady = true
end

local function hookRows()
    if ui.rowsVersion == 23 or not CoD.LobbyMenus or not CoD.LobbyMenus.AddButtonsForTarget then
        return
    end
    local original = CoD.LobbyMenus.AddButtonsForTarget
    ui.rowsWrapper = function(controller, target)
        local rows = original(controller, target)
        if type(rows) ~= "table" then
            return rows
        end
        local targets = LobbyData and LobbyData.UITargets
        local mp = false
        for _, key in ipairs({
            "UI_MPLOBBYLANGAME",
            "UI_MPLOBBYONLINE",
            "UI_MPLOBBYONLINECUSTOMGAME"
        }) do
            if targets and targets[key] and target == targets[key].id then
                mp = true
            end
        end
        if mp then
            for i = #rows, 1, - 1 do
                local id = rows[i].customId
                if id == "t7mp_botsetup" or id == "btnInventoryTest" or id == "t7mp_addbots" or
                id == "btnSetupBots" or id == "btnSettingUpBots" or id == "t7mp_setup_bots" then
                    table.remove(rows, i)
                end
            end
            rows[#rows + 1] = {
                optionDisplay = "ADD BOTS",
                customId = "t7mp_addbots",
                disabled = false,
                isLargeButton = false,
                isLastButtonInGroup = false,
                action = function(menu, element, ctrl)
                    OpenPopup(menu, "T7MP_Bots", ctrl or controller)
                end
            }
            local found = false
            for _, row in ipairs(rows) do
                if row.customId == "t7mp_challenges" then
                    found = true
                end
            end
            if not found then
                rows[#rows + 1] = {
                    optionDisplay = "CHALLENGES",
                    customId = "t7mp_challenges",
                    disabled = false,
                    isLargeButton = false,
                    isLastButtonInGroup = false,
                    action = function(menu, element, ctrl)
                        OpenPopup(menu, "T7MP_Challenges", ctrl or controller)
                    end
                }
            end
        end
        -- Keep the list compact in either theme, including the old custom rows.
        if mp then
            for _, row in ipairs(rows) do
                row.isLastButtonInGroup = false
            end
        end
        return rows
    end
    CoD.LobbyMenus.AddButtonsForTarget = ui.rowsWrapper
    -- test.lua remembers its wrapper for reload detection. Preserve this wrapper chain.
    if mod.nativeTest then
        mod.nativeTest.addWrapper = ui.rowsWrapper
    end
    ui.rowsReady = true
    ui.rowsVersion = 23
end

local function makeCard(menu)
    local panel = LUI.UIElement.new()
    panel:setLeftRight(false, true, - 375, - 55)
    panel:setTopBottom(true, false, 390, 625)
    menu:addElement(panel)
    rect(panel, 0, 0, 320, 235, 0.02, 0.03, 0.04, 0.88)
    rect(panel, 0, 0, 3, 235, 0.1, 0.75, 0.95)
    local name = text(panel, 17, 12, 285, 23, "")
    local icon = rect(panel, 17, 44, 28, 28, 1, 1, 1)
    local level = text(panel, 55, 46, 235, 22, "")
    rect(panel, 17, 81, 284, 4, 0.12, 0.16, 0.19)
    local bar = rect(panel, 17, 81, 1, 4, 0.1, 0.75, 0.95)
    local xp = text(panel, 17, 92, 285, 15, "")
    text(panel, 17, 120, 285, 18, "CHALLENGES")
    local lines = {
    }
    for i = 1, 3 do
        lines[i] = text(panel, 17, 144 + (i - 1) * 22, 287, 16, "")
    end
    local tokens = text(panel, 17, 214, 287, 14, "")
    LUI.OverrideFunction_CallOriginalSecond(menu, "close", function()
        panel:close()
        if mod.nativeTest and mod.nativeTest.lastLobby == menu then
            mod.nativeTest.lastLobby = nil
        end
    end)
    return {
        root = panel,
        name = name,
        icon = icon,
        level = level,
        bar = bar,
        xp = xp,
        lines = lines,
        tokens = tokens
    }
end

local function update(menu)
    if not menu or not menu.LeftContainer then
        return
    end
    local state = mod.nativeTest
    local selection = menu.LeftContainer.selectionList
    local list = selection and selection.selectionList
    local enabled = cool()
    if list and menu.t7mpCoolEnabled ~= enabled then
        list:setWidgetType(enabled and CoD.T7MPPlaylistButton or CoD.List1ButtonLarge_PH)
        list:setVerticalCount(enabled and 9 or 7)
        list:setSpacing(1)
        -- Visible rows scroll instead of extending into the map tile.
        list:setTopBottom(true, false, 4, 256)
        if list.updateDataSource then
            list:updateDataSource()
        end
        menu.t7mpCoolEnabled = enabled
    end
    local targets = LobbyData and LobbyData.UITargets
    local nav = Engine.GetModel(Engine.GetGlobalModel(), "lobbyRoot.lobbyNav")
    local id = nav and Engine.GetModelValue(nav)
    local mp = false
    for _, key in ipairs({
        "UI_MPLOBBYLANGAME",
        "UI_MPLOBBYONLINE",
        "UI_MPLOBBYONLINECUSTOMGAME"
    }) do
        if targets and targets[key] and id == targets[key].id then
            mp = true
        end
    end
    local roster = menu.ClientList and menu.ClientList.lobbyList
    if roster and menu.t7mpRosterCompact ~= mp then
        -- Nine visible rows; all 18 slots remain reachable by native list scrolling.
        roster:setVerticalCount(mp and 9 or 18)
        roster:setTopBottom(true, false, 27, mp and 286 or 547)
        menu.t7mpRosterCompact = mp
    end
    if mp and selection then
        selection:completeAnimation()
        selection:setTopBottom(true, false, 145, 425)
        if selection.ContextualHelp then
            selection.ContextualHelp:setAlpha(0)
        end
        if menu.MapVote then
            menu.MapVote:completeAnimation()
            menu.MapVote:setTopBottom(true, false, 448, 628)
        end
    end
    local card = menu.t7mpPlayerCard
    if not card then
        card = makeCard(menu);
        menu.t7mpPlayerCard = card
    end
    card.root:setAlpha(mp and 1 or 0)
    if not mp then
        return
    end
    local r = mod.playerRank and mod.playerRank() or 1
    local s = mod.leveling
    local points = s and s.xp or mod.savedXP or 0
    local low, high = 250 * (r - 1) * r, 250 * r * (r + 1)
    local fraction = r == 60 and 1 or math.max(0, math.min(1, (points - low) / (high - low)))
    card.name:setText(mod.displayName or (Engine.GetSelfGamertag and Engine.GetSelfGamertag(cnum())) or "Player")
    card.level:setText("LEVEL " .. r)
    card.bar:setLeftRight(true, false, 17, 17 + math.max(1, 284 * fraction))
    card.xp:setText(r == 60 and "MAX LEVEL" or (points - low) .. " / " .. (high - low) .. " XP")
    if Engine.GetRankIcon and RegisterImage then
        local image = Engine.GetRankIcon(r - 1, 0)
        if image then
            card.icon:setImage(RegisterImage(image))
        end
    end
    for i, d in ipairs(mod.challengeDefinitions or {
    }) do
        local value, claimed, ready = mod.challengeStatus(d)
        card.lines[i]:setText(d.title .. " " .. value .. "/" .. d.goal .. (claimed and " DONE" or ready and " CLAIM" or ""))
    end
    local p = mod.lobbyProgress
    if p then
        card.tokens:setText("3X TOKENS: " .. p.triple .. (p.remaining > 0 and "  ACTIVE " .. math.ceil(p.remaining / 60) .. " MIN" or "  /  15 MIN EACH"))
    end
end

local function tick()
    installChallengeMenu()
    hookRows()
    local state = mod.nativeTest
    if state and state.lastLobby then
        update(state.lastLobby)
    end
end
-- Called after a successful luarefresh batch; rebuild owned widgets without changing game state.

function mod.refreshUI()
    local state = mod.nativeTest
    if not state then
        return
    end
    local red = InheritFrom(CoD.T7MPXPButton)
    red.new = CoD.T7MPXPButton.new
    for _, menu in pairs({
        state.tokenMenu,
        state.xpStyleMenu,
        ui.challengeMenu
    }) do
        if menu and menu.Options then
            menu.Options:setWidgetType(red);
            menu.Options:updateDataSource()
        end
    end
    local left = state.lastLobby and state.lastLobby.LeftContainer
    local list = left and left.selectionList and left.selectionList.selectionList
    if list then
        if cool() then
            local blue = InheritFrom(CoD.T7MPPlaylistButton);
            blue.new = CoD.T7MPPlaylistButton.new
            list:setWidgetType(blue)
        end
        list:updateDataSource()
    end
end
-- Re-execution must not accumulate timers or widgets.
if ui.timer then
    pcall(function()
        ui.timer:close()
    end)
end
if LUI.UITimer and LUI.UITimer.newElementTimer and LUI.roots then
    local root = LUI.roots.UIRootFull or LUI.roots.UIRoot0
    if root then
        ui.timer = LUI.UITimer.newElementTimer(500, false, function()
            local ok, err = pcall(tick)
            if not ok and not ui.error then
                ui.error = true
                Engine.Exec(cnum(), "t7mp_lualog Lobby UI: " .. tostring(err))
            end
        end)
        root:addElement(ui.timer)
    end
end
