if not CoD or not CoD.T7MPMod or not Engine or not LUI then return end
local mod=CoD.T7MPMod
local state=mod.primaryGrid or {hooks={}}
mod.primaryGrid=state
local weapons={
    weapon_smg={id=1,name="MSMC",rank=60,donor="smg_standard"},
    weapon_assault={id=2,name="FAMAS",rank=55,donor="ar_standard"}
}
local byId={[1]=weapons.weapon_smg,[2]=weapons.weapon_assault}
local function allowed(w)
    return (mod.account and mod.account.unlocked) or mod.playerRank and mod.playerRank()>=w.rank
end
local function value(model,key)
    local child=model and Engine.GetModel(model,key)
    return child and Engine.GetModelValue(child)
end
local function marked(element,c)
    if not element or not element.getModel then return nil end
    return byId[tonumber(value(element:getModel(c),"t7mpPrimary"))]
end
function mod.saveCustomPrimary(c,index,id)
    mod.savedPrimaries=mod.savedPrimaries or {}
    mod.savedPrimaries[index]=id
    Engine.Exec(c,"t7mp_primary "..index.." "..id)
end
local function wrap(owner,key,make)
    if not owner or type(owner[key])~="function" or state.hooks[key]==owner[key] then return end
    local fn=make(owner[key])
    owner[key]=fn
    state.hooks[key]=fn
end
local function gridWeapon(list)
    local source=DataSources.Unlockables
    local w=weapons[source.currentFilter]
    if w and (list.id=="weaponList" or (list.menu and list.menu.menuName=="PrimaryWeaponSelect")) then
        return w
    end
end
local function makeRow(c,list,w)
    local group=DataSources.Unlockables.currentFilter
    local rows=list.dataSource and list.dataSource[group]
    local donor=Engine.GetItemIndexFromReference(w.donor,1)
    if not donor or donor<=0 then donor=Engine.GetItemIndexFromReference(w.donor.."_mp",1) end
    local row=Engine.CreateModel(Engine.GetModelForController(c),"T7MP.PrimaryGrid."..group)
    local function set(k,v)
        if v~=nil then Engine.SetModelValue(Engine.CreateModel(row,k),v) end
    end
    for _,stock in ipairs(rows or {}) do
        if value(stock,"itemIndex")==donor then
            for _,k in ipairs({"image","desc","description","allocation","weaponAttributes.damage","weaponAttributes.range","weaponAttributes.fireRate","weaponAttributes.accuracy"}) do
                set(k,value(stock,k))
            end
            break
        end
    end
    set("image",w.id==1 and "t7mp_preview_msmc" or "t7mp_preview_famas")
    set("itemIndex",donor)
    set("group",group)
    set("t7mpPrimary",w.id)
    set("name",allowed(w) and w.name or (w.name.."  [LEVEL "..w.rank.."]"))
    set("unlockLevel",w.rank-1)
    return row
end
local function install()
    local source=DataSources and DataSources.Unlockables
    wrap(source,"getCount",function(original)
        return function(list)
            local count=original(list)
            return count+(gridWeapon(list) and 1 or 0)
        end
    end)
    wrap(source,"getItem",function(original)
        return function(c,list,index)
            local w=gridWeapon(list)
            if w and index==#(list.dataSource[DataSources.Unlockables.currentFilter] or {})+1 then
                return makeRow(c,list,w)
            end
            return original(c,list,index)
        end
    end)
    for _,key in ipairs({"IsCACItemLocked","IsCACItemLockedForBeta","IsCACItemLockedForGamesCom","IsCACItemClassified","IsCACItemEquipped"}) do
        local kind=key
        wrap(_G,key,function(original)
            return function(menu,element,c,...)
                local w=marked(element,c)
                if w then
                    if kind=="IsCACItemClassified" then return false end
                    if kind=="IsCACItemEquipped" then
                        local pc=CoD.perController[c]
                        return pc and mod.savedPrimaries and mod.savedPrimaries[pc.classNum]==w.id or false
                    end
                    return not allowed(w)
                end
                return original(menu,element,c,...)
            end
        end)
    end
    for _,key in ipairs({"IsCACItemPurchased","IsCACWeaponVariantAvailable","IsCACItemNew"}) do
        local purchased=key=="IsCACItemPurchased"
        wrap(_G,key,function(original)
            return function(element,c,...)
                if marked(element,c) then return purchased end
                return original(element,c,...)
            end
        end)
    end
    wrap(_G,"CAC_TabChanged",function(original)
        return function(menu,...)
            if menu.t7mpPreview then menu.t7mpPreview:setAlpha(0) end
            return original(menu,...)
        end
    end)
    wrap(_G,"FocusWeapon",function(original)
        return function(menu,element,c,...)
            local w=marked(element,c)
            if not w then
                if menu.t7mpPreview then menu.t7mpPreview:setAlpha(0) end
                return original(menu,element,c,...)
            end
            if not menu.t7mpPreview then
                local panel=LUI.UIElement.new()
                panel:setLeftRight(true,false,395,1095)
                panel:setTopBottom(true,false,185,535)
                local background=LUI.UIImage.new()
                background:setLeftRight(true,true,0,0)
                background:setTopBottom(true,true,0,0)
                background:setRGB(0.065,0.075,0.09)
                panel:addElement(background)
                local image=LUI.UIImage.new()
                image:setLeftRight(true,true,8,-8)
                image:setTopBottom(true,true,4,-4)
                panel:addElement(image)
                panel.weaponImage=image
                menu:addElement(panel)
                menu.t7mpPreview=panel
            end
            menu.t7mpPreview.weaponImage:setImage(RegisterImage(w.id==1 and "t7mp_preview_msmc" or "t7mp_preview_famas"))
            menu.t7mpPreview:setAlpha(1)
        end
    end)
    wrap(_G,"SetClassItem",function(original)
        return function(menu,element,c,...)
            local w=marked(element,c)
            if not w then return original(menu,element,c,...) end
            if not allowed(w) then return end
            local class=CoD.perController[c].classNum
            local donor=value(element:getModel(c),"itemIndex")
            local result=original(menu,element,c,...)
            if donor and donor>0 and CoD.GetClassItem(c,class,"primary")==donor then
                mod.saveCustomPrimary(c,class,w.id)
            end
            return result
        end
    end)
end
install()
local root=LUI.roots and (LUI.roots.UIRootFull or LUI.roots.UIRoot0)
if state.timer then state.timer:close() end
if root and LUI.UITimer and LUI.UITimer.newElementTimer then
    state.timer=LUI.UITimer.newElementTimer(500,false,install)
    root:addElement(state.timer)
end
