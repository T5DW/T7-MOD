local commands, nativeSelects, nativeFocus, classWrites = {
}, 0, 0, {
}

local function node()
    return {
        children = {
        }
    }
end
local controller = node()
Engine = {
}

function Engine.CreateModel(parent, key)
    parent.children[key] = parent.children[key] or node()
    return parent.children[key]
end

function Engine.GetModel(parent, key)
    return parent and parent.children[key]
end

function Engine.SetModelValue(m, v)
    m.value = v
end

function Engine.GetModelValue(m)
    return m.value
end

function Engine.GetModelForController()
    return controller
end

function Engine.Exec(c, cmd)
    commands[#commands + 1] = cmd
end

function Engine.GetPrimaryController()
    return 0
end
Enum = {
    eWeaponOptionGroup = {
        WEAPONOPTION_GROUP_CAMO = 0
    }
}
CoD = {
    T7MPMod = {
        customCamos = {
            {
                slot = 1,
                name = "Ocean",
                icon = "t7mp_camo_icon_1"
            },
            {
                slot = 100,
                name = "Last",
                icon = "t7mp_camo_icon_100"
            }
        }
    },
    perController = {
        [0] = {
            classNum = 0,
            weaponCategory = "primary"
        }
    }
}

function CoD.SetClassItem(c, number, key, v)
    classWrites[#classWrites + 1] = {
        key,
        v
    }
end
local stock = node()
local kind = Engine.CreateModel(stock, "weaponOptionTypeName");
Engine.SetModelValue(kind, "camo")

function CoD.GetWeaponOptionsTable()
    return {
        camo = {
            stock
        },
        reticle = {
            stock
        }
    }
end

function SetWeaponOptionClassItem()
    nativeSelects = nativeSelects + 1
end

function WC_WeaponOptionGainFocus()
    nativeFocus = nativeFocus + 1
end

function Gunsmith_FocusCamo()
    nativeFocus = nativeFocus + 1
end

function Gunsmith_SelectCamo()
    nativeSelects = nativeSelects + 1
end
local baseCategory = node()
Engine.SetModelValue(Engine.CreateModel(baseCategory, "type"), "paintjob")
DataSources = {
    GunsmithCamoList = {
        prepare = function(c, list)
            list.camos = {
                {
                    model = stock
                }
            }
        end
    },
    WeaponCustomCategory = {
        prepare = function()
        end,
        getCount = function()
            return 1
        end,
        getItem = function()
            return baseCategory
        end,
        getCustomPropertiesForItem = function()
            return {
                original = true
            }
        end
    }
}
LUI = {
}
local file = assert(arg[1]);
dofile(file)
local options = CoD.GetWeaponOptionsTable(0)
assert(#options.camo == 3 and #options.reticle == 1)
local customModel = options.camo[3]
assert(Engine.GetModelValue(Engine.GetModel(customModel, "itemIndex")) == 9100)

local function element(m)
    return {
        getModel = function(self, c, key)
            if key then
                return Engine.GetModel(m, key)
            end
            return m
        end
    }
end
SetWeaponOptionClassItem({
}, element(customModel), 0)
assert(commands[#commands] == "camo_select 100" and nativeSelects == 0)
assert(classWrites[1][1] == "primarycamo" and classWrites[1][2] == 0)
WC_WeaponOptionGainFocus({
}, element(customModel), 0)
assert(nativeFocus == 0)
SetWeaponOptionClassItem({
}, element(stock), 0)
assert(commands[#commands] == "camo_select 0" and nativeSelects == 1)
WC_WeaponOptionGainFocus({
}, element(stock), 0);
assert(nativeFocus == 1)
local list = {
};
DataSources.GunsmithCamoList.prepare(0, list)
assert(#list.camos == 3)
Gunsmith_SelectCamo({
}, element(list.camos[2].model), 0)
assert(commands[#commands] == "camo_select 1" and nativeSelects == 1)
local cat = DataSources.WeaponCustomCategory
local categories = {
};
cat.prepare(0, categories)
assert(cat.getCount(categories) == 2)
assert(Engine.GetModelValue(Engine.GetModel(cat.getItem(0, categories, 2), "type")) == "camo")
assert(cat.getCustomPropertiesForItem(categories, 2).viewWidget == "CoD.WeaponCustomizationSelect")
assert(cat.getCustomPropertiesForItem(categories, 1).original)
-- Reload must preserve the original functions and append once per fresh list.
dofile(file)
assert(#CoD.GetWeaponOptionsTable(0).camo == 3)
DataSources.GunsmithCamoList.prepare(0, list);
assert(#list.camos == 3)
Engine.SetModelValue(Engine.GetModel(baseCategory, "type"), "camo")
cat.prepare(0, categories);
assert(cat.getCount(categories) == 1)
CoD.T7MPMod.customCamos = {
}
cat.prepare(0, categories);
assert(cat.getCount(categories) == 1)
CoD.WeaponOptionsTable = {
};
CoD.T7MPMod.refreshCamos();
assert(CoD.WeaponOptionsTable == nil)
print("PASS custom camo models/category/gunsmith slots, native selection guards, stock selection, hot reload without duplicate slots")
