/**
 * @file builtin_devices.hpp
 * @author nullptr Studios
 * @date 28 Nov 2026
 * @brief The devices the extension comes with: keyboard, mouse and gamepads
 * @ingroup api_ext_input
 */

#pragma once

#include <input/devices.hpp>
#include <input/haptics.hpp>
#include <map>
#include <string>
#include <toast/events/listener.hpp>
#include <toast/window/window_events.hpp>
#include <unordered_set>
#include <vector>

struct SDL_Gamepad;

namespace input {

/**
 * @brief State the keyboard and the mouse share
 * @ingroup api_ext_input
 */
struct SharedInput {
	ModifierKey mods = ModifierKey::none;    ///< Modifier keys, as of the last key or button event
};

/**
 * @brief The `keyboard` device, fed by the engine's window events
 *
 * A key pressed and released between two polls still counts for one frame. While the debug overlay has the
 * keyboard new presses are ignored, but releases always land, so a key can't get stuck.
 *
 * @ingroup api_ext_input
 */
class KeyboardProvider final : public IDeviceProvider {
public:
	/**
	 * @brief Lists the keycodes and starts listening
	 * @param shared  Where to keep the modifier keys, must outlive the device
	 */
	explicit KeyboardProvider(SharedInput& shared);

	[[nodiscard]]
	auto prefix() const -> std::string_view override {
		return "keyboard";
	}

	void poll(InputFrame& frame) override;

	[[nodiscard]]
	auto codes() const -> std::span<const CodeInfo> override {
		return m_codes;
	}

	/**
	 * @brief Finds a key by its keycode name, an alias, or the name SDL has for it
	 * @param name  Name after `keyboard/`
	 * @return The key, or nothing if nobody knows it
	 */
	[[nodiscard]]
	auto resolve(std::string_view name) const -> std::optional<CodeInfo> override;

private:
	event::Listener m_listener;           ///< Key and overlay events
	SharedInput& m_shared;                ///< Modifier keys
	std::vector<CodeInfo> m_codes;        ///< Listed keycodes, without the aliases
	std::unordered_set<i32> m_down;       ///< Keys held now
	std::unordered_set<i32> m_pressed;    ///< Keys pressed since the last poll
	bool m_overlay_keyboard = false;      ///< The debug overlay has the keyboard
	bool m_activity = false;              ///< A key was used since the last poll
};

/**
 * @brief The `mouse` device, fed by the engine's window events
 *
 * Movement alone doesn't make the mouse the last input device, only buttons and the wheel do.
 *
 * @ingroup api_ext_input
 */
class MouseProvider final : public IDeviceProvider {
public:
	/**
	 * @brief Lists the keycodes and starts listening
	 * @param shared  Where to keep the modifier keys, must outlive the device
	 */
	explicit MouseProvider(SharedInput& shared);

	[[nodiscard]]
	auto prefix() const -> std::string_view override {
		return "mouse";
	}

	void poll(InputFrame& frame) override;

	[[nodiscard]]
	auto codes() const -> std::span<const CodeInfo> override {
		return m_codes;
	}

	/**
	 * @brief Takes the player's mouse settings, once a frame
	 * @param sensitivity   Factor for delta()
	 * @param scroll_speed  Factor for the wheel
	 */
	void setSettings(f32 sensitivity, f32 scroll_speed) {
		m_sensitivity = sensitivity;
		m_scroll_speed = scroll_speed;
	}

	/**
	 * @brief Returns where the cursor is
	 * @return Window pixels, keeps growing past the window while the mouse is locked
	 */
	[[nodiscard]]
	auto position() const -> glm::vec2 {
		return m_position;
	}

	/**
	 * @brief Returns how far the mouse moved between the last two polls
	 * @return Pixels times the sensitivity setting
	 */
	[[nodiscard]]
	auto delta() const -> glm::vec2 {
		return m_delta;
	}

private:
	event::Listener m_listener;           ///< Mouse, lock and overlay events
	SharedInput& m_shared;                ///< Modifier keys
	std::vector<CodeInfo> m_codes;        ///< Listed keycodes
	std::unordered_set<i32> m_down;       ///< Buttons held now
	std::unordered_set<i32> m_pressed;    ///< Buttons pressed since the last poll

