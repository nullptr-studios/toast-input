/**
 * @file devices.hpp
 * @author nullptr Studios
 * @date 28 Nov 2026
 * @brief Devices: the interface an extension implements to add its own, and what they write every frame
 * @ingroup api_ext_input
 */

#pragma once

#include <functional>
#include <glm/glm.hpp>
#include <input/keycodes.hpp>
#include <input/value.hpp>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace input {

/**
 * @brief One keycode a device offers
 * @ingroup api_ext_input
 */
struct CodeInfo {
	std::string name;                      ///< Name after the prefix, lowercase with underscores, `left_stick`
	InputKind kind = InputKind::button;    ///< What it reads
	i32 code = 0;                          ///< Number its samples are written under, any the device likes
};

/**
 * @brief What a device reads in one frame, filled by IDeviceProvider::poll()
 *
 * It starts empty every frame. A code nobody writes counts as released, so only write what's pressed or
 * has a reading.
 *
 * @ingroup api_ext_input
 */
class INPUT_API InputFrame {
public:
	/**
	 * @brief Writes a sample, replacing one already there
	 * @param code    Code from CodeInfo
	 * @param sample  The reading
	 */
	void set(i32 code, const InputSample& sample);

	/**
	 * @brief Writes a button
	 * @param code  Code from CodeInfo
	 * @param down  Whether it's pressed
	 */
	void button(i32 code, bool down);

	/**
	 * @brief Writes one number, for axis1d and scroll codes
	 * @param code   Code from CodeInfo
	 * @param value  Usually -1 to 1, or 0 to 1 for a trigger
	 */
	void axis(i32 code, f32 value);

	/**
	 * @brief Writes a vector, for axis2d and cursor codes
	 * @param code   Code from CodeInfo
	 * @param value  Both axes
	 */
	void axis2d(i32 code, glm::vec2 value);

	/**
	 * @brief Says whether there's a device to read, every frame starts as connected
	 *
	 * The keycodes of a device that isn't connected read as not `present`, which triggers treat as released.
	 *
	 * @param is_connected  False when nothing is plugged in
	 */
	void connected(bool is_connected);

	/**
	 * @brief Says the player is using this device, which makes it the last input device
	 *
	 * Call it only for real use. A stick that drifts would steal the prompts from the keyboard.
	 *
	 * @param name  Name for input::lastDeviceName(), the prefix when empty
	 */
	void activity(std::string_view name = {});

	/**
	 * @brief Returns the sample written for a code
	 * @param code  Code from CodeInfo
	 * @return The sample, valid until the next clear(), or null if nothing was written
	 */
	[[nodiscard]]
	auto find(i32 code) const -> const InputSample*;

	/**
	 * @brief Tells whether there was a device to read
	 * @return What connected() was last given, true by default
	 */
	[[nodiscard]]
	auto isConnected() const -> bool {
		return m_connected;
	}

	/**
	 * @brief Returns the name given to activity()
	 * @return The name, empty when there was none
	 */
	[[nodiscard]]
	auto activityName() const -> const std::string& {
		return m_activity;
	}

	/**
	 * @brief Tells whether activity() was called this frame
	 * @return True if the player used the device
	 */
	[[nodiscard]]
	auto hadActivity() const -> bool {
		return m_had_activity;
	}

	/// Empties it for the next frame, the input system does it before each poll
	void clear();

private:
	std::unordered_map<i32, InputSample> m_samples;    ///< Samples by code
	std::string m_activity;                            ///< Name given to activity()
	bool m_had_activity = false;                       ///< activity() was called
	bool m_connected = true;                           ///< Whether there's a device
};

/**
 * @brief A source of input with its own keycode prefix, implement it to support new hardware
 *
 * The keyboard, the mouse and the gamepads are built on this same interface. Hand yours to addDevice()
 * from your extension's init() and its keycodes work in action assets like any other.
 *
 * @code{.cpp}
 * class Pedals final : public input::IDeviceProvider {
 * public:
 *     auto prefix() const -> std::string_view override { return "pedals"; }
 *
 *     void poll(input::InputFrame& frame) override {
 *         frame.connected(m_wheel.open());
 *         frame.axis(0, m_wheel.throttle());
 *     }
 *
 *     auto codes() const -> std::span<const input::CodeInfo> override { return m_codes; }
 *
 * private:
 *     std::vector<input::CodeInfo> m_codes {{"throttle", input::InputKind::axis1d, 0}};
 *     Wheel m_wheel;
 * };
 *
 * input::addDevice(std::make_unique<Pedals>());    // binds can now use "pedals/throttle"
 * @endcode
 *
 * @see @ref manual_ext_input
 *
 * @ingroup api_ext_input
 */
