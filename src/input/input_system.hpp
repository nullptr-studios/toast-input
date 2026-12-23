/**
 * @file input_system.hpp
 * @author Xein
 * @date 12 Dec 2025
 * @brief Polls the devices and evaluates the actions, behind the functions in input.hpp
 * @ingroup api_ext_input
 */

#pragma once

#include "builtin_devices.hpp"
#include "device_registry.hpp"
#include "input_params.hpp"

#include <atomic>
#include <chrono>
#include <glm/glm.hpp>
#include <input/action.hpp>
#include <input/value.hpp>
#include <memory>
#include <string>
#include <toast/events/listener.hpp>
#include <vector>

namespace input {

/**
 * @brief Owns the devices and the actions, and runs both once a frame
 *
 * A poll reads every enabled device, evaluates every action, and sends an InputEvent for each thing that
 * happened. The extension calls it from earlyTick(), so the values are ready before any node ticks.
 *
 * Actions are built again when a project opens, a `.taction` changes or appears, or a device is added or
 * removed. The old ones are kept until the next poll, because events already in the queue point at them.
 *
 * @ingroup api_ext_input
 */
class InputSystem {
public:
	/**
	 * @brief Makes it the current one and starts listening, with no devices or actions yet
	 * @param params  The player's settings, must outlive this
	 */
	explicit InputSystem(const InputParams& params);
	/// Destroys the actions and the devices
	~InputSystem();

	InputSystem(const InputSystem&) = delete;
	auto operator=(const InputSystem&) -> InputSystem& = delete;

	/**
	 * @brief Returns the system in use
	 * @return The system, or null while the extension isn't running
	 */
	[[nodiscard]]
	static auto get() noexcept -> InputSystem*;

	/**
	 * @brief Reads the devices and evaluates the actions, once a frame
	 * @mainthread
	 */
	void poll();

	/// Builds an action from every `.taction` in the asset database
	void reloadActions();

	/// Drops the actions when the project closes
	void clearActions();

	/**
	 * @brief Sets the area the cursor is normalized to
	 * @param position  Top-left corner in window pixels
	 * @param size      Size in pixels
	 */
	void setViewport(glm::vec2 position, glm::vec2 size) noexcept;

	/**
	 * @brief Returns the device list
	 * @return The registry, owned by this
	 */
	[[nodiscard]]
	auto devices() noexcept -> DeviceRegistry& {
		return m_devices;
	}

	/**
	 * @brief Finds an action by name
	 * @param name  The action's `name`
	 * @return The first one with that name, or null
	 */
	[[nodiscard]]
	auto findAction(std::string_view name) const -> const Action*;

	/**
	 * @brief Finds an action by asset
	 * @param uid  UID of its `.taction`
	 * @return The action, or null
	 */
	[[nodiscard]]
	auto findAction(toast::UID uid) const -> const Action*;

	/**
	 * @brief Returns the last used device
	 * @return Device prefix, empty until something is used
	 */
	[[nodiscard]]
	auto lastDevice() const noexcept -> const std::string& {
		return m_last_device;
	}

	/**
	 * @brief Returns the last used device's own name
	 * @return The name, the prefix if the device didn't give one
	 */
	[[nodiscard]]
	auto lastName() const noexcept -> const std::string& {
		return m_last_name;
	}

	/**
	 * @brief Returns where the cursor is
	 * @return Window pixels
	 */
	[[nodiscard]]
	auto mousePosition() const noexcept -> glm::vec2;

	/**
	 * @brief Returns how far the mouse moved in the last frame
	 * @return Pixels times the sensitivity
	 */
	[[nodiscard]]
	auto mouseDelta() const noexcept -> glm::vec2;

	/**
	 * @brief Returns the built-in gamepad device, for its rumble backend
	 * @return The device, null before addBuiltinDevices()
	 */
	[[nodiscard]]
	auto gamepads() const noexcept -> const GamepadProvider* {
		return m_gamepads;
	}

	/// Adds the keyboard, the mouse and the gamepads
	void addBuiltinDevices();

private:
	/**
	 * @brief Remembers the last used device and sends LastInputType if it changed
	 * @param device  Device prefix
	 * @param name    The device's own name
	 */
	void noteLastInput(const std::string& device, const std::string& name);

	const InputParams& m_params;                       ///< The player's settings
	DeviceRegistry m_devices;                          ///< Every device
	SharedInput m_shared;                              ///< Modifier keys
	event::Listener m_listener;                        ///< Window, asset and reload events

	MouseProvider* m_mouse = nullptr;                  ///< The mouse, owned by m_devices
	GamepadProvider* m_gamepads = nullptr;             ///< The gamepads, owned by m_devices

	std::vector<std::unique_ptr<Action>> m_actions;    ///< Live actions
	std::vector<std::unique_ptr<Action>> m_retired;    ///< Replaced actions, freed at the next poll

	std::string m_last_device;                         ///< Prefix of the last used device
	std::string m_last_name;                           ///< Its own name

	glm::vec2 m_viewport_position {0.0F};              ///< Top-left corner of the viewport
	glm::vec2 m_viewport_size {0.0F};                  ///< Its size, 0 until the first resize event

	bool m_project_open = false;                       ///< Whether there should be actions
	/// Set when the asset database was re-read, so the next poll picks up added or removed `.taction` files
	std::atomic<bool> m_manifest_changed {false};
	u32 m_devices_version = 0;                            ///< Device list the actions were built with
	bool m_has_last_poll = false;                         ///< Whether m_last_poll is set
	std::chrono::steady_clock::time_point m_last_poll;    ///< When the last poll ran
};

}
