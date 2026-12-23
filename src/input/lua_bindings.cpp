/**
 * @file lua_bindings.cpp
 *
 * @ingroup api_ext_input
 */

#include "lua_bindings.hpp"

#include <input/action.hpp>
#include <input/devices.hpp>
#include <input/haptics.hpp>
#include <input/input.hpp>
#include <input/input_events.hpp>
#include <toast/scripting/lua.hpp>
#include <toast/scripting/lua_event.hpp>

/// @cond CONVERT
template<>
struct toast::lua::Convert<input::Value> {
	/**
	 * @brief Pushes an action's value as the Lua type that matches its action: a boolean, a number or a vec2
	 * @param l      Interpreter
	 * @param value  Value to push
	 */
	static void push(lua_State* l, const input::Value& value) {
		switch (value.type) {
			case input::ValueType::axis_0d: _detail::pushBool(l, value.as<bool>()); break;
			case input::ValueType::axis_1d: _detail::pushNumber(l, static_cast<f64>(value.as<f32>())); break;
			case input::ValueType::axis_2d: _detail::pushVec2(l, value.as<glm::vec2>()); break;
		}
	}
};

/// @endcond

namespace input {

namespace _detail {

/// Registers InputEvent and PlayHapticDirect, whose fields the generator can't read
void bindEvents() {
	using scripting::luaEventField;

	scripting::registerLuaEvent<InputEvent, false>(
	    "InputEvent",
	    luaEventField<InputEvent>("action_id", &InputEvent::action_id),
	    luaEventField<InputEvent>(
	        "action", "", [](const InputEvent& e) -> const Action& { return e.action; }, [](InputEvent&, Action) { }
	    ),
	    luaEventField<InputEvent>("type", &InputEvent::type)
	);

	// InputEvent and PlayHapticDirect have fields reflection cannot read
	scripting::registerLuaEvent<PlayHapticDirect>(
	    "PlayHapticDirect",
	    luaEventField<PlayHapticDirect>(
	        "backend",
	        "",
	        [](const PlayHapticDirect& e) { return e.target.backend; },
	        [](PlayHapticDirect& e, std::string v) { e.target.backend = std::move(v); }
	    ),
	    luaEventField<PlayHapticDirect>(
	        "device",
	        "",
	        [](const PlayHapticDirect& e) { return e.target.device; },
	        [](PlayHapticDirect& e, i32 v) { e.target.device = v; }
	    ),
	    luaEventField<PlayHapticDirect>(
	        "haptic",
	        "haptic",
	        [](const PlayHapticDirect& e) -> const assets::Handle<Haptic>& { return e.haptic; },
	        [](PlayHapticDirect& e, assets::Handle<Haptic> v) { e.haptic = std::move(v); }
	    )
	);
}

}

using namespace _detail;

void bindLua(toast::ExtensionContext& ctx) {
	auto lua = ctx.lua();

	lua.enumeration<ActionEvent>(
	    "Event",
	    {
	      {    "start",     ActionEvent::start},
	      {     "hold",      ActionEvent::hold},
	      {  "release",   ActionEvent::release},
	      {    "tries",     ActionEvent::tries},
	      {"countdown", ActionEvent::countdown},
	      {"cancelled", ActionEvent::cancelled}
	}
	);
	lua.enumeration<ValueType>(
	    "ValueType",
	    {
	      {"axis0d", ValueType::axis_0d},
        {"axis1d", ValueType::axis_1d},
        {"axis2d", ValueType::axis_2d}
	}
	);
	lua.enumeration<ModifierKey>(
	    "Modifier",
	    {
	      {   "none",    ModifierKey::none},
        {  "shift",   ModifierKey::shift},
        {"control", ModifierKey::control},
        {    "alt",     ModifierKey::alt}
	}
	);
	lua.enumeration<InputKind>(
	    "Kind",
	    {
	      {"button", InputKind::button},
	      {"axis1d", InputKind::axis1d},
	      {"axis2d", InputKind::axis2d},
	      {"scroll", InputKind::scroll},
	      {"cursor", InputKind::cursor}
	}
	);

	// ActionEvent reaches node lua functions as an integer

	lua.type<KeyCode>("KeyCode")
	    .property("device", &KeyCode::device)
	    .property("kind", &KeyCode::kind)
	    .property("code", &KeyCode::code)
	    .property("valid", &KeyCode::valid);

	lua.type<Bind>("Bind").method(
	                          "keycode", [](const Bind& bind) { return bind.keycode(); }
	).method("keycodeString", [](const Bind& bind) { return std::string(bind.keycodeString()); });

	lua.type<Action>("Action")
	    .method("uid", [](const Action& action) { return static_cast<i64>(action.uid().data()); })
	    .method("name", &Action::name)
	    .method("functionName", &Action::functionName)
	    .method("valueType", &Action::valueType)
	    .method("value", &Action::value)
	    .method("modifiers", &Action::modifiers)
	    .method("device", &Action::device)
	    .method("timeSinceStart", &Action::timeSinceStart)
	    .method("timeSinceTry", &Action::timeSinceTry)
	    .method("remainingCountdown", &Action::remainingCountdown)
	    .method("binds", &Action::binds);

	lua.function("isPressed", [](const std::string& action) { return isPressed(action); });
	lua.function("value", [](const std::string& action) { return value(action); });
	lua.function("vec2", [](const std::string& action) { return vec2(action); });
	lua.function("lastDevice", [] { return lastDevice(); });
	lua.function("lastDeviceName", [] { return lastDeviceName(); });
	lua.function("mousePosition", [] { return mousePosition(); });
	lua.function("mouseDelta", [] { return mouseDelta(); });
	lua.function("activeGamepad", [] { return activeGamepad(); });
	lua.function("setViewport", [](glm::vec2 position, glm::vec2 size) { setViewport(position, size); });
	lua.function("reloadActions", [] { reloadActions(); });

	// devices and keycodes
	lua.function("devices", [] { return devices(); });
	lua.function("setDeviceEnabled", [](const std::string& prefix, bool enabled) { setDeviceEnabled(prefix, enabled); });
	lua.function("keycodes", [] { return allKeycodes(); });
	lua.function("parseKeycode", [](const std::string& text) { return parseKeycode(text); });

	// haptics
	lua.function("playHaptic", [](assets::Handle<Haptic> haptic, std::optional<std::string> backend, std::optional<i32> device) {
		playHaptic(haptic, HapticTarget {.backend = backend.value_or(std::string {}), .device = device.value_or(0)});
	});
	lua.function("stopHaptics", [](std::optional<std::string> backend, std::optional<i32> device) {
		stopHaptics(HapticTarget {.backend = backend.value_or(std::string {}), .device = device.value_or(0)});
	});
	lua.function("setHapticsMultiplier", [](f32 multiplier) { setHapticsMultiplier(multiplier); });
	lua.function("hapticsMultiplier", [] { return hapticsMultiplier(); });
	lua.function("hapticModes", [] { return hapticModes(); });
	lua.function("hapticBackends", [] { return hapticBackends(); });

	bindEvents();
}

}