struct IDeviceProvider {
	/// Makes a device
	IDeviceProvider() = default;
	IDeviceProvider(const IDeviceProvider&) = delete;
	auto operator=(const IDeviceProvider&) -> IDeviceProvider& = delete;
	/// Closes the device
	virtual ~IDeviceProvider() = default;

	/**
	 * @brief Returns the part before the slash in its keycodes
	 *
	 * Read once, by addDevice(). Use lowercase, since keycodes are lowered before the lookup.
	 *
	 * @return A name without `/` that no other device has
	 */
	[[nodiscard]]
	virtual auto prefix() const -> std::string_view = 0;

	/**
	 * @brief Reads the hardware, once a frame before the actions
	 * @param frame  Empty frame to write to
	 * @mainthread
	 */
	virtual void poll(InputFrame& frame) = 0;

	/**
	 * @brief Lists its keycodes, for input::allKeycodes() and the default resolve()
	 * @return Every keycode, valid as long as the device
	 */
	[[nodiscard]]
	virtual auto codes() const -> std::span<const CodeInfo> = 0;

	/**
	 * @brief Finds the keycode with a name
	 *
	 * Override it to accept more names than codes() lists. The keyboard does that for aliases like `esc`.
	 *
	 * @param name  Name after the prefix, lowercase with underscores
	 * @return The keycode, or nothing if there's no such name
	 */
	[[nodiscard]]
	virtual auto resolve(std::string_view name) const -> std::optional<CodeInfo> {
		for (const CodeInfo& info : codes()) {
			if (info.name == name) {
				return info;
			}
		}
		return std::nullopt;
	}
};

/**
 * @brief Adds a device, whose keycodes work from the next frame on
 *
 * Owned by the input extension from here on. It's dropped by itself when your module unloads, so you only
 * need removeDevice() to take it out earlier.
 *
 * A bad or repeated prefix logs an error and the device is destroyed. So does calling this while the input
 * extension isn't running, which means your manifest should depend on it.
 *
 * @param provider  Device to add, a null one is ignored
 * @mainthread
 *
 * @ingroup api_ext_input
 */
INPUT_API void addDevice(std::unique_ptr<IDeviceProvider> provider);

/**
 * @brief Removes a device and destroys it
 * @param provider  Pointer to a device given to addDevice(), unknown ones are ignored
 * @mainthread
 *
 * @ingroup api_ext_input
 */
INPUT_API void removeDevice(IDeviceProvider* provider);

/**
 * @brief Turns a device off or on again
 *
 * A device that's off isn't polled and its keycodes read as released. An unknown prefix does nothing.
 *
 * @param prefix   Device prefix like `mouse`
 * @param enabled  False to turn it off
 *
 * @ingroup api_ext_input
 */
INPUT_API void setDeviceEnabled(std::string_view prefix, bool enabled);

/**
 * @brief What a gamepad filter knows about a pad
 * @ingroup api_ext_input
 */
struct GamepadInfo {
	std::string name;            ///< Name SDL gives it
	u16 vendor = 0;              ///< USB vendor id
	u16 product = 0;             ///< USB product id
	bool playstation = false;    ///< A PS3, PS4 or PS5 pad
};

/**
 * @brief Makes the built-in gamepad device leave some pads alone, for an extension that drives them itself
 *
 * An ignored pad is closed, so it stops giving `controller/` input and SDL sends it no rumble. Filters run
 * on every connected pad every frame, so keep them short and let them change their answer when your
 * extension's settings do. This one is dropped when your module unloads.
 *
 * @param ignore  Returns true for a pad to ignore
 * @return Id for removeGamepadFilter(), 0 if the input extension isn't running
 * @mainthread
 *
 * @ingroup api_ext_input
 */
INPUT_API auto addGamepadFilter(std::function<bool(const GamepadInfo&)> ignore) -> u32;

/**
 * @brief Removes a filter, its pads are opened again on the next frame
 * @param id  What addGamepadFilter() returned
 * @mainthread
 *
 * @ingroup api_ext_input
 */
INPUT_API void removeGamepadFilter(u32 id);

/**
 * @brief Lists the prefixes of every device, enabled or not
 * @return Prefixes in the order the devices were added
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto devices() -> std::vector<std::string>;

/**
 * @brief Lists every keycode of every device, for a controls menu
 * @return Names like `mouse/left`, without the aliases
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto allKeycodes() -> std::vector<std::string>;

}
