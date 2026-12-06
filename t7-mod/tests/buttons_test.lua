local file = assert(arg[1])

local function element()
    local e = {
        children = {
        },
        handlers = {
        },
        models = {
        }
    }
    for _, key in ipairs({
        "setClass",
        "setLeftRight",
        "setTopBottom",
        "setTTF",
        "setAlignment",
        "makeFocusable"
    }) do
        e[key] = function()
        end
    end

    function e:setHandleMouse(v)
        self.mouse = v
    end

    function e:setRGB(r, g, b)
        self.rgb = {
            r,
            g,
            b
        }
    end

    function e:setAlpha(v)
        self.alpha = v
    end

    function e:setText(v)
        self.text = v
    end

    function e:addElement(v)
        self.children[#self.children + 1] = v
    end

    function e:linkToElementModel(owner, key, immediate, fn)
        self.models[key] = fn
    end

    function e:registerEventHandler(key, fn)
        self.handlers[key] = fn
    end

    function e:close()
        self.closed = true
    end
    return e
end
CoD = {
}
InheritFrom = function()
    return {
    }
end
Engine = {
    GetModelValue = function(m)
        return m.value
    end,
    Localize = function(s)
        return s
    end
}
LUI = {
    UIElement = {
        new = element
    },
    UIImage = {
        new = element
    },
    UIText = {
        new = element
    },
    OverrideFunction_CallOriginalSecond = function(e, key, fn)
        local old = e[key];
        e[key] = function(...)
            old(...);
            fn(...)
        end
    end
}
local clicks = 0
ProcessListAction = function(menu, e, c)
    assert(c == 2);
    clicks = clicks + 1
end
dofile(file)
local red = CoD.T7MPXPButton.new({
}, 2)
assert(red.mouse)
red.models.displayText({
    value = "USE TRIPLE XP"
})
red.models.disabled({
    value = false
})
assert(red.children[3].text == "USE TRIPLE XP")
red.handlers.mouseenter(red, {
    controller = 2
})
assert(red.children[1].rgb[1] > .5 and red.children[1].rgb[2] < .1)
red.handlers.leftmousedown(red, {
    controller = 2
})
red.handlers.leftmouseup(red, {
    inside = true,
    controller = 2
})
assert(clicks == 1)
red.handlers.leftmouseup(red, {
    inside = true,
    controller = 2
})
assert(clicks == 1, "Mouse release repeated an action")
red.handlers.leftmousedown(red, {
    controller = 2
})
red.handlers.leftmouseup(red, {
    inside = false,
    controller = 2
})
assert(clicks == 1, "Release outside the button activated it")
red.models.disabled({
    value = true
})
red.handlers.leftmousedown(red, {
    controller = 2
})
red.handlers.leftmouseup(red, {
    inside = true,
    controller = 2
})
red.handlers.button_action(red, {
    controller = 2
})
assert(clicks == 1, "Disabled button activated")
red.models.disabled({
    value = false
})
red.handlers.button_action(red, {
    controller = 2
})
assert(clicks == 2, "Controller action stopped working")
red.handlers.mouseleave(red, {
    controller = 2
})
assert(red.children[2].alpha == 0)
local blue = CoD.T7MPPlaylistButton.new({
}, 2)
blue.handlers.mouseenter(blue, {
    controller = 2
})
assert(blue.children[1].rgb[3] > blue.children[1].rgb[1])
red:close()
assert(red.children[1].closed and red.children[2].closed and red.children[3].closed)
print("PASS red XP and blue lobby widgets, mouse hover, click-once, outside release, disabled state, controller action and cleanup")
