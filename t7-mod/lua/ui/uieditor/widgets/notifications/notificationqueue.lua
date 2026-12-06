require( "ui.uieditor.widgets.Notifications.NotificationQueueWidgets.NotificationRewardQueue" )

local f0_local0 = 1.5
local f0_local1 = 250
local f0_local2 = 500
local f0_local3 = 0
local f0_local4 = 250
local f0_local5 = 0.75
local f0_local6 = 0.65
local f0_local7 = {
    WeaponLevelUp = "107 42 187",
    RankUp = "69 218 255"
}
local f0_local8 = {
    Medal = 3
}
local f0_local9 = {
    Medal = 2300,
    WeaponLevelUp = 2000,
    RankUp = 3000
}
local f0_local10 = {
    Medal = 1,
    WeaponLevelUp = 5,
    RankUp = 7
}
local f0_local11 = nil
local f0_local12 = {
}
local f0_local13 = {
}
local f0_local14 = {
}
local f0_local15, f0_local16, f0_local17, f0_local18, f0_local19 = nil
local f0_local20 = function ( f1_arg0, f1_arg1 )
    if CoD.IsShoutcaster( f1_arg1.controller ) and not CoD.ShoutcasterProfileVarBool( f1_arg1.controller, "shoutcaster_playernotifications" ) then
        f1_arg0:setAlpha( 0 )
    else
        f1_arg0:setAlpha( 1 )
    end
end

local PostLoadFunc = function ( self, controller, menu )
    CoD.T7MPMod = CoD.T7MPMod or {
    }
    CoD.T7MPMod.queues = CoD.T7MPMod.queues or {
    }
    CoD.T7MPMod.queues[controller] = self
    self.t7mpEnqueue = function(_, notification)
        f0_local11(self, notification)
    end
    if Engine.Exec then
        Engine.Exec(controller, "t7mp_lualog Native rank/weapon popup queue ready")
    end
    LUI.OverrideFunction_CallOriginalSecond(self, "close", function()
        if CoD.T7MPMod.queues[controller] == self then
            CoD.T7MPMod.queues[controller] = nil
        end
    end)
    self.controller = controller
    self.menu = menu
    self:setModel( Engine.CreateModel( Engine.GetModelForController( controller ), "NotificationQueue" ) )
    self.availableNotificationModels = {
    }
    local f2_local0 = 0
    for f2_local4, f2_local5 in pairs( f0_local8 ) do
        if f2_local0 < f2_local5 then
            f2_local0 = f2_local5
        end
    end
    f2_local0 = f2_local0 + 1
    for f2_local1 = 1, f2_local0, 1 do
        table.insert( self.availableNotificationModels, Engine.CreateModel( self:getModel(), "Notification" .. f2_local1 ) )
    end
    self.notificationWidgetsBeingShown = {
    }
    self.notificationQueue = {
    }
    self:subscribeToGlobalModel( controller, "PerController", "scriptNotify", function ( model )
        local modelValue = Engine.GetModelValue( model )
        local f3_local1 = {
            controller = controller,
            name = modelValue,
            data = CoD.GetScriptNotifyData( model )
        }
        if modelValue == "medal_received" then
            f0_local16( self, f3_local1 )
        elseif modelValue == "gun_level_complete" then
            f0_local11( self, {
                rank = f3_local1.data[1],
                itemIndex = f3_local1.data[2],
                attachmentIndex = f3_local1.data[3],
                rewardXP = f3_local1.data[4],
                type = "WeaponLevelUp"
            } )
        elseif modelValue == "rank_up" then
            f0_local11( self, {
                rank = f3_local1.data[1],
                prestige = f3_local1.data[2],
                unlockTokensAdded = f3_local1.data[3],
                type = "RankUp"
            } )
        end
    end )
    self:registerEventHandler("notification_time_up", function(_, event)
        local container = event and event.notificationContainer
        if not container or container.fadingOffQueue then
            return
        end
        container.timeUp = true
        if container.widget:hasClip("TimeUp") then
            container.widget:registerEventHandler("clip_over", function()
                f0_local17(self, container)
            end)
            container.widget:playClip("TimeUp")
        else
            container:registerEventHandler("transition_complete_time_up", function()
                f0_local17(self, container)
            end)
            container:beginAnimation("time_up", f0_local2)
            container:setAlpha(0)
        end
    end)

    self:registerEventHandler( "queue_done_animating", function ( element, event )
        element.queueAnimating = nil
        f0_local19( element )
    end )
    local f2_local1 = function ( f8_arg0 )
        f0_local20( self, {
            controller = controller
        } )
    end

    if IsMultiplayer() then
        local f2_local2 = Engine.GetModelForController( controller )
        self:subscribeToModel( Engine.GetModel( f2_local2, "UIVisibilityBit." .. Enum.UIVisibilityBit.BIT_TEAM_SPECTATOR ), f2_local1 )
        self:subscribeToModel( Engine.GetModel( f2_local2, "CodCaster.profileSettingsUpdated" ), f2_local1 )
    end
