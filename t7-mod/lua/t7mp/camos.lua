-- Custom entries use private UI models. Never send their synthetic indices into
-- native weapon-option arrays. Selection goes to the DLL's texture replacement.
if not CoD or not Engine or not LUI then
    return
end
CoD.T7MPMod = CoD.T7MPMod or {
}
local mod = CoD.T7MPMod
local state = mod.camoUI or {
}
mod.camoUI = state
mod.customCamos = mod.customCamos or {
}
state.originals = state.originals or {
}
state.wrappers = state.wrappers or {
}

local function value(model, key)
    local child = model and Engine.GetModel(model, key)
    return child and Engine.GetModelValue(child)
end

local function set(model, key, v)
    Engine.SetModelValue(Engine.CreateModel(model, key), v)
end

local function custom(element, controller)
    if not element or not element.getModel then
        return nil
    end
    local m = element:getModel(controller, "t7mpCustomCamo")
    local slot = m and tonumber(Engine.GetModelValue(m))
    if slot and slot >= 1 and slot <= 100 then
        return slot
    end
end

local function model(controller, entry)
    local root = Engine.CreateModel(Engine.GetModelForController(controller), "T7MP.CustomCamos")
    local m = Engine.CreateModel(root, "slot" .. entry.slot)
    local group = Enum and Enum.eWeaponOptionGroup and Enum.eWeaponOptionGroup.WEAPONOPTION_GROUP_CAMO or 0
    set(m, "name", entry.name)
    set(m, "image", entry.icon)
    set(m, "ref", "t7mp_customcamo" .. entry.slot)
    set(m, "itemIndex", 9000 + entry.slot)
    set(m, "weaponOptionSubIndex", 9000 + entry.slot)
    set(m, "weaponOptionTypeName", "camo")
    set(m, "weaponOptionType", group)
    set(m, "t7mpCustomCamo", entry.slot)
    set(m, "allocation", 0)
    set(m, "isLocked", false)
    set(m, "isEquipped", mod.selectedCustomCamo == entry.slot)
    return m
end

local function select(slot, controller)
    mod.selectedCustomCamo = slot
    -- Clear the stock overlay so it cannot hide the custom diffuse texture.
    local pc = CoD.perController and CoD.perController[controller]
    if pc and pc.classNum and pc.weaponCategory and CoD.SetClassItem then
        CoD.SetClassItem(controller, pc.classNum, pc.weaponCategory .. "camo", 0)
        if CoD.CACUtility and CoD.CACUtility.UpdateWeaponOptions and pc.classModel then
            CoD.CACUtility.UpdateWeaponOptions(controller, pc.classModel)
        end
    end
    Engine.Exec(controller, "camo_select " .. slot)
end

local function wrap(owner, key, build)
    local current = owner[key]
    if type(current) ~= "function" or current == state.wrappers[key] then
        return
    end
    state.originals[key] = current
    local fn = build(current)
    owner[key] = fn
    state.wrappers[key] = fn
end

local function install()
    wrap(CoD, "GetWeaponOptionsTable", function(original)
        return function(controller, ...)
            local options = original(controller, ...) or {
            }
            options.camo = options.camo or {
            }
            for _, entry in ipairs(mod.customCamos) do
                options.camo[#options.camo + 1] = model(controller, entry)
            end
            return options
        end
    end)
    -- Existing engine globals may be replaced; no new globals are created.
    wrap(_G, "SetWeaponOptionClassItem", function(original)
        return function(menu, element, controller, ...)
            local slot = custom(element, controller)
            if slot then
                select(slot, controller);
                return
            end
            local kind = value(element:getModel(), "weaponOptionTypeName")
            if kind == "camo" then
                mod.selectedCustomCamo = nil;
                Engine.Exec(controller, "camo_select 0")
            end
            return original(menu, element, controller, ...)
        end
    end)
    wrap(_G, "WC_WeaponOptionGainFocus", function(original)
        return function(menu, element, controller, ...)
            if custom(element, controller) then
                return
            end
            return original(menu, element, controller, ...)
        end
    end)
    wrap(_G, "Gunsmith_FocusCamo", function(original)
        return function(menu, element, controller, ...)
            if custom(element, controller) then
                return
            end
            return original(menu, element, controller, ...)
        end
    end)
    wrap(_G, "Gunsmith_SelectCamo", function(original)
        return function(menu, element, controller, ...)
            local slot = custom(element, controller)
            if slot then
                select(slot, controller);
                return
            end
            mod.selectedCustomCamo = nil
            Engine.Exec(controller, "camo_select 0")
            return original(menu, element, controller, ...)
        end
    end)
    local gunsmith = DataSources and DataSources.GunsmithCamoList
    if gunsmith then
        wrap(gunsmith, "prepare", function(original)
            return function(controller, list, ...)
                original(controller, list, ...)
                list.camos = list.camos or {
                }
                for _, entry in ipairs(mod.customCamos) do
                    list.camos[#list.camos + 1] = {
                        model = model(controller, entry),
                        properties = {
                            selectIndex = mod.selectedCustomCamo == entry.slot
                        }
                    }
                end
            end
        end)
    end
    -- The beta hides the ordinary CAMO category behind ui_execdemo_beta.
    -- Add just that category when folders exist; other beta feature gates stay intact.
    local categories = DataSources and DataSources.WeaponCustomCategory
    if categories and categories ~= state.categorySource then
        state.categorySource = categories
        local prepare, count, item, props = categories.prepare, categories.getCount, categories.getItem, categories.getCustomPropertiesForItem
        categories.prepare = function(controller, list, ...)
            prepare(controller, list, ...)
            list.t7mpCamoCategory = nil
            list.t7mpCamoBaseCount = count(list)
            if #mod.customCamos == 0 then
                return
            end
            for i = 1, list.t7mpCamoBaseCount do
                if value(item(controller, list, i), "type") == "camo" then
                    return
                end
            end
            local m = Engine.CreateModel(Engine.GetModelForController(controller), "T7MP.CamoCategory")
            set(m, "displayText", "CAMOS")
            set(m, "type", "camo")
            set(m, "name", "Custom camos")
            set(m, "image", mod.customCamos[1].icon)
            list.t7mpCamoCategory = m
        end
        categories.getCount = function(list)
            return count(list) + (list.t7mpCamoCategory and 1 or 0)
        end
        categories.getItem = function(controller, list, index)
            if list.t7mpCamoCategory and index == list.t7mpCamoBaseCount + 1 then
                return list.t7mpCamoCategory
            end
            return item(controller, list, index)
        end
        categories.getCustomPropertiesForItem = function(list, index)
            if list.t7mpCamoCategory and index == list.t7mpCamoBaseCount + 1 then
                return {
                    viewWidget = "CoD.WeaponCustomizationSelect",
                    xcamNotetrack = "select01"
                }
            end
            return props and props(list, index) or {
            }
        end
    end
end

function mod.refreshCamos()
    CoD.WeaponOptionsTable = nil
end

local function tick()
    install()
    local c = Engine.GetPrimaryController and Engine.GetPrimaryController() or 0
    Engine.Exec(c, "t7mp_camotick")
end
if state.timer then
    pcall(function()
        state.timer:close()
    end)
end
local root = LUI.roots and (LUI.roots.UIRootFull or LUI.roots.UIRoot0)
if root and LUI.UITimer and LUI.UITimer.newElementTimer then
    state.timer = LUI.UITimer.newElementTimer(1500, false, tick)
    root:addElement(state.timer)
end
install()
Engine.Exec(Engine.GetPrimaryController and Engine.GetPrimaryController() or 0, "t7mp_camo_catalog")
