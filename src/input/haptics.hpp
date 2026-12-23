/**
 * @file haptics.hpp
 * @author nullptr Studios
 * @date 28 Nov 2026
 * @brief Haptics: playing effects, and the modes and backends an extension can add
 * @ingroup api_ext_input
 */

#pragma once

#include <glm/glm.hpp>
#include <input/assets/haptic.hpp>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <toast/assets/core_types.hpp>
#include <toast/types.hpp>
#include <vector>

namespace input {

/**
 * @brief Which device an effect plays on, the defaults mean the one in the player's hands
 * @ingroup api_ext_input
 */
struct HapticTarget {
	std::string backend;    ///< Backend name like `controller`, empty for the last used device's
	i32 device = 0;         ///< Id the backend gave the device, 0 for its active one
};

/**
 * @brief An effect that's playing, as a mode sees it
 * @ingroup api_ext_input
 */
struct HapticRequest {
	assets::Handle<Haptic> haptic;    ///< The effect
	HapticTarget target;              ///< Where it plays, always filled in
	f32 elapsed = 0.0F;               ///< Seconds since it started
	f32 duration = 0.0F;              ///< Seconds it lasts, from the asset
	f32 strength = 1.0F;              ///< Multiplier times the strength setting, 0 with rumble off
};

/**
 * @brief A kind of haptic effect, picked by the `mode` key of a `.thaptic` file
 *
 * `standard` and `curve` are built in. A mode either returns motor levels from update() and lets the
 * system mix and send them, or drives its hardware itself from play() and stop(), like the adaptive
 * triggers of a DualSense.
 *
 * Add one with addHapticMode(). One object serves every effect of its kind, so don't keep per-effect state
 * without looking at the target.
 *
 * @ingroup api_ext_input
 */
struct IHapticMode {
	/// Makes a mode
	IHapticMode() = default;
	IHapticMode(const IHapticMode&) = delete;
	auto operator=(const IHapticMode&) -> IHapticMode& = delete;
	/// Destroys the mode, stop() was already called for what it was playing
	virtual ~IHapticMode() = default;

	/**
	 * @brief Returns the name `.thaptic` files use
	 * @return A name no other mode has
	 */
	[[nodiscard]]
	virtual auto name() const -> std::string_view = 0;

	/**
	 * @brief An effect starts, does nothing by default
	 * @param request  The effect, its `elapsed` is 0
	 */
	virtual void play(const HapticRequest& request) { (void)request; }

	/**
	 * @brief Gives the motor levels of an effect for this frame
	 *
	 * Return them without applying `strength`, the system does that. Several effects on one device are mixed
	 * by priority.
	 *
	 * @param request  The effect
	 * @return Low and high frequency motor from 0 to 1, or nothing if the mode drives its hardware itself
	 */
	[[nodiscard]]
	virtual auto update(const HapticRequest& request) -> std::optional<glm::vec2> {
		(void)request;
		return std::nullopt;
	}

	/**
	 * @brief An effect ended, was stopped or lost its device, does nothing by default
	 * @param target  Where it was playing, other effects of this mode may still be playing there
	 */
	virtual void stop(const HapticTarget& target) { (void)target; }
};

/**
 * @brief Hardware that can rumble
 *
 * The built-in one is `controller`, for SDL gamepads. Name yours like the device it belongs to (the prefix
 * of an IDeviceProvider): an effect without a target goes to the backend with the last used device's name.
 *
 * Add one with addHapticBackend().
 *
 * @ingroup api_ext_input
 */
struct IHapticBackend {
	/// Makes a backend
	IHapticBackend() = default;
	IHapticBackend(const IHapticBackend&) = delete;
	auto operator=(const IHapticBackend&) -> IHapticBackend& = delete;
	/// Destroys the backend, its motors were already stopped
	virtual ~IHapticBackend() = default;

	/**
	 * @brief Returns the name targets use
	 * @return A name no other backend has
	 */
	[[nodiscard]]
	virtual auto name() const -> std::string_view = 0;

	/**
	 * @brief Returns the device to use when nobody asks for a specific one
	 * @return Its id, or 0 when nothing is connected
	 */
	[[nodiscard]]
	virtual auto activeDevice() const -> i32 = 0;

	/**
	 * @brief Sets the motors, called every frame while something plays
	 * @param device       Device id
	 * @param low          Low frequency motor, usually the left one, can go over 1
	 * @param high         High frequency motor, usually the right one, can go over 1
	 * @param duration_ms  When to stop by itself if no other call arrives, a bit longer than a frame
	 */
	virtual void rumble(i32 device, f32 low, f32 high, u32 duration_ms) = 0;

	/**
	 * @brief Stops the motors, by default with a rumble of 0
	 * @param device  Device id
	 */
	virtual void stop(i32 device) { rumble(device, 0.0F, 0.0F, 0); }
};

/**
 * @brief Adds a mode, so effects with its name can play
 *
 * An empty or repeated name logs an error and the mode is destroyed. It's removed when your module
 * unloads.
 *
 * @param mode  Mode to own
 * @mainthread
 *
 * @ingroup api_ext_input
 */
INPUT_API void addHapticMode(std::unique_ptr<IHapticMode> mode);

/**
 * @brief Stops a mode's effects and destroys it
 * @param mode  Pointer to a mode given to addHapticMode(), unknown ones are ignored
 * @mainthread
 *
 * @ingroup api_ext_input
 */
INPUT_API void removeHapticMode(IHapticMode* mode);

/**
 * @brief Adds a backend
 *
 * An empty or repeated name logs an error and the backend is destroyed. It's removed when your module
 * unloads.
 *
 * @param backend  Backend to own
 * @mainthread
 *
 * @ingroup api_ext_input
 */
INPUT_API void addHapticBackend(std::unique_ptr<IHapticBackend> backend);

/**
 * @brief Stops what's playing on a backend and destroys it
 * @param backend  Pointer to a backend given to addHapticBackend(), unknown ones are ignored
 * @mainthread
 *
 * @ingroup api_ext_input
 */
INPUT_API void removeHapticBackend(IHapticBackend* backend);

/**
 * @brief Lists the modes, `standard` and `curve` first
 * @return Their names
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto hapticModes() -> std::vector<std::string>;

/**
 * @brief Lists the backends, `controller` first
 * @return Their names
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto hapticBackends() -> std::vector<std::string>;

/**
 * @brief Plays an effect
 *
 * Playing the same effect twice layers it. Nothing plays, with a warning in the log, if the asset isn't
 * loaded, its mode is unknown or there's no device.
 *
 * @code{.cpp}
 * input::playHaptic(m_hit_rumble);    // on the pad the player is using
 * @endcode
 *
 * @param haptic  Effect to play
 * @param target  Where, the default is the device in use
 * @mainthread
 *
 * @ingroup api_ext_input
 */
INPUT_API void playHaptic(const assets::Handle<Haptic>& haptic, const HapticTarget& target = {});

/**
 * @brief Stops effects before they end
 * @param target  Which ones, an empty backend stops everything on every device whatever `device` says
 * @mainthread
 *
 * @ingroup api_ext_input
 */
INPUT_API void stopHaptics(const HapticTarget& target = {});

/**
 * @brief Scales every effect, on top of the player's strength setting
 *
 * Good for a pause menu or a cutscene. It isn't saved.
 *
 * @param multiplier  1 is normal, negative values count as 0
 *
 * @ingroup api_ext_input
 */
INPUT_API void setHapticsMultiplier(f32 multiplier);

/**
 * @brief Returns what setHapticsMultiplier() was last given
 * @return The multiplier, 1 by default
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto hapticsMultiplier() -> f32;

}