end

f0_local11 = function ( f9_arg0, f9_arg1 )
    if Engine.IsVisibilityBitSet( f9_arg0.controller, Enum.UIVisibilityBit.BIT_GAME_ENDED ) then
        return
    end
    f9_arg1.priority = f0_local10[f9_arg1.type]
    local f9_local0 = 1
    while f9_local0 <= #f9_arg0.notificationQueue do
        if f9_arg1.priority < f9_arg0.notificationQueue[f9_local0].priority then
            break
        end
        f9_local0 = f9_local0 + 1
    end
    table.insert( f9_arg0.notificationQueue, f9_local0, f9_arg1 )
    f0_local19( f9_arg0 )
end

f0_local13.Medal = function ( f10_arg0, f10_arg1 )
    if not f10_arg0.numStacks then
        f10_arg0.numStacks = 2
    else
        f10_arg0.numStacks = f10_arg0.numStacks + 1
    end
    Engine.SetModelValue( Engine.CreateModel( f10_arg0.widget:getModel(), "subtitle" ), "x" .. f10_arg0.numStacks )
end

f0_local12.Medal = function ( f11_arg0, f11_arg1, f11_arg2 )
    local f11_local0, f11_local1, f11_local2, f11_local3 = f0_local15( f11_arg1.scoreInfoIndex )
    local f11_local4 = Engine.CreateModel( f11_arg2, "backing" )
    local f11_local5 = Engine.CreateModel( f11_arg2, "icon" )
    local f11_local6 = Engine.CreateModel( f11_arg2, "title" )
    local f11_local7 = Engine.CreateModel( f11_arg2, "subtitle" )
    Engine.SetModelValue( f11_local6, f11_local0 )
    Engine.SetModelValue( f11_local7, "" )
    Engine.SetModelValue( f11_local5, f11_local1 )
    Engine.SetModelValue( f11_local4, f11_local2 )
    return CoD[f11_local3].new( f11_arg0.menu, f11_arg0.controller )
end

-- The prototype can load its queue before the optional level-up widget factories.
local function rankPanel(title,subtitle)
    local panel=LUI.UIElement.new()
    panel:setLeftRight(false,false,-160,160)
    panel:setTopBottom(true,false,0,66)
    local background=LUI.UIImage.new()
    background:setLeftRight(true,true,0,0)
    background:setTopBottom(true,true,0,0)
    background:setRGB(0.07,0.05,0.12)
    background:setAlpha(0.9)
    panel:addElement(background)
    for index,text in ipairs({title,subtitle}) do
        local label=LUI.UIText.new()
        label:setLeftRight(true,true,6,-6)
        label:setTopBottom(true,false,4+(index-1)*28,30+(index-1)*28)
        label:setTTF("fonts/UnitedSansSmCdBd_0.ttf")
        label:setText(text)
        panel:addElement(label)
    end
    return panel
end

