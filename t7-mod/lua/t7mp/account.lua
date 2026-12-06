-- T7MP-MOD account, native lobby menus, and local progression gates.
if not CoD or not Engine then
    return
end
CoD.T7MPMod = CoD.T7MPMod or {
}
local mod = CoD.T7MPMod
mod.account = mod.account or {
    tokens = 0,
    seconds = 0,
    unlocked = false
}
local a = mod.account
local state = mod.nativeTest

local function controller(c)
    return c or (Engine.GetPrimaryController and Engine.GetPrimaryController()) or 0
end

local function log(text, c)
    Engine.Exec(controller(c), "t7mp_lualog " .. text)
end

function mod.saveAccount(c)
    Engine.Exec(controller(c), "t7mp_account " .. math.floor(a.tokens) .. " " .. math.floor(a.seconds) .. " " .. (a.unlocked and "1" or "0"))
end

function mod.rewardRank(count, c)
    a.tokens = math.min(100000, a.tokens + count);
    mod.saveAccount(c)
    log("Earned " .. count .. " Double XP Token(s)", c)
end

function mod.activateToken(c)
    if a.tokens < 1 or a.seconds > 0 or (mod.lobbyProgress and mod.lobbyProgress.remaining > 0) then
        return false
    end
    a.tokens = a.tokens - 1;
    a.seconds = 900;
    mod.saveAccount(c);
    log("Double XP active for 15 minutes of match time", c);
    return true
end

local function level()
    local xp = mod.leveling and mod.leveling.xp or mod.savedXP or 0
    local r = 1;
    while r < 60 and xp >= 250 * r * (r + 1) do
        r = r + 1
    end;
    return r
end

function mod.itemLocked(item)
    if a.unlocked then
        return false
    end
    if not item or item <= 0 or not Engine.GetItemUnlockLevel then
        return false
    end
    local required = tonumber(Engine.GetItemUnlockLevel(item, 1))
    return required ~= nil and required > level() - 1
end
mod.accountHooks = mod.accountHooks or {
}

local function hook(owner, key, make)
    local current = owner[key];
    if type(current) ~= "function" or current == mod.accountHooks[key] then
        return
    end
    local wrapped = make(current)
    local ok = pcall(function()
        owner[key] = wrapped
    end)
    if ok then
        mod.accountHooks[key] = wrapped
    else
        log("Could not hook " .. key)
    end
end
hook(Engine, "IsItemLocked", function(original)
    return function(c, item, ...)
        return mod.itemLocked(tonumber(item))
    end
end)
hook(Engine, "IsItemPurchased", function(original)
    return function(c, item, ...)
        return not mod.itemLocked(tonumber(item))
    end
end)
hook(Engine, "IsItemAttachmentLocked", function(original)
    return function(...)
        if a.unlocked then
            return false
        end;
        return original(...)
    end
end)
hook(_G, "IsProgressionEnabled", function(original)
    return function(...)
        if IsMultiplayer and IsMultiplayer() then
            return true
        end;
        return original(...)
    end
end)
hook(CoD, "SetClassItem", function(original)
    return function(c, class, slot, item, ...)
        if mod.itemLocked(tonumber(item)) then
            log("Item locked until rank " .. tostring((tonumber(Engine.GetItemUnlockLevel(item, 1)) or 0) + 1), c);
            return false
        end
        local result = original(c, class, slot, item, ...)
        if result ~= false and slot == "primary" and mod.saveCustomPrimary and mod.savedPrimaries and (mod.savedPrimaries[class] or 0) > 0 then
            mod.saveCustomPrimary(c,class,0)
        end
        return result
    end
end)

