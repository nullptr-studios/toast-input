/**
 * @file bind.hpp
 * @author Xein
 * @date 13 Dec 2025
 * @brief One keycode of an action, with its triggers and modifiers
 * @ingroup api_ext_input
 */

#pragma once

#include <input/keycodes.hpp>
#include <input/value.hpp>
#include <memory>
#include <string>
#include <string_view>
#include <toml++/toml.hpp>
#include <vector>

namespace input {

class ITrigger;
class IModifier;

/**
 * @brief One `[[bind]]` of an action: a keycode, the triggers that decide when it counts, and the modifiers that change its value
 *
 * A bind without triggers never becomes active. Copies share their triggers and modifiers, and those keep
 * state (countdowns, smoothing), so evaluate only one of the copies.
 *
 * @see @ref manual_ext_input
 *
 * @ingroup api_ext_input
 */
class INPUT_API Bind {
public:
	/// Makes an empty bind that never fires, fromToml() makes the useful ones
	Bind();
	/// Copies the bind, sharing its triggers and modifiers
	Bind(const Bind&);
	/**
	 * @brief Copies the bind, sharing its triggers and modifiers
	 * @return This bind
	 */
	auto operator=(const Bind&) -> Bind&;
	/// Moves the bind
	Bind(Bind&&) noexcept;
	/**
	 * @brief Moves the bind
	 * @return This bind
	 */
	auto operator=(Bind&&) noexcept -> Bind&;
	/// Drops its share of the triggers and modifiers
	~Bind();

	/// What the bind gives this frame
	struct Result {
		bool active = false;    ///< Whether any trigger was active
		Value value;            ///< Strongest active trigger's value, after the modifiers
		SignalList signals;     ///< Events of every trigger, active or not
	};

	/**
	 * @brief Reads a `[[bind]]` table
	 *
	 * Unknown triggers and modifiers are logged and skipped. A bad keycode still makes a bind, one that never
	 * fires.
	 *
	 * @param table  The bind's table
	 * @param vt     The action's type, which decides how a trigger's `value` is read
	 * @return The bind
	 */
	static auto fromToml(const toml::table& table, ValueType vt) -> Bind;

	/**
	 * @brief Runs the triggers and then the modifiers on this frame's reading
	 *
	 * With several active triggers the strongest value wins. Modifiers are skipped when no trigger is active,
	 * so `smooth` on a bind freezes instead of easing back to 0.
	 *
	 * Triggers count time in here, so call it once a frame.
	 *
	 * @param sample  The keycode's reading
	 * @param ctx     Shared state of the frame
	 * @return Value and events
	 */
	auto evaluate(const InputSample& sample, const EvalContext& ctx) -> Result;

	/**
	 * @brief Returns the resolved keycode
	 * @return The keycode, check its `valid`
	 */
	[[nodiscard]]
	auto keycode() const noexcept -> const KeyCode& {
		return m_keycode;
	}

	/**
	 * @brief Returns the keycode as written in the asset
	 * @return The text, valid as long as the bind
	 */
	[[nodiscard]]
	auto keycodeString() const noexcept -> std::string_view {
		return m_keycode_string;
	}

private:
	std::string m_keycode_string;                           ///< As written in the asset
	KeyCode m_keycode;                                      ///< What it resolved to
	std::vector<std::shared_ptr<ITrigger>> m_triggers;      ///< In file order
	std::vector<std::shared_ptr<IModifier>> m_modifiers;    ///< Applied in file order
};

}