f0_local12.WeaponLevelUp = function ( f12_arg0, f12_arg1, f12_arg2 )
    local f12_local0 = Engine.CreateModel( f12_arg2, "icon" )
    local f12_local1 = Engine.CreateModel( f12_arg2, "title" )
    local f12_local2 = Engine.CreateModel( f12_arg2, "subtitle" )
    local f12_local3 = Engine.CreateModel( f12_arg2, "color" )
    Engine.SetModelValue( f12_local1, f12_arg1.customWeaponName or Engine.Localize( Engine.GetItemName( f12_arg1.itemIndex ) ) )
    Engine.SetModelValue( f12_local2, Engine.Localize( "MPUI_LEVEL_N", f12_arg1.rank + 2 ) )
    Engine.SetModelValue( f12_local0, f12_arg1.customWeaponName and "t7_hud_mp_notifications_xp_blue" or Engine.GetItemImage( f12_arg1.itemIndex ) .. "_pu" )
    Engine.SetModelValue( f12_local3, f0_local7[f12_arg1.type] )
    if f12_arg1.rewardXP and f12_arg1.rewardXP > 0 then
        f12_arg0.NotificationRewardQueue:addReward( f0_local7[f12_arg1.type], "t7_hud_mp_notifications_xp_blue", Engine.Localize( "RANK_XP", f12_arg1.rewardXP ) )
    end
    local f12_local4 = f12_arg1.attachmentIndex
    if f12_local4 and f12_local4 ~= 0 then
        f12_arg0.NotificationRewardQueue:addReward( f0_local7[f12_arg1.type], Engine.GetAttachmentUniqueImageByAttachmentIndex( Enum.eModes.MODE_MULTIPLAYER, f12_arg1.itemIndex, f12_local4 ) .. "_rwd", Engine.Localize( Engine.GetAttachmentNameByIndex( f12_local4 ) ) )
    end
    if CoD.WeaponLevelUpNotification and CoD.WeaponLevelUpNotification.new then
        return CoD.WeaponLevelUpNotification.new(f12_arg0.menu,f12_arg0.controller)
    end
    return rankPanel(Engine.GetModelValue(f12_local1),"WEAPON LEVEL "..(f12_arg1.rank+2))
end

f0_local12.RankUp = function ( f13_arg0, f13_arg1, f13_arg2 )
    local f13_local0 = Engine.CreateModel( f13_arg2, "icon" )
    local f13_local1 = Engine.CreateModel( f13_arg2, "title" )
    local f13_local2 = Engine.CreateModel( f13_arg2, "subtitle" )
    local f13_local3 = Engine.CreateModel( f13_arg2, "color" )
    Engine.SetModelValue( f13_local1, Engine.Localize( Engine.GetRankName( f13_arg1.rank ) ) )
    Engine.SetModelValue( f13_local2, Engine.Localize( "MPUI_LEVEL_N", f13_arg1.rank + 1 ) )
    Engine.SetModelValue( f13_local0, Engine.GetRankIcon( f13_arg1.rank, f13_arg1.prestige ) .. "_lrg" )
    Engine.SetModelValue( f13_local3, f0_local7[f13_arg1.type] )
    if f13_arg1.unlockTokensAdded and f13_arg1.unlockTokensAdded ~= 0 then
        f13_arg0.NotificationRewardQueue:addReward( f0_local7[f13_arg1.type], "t7_hud_mp_token_reward", Engine.Localize( "MPUI_UNLOCK_TOKEN" ) )
    end
    if f13_arg1.rewardXP and f13_arg1.rewardXP > 0 then
        f13_arg0.NotificationRewardQueue:addReward( f0_local7[f13_arg1.type], "t7_hud_mp_notifications_xp_blue", Engine.Localize( "RANK_XP", f13_arg1.rewardXP ) )
    end
    local f13_local4 = Engine.GetUnlockedItemsForLevel( f13_arg0.controller, f13_arg1.rank )
    local f13_local5 = false
    for f13_local16, f13_local17 in ipairs( f13_local4 ) do
        if f13_local17.isHeroUnlocked then
            if f13_local17.loadoutType == "heroweapon" then
                local f13_local9 = Engine.CurrentSessionMode()
                for f13_local13, f13_local14 in ipairs( Engine.GetHeroList( f13_local9 ) ) do
                    local f13_local15 = Engine.GetLoadoutInfoForHero( f13_local9, f13_local14.bodyIndex, Enum.heroLoadoutTypes_e.HERO_LOADOUT_TYPE_WEAPON )
                    if f13_local17.itemIndex == f13_local15.itemIndex then
                        f13_arg0.NotificationRewardQueue:addReward( f0_local7[f13_arg1.type], f13_local14.defaultHeroRender, Engine.Localize( f13_local14.displayName ) )
                    end
                end
            end
        end
        f13_arg0.NotificationRewardQueue:addReward( f0_local7[f13_arg1.type], f13_local17.itemImage .. "_rwd", Engine.Localize( f13_local17.itemName ) )
    end
    if CoD.RankUpNotification and CoD.RankUpNotification.new then
        return CoD.RankUpNotification.new(f13_arg0.menu,f13_arg0.controller)
    end
    return rankPanel("RANK UP","LEVEL "..(f13_arg1.rank+1))
