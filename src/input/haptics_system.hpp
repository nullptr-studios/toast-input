/**
 * @file haptics_system.hpp
 * @author Xein
 * @date 6 Apr 2026
 * @brief Mixes the playing effects and sends them to the devices, behind the functions in haptics.hpp
 * @ingroup api_ext_input
 */

#pragma once

#include "input_params.hpp"

#include <input/haptics.hpp>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <toast/events/listener.hpp>
#include <toast/module.hpp>
#include <vector>

namespace input {

/**
 * @brief Owns the modes and backends, and every effect that's playing
 *
 * One tick: end the effects that ran out, ask each mode for motor levels, mix them per device (highest
 * priority wins, ties take the stronger motor), and send the result to the backends. A device that isn't
 * in the mix anymore is stopped.
 *
 * SetHapticsMultiplier and PlayHapticDirect events arrive here.
 *
 * @ingroup api_ext_input
 */
class HapticsSystem {
public:
	/**
	 * @brief Makes it the current one and starts listening, with no modes or backends yet
	 * @param params  The player's settings, must outlive this
	 */
	explicit HapticsSystem(const InputParams& params);
	/// Destroys the modes and backends, call stopAll() first
	~HapticsSystem();

	HapticsSystem(const HapticsSystem&) = delete;
	auto operator=(const HapticsSystem&) -> HapticsSystem& = delete;

	/**
	 * @brief Returns the system in use
	 * @return The system, or null while the extension isn't running
	 */
	[[nodiscard]]
	static auto current() noexcept -> HapticsSystem*;

	/**
	 * @brief Adds a mode, logging an error if its name is empty or taken
	 * @param mode    Mode to own
	 * @param module  Module to tie it to
	 */
	void addMode(std::unique_ptr<IHapticMode> mode, toast::ModuleId module);
	/**
	 * @brief Stops a mode's effects and destroys it
	 * @param mode  Mode to look for, unknown ones are ignored
	 */
	void removeMode(const IHapticMode* mode);
	/**
	 * @brief Adds a backend, logging an error if its name is empty or taken
	 * @param backend  Backend to own
	 * @param module   Module to tie it to
	 */
	void addBackend(std::unique_ptr<IHapticBackend> backend, toast::ModuleId module);
	/**
	 * @brief Stops what's playing on a backend and destroys it
	 * @param backend  Backend to look for, unknown ones are ignored
	 */
	void removeBackend(const IHapticBackend* backend);

	/**
	 * @brief Drops the modes and backends of a module that's unloading
	 * @param module  The module
	 */
	void removeModule(toast::ModuleId module);

	/**
	 * @brief Lists the modes
	 * @return Names in the order they were added
	 */
	[[nodiscard]]
	auto modes() const -> std::vector<std::string>;

	/**
	 * @brief Lists the backends
	 * @return Names in the order they were added
	 */
	[[nodiscard]]
	auto backends() const -> std::vector<std::string>;

	/**
	 * @brief Starts an effect, see input::playHaptic()
	 * @param haptic  Effect to play
	 * @param target  Where, resolved once here and kept until it ends
	 */
	void play(const assets::Handle<Haptic>& haptic, const HapticTarget& target);
	/**
	 * @brief Stops effects, see input::stopHaptics()
	 * @param target  Which ones, an empty backend stops them all
	 */
	void stop(const HapticTarget& target);

	/**
	 * @brief Sets the game's multiplier
	 * @param multiplier  Negative values count as 0
	 */
	void setMultiplier(f32 multiplier) noexcept;

	/**
	 * @brief Returns the game's multiplier
	 * @return The multiplier
	 */
	[[nodiscard]]
	auto multiplier() const noexcept -> f32 {
		return m_multiplier;
	}

	/**
	 * @brief Advances and mixes the effects, once a frame
	 * @param delta  Seconds of the frame, 0 in a paused game, which holds every effect where it is, motors on
	 */
	void tick(f32 delta);

	/// Stops every effect and every motor, when the project closes
	void stopAll();

	/// Adds `standard` and `curve`
	void addBuiltinModes();

private:
	/// A mode and who added it
	struct ModeEntry {
		std::unique_ptr<IHapticMode> mode;    ///< The mode
		toast::ModuleId module;               ///< Module that added it
	};

	/// A backend and who added it
	struct BackendEntry {
		std::unique_ptr<IHapticBackend> backend;    ///< The backend
		toast::ModuleId module;                     ///< Module that added it
	};

	/// An effect that's playing
	struct Playback {
		assets::Handle<Haptic> haptic;    ///< The effect
		HapticTarget target;              ///< Where it plays, resolved
		f32 elapsed = 0.0F;               ///< Seconds since it started
		f32 duration = 0.0F;              ///< Seconds it lasts
	};

	/**
	 * @brief Finds a mode
	 * @param name  Its name
	 * @return The mode, or null
	 */
	[[nodiscard]]
	auto findMode(std::string_view name) const -> IHapticMode*;

	/**
	 * @brief Finds a backend
	 * @param name  Its name
	 * @return The backend, or null
	 */
	[[nodiscard]]
	auto findBackend(std::string_view name) const -> IHapticBackend*;

	/**
	 * @brief Turns a request for a device into a real one
	 *
	 * Without a backend it takes the one named like the last used device, if that has a device connected, and
	 * otherwise the first one that does.
	 *
	 * @param wanted  What the caller asked for
	 * @param[out] out  The device to play on, untouched when there's none
	 * @return False when there's no device
	 */
	[[nodiscard]]
	auto resolve(const HapticTarget& wanted, HapticTarget& out) const -> bool;

	/**
	 * @brief Returns the factor every effect is scaled by
	 * @return Multiplier times the strength setting, 0 with rumble off
	 */
	[[nodiscard]]
	auto strength() const -> f32;

	/**
	 * @brief Describes an effect to its mode
	 * @param playback  The effect
	 * @return The request
	 */
	[[nodiscard]]
	auto request(const Playback& playback) const -> HapticRequest;

	/**
	 * @brief Tells an effect's mode it ended, without taking it off the list
	 * @param playback  The effect
	 */
	void end(const Playback& playback);

	const InputParams& m_params;                          ///< The player's settings
	std::vector<ModeEntry> m_modes;                       ///< Modes
	std::vector<BackendEntry> m_backends;                 ///< Backends, the order matters for the default device
	std::vector<Playback> m_playbacks;                    ///< What's playing
	std::vector<HapticTarget> m_rumbling;                 ///< Devices that got a rumble last tick
	std::set<std::string, std::less<>> m_warned_modes;    ///< Unknown modes already warned about
	f32 m_multiplier = 1.0F;                              ///< The game's multiplier
	event::Listener m_listener;                           ///< Haptic events
};

}
