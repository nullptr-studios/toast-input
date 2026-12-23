/**
 * @file builtin_devices.cpp
 *
 * @ingroup api_ext_input
 */

#include "builtin_devices.hpp"

#include "device_registry.hpp"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_sensor.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <input/input_events.hpp>
#include <string>
#include <toast/log.hpp>

namespace input {

namespace _detail {

/// SDL's largest axis value, which becomes 1.0
constexpr f32 k_axis_normalize = 32767.0F;

constexpr i32 k_mouse_scroll_vertical = 100;      ///< Code of `mouse/scroll`
constexpr i32 k_mouse_scroll_horizontal = 101;    ///< Code of `mouse/horizontal_scroll`
constexpr i32 k_mouse_cursor = 200;               ///< Code of `mouse/cursor`

/// First code of the axes, buttons use SDL's own numbers below it
constexpr i32 k_pad_axis = 100;           // + SDL_GamepadAxis
constexpr i32 k_pad_gyro = 200;           ///< Code of `controller/gyro_x`, y and z follow
constexpr i32 k_pad_stick_left = 300;     ///< Code of `controller/left_stick`
constexpr i32 k_pad_stick_right = 301;    ///< Code of `controller/right_stick`
constexpr i32 k_pad_touchpad = 302;       ///< Code of `controller/touchpad`

/**
 * @brief Converts SDL's modifier bits to ours
 * @param sdl_mods  `SDL_KMOD_*` bits
 * @return Shift, control and alt, left or right
 */
auto toModifierKey(u16 sdl_mods) -> ModifierKey {
	ModifierKey mods = ModifierKey::none;
	if ((sdl_mods & SDL_KMOD_SHIFT) != 0) {
		mods = mods | ModifierKey::shift;
	}
	if ((sdl_mods & SDL_KMOD_CTRL) != 0) {
		mods = mods | ModifierKey::control;
	}
	if ((sdl_mods & SDL_KMOD_ALT) != 0) {
		mods = mods | ModifierKey::alt;
	}
	return mods;
}

/**
 * @brief Parses a whole number
 * @param s  Digits and nothing else
 * @return The number, or nothing if there's anything else in it
 */
auto toInt(std::string_view s) -> std::optional<i32> {
	i32 value = 0;
	const auto* end = s.data() + s.size();
	auto [ptr, ec] = std::from_chars(s.data(), end, value);
	if (ec != std::errc {} || ptr != end) {
		return std::nullopt;
	}
	return value;
}

/// A keyboard keycode that isn't a single character
struct NamedKey {
	std::string_view name;    ///< Name after `keyboard/`
	SDL_Keycode key;          ///< SDL's key
	bool listed;              ///< False for an alias, which works but isn't in codes()
};

// clang-format off
/// Every named key, function keys aside
constexpr std::array k_named_keys {
	NamedKey {"space", SDLK_SPACE, true},
	NamedKey {"enter", SDLK_RETURN, true},
	NamedKey {"return", SDLK_RETURN, false},
	NamedKey {"tab", SDLK_TAB, true},
	NamedKey {"backspace", SDLK_BACKSPACE, true},
	NamedKey {"delete", SDLK_DELETE, true},
	NamedKey {"insert", SDLK_INSERT, true},
	NamedKey {"escape", SDLK_ESCAPE, true},
	NamedKey {"esc", SDLK_ESCAPE, false},
	NamedKey {"home", SDLK_HOME, true},
	NamedKey {"end", SDLK_END, true},
	NamedKey {"page_up", SDLK_PAGEUP, true},
	NamedKey {"page_down", SDLK_PAGEDOWN, true},
	NamedKey {"up", SDLK_UP, true},
	NamedKey {"down", SDLK_DOWN, true},
	NamedKey {"left", SDLK_LEFT, true},
	NamedKey {"right", SDLK_RIGHT, true},
	NamedKey {"caps", SDLK_CAPSLOCK, false},
	NamedKey {"caps_lock", SDLK_CAPSLOCK, true},
	NamedKey {"left_shift", SDLK_LSHIFT, true},
	NamedKey {"right_shift", SDLK_RSHIFT, true},
	NamedKey {"left_control", SDLK_LCTRL, true},
	NamedKey {"right_control", SDLK_RCTRL, true},
	NamedKey {"left_alt", SDLK_LALT, true},
	NamedKey {"right_alt", SDLK_RALT, true},
	NamedKey {"left_super", SDLK_LGUI, true},
	NamedKey {"right_super", SDLK_RGUI, true},
	NamedKey {"left_bracket", SDLK_LEFTBRACKET, true},
	NamedKey {"right_bracket", SDLK_RIGHTBRACKET, true},
	NamedKey {"backslash", SDLK_BACKSLASH, true},
	NamedKey {"semicolon", SDLK_SEMICOLON, true},
	NamedKey {"apostrophe", SDLK_APOSTROPHE, true},
	NamedKey {"comma", SDLK_COMMA, true},
	NamedKey {"period", SDLK_PERIOD, true},
	NamedKey {"slash", SDLK_SLASH, true},
	NamedKey {"minus", SDLK_MINUS, true},
	NamedKey {"equal", SDLK_EQUALS, true},
	NamedKey {"grave", SDLK_GRAVE, true},
};
// clang-format on

/// A gamepad keycode
struct PadCode {
	std::string_view name;    ///< Name after `controller/`
	InputKind kind;           ///< What it reads
	i32 code;                 ///< SDL button, or one of the `k_pad_*` codes
};

// clang-format off
/// Every gamepad keycode, the letters are the positions on an Xbox pad
constexpr std::array k_pad_codes {
	// face buttons and d-pad
	PadCode {"a", InputKind::button, SDL_GAMEPAD_BUTTON_SOUTH},
	PadCode {"b", InputKind::button, SDL_GAMEPAD_BUTTON_EAST},
	PadCode {"x", InputKind::button, SDL_GAMEPAD_BUTTON_WEST},
	PadCode {"y", InputKind::button, SDL_GAMEPAD_BUTTON_NORTH},
	PadCode {"up", InputKind::button, SDL_GAMEPAD_BUTTON_DPAD_UP},
	PadCode {"down", InputKind::button, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
	PadCode {"left", InputKind::button, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
	PadCode {"right", InputKind::button, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
	// menu buttons
	PadCode {"start", InputKind::button, SDL_GAMEPAD_BUTTON_START},
	PadCode {"select", InputKind::button, SDL_GAMEPAD_BUTTON_BACK},
	PadCode {"left_shoulder", InputKind::button, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
	PadCode {"left_stick_press", InputKind::button, SDL_GAMEPAD_BUTTON_LEFT_STICK},
	PadCode {"left_4", InputKind::button, SDL_GAMEPAD_BUTTON_LEFT_PADDLE1},
	PadCode {"left_5", InputKind::button, SDL_GAMEPAD_BUTTON_LEFT_PADDLE2},
	PadCode {"right_shoulder", InputKind::button, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
	PadCode {"right_stick_press", InputKind::button, SDL_GAMEPAD_BUTTON_RIGHT_STICK},
	PadCode {"right_4", InputKind::button, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1},
	PadCode {"right_5", InputKind::button, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2},
	PadCode {"touchpad_click", InputKind::button, SDL_GAMEPAD_BUTTON_TOUCHPAD},
	// axes
	PadCode {"left_stick_x", InputKind::axis1d, k_pad_axis + SDL_GAMEPAD_AXIS_LEFTX},
	PadCode {"left_stick_y", InputKind::axis1d, k_pad_axis + SDL_GAMEPAD_AXIS_LEFTY},
	PadCode {"right_stick_x", InputKind::axis1d, k_pad_axis + SDL_GAMEPAD_AXIS_RIGHTX},
	PadCode {"right_stick_y", InputKind::axis1d, k_pad_axis + SDL_GAMEPAD_AXIS_RIGHTY},
	PadCode {"left_trigger", InputKind::axis1d, k_pad_axis + SDL_GAMEPAD_AXIS_LEFT_TRIGGER},
	PadCode {"right_trigger", InputKind::axis1d, k_pad_axis + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER},
	PadCode {"gyro_x", InputKind::axis1d, k_pad_gyro + 0},
	PadCode {"gyro_y", InputKind::axis1d, k_pad_gyro + 1},
	PadCode {"gyro_z", InputKind::axis1d, k_pad_gyro + 2},
	// sticks and touchpad as vectors
	PadCode {"left_stick", InputKind::axis2d, k_pad_stick_left},
	PadCode {"right_stick", InputKind::axis2d, k_pad_stick_right},
	PadCode {"touchpad", InputKind::axis2d, k_pad_touchpad},
};
// clang-format on

/**
 * @brief Returns the name input::lastDeviceName() gives a pad
 * @param pad  The pad, may be null
 * @return `controller`, with `, xbox`, `, playstation` or `, nintendo` after it when the maker is known
 */
auto gamepadName(SDL_Gamepad* pad) -> std::string {
	if (pad == nullptr) {
		return "controller";
	}
	switch (SDL_GetGamepadType(pad)) {
		case SDL_GAMEPAD_TYPE_XBOX360:
		case SDL_GAMEPAD_TYPE_XBOXONE: return "controller, xbox";
		case SDL_GAMEPAD_TYPE_PS3:
		case SDL_GAMEPAD_TYPE_PS4:
		case SDL_GAMEPAD_TYPE_PS5: return "controller, playstation";
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
		case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return "controller, nintendo";
		default: return "controller";
	}
}

/**
 * @brief Reads an axis
 * @param pad   The pad
 * @param axis  SDL axis
 * @return -1 to 1, or 0 to 1 for the triggers
 */
auto axisValue(SDL_Gamepad* pad, SDL_GamepadAxis axis) -> f32 {
	return static_cast<f32>(SDL_GetGamepadAxis(pad, axis)) / k_axis_normalize;
}

}

using namespace _detail;

// keyboard

KeyboardProvider::KeyboardProvider(SharedInput& shared) : m_shared(shared) {
	for (char c = 'a'; c <= 'z'; ++c) {
		m_codes.push_back({std::string(1, c), InputKind::button, static_cast<i32>(c)});
	}
	for (char c = '0'; c <= '9'; ++c) {
		m_codes.push_back({std::string(1, c), InputKind::button, static_cast<i32>(c)});
	}
	for (i32 i = 1; i <= 24; ++i) {
		m_codes.push_back({"f" + std::to_string(i), InputKind::button, static_cast<i32>(SDLK_F1) + (i - 1)});
	}
	for (const NamedKey& named : k_named_keys) {
		if (named.listed) {
			m_codes.push_back({std::string(named.name), InputKind::button, static_cast<i32>(named.key)});
		}
	}

	// releases always land so a press before ImGui never sticks
	m_listener.subscribe<event::WindowKey>([this](const event::WindowKey& e) {
		m_shared.mods = toModifierKey(static_cast<u16>(e.mods));
		if (e.action == event::window_input_released) {
			m_down.erase(e.key);
		} else if (!m_overlay_keyboard) {
			m_down.insert(e.key);
			if (e.action == event::window_input_pressed) {
				m_pressed.insert(e.key);
			}
			m_activity = true;
		}
		return false;
	});

	m_listener.subscribe<event::DebugOverlayCapture>([this](const event::DebugOverlayCapture& e) {
		m_overlay_keyboard = e.keyboard;
		return false;
	});
}

auto KeyboardProvider::resolve(std::string_view name) const -> std::optional<CodeInfo> {
	const std::string n(name);

	if (n.size() == 1) {
		const SDL_Keycode key = SDL_GetKeyFromName(n.c_str());
		if (key != SDLK_UNKNOWN) {
			return CodeInfo {n, InputKind::button, static_cast<i32>(key)};
		}
		return std::nullopt;
	}

	// function keys f1 through f24
	if (n.size() >= 2 && n[0] == 'f') {
		if (const auto idx = toInt(std::string_view(n).substr(1)); idx && *idx >= 1 && *idx <= 24) {
			return CodeInfo {n, InputKind::button, static_cast<i32>(SDLK_F1) + (*idx - 1)};
		}
	}

	for (const NamedKey& named : k_named_keys) {
		if (named.name == n) {
			return CodeInfo {n, InputKind::button, static_cast<i32>(named.key)};
		}
	}

	const SDL_Keycode by_name = SDL_GetKeyFromName(n.c_str());
	if (by_name != SDLK_UNKNOWN) {
		return CodeInfo {n, InputKind::button, static_cast<i32>(by_name)};
	}
	return std::nullopt;
}

void KeyboardProvider::poll(InputFrame& frame) {
	for (const i32 key : m_down) {
		frame.button(key, true);
	}
	for (const i32 key : m_pressed) {
		frame.button(key, true);
	}
	m_pressed.clear();

	if (m_activity) {
		frame.activity("keyboard");
		m_activity = false;
	}
}

// mouse

MouseProvider::MouseProvider(SharedInput& shared) : m_shared(shared) {
	m_codes = {
	  {             "left", InputKind::button,           SDL_BUTTON_LEFT},
	  {            "right", InputKind::button,          SDL_BUTTON_RIGHT},
	  {           "center", InputKind::button,         SDL_BUTTON_MIDDLE},
	  {         "button_4", InputKind::button,             SDL_BUTTON_X1},
	  {         "button_5", InputKind::button,             SDL_BUTTON_X2},
	  {           "scroll", InputKind::scroll,   k_mouse_scroll_vertical},
	  {"horizontal_scroll", InputKind::scroll, k_mouse_scroll_horizontal},
	  {           "cursor", InputKind::cursor,            k_mouse_cursor},
	};

	m_listener.subscribe<event::WindowMouseButton>([this](const event::WindowMouseButton& e) {
		m_shared.mods = toModifierKey(static_cast<u16>(e.mods));
		if (e.action == event::window_input_released) {
			m_down.erase(e.button);
		} else if (!m_overlay_mouse) {
			m_down.insert(e.button);
			m_pressed.insert(e.button);
			m_activity = true;
		}
		return false;
	});

	m_listener.subscribe<event::WindowMousePosition>([this](const event::WindowMousePosition& e) {
		const glm::vec2 raw {e.x, e.y};
		// host sends the overlay cursor instead of lock deltas
		if (m_overlay_cursor && m_game_mouse_locked) {
			m_resync_cursor = true;
			return false;
		}
		if (m_resync_cursor) {
			m_cursor_offset = m_position - raw;
			m_resync_cursor = false;
		}
		m_position = raw + m_cursor_offset;
		return false;
	});

	m_listener.subscribe<event::WindowMouseScroll>([this](const event::WindowMouseScroll& e) {
		if (m_overlay_mouse) {
			return false;
		}
		m_scroll += glm::vec2 {e.x, e.y} * m_scroll_speed;
		m_activity = true;
		return false;
	});

	m_listener.subscribe<event::WindowMouseLock>([this](const event::WindowMouseLock& e) {
		m_game_mouse_locked = e.locked;
		if (!e.locked) {
			m_cursor_offset = glm::vec2 {0.0F};
			m_resync_cursor = false;
		}
		return false;
	});

	m_listener.subscribe<event::DebugOverlayCursor>([this](const event::DebugOverlayCursor& e) {
		m_overlay_cursor = e.owned;
		return false;
	});

	m_listener.subscribe<event::DebugOverlayCapture>([this](const event::DebugOverlayCapture& e) {
		m_overlay_mouse = e.mouse;
		return false;
	});
}

void MouseProvider::poll(InputFrame& frame) {
	m_delta = (m_position - m_prev_position) * m_sensitivity;

	for (const i32 button : m_down) {
		frame.button(button, true);
	}
	for (const i32 button : m_pressed) {
		frame.button(button, true);
	}
	frame.axis(k_mouse_scroll_vertical, m_scroll.y);
	frame.axis(k_mouse_scroll_horizontal, m_scroll.x);
	frame.axis2d(k_mouse_cursor, m_position);

	if (m_activity) {
		frame.activity("mouse");
		m_activity = false;
	}

	m_scroll = glm::vec2 {0.0F};
	m_pressed.clear();
	m_prev_position = m_position;
}

// gamepads

GamepadProvider::GamepadProvider() {
	for (const PadCode& code : k_pad_codes) {
		m_codes.push_back({std::string(code.name), code.kind, code.code});
	}
}

GamepadProvider::~GamepadProvider() {
	for (auto& [_, pad] : m_gamepads) {
		if (pad != nullptr) {
			SDL_CloseGamepad(pad);
		}
	}
	m_gamepads.clear();
	if (m_started) {
		SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
	}
}

void GamepadProvider::start() {
	m_wanted = true;
}

void GamepadProvider::startSdl() {
	m_wanted = false;
	// pads need background events since the engine window has its own SDL
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");

	if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
		TOAST_WARN("Input", "Could not initialize the SDL gamepad subsystem: {}", SDL_GetError());
		return;
	}
	m_started = true;
}

auto GamepadProvider::active() const -> SDL_Gamepad* {
	return m_gamepads.empty() ? nullptr : m_gamepads.begin()->second;
}

auto GamepadProvider::activeId() const -> u32 {
	return m_gamepads.empty() ? 0 : m_gamepads.begin()->first;
}

namespace _detail {

/**
 * @brief Collects what filters and GamepadChanged need
 * @param id  SDL joystick id
 * @return The pad's details, the name is empty if SDL doesn't know it
 */
auto gamepadInfo(u32 id) -> GamepadInfo {
	GamepadInfo info;
	if (const char* name = SDL_GetGamepadNameForID(id)) {
		info.name = name;
	}
	info.vendor = SDL_GetGamepadVendorForID(id);
	info.product = SDL_GetGamepadProductForID(id);
	switch (SDL_GetGamepadTypeForID(id)) {
		case SDL_GAMEPAD_TYPE_PS3:
		case SDL_GAMEPAD_TYPE_PS4:
		case SDL_GAMEPAD_TYPE_PS5: info.playstation = true; break;
		default: break;
	}
	return info;
}

}

void GamepadProvider::refresh() {
	SDL_UpdateGamepads();

	i32 count = 0;
	SDL_JoystickID* ids = SDL_GetGamepads(&count);

	std::map<u32, GamepadInfo> present;
	if (ids != nullptr) {
		for (i32 i = 0; i < count; ++i) {
			present.emplace(static_cast<u32>(ids[i]), gamepadInfo(ids[i]));
		}
		SDL_free(ids);
	}

	for (const auto& [id, info] : present) {
		if (!m_known.contains(id)) {
			TOAST_INFO("Input", "Gamepad connected: {}", info.name);
			event::send<GamepadChanged>(true, info.name, info.vendor, info.product, info.playstation);
		}
	}
	for (const auto& [id, info] : m_known) {
		if (!present.contains(id)) {
			TOAST_INFO("Input", "Gamepad disconnected: {}", info.name);
			event::send<GamepadChanged>(false, info.name, info.vendor, info.product, info.playstation);
		}
	}
	m_known = present;

	const DeviceRegistry* registry = DeviceRegistry::current();
	std::map<u32, SDL_Gamepad*> next;
	for (const auto& [id, info] : present) {
		// ignored pads stay closed so SDL sends them no rumble reports
		const bool ignored = registry != nullptr && registry->gamepadIgnored(info);
		auto it = m_gamepads.find(id);
		if (it != m_gamepads.end()) {
			if (ignored) {
				continue;    // closed with the rest of the old map below
			}
			next[id] = it->second;
			m_gamepads.erase(it);
		} else if (!ignored) {
			if (SDL_Gamepad* pad = SDL_OpenGamepad(id)) {
				// gyro must be enabled to sample the gyro keycodes
				if (SDL_GamepadHasSensor(pad, SDL_SENSOR_GYRO)) {
					SDL_SetGamepadSensorEnabled(pad, SDL_SENSOR_GYRO, true);
				}
				next[id] = pad;
			}
		}
	}

	for (auto& [_, pad] : m_gamepads) {
		if (pad != nullptr) {
			SDL_CloseGamepad(pad);
		}
	}
	m_gamepads = std::move(next);
}

void GamepadProvider::poll(InputFrame& frame) {
	if (m_wanted && !m_started) {
		startSdl();
	}
	if (m_started) {
		refresh();
	}

	SDL_Gamepad* pad = active();
	if (pad == nullptr) {
		frame.connected(false);
		return;
	}

	bool used = false;

	for (i32 b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b) {
		if (SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(b))) {
			frame.button(b, true);
			used = true;
		}
	}

	for (i32 a = 0; a < SDL_GAMEPAD_AXIS_COUNT; ++a) {
		const f32 v = axisValue(pad, static_cast<SDL_GamepadAxis>(a));
		frame.axis(k_pad_axis + a, v);
		used = used || std::abs(v) >= m_activity_threshold;
	}

	frame.axis2d(k_pad_stick_left, {axisValue(pad, SDL_GAMEPAD_AXIS_LEFTX), axisValue(pad, SDL_GAMEPAD_AXIS_LEFTY)});
	frame.axis2d(k_pad_stick_right, {axisValue(pad, SDL_GAMEPAD_AXIS_RIGHTX), axisValue(pad, SDL_GAMEPAD_AXIS_RIGHTY)});

	if (SDL_GetNumGamepadTouchpads(pad) > 0) {
		bool down = false;
		f32 x = 0.0F;
		f32 y = 0.0F;
		SDL_GetGamepadTouchpadFinger(pad, 0, 0, &down, &x, &y, nullptr);
		frame.axis2d(k_pad_touchpad, down ? glm::vec2 {x, y} : glm::vec2 {0.0F});
	}

	if (SDL_GamepadHasSensor(pad, SDL_SENSOR_GYRO)) {
		std::array<f32, 3> gyro {0.0F, 0.0F, 0.0F};
		SDL_GetGamepadSensorData(pad, SDL_SENSOR_GYRO, gyro.data(), static_cast<i32>(gyro.size()));
		for (i32 i = 0; i < 3; ++i) {
			frame.axis(k_pad_gyro + i, gyro[static_cast<usize>(i)]);
		}
	}

	// the last-input device follows the gamepad when it is used
	if (used) {
		frame.activity(gamepadName(pad));
	}
}

void SdlRumbleBackend::rumble(i32 device, f32 low, f32 high, u32 duration_ms) {
	SDL_Gamepad* pad = SDL_GetGamepadFromID(static_cast<SDL_JoystickID>(device));
	if (pad == nullptr) {
		return;
	}
	const auto to16 = [](f32 v) { return static_cast<u16>(std::clamp(v, 0.0F, 1.0F) * 65535.0F); };
	SDL_RumbleGamepad(pad, to16(low), to16(high), duration_ms);
}

}