end

f0_local14.Medal = function ( f14_arg0, f14_arg1 )
    return f14_arg0.scoreInfoIndex == f14_arg1.scoreInfoIndex
end

f0_local15 = function ( f15_arg0 )
    local f15_local0 = 2
    local f15_local1 = 3
    local f15_local2 = Engine.TableLookupGetColumnValueForRow( CoD.scoreInfoTable, f15_arg0, f15_local0 )
    local f15_local3 = Engine.TableLookupGetColumnValueForRow( CoD.scoreInfoTable, f15_arg0, f15_local1 )
    local f15_local4 = Engine.GetMedalInfo( f15_local3 )
    if f15_local4 then
        return f15_local2, f15_local4.iconSmall, f15_local4.backingSmall, f15_local4.widget
    else
        return f15_local2, f15_local3, "", "BO2Medal"
    end
end

f0_local16 = function ( f16_arg0, f16_arg1 )
    local f16_local0 = f16_arg1.data[1]
    local f16_local1, f16_local2, f16_local3, f16_local4 = f0_local15( f16_local0 )
    local self = LUI.UIImage.new()
    self:setAlpha( 0 )
    self:setImage( RegisterImage( f16_local2 ) )
    self:setupUIStreamedImage( 4000 )
    self:registerEventHandler( "streamed_image_ready", function ( element, event )
        self:close()
        f0_local11( f16_arg0, {
            scoreInfoIndex = f16_local0,
            type = "Medal"
        } )
    end )
    self:registerEventHandler( "streamed_image_timed_out", function ( element, event )
        self:close()
    end )
    f16_arg0:addElement( self )
end

f0_local17 = function(queue, container)
    local shown = queue.notificationWidgetsBeingShown
    if type(shown) ~= "table" or type(queue.availableNotificationModels) ~= "table" then
        return
    end
    local index
    for i, candidate in ipairs(shown) do
        if candidate == container then
            index = i;
            break
        end
    end
    if not index then
        return
    end
    -- Repeated/late completion events are harmless.
    table.remove(shown, index)
    local model = container.widget:getModel() -- close() can release the model binding.
    container.timeUpTimer:close()
    container.widget:close()
    container:close()
    if model then
        table.insert(queue.availableNotificationModels, model)
    end
    f0_local19(queue)
end

