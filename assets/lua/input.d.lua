--[[
 * @file input.d.lua
 * @author Xein
 * @date 22 Sep 2026
 * @brief What a PlayerController hands to Lua: actions, binds and keycodes
 *
 * A `function_name` in an action asset names a function of the parent's script, which gets the action and
 * what happened to it:
 *
 * @code{.lua}
 * function M:onJump(action, event)
 *     if event == input.Event.start then
 *         self:jump()
 *     end
 * end
 * @endcode
 *
 * The `input` table itself (`input.isPressed()`, `input.vec2()`, `input.playHaptic()`...) has no stubs
 * here yet, the manual page lists it.
]]

--- What happened to an action. At run time these values are in `input.Event`, there's no `InputEvent` global.
---@enum InputActionEvent
InputEvent = {
    start = 0,
    hold = 1,
    release = 2,
    tries = 3,
    countdown = 4,
    cancelled = 5,
}

--- Unused: devices are names like `"keyboard"`. Compare those instead, there's no `InputDevice` global.
---@enum InputDeviceValue
InputDevice = {
    none = 0,
    keyboard = 1,
    mouse = 2,
    controller = 3,
}

--- How many numbers an action's value has. At run time these are in `input.ValueType`.
---@enum InputValueTypeValue
InputValueType = {
    axis0d = 0,
    axis1d = 1,
    axis2d = 2,
}

--- Keyboard modifiers, added together. At run time these are in `input.Modifier`.
---@enum InputModifierValue
InputModifier = {
    none = 0,
    shift = 1,
    control = 2,
    alt = 4,
}

--- What a keycode reads. At run time these are in `input.Kind`.
---@enum InputKindValue
InputKind = {
    button = 0,
    axis1d = 1,
    axis2d = 2,
    scroll = 3,
    cursor = 4,
}

--- A resolved keycode, from `input.parseKeycode()` or a bind
---@class InputKeyCode
---@field device string Device prefix, `"keyboard"`
---@field kind InputKindValue What it reads
---@field code integer Number that only means something to the device
---@field valid boolean False when the name wasn't recognized
local InputKeyCode = {}

--- One of an action's binds, to show in a controls menu
---@class InputBind
local InputBind = {}

--- Returns the resolved keycode
---@return InputKeyCode
function InputBind:keycode() end

--- Returns the keycode as written in the asset, like `"keyboard/space"`
---@return string
function InputBind:keycodeString() end

--- An action, as a PlayerController hands it over. It's a copy, so it's safe to keep, but its value won't change.
---@class InputAction
local InputAction = {}

--- Returns the UID of the action's asset
---@return integer
function InputAction:uid() end

--- Returns the action's name, what `input.isPressed()` takes
---@return string
function InputAction:name() end

--- Returns the function a PlayerController calls
---@return string
function InputAction:functionName() end

--- Returns the type of its value
---@return InputValueTypeValue
function InputAction:valueType() end

--- Returns the value: a boolean, a number or a vec2, by the action's type
---@return boolean|number|vec2
function InputAction:value() end

--- Returns the shift, control and alt keys held this frame, added together
---@return InputModifierValue
function InputAction:modifiers() end

--- Returns the device behind the value, empty while the action isn't active
---@return string
function InputAction:device() end

--- Returns the seconds the action has been active
---@return number
function InputAction:timeSinceStart() end

--- Returns the seconds a countdown has been running
---@return number
function InputAction:timeSinceTry() end

--- Always returns 0 for now
---@return number
function InputAction:remainingCountdown() end

--- Returns the binds, in file order
---@return InputBind[]
function InputAction:binds() end

--- Shape of a function a PlayerController calls
---@alias InputHandler fun(self: Node, action: InputAction, event: InputActionEvent)