local function localClient(c, client)
    if not Engine.GetClientNum then
        return false
    end
    local number = tonumber(client)
    if not number and type(client) == "string" and Engine.GetScoreboardPlayerData and Enum and Enum.scoreBoardColumns_e then
        local team, row = string.match(client, "team:%s*(-?%d+)%s+client:%s*(-?%d+)")
        if team and tonumber(row) >= 0 then
            number = tonumber(Engine.GetScoreboardPlayerData(tonumber(row), tonumber(team), Enum.scoreBoardColumns_e.SCOREBOARD_COLUMN_CLIENTNUM))
        end
    end
    return number == Engine.GetClientNum(controller(c))
end

local function botLevel(client)
    local number = tonumber(client)
    if not number and type(client) == "string" and Engine.GetScoreboardPlayerData and Enum and Enum.scoreBoardColumns_e then
        local team, row = string.match(client, "team:%s*(-?%d+)%s+client:%s*(-?%d+)")
        if team and tonumber(row) >= 0 then
            number = tonumber(Engine.GetScoreboardPlayerData(tonumber(row), tonumber(team), Enum.scoreBoardColumns_e.SCOREBOARD_COLUMN_CLIENTNUM))
        end
    end
    local b = mod.bots and mod.bots[number];
    return b and b.level
end

local function playerName(c)
    if mod.displayName and mod.displayName ~= "" then
        return mod.displayName
    end
    local name = Engine.GetDvarString and Engine.GetDvarString("name")
    if name and name ~= "" then
        return name
    end
end
hook(Engine, "GetPlayerNameForClientNum", function(original)
    return function(c, client, ...)
        if localClient(c, client) then
            local name = playerName(c);
            if name then
                return name
            end
        end
        return original(c, client, ...)
    end
end)
hook(Engine, "GetGamertagForClient", function(original)
    return function(c, client, ...)
        if localClient(c, client) then
            local name = playerName(c);
            if name then
                return name
            end
        end
        return original(c, client, ...)
    end
end)
hook(Engine, "GetRankStringForClient", function(original)
    return function(c, client, ...)
        if localClient(c, client) then
            return tostring(level())
        end;
        local r = botLevel(client);
        if r then
            return tostring(r)
        end;
        return original(c, client, ...)
    end
end)
hook(Engine, "GetRankIconForClient", function(original)
    return function(c, client, ...)
        if localClient(c, client) then
            return Engine.GetRankIcon(level() - 1, 0)
        end;
        local r = botLevel(client);
        if r then
            return Engine.GetRankIcon(r - 1, 0)
        end;
        return original(c, client, ...)
    end
end)
hook(Engine, "GetScoreboardPlayerData", function(original)
    return function(row, team, column, ...)
        local columns = Enum and Enum.scoreBoardColumns_e
        if columns then
            local client = original(row, team, columns.SCOREBOARD_COLUMN_CLIENTNUM)
            local botRank = botLevel(client)
            if botRank then
                if column == columns.SCOREBOARD_COLUMN_RANK then
                    return botRank - 1
                end
                if column == columns.SCOREBOARD_COLUMN_RANK_ICON then
                    return Engine.GetRankIcon(botRank - 1, 0)
                end
            end
            if localClient(controller(), client) then
                if column == columns.SCOREBOARD_COLUMN_NAME then
                    local name = playerName();
                    if name then
                        return name
                    end
                end
                if column == columns.SCOREBOARD_COLUMN_RANK then
                    return level() - 1
                end
                if column == columns.SCOREBOARD_COLUMN_RANK_ICON then
                    return Engine.GetRankIcon(level() - 1, 0)
                end
            end
        end
        return original(row, team, column, ...)
    end
end)

