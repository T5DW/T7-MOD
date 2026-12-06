-- Mouse-enabled LUI list widgets. XP menus use a red selection/hover accent.
if not CoD or not Engine or not LUI or not LUI.UIElement or type(InheritFrom) ~= "function" then
    return
end
CoD.T7MPMod = CoD.T7MPMod or {
}

local function fill(parent, x, width, r, g, b, alpha)
    local e = LUI.UIImage.new()
    e:setLeftRight(true, false, x, x + width)
    e:setTopBottom(true, false, 0, 26)
    e:setRGB(r, g, b);
    e:setAlpha(alpha)
    if e.setHandleMouse then
        e:setHandleMouse(false)
    end
    parent:addElement(e)
    return e
end
CoD.T7MPPlaylistButton = CoD.T7MPPlaylistButton or InheritFrom(LUI.UIElement)
CoD.T7MPXPButton = CoD.T7MPXPButton or InheritFrom(LUI.UIElement)

local function makeButton(menu, controller, red)
    local self = LUI.UIElement.new()
    self:setClass(red and CoD.T7MPXPButton or CoD.T7MPPlaylistButton)
    self.id = red and "T7MPXPButton" or "T7MPPlaylistButton"
    self.soundSet = "default"
    self:setLeftRight(true, false, 0, 280)
    self:setTopBottom(true, false, 0, 27)
    self:makeFocusable()
    if self.setHandleMouse then
        self:setHandleMouse(true)
    end
    local background = fill(self, 0, 280, 0.025, 0.035, 0.045, 0.94)
    local edge = fill(self, 0, 3, red and 1 or 0.15, red and 0.1 or 0.8, red and 0.1 or 1, 0)
    local label = LUI.UIText.new()
    label:setLeftRight(true, false, 12, 270)
    label:setTopBottom(true, false, 4, 22)
    label:setTTF("fonts/UnitedSansSmCdBd_0.ttf")
    if Enum and Enum.LUIAlignment then
        label:setAlignment(Enum.LUIAlignment.LUI_ALIGNMENT_LEFT)
    end
    if label.setHandleMouse then
        label:setHandleMouse(false)
    end
    self:addElement(label)
    local hovered, focused, pressed = false, false, false

    local function paint(active)
        active = active and not self.disabled
        background:setRGB(active and (red and 0.62 or 0.03) or 0.025,
        active and (red and 0.035 or 0.32) or 0.035,
        active and (red and 0.045 or 0.43) or 0.045)
        edge:setAlpha(active and 1 or 0)
    end
    self:linkToElementModel(self, "displayText", true, function(model)
        label:setText(Engine.Localize(Engine.GetModelValue(model) or ""))
    end)
    self:linkToElementModel(self, "disabled", true, function(model)
        local value = Engine.GetModelValue(model)
        self.disabled = value == true or value == 1
        label:setAlpha(self.disabled and 0.4 or 1)
        paint(hovered or focused)
    end)

    local function action(element, event)
        if not element.disabled and type(ProcessListAction) == "function" then
            ProcessListAction(menu, element, event.controller or controller)
        end
        return true
    end
    self:registerEventHandler("gain_focus", function(element, event)
        focused = true;
        paint(true)
        return LUI.UIElement.gainFocus and LUI.UIElement.gainFocus(element, event)
    end)
    self:registerEventHandler("lose_focus", function(element, event)
        focused = false;
        paint(hovered)
        return LUI.UIElement.loseFocus and LUI.UIElement.loseFocus(element, event)
    end)
    self:registerEventHandler("mouseenter", function()
        hovered = true;
        paint(true);
        return true
    end)
    self:registerEventHandler("mouseleave", function()
        hovered = false;
        pressed = false;
        paint(focused);
        return true
    end)
    self:registerEventHandler("leftmousedown", function()
        pressed = not self.disabled;
        paint(true);
        return true
    end)
    self:registerEventHandler("leftmouseup", function(element, event)
        local clicked = pressed and event.inside and not element.disabled
        pressed = false
        if clicked then
            return action(element, event)
        end
        return event.inside == true
    end)
    self:registerEventHandler("button_action", action)
    self.clipsPerState = {
        DefaultState = {
            DefaultClip = function()
                paint(hovered or focused)
            end,
            Focus = function()
                paint(true)
            end,
            GainFocus = function()
                paint(true)
            end,
            LoseFocus = function()
                paint(hovered)
            end,
            Over = function()
                paint(true)
            end,
            GainOver = function()
                paint(true)
            end,
            LoseOver = function()
                paint(focused)
            end
        }
    }
    LUI.OverrideFunction_CallOriginalSecond(self, "close", function()
        label:close();
        background:close();
        edge:close()
    end)
    return self
end
CoD.T7MPPlaylistButton.new = function(menu, controller)
    return makeButton(menu, controller, false)
end
CoD.T7MPXPButton.new = function(menu, controller)
    return makeButton(menu, controller, true)
end