f0_local18 = function ( f20_arg0 )
    if #f20_arg0.notificationQueue == 0 then
        return false
    elseif #f20_arg0.notificationWidgetsBeingShown == 0 then
        return true
    else
        local f20_local0 = f20_arg0.notificationQueue[1]
        if f20_local0.type ~= f20_arg0.notificationWidgetsBeingShown[1].notification.type then
            return false
        elseif f0_local14[f20_local0.type] and f0_local14[f20_local0.type]( f20_arg0.notificationWidgetsBeingShown[#f20_arg0.notificationWidgetsBeingShown].notification, f20_local0 ) then
            return true
        elseif f20_arg0.queueAnimating then
            return false
        elseif f0_local8[f20_local0.type] then
            return true
        else
            return false
        end
    end
end

f0_local19 = function ( f21_arg0 )
    if not f0_local18( f21_arg0 ) then
        return
    end
    local f21_local0 = table.remove( f21_arg0.notificationQueue, 1 )
    local f21_local1 = f21_arg0.notificationWidgetsBeingShown[#f21_arg0.notificationWidgetsBeingShown]
    if f21_local1 and not f21_local1.timeUp and f0_local13[f21_local0.type] and f0_local14[f21_local0.type]( f21_local1.notification, f21_local0 ) then
        f0_local13[f21_local0.type]( f21_local1, f21_local0 )
        f21_local1.timeUpTimer:reset()
        f21_local1.widget:playClip( "Combined" )
        return
    end
    local f21_local2 = table.remove( f21_arg0.availableNotificationModels )
    local f21_local3 = f0_local12[f21_local0.type]( f21_arg0, f21_local0, f21_local2 )
    local f21_local4, f21_local5 = f21_local3:getLocalSize()
    f21_local3:setLeftRight( false, false, - f21_local4 / 2, f21_local4 / 2 )
    f21_local3:setTopBottom( true, false, 0, f21_local5 )
    f21_local3:setModel( f21_local2 )
    f21_local3:setState( "DefaultState" )
    local self = LUI.UIElement.new()
    self:setLeftRight( false, false, 0, 0 )
    self:setTopBottom( true, false, f0_local3, f0_local3 )
    self:setAlpha( 1 )
    self:setScale( 1 )
    self.notification = f21_local0
    self.widget = f21_local3
    self:addElement( f21_local3 )
    self.timeUpTimer = LUI.UITimer.new( f0_local9[f21_local0.type], {
        name = "notification_time_up",
        notificationContainer = self
    }, true, f21_arg0 )
    self:addElement( self.timeUpTimer )
    table.insert( f21_arg0.notificationWidgetsBeingShown, self )
    f21_arg0:addElement( self )
    if #f21_arg0.notificationWidgetsBeingShown > 1 then
        local f21_local7, f21_local8 = f21_local3:getLocalSize()
        f21_local5 = f21_local8
        f21_local7 = f21_local7 / 2
        for f21_local8 = #f21_arg0.notificationWidgetsBeingShown - 1, 1, - 1 do
            local f21_local11 = f21_arg0.notificationWidgetsBeingShown[f21_local8]
            f21_local4, f21_local5 = f21_local11.widget:getLocalSize()
            f21_local7 = f21_local7 + f21_local4 / 2 * f0_local6
            f21_local11:beginAnimation( "notification_queue_move", f0_local4, true, true )
            f21_local11:setLeftRight( false, false, f21_local7, f21_local7 )
            f21_local11:setAlpha( f0_local5 )
            f21_local11:setScale( f0_local6 )
            f21_local7 = f21_local7 + f21_local4 / 2 * f0_local6
        end
        if f0_local8[f21_local0.type] < #f21_arg0.notificationWidgetsBeingShown then
            f21_arg0.notificationWidgetsBeingShown[1].timeUpTimer:close()
            f21_arg0.notificationWidgetsBeingShown[1]:setAlpha( 0 )
            f21_arg0.notificationWidgetsBeingShown[1]:setScale( 0 )
            f21_arg0.notificationWidgetsBeingShown[1].fadingOffQueue = true
            f21_arg0.notificationWidgetsBeingShown[1]:registerEventHandler( "transition_complete_notification_queue_move", function ( element, event )
                f0_local17( f21_arg0, element )
            end )
        end
    end
    f21_arg0:addElement( LUI.UITimer.new( f0_local4, "queue_done_animating", true, f21_arg0 ) )
    f21_arg0.queueAnimating = true
end

CoD.NotificationQueue = InheritFrom( LUI.UIElement )
CoD.NotificationQueue.new = function ( menu, controller )
    local self = LUI.UIElement.new()
    if PreLoadFunc then
        PreLoadFunc( self, controller )
    end
    self:setUseStencil( false )
    self:setClass( CoD.NotificationQueue )
    self.id = "NotificationQueue"
    self.soundSet = "default"
    self:setLeftRight( true, false, 0, 1280 )
    self:setTopBottom( true, false, 0, 720 )

    local NotificationRewardQueue = CoD.NotificationRewardQueue.new( menu, controller )
    NotificationRewardQueue:setLeftRight( false, true, - 596, - 20 )
    NotificationRewardQueue:setTopBottom( true, false, 142, 340 )
    self:addElement( NotificationRewardQueue )
    self.NotificationRewardQueue = NotificationRewardQueue

    LUI.OverrideFunction_CallOriginalSecond( self, "close", function ( element )
        element.NotificationRewardQueue:close()
    end )

    if PostLoadFunc then
        PostLoadFunc( self, controller, menu )
    end

    return self
end