local function setupMenus()
    if not state or not state.buildMenu or not DataSources or not DataSourceHelpers or not LUI or not LUI.createMenu then
        return
    end

    local function row(text, id, action, disabled)
        return {
            models = {
                displayText = text,
                customId = id,
                disabled = disabled or false
            },
            properties = {
                action = action,
                disabled = disabled or false
            }
        }
    end
    DataSources.T7MPTokenOptions = DataSourceHelpers.ListSetup("T7MPTokenOptions", function(c)
        return {
            row("TOKENS: " .. a.tokens, "balance", nil, true),
            row("DOUBLE XP: " .. (a.seconds > 0 and (math.ceil(a.seconds / 60) .. " MIN LEFT") or "INACTIVE"), "active", nil, true),
            row("USE TOKEN - 15 MIN", "activate", function()
                if mod.activateToken(c) and state.tokenMenu and state.tokenMenu.Options then
                    state.tokenMenu.Options:updateDataSource()
                end
            end, a.tokens == 0 or a.seconds > 0 or (mod.lobbyProgress and mod.lobbyProgress.remaining > 0)),
            row("3X XP TOKENS: " .. (mod.lobbyProgress and mod.lobbyProgress.triple or 0), "triplebalance", nil, true),
            row("USE 3X TOKEN - 15 MIN", "triple", function()
                if mod.activateTripleToken then
                    mod.activateTripleToken(c)
                end
                if state.tokenMenu and state.tokenMenu.Options then
                    state.tokenMenu.Options:updateDataSource()
                end
            end, not mod.lobbyProgress or mod.lobbyProgress.triple == 0 or mod.lobbyProgress.remaining > 0 or a.seconds > 0),
            row("2X EACH RANK / 3X EVERY 10 LEVELS", "help", nil, true),
            row("BACK", "back", function()
                GoBack(state.tokenMenu, controller(c))
            end)
        }
    end, true)
    DataSources.T7MPPatchOptions = DataSourceHelpers.ListSetup("T7MPPatchOptions", function(c)
        return {
            row("T7MP-MOD 0.15", "version", nil, true),
            row("NATIVE RANK-UP POPUPS", "note1", nil, true),
            row("XP-TOKENS: 2X PLAYER XP", "note2", nil, true),
            row("ONE TOKEN PER RANK GAINED", "note3", nil, true),
            row("LOCAL CREATE-A-CLASS RANK GATES", "note4", nil, true),
            row("CONSOLE: name YOUR NAME", "note5", nil, true),
            row("CONSOLE: UnlockAll", "note6", nil, true),
            row("CLOSE", "back", function()
                GoBack(state.patchMenu, controller(c))
            end)
        }
    end, true)
    DataSources.T7MPXPStyleOptions = DataSourceHelpers.ListSetup("T7MPXPStyleOptions", function(c)

        local function choice(label, style)
            local selected = (mod.xpStyle or "bo3") == style
            local entry = row(label .. (selected and " [ACTIVE]" or ""), style, function()
                mod.xpStyle = style;
                Engine.Exec(controller(c), "t7mp_xpstyle " .. style)
                if state.xpStyleMenu and state.xpStyleMenu.Options then
                    state.xpStyleMenu.Options:updateDataSource()
                end
            end)
            entry.properties.selectIndex = selected;
            return entry
        end
        return {
            choice("BO3 BETA XP", "bo3"),
            choice("COD GHOST XP", "ghosts"),
            row("PREVIEW GHOST HITMARKER", "preview", function()
                Engine.Exec(controller(c), "t7mp_ghost_sound")
            end),
            row("BACK", "back", function()
                GoBack(state.xpStyleMenu, controller(c))
            end)
        }
    end, true)
    LUI.createMenu.T7MP_XPStuff = function(c)
        local menu = state.buildMenu("T7MP_XPStuff", "T7MPXPStyleOptions", c, "XP-STUFF")
        state.xpStyleMenu = menu;
        LUI.OverrideFunction_CallOriginalSecond(menu, "close", function()
            if state.xpStyleMenu == menu then
                state.xpStyleMenu = nil
            end
        end)
        return menu
    end
    LUI.createMenu.T7MP_XPTokens = function(c)
        local menu = state.buildMenu("T7MP_XPTokens", "T7MPTokenOptions", c, "XP-TOKENS");
        state.tokenMenu = menu;
        LUI.OverrideFunction_CallOriginalSecond(menu, "close", function()
            if state.tokenMenu == menu then
                state.tokenMenu = nil
            end
        end)
        return menu
    end
    LUI.createMenu.T7MP_PatchNotes = function(c)
        local menu = CoD.Menu.NewForUIEditor("T7MP_PatchNotes")
        menu:setOwner(c);
        menu:setLeftRight(true, true, 0, 0);
        menu:setTopBottom(true, true, 0, 0)
        menu.soundSet = "default";
        menu.anyChildUsesUpdateState = true;
        menu.onlyChildrenFocusable = true
        menu.disableBlur = true;
        menu.disablePopupOpenCloseAnim = true
        menu.buttonModel = Engine.CreateModel(Engine.GetModelForController(c), "T7MP_PatchNotes.buttonPrompts")
        local children = {
        }

        local function image(l, t, r, b, red, green, blue, alpha)
            local e = LUI.UIImage.new();
            e:setLeftRight(true, false, l, r);
            e:setTopBottom(true, false, t, b)
            e:setRGB(red, green, blue);
            e:setAlpha(alpha or 1);
            menu:addElement(e);
            children[#children + 1] = e;
            return e
        end

        local function text(l, t, r, b, value, size, color)
            local e = LUI.UIText.new();
            e:setLeftRight(true, false, l, r);
            e:setTopBottom(true, false, t, b)
            e:setTTF("fonts/UnitedSansSmCdBd_0.ttf");
            e:setText(value)
            if color then
                e:setRGB(color[1], color[2], color[3])
            end
            if Enum.LUIAlignment then
                e:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
            end
            menu:addElement(e);
            children[#children + 1] = e;
            return e
        end
        image(0, 0, 1280, 720, 0, 0, 0, 0.88)
        image(170, 70, 1110, 650, 0.055, 0.065, 0.08, 1)
        image(170, 70, 178, 650, 1, 0.42, 0.08, 1)
        image(210, 191, 1070, 193, 0.24, 0.27, 0.32, 1)
        text(215, 104, 1050, 150, "T7MP-MOD", 42, {
            1,
            0.47,
            0.12
        })
        text(215, 155, 1050, 180, "PATCH NOTES   /   VERSION 0.23", 22, {
            0.75,
            0.79,
            0.85
        })
        text(220, 222, 1040, 250, "PROGRESSION", 25, {
            1,
            0.55,
            0.15
        })
        text(220, 263, 1040, 288, "Discord RPC shows your match, map, mode and player count.", 22, {
            1,
            1,
            1
        })
        text(220, 297, 1040, 322, "Set your T7MP-MOD Application ID in discord.ini.", 22, {
            0.85,
            0.89,
            0.94
        })
        text(220, 353, 1040, 381, "FIXES & COMMANDS", 25, {
            1,
            0.55,
            0.15
        })
        text(220, 395, 1040, 420, "name YourName   /   UnlockAll 1   /   UnlockAll 0", 22, {
            1,
            1,
            1
        })
        text(220, 432, 1040, 458, "Edit bots.json for bot names and random level ranges.", 22, {
            0.85,
            0.89,
            0.94
        })
        local button = LUI.UIButton.new();
        button:setLeftRight(true, false, 220, 500);
        button:setTopBottom(true, false, 555, 605)
        local fill = LUI.UIImage.new();
        fill:setLeftRight(true, true, 0, 0);
        fill:setTopBottom(true, true, 0, 0);
        fill:setRGB(1, 0.42, 0.08);
        button:addElement(fill)
        local label = LUI.UIText.new();
        label:setLeftRight(true, true, 20, - 10);
        label:setTopBottom(true, true, 10, - 10);
        label:setTTF("fonts/UnitedSansSmCdBd_0.ttf");
        label:setText("CONTINUE");
        label:setRGB(0.04, 0.04, 0.04);
        button:addElement(label)
        button:makeFocusable();
        button.id = "ContinueButton";
        menu:addElement(button);
        menu.ContinueButton = button
        button:registerEventHandler("gain_focus", function(element, event)
            if LUI.UIButton.gainFocus then
                LUI.UIButton.gainFocus(element, event)
            end;
            fill:setRGB(1, 0.42, 0.08);
            label:setRGB(0.04, 0.04, 0.04);
            return true
        end)
        button:registerEventHandler("lose_focus", function(element, event)
            if LUI.UIButton.loseFocus then
                LUI.UIButton.loseFocus(element, event)
            end;
            fill:setRGB(0.2, 0.23, 0.28);
            label:setRGB(1, 1, 1);
            return true
        end)
        button:registerEventHandler("button_action", function()
            GoBack(menu, controller(c));
            return true
        end)
        menu:AddButtonCallbackFunction(button, c, Enum.LUIButton.LUI_KEY_XBA_PSCROSS, "ENTER", function()
            GoBack(menu, controller(c));
            return true
        end, function()
            return true
        end, false)
        menu:AddButtonCallbackFunction(menu, c, Enum.LUIButton.LUI_KEY_XBB_PSCIRCLE, nil, function()
            GoBack(menu, controller(c));
            return true
        end, function()
            return false
        end, false)
        text(530, 568, 1040, 590, "ENTER / A: CONTINUE     ESC / B: CLOSE", 18, {
            0.72,
            0.77,
            0.84
        })
        menu:processEvent({
            name = "menu_loaded",
            controller = c
        });
        menu:processEvent({
            name = "update_state",
            menu = menu
        })
        button:processEvent({
            name = "gain_focus",
            controller = c
        })
        LUI.OverrideFunction_CallOriginalSecond(menu, "close", function()
            fill:close();
            label:close();
            button:close();
            for _, child in ipairs(children) do
                child:close()
            end
            Engine.UnsubscribeAndFreeModel(menu.buttonModel);
            if state.patchMenu == menu then
                state.patchMenu = nil
            end
        end)
        state.patchMenu = menu;
        return menu
    end

end
setupMenus()

local function launchNotes(c)
    if mod.patchNotesShown or not state or not LUI or not LUI.roots or not LUI.createMenu.T7MP_PatchNotes then
        return
    end
    local nav = Engine.GetModel(Engine.GetGlobalModel(), "lobbyRoot.lobbyNav")
    local value = nav and Engine.GetModelValue(nav)
    local targets = LobbyData and LobbyData.UITargets
    if not targets or not ((targets.UI_MAIN and value == targets.UI_MAIN.id) or (targets.UI_MODESELECT and value == targets.UI_MODESELECT.id)) then
        return
    end
    local seen, count = {
    }, 0

    local function find(e, depth)
        if not e or seen[e] or depth > 14 or count >= 512 then
            return
        end
        seen[e] = true;
        count = count + 1
        if e.id == "Lobby" or e.menuName == "Lobby" then
            return e
        end
        if e.getFirstChild then
            local child = e:getFirstChild()
            while child and not seen[child] do
                local match = find(child, depth + 1);
                if match then
                    return match
                end
                child = child.getNextSibling and child:getNextSibling()
            end
        end
    end
    for _, root in pairs(LUI.roots) do
        local menu = find(root, 0)
        if menu then
            local ok, popup = pcall(OpenPopup, menu, "T7MP_PatchNotes", controller(c));
            if ok and popup then
                mod.patchNotesShown = true;
                Engine.Exec(controller(c), "t7mp_notes_seen")
            end;
            return
        end
    end
end

function mod.accountTick(c)
    a.ticks = (a.ticks or 0) + 1
    if a.ticks < 5 then
        return
    end;
    a.ticks = 0
    local inGame = Engine.IsInGame and Engine.IsInGame()
    if inGame and a.seconds > 0 then
        a.seconds = a.seconds - 1
        if a.seconds == 0 or a.seconds % 30 == 0 then
            mod.saveAccount(c)
        end
    elseif not inGame then
        if a.wasInGame and a.seconds > 0 then
            mod.saveAccount(c)
        end
        launchNotes(c)
    end
    a.wasInGame = inGame
end
