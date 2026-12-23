/**
 * @file device_registry.hpp
 * @author nullptr Studios
 * @date 28 Nov 2026
 * @brief The list of devices and gamepad filters behind the functions in devices.hpp
 * @ingroup api_ext_input
 */

#pragma once

#include <functional>
#include <input/devices.hpp>
#include <memory>
#include <string>
#include <string_view>
#include <toast/module.hpp>
#include <vector>

namespace input {

/**
 * @brief Owns every device, together with its frame and the module it came from
 *
 * The last one created is the current one, which is what parseKeycode() and the public functions use. The
 * input system has one; the tests make their own.
 *
 * @ingroup api_ext_input
 */
class DeviceRegistry {
public:
	/// A device and its state
	struct Entry {
		std::unique_ptr<IDeviceProvider> provider;    ///< The device
		toast::ModuleId module;                       ///< Module that added it
		InputFrame frame;                             ///< What it read this frame
		std::string prefix;                           ///< Its prefix, read once
		bool enabled = true;                          ///< Off devices aren't polled
	};

	/// Makes an empty registry and the current one
	DeviceRegistry();
	/// Destroys the devices, there's no current registry afterwards
	~DeviceRegistry();

	DeviceRegistry(const DeviceRegistry&) = delete;
	auto operator=(const DeviceRegistry&) -> DeviceRegistry& = delete;

	/**
	 * @brief Returns the registry in use
	 * @return The registry, or null while the extension isn't running
	 */
	[[nodiscard]]
	static auto current() noexcept -> DeviceRegistry*;

	/**
	 * @brief Adds a device, logging an error if its prefix is bad or taken
	 * @param provider  Device to own
	 * @param module    Module to tie it to
	 */
	void add(std::unique_ptr<IDeviceProvider> provider, toast::ModuleId module);
	/**
	 * @brief Destroys a device
	 * @param provider  Device to look for, unknown ones are ignored
	 */
	void remove(const IDeviceProvider* provider);

	/**
	 * @brief Drops the devices and filters of a module that's unloading
	 * @param module  The module
	 */
	void removeModule(toast::ModuleId module);

	/**
	 * @brief Adds a gamepad filter
	 * @param ignore  Returns true for a pad to ignore
	 * @param module  Module to tie it to
	 * @return Its id, never 0
	 */
	u32 addGamepadFilter(std::function<bool(const GamepadInfo&)> ignore, toast::ModuleId module);
	/**
	 * @brief Removes a gamepad filter
	 * @param id  What addGamepadFilter() returned
	 */
	void removeGamepadFilter(u32 id);

	/**
	 * @brief Asks the filters about a pad
	 * @param info  The pad
	 * @return True if any of them ignores it
	 */
	[[nodiscard]]
	auto gamepadIgnored(const GamepadInfo& info) const -> bool;

	/**
	 * @brief Finds a device
	 * @param prefix  Its prefix, lowercase
	 * @return The device, or null
	 */
	[[nodiscard]]
	auto find(std::string_view prefix) -> Entry*;

	/**
	 * @brief Finds a device
	 * @param prefix  Its prefix, lowercase
	 * @return The device, or null
	 */
	[[nodiscard]]
	auto find(std::string_view prefix) const -> const Entry*;

	/**
	 * @brief Returns every device
	 * @return The list itself, in the order they were added
	 */
	[[nodiscard]]
	auto entries() -> std::vector<std::unique_ptr<Entry>>& {
		return m_entries;
	}

	/**
	 * @brief Reads a keycode from this frame
	 * @param key  The keycode
	 * @return Its sample, released if the device wrote nothing, not `present` if there's no device to read
	 */
	[[nodiscard]]
	auto sample(const KeyCode& key) const -> InputSample;

	/**
	 * @brief Returns a number that changes when a device is added or removed
	 *
	 * The input system compares it to know when the actions need building again.
	 *
	 * @return The current version
	 */
	[[nodiscard]]
	auto version() const noexcept -> u32 {
		return m_version;
	}

	/**
	 * @brief Resolves a name within a device
	 * @param device  Device prefix
	 * @param name    Name after the prefix, already in lowercase
	 * @return The keycode, not `valid` if either is unknown
	 */
	[[nodiscard]]
	auto parse(std::string_view device, std::string_view name) const -> KeyCode;

private:
	/// A gamepad filter
	struct Filter {
		u32 id;                                            ///< For removeGamepadFilter()
		toast::ModuleId module;                            ///< Module that added it
		std::function<bool(const GamepadInfo&)> ignore;    ///< The filter
	};

	std::vector<std::unique_ptr<Entry>> m_entries;       ///< Devices, behind pointers so an Entry never moves
	std::vector<Filter> m_filters;                       ///< Gamepad filters
	u32 m_next_filter = 1;                               ///< Next filter id
	u32 m_version = 0;                                   ///< Changes with the device list
};

}