	glm::vec2 m_position {0.0F};          ///< Cursor position
	glm::vec2 m_prev_position {0.0F};     ///< Position at the last poll
	glm::vec2 m_delta {0.0F};             ///< Movement at the last poll
	glm::vec2 m_scroll {0.0F};            ///< Wheel movement since the last poll

	bool m_overlay_cursor = false;        ///< The debug overlay wants a free cursor
	bool m_overlay_mouse = false;         ///< The debug overlay has the mouse
	bool m_game_mouse_locked = false;     ///< The game locked the mouse
	bool m_activity = false;              ///< A button or the wheel was used since the last poll

	glm::vec2 m_cursor_offset {0.0F};     ///< Added to window positions so closing the overlay doesn't jump the camera
	bool m_resync_cursor = false;         ///< Work the offset out again on the next movement

	f32 m_sensitivity = 1.0F;             ///< Setting `mouse.sensitivity`
	f32 m_scroll_speed = 1.0F;            ///< Setting `mouse.scroll_speed`
};

/**
 * @brief The `controller` device: whichever pad has been connected the longest, through SDL
 *
 * Every pad is open, but only the first one is read, so there's no local multiplayer with this device
 * alone. SDL starts on the first poll rather than in the constructor.
 *
 * @ingroup api_ext_input
 */
class GamepadProvider final : public IDeviceProvider {
public:
	/// Lists the keycodes, doesn't touch SDL
	GamepadProvider();
	/// Closes the pads and SDL's gamepad subsystem
	~GamepadProvider() override;

	/// Lets the next poll start SDL, without it no pad is ever read (the tests skip it)
	void start();

	[[nodiscard]]
	auto prefix() const -> std::string_view override {
		return "controller";
	}

	void poll(InputFrame& frame) override;

	[[nodiscard]]
	auto codes() const -> std::span<const CodeInfo> override {
		return m_codes;
	}

	/**
	 * @brief Takes the player's `gamepad.activity_threshold` setting, once a frame
	 * @param threshold  How far an axis has to go to make the pad the last input device
	 */
	void setActivityThreshold(f32 threshold) { m_activity_threshold = threshold; }

	/**
	 * @brief Returns the pad being read
	 * @return SDL joystick id, 0 without a pad
	 */
	[[nodiscard]]
	auto activeId() const -> u32;

private:
	/// Updates SDL, opens and closes pads, and sends GamepadChanged
	void refresh();
	/// Starts SDL's gamepad subsystem, logging a warning if it can't
	void startSdl();

	/**
	 * @brief Returns the pad being read
	 * @return The pad, or null
	 */
	[[nodiscard]]
	auto active() const -> SDL_Gamepad*;

	std::vector<CodeInfo> m_codes;             ///< Listed keycodes
	std::map<u32, SDL_Gamepad*> m_gamepads;    ///< Open pads by SDL id, the first one is read
	std::map<u32, GamepadInfo> m_known;        ///< Connected pads, ignored ones too
	f32 m_activity_threshold = 0.5F;           ///< Setting `gamepad.activity_threshold`
	bool m_wanted = false;                     ///< start() was called and SDL hasn't been tried yet
	bool m_started = false;                    ///< SDL's subsystem is running
};

/**
 * @brief The `controller` haptic backend: the two motors of an SDL gamepad
 * @ingroup api_ext_input
 */
class SdlRumbleBackend final : public IHapticBackend {
public:
	/**
	 * @brief Makes the backend
	 * @param gamepads  Device that opens the pads, must outlive this
	 */
	explicit SdlRumbleBackend(const GamepadProvider& gamepads) : m_gamepads(gamepads) { }

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "controller";
	}

	[[nodiscard]]
	auto activeDevice() const -> i32 override {
		return static_cast<i32>(m_gamepads.activeId());
	}

	void rumble(i32 device, f32 low, f32 high, u32 duration_ms) override;

private:
	const GamepadProvider& m_gamepads;    ///< Knows the active pad
};

}
