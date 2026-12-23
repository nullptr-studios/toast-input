/**
 * @file modifier.hpp
 * @author Xein
 * @date 13 Dec 2025
 * @brief The modifiers a bind or an action can list, one class per `name`
 * @ingroup api_ext_input
 */

#pragma once

#include "parse_util.hpp"

#include <cmath>
#include <glm/glm.hpp>
#include <input/value.hpp>
#include <memory>
#include <string_view>
#include <toast/time.hpp>
#include <toml++/toml.hpp>

namespace input {

/**
 * @brief Something that changes a value after the triggers, listed as `modifier` in an action asset
 *
 * Every subclass reads its options from the modifier's TOML table in its constructor. Most work on both
 * components; for a 0D or 1D value y is 0 and stays 0. A new kind of modifier has to be added to
 * fromToml(), there's no registry for them.
 *
 * @ingroup api_ext_input
 */
class IModifier {
public:
	/// Makes a modifier
	IModifier() = default;
	/// Copies a modifier, with its state
	IModifier(const IModifier&) = default;
	/**
	 * @brief Copies a modifier, with its state
	 * @return This modifier
	 */
	auto operator=(const IModifier&) -> IModifier& = default;
	/// Destroys the modifier
	virtual ~IModifier() = default;

	/**
	 * @brief Changes the value in place
	 *
	 * Runs once a frame. On a bind it only runs while the bind is active, on an action it always runs.
	 *
	 * @param value  Value to change
	 * @param ctx    Shared state of the frame
	 */
	virtual void apply(Value& value, const EvalContext& ctx) = 0;

	/**
	 * @brief Returns the name the asset uses for it
	 * @return The modifier's `name`
	 */
	[[nodiscard]]
	virtual auto name() const -> std::string_view = 0;

	/**
	 * @brief Makes the modifier a table describes
	 *
	 * Logs `Unknown modifier '...'; ignoring it` when no class has that name.
	 *
	 * @param table  A `[[modifier]]` table
	 * @return The modifier, or null if its `name` is unknown
	 */
	static auto fromToml(const toml::table& table) -> std::shared_ptr<IModifier>;
};

/// Helpers of the modifiers
namespace _detail {

/**
 * @brief Tells whether a key is among the held ones
 * @param mask  Keys held
 * @param key   Key to look for
 * @return True when it's held
 */
inline auto modifierHeld(ModifierKey mask, ModifierKey key) -> bool {
	return (mask & key) == key;
}

}

/**
 * @brief `deadzone`: ignores small values and stretches the rest to 0 to 1
 *
 * Works on x and y on their own, so a stick's dead area is a cross rather than a circle.
 *
 * @ingroup api_ext_input
 */
class DeadzoneModifier : public IModifier {
public:
	/**
	 * @brief Reads `lower_threshold` (0.2) and `upper_threshold` (1.0)
	 * @param t  The modifier's table
	 */
	explicit DeadzoneModifier(const toml::table& t)
	    : m_lower(parse::number(t["lower_threshold"], 0.2F)),
	      m_upper(parse::number(t["upper_threshold"], 1.0F)) { }

	void apply(Value& value, const EvalContext& /*ctx*/) override {
		value.data.x = remap(value.data.x);
		value.data.y = remap(value.data.y);
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "deadzone";
	}

private:
	/**
	 * @brief Applies the deadzone to one component
	 * @param v  Component, sign included
	 * @return 0 below the lower threshold, 1 from the upper one on, same sign as @p v
	 */
	[[nodiscard]]
	auto remap(f32 v) const -> f32 {
		const f32 mag = std::abs(v);
		if (mag < m_lower) {
			return 0.0F;
		}
		const f32 span = std::max(m_upper - m_lower, 0.0001F);
		const f32 t = glm::clamp((mag - m_lower) / span, 0.0F, 1.0F);
		return std::copysign(t, v);
	}

	f32 m_lower = 0.2F;    ///< Below this it's 0
	f32 m_upper = 1.0F;    ///< From here on it's 1
};

/**
 * @brief `invert`: flips the sign of a component
 * @ingroup api_ext_input
 */
class InvertModifier : public IModifier {
public:
	/**
	 * @brief Reads `x` (true) and `y` (false), as booleans
	 * @param t  The modifier's table
	 */
	explicit InvertModifier(const toml::table& t) : m_x(parse::boolean(t["x"], true)), m_y(parse::boolean(t["y"], false)) { }

	void apply(Value& value, const EvalContext& /*ctx*/) override {
		if (m_x) {
			value.data.x *= -1.0F;
		}
		if (m_y) {
			value.data.y *= -1.0F;
		}
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "invert";
	}

private:
	bool m_x = true;     ///< Flips x
	bool m_y = false;    ///< Flips y
};

/**
 * @brief `exponential`: raises each component to a power and keeps its sign, for finer aim near the center
 * @ingroup api_ext_input
 */
class ExponentialModifier : public IModifier {
public:
	/**
	 * @brief Reads `power` (2.0)
	 * @param t  The modifier's table
	 */
	explicit ExponentialModifier(const toml::table& t) : m_power(parse::number(t["power"], 2.0F)) { }

	void apply(Value& value, const EvalContext& /*ctx*/) override {
		value.data.x = curve(value.data.x);
		value.data.y = curve(value.data.y);
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "exponential";
	}

private:
	/**
	 * @brief Applies the power to one component
	 * @param v  Component, sign included
	 * @return |v| to the power, same sign as @p v
	 */
	[[nodiscard]]
	auto curve(f32 v) const -> f32 {
		return std::copysign(std::pow(std::abs(v), m_power), v);
	}

	f32 m_power = 2.0F;    ///< Above 1 softens small values, below 1 boosts them
};

/**
 * @brief `scale`: multiplies each component, a negative factor also flips it
 * @ingroup api_ext_input
 */
class ScaleModifier : public IModifier {
public:
	/**
	 * @brief Reads `x` and `y` (1.0 each)
	 * @param t  The modifier's table
	 */
	explicit ScaleModifier(const toml::table& t) : m_x(parse::number(t["x"], 1.0F)), m_y(parse::number(t["y"], 1.0F)) { }

	void apply(Value& value, const EvalContext& /*ctx*/) override {
		value.data.x *= m_x;
		value.data.y *= m_y;
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "scale";
	}

private:
	f32 m_x = 1.0F;    ///< Factor for x
	f32 m_y = 1.0F;    ///< Factor for y
};

/**
 * @brief `scale_by_deltatime`: multiplies by Time::delta(), to turn a speed into a step
 *
 * Uses the game's delta, so it follows the time scale. The triggers' countdowns use real time.
 *
 * @ingroup api_ext_input
 */
class ScaleByDeltaTimeModifier : public IModifier {
public:
	/**
	 * @brief Reads `x` and `y` (true each), as booleans
	 * @param t  The modifier's table
	 */
	explicit ScaleByDeltaTimeModifier(const toml::table& t)
	    : m_x(parse::boolean(t["x"], true)),
	      m_y(parse::boolean(t["y"], true)) { }

	void apply(Value& value, const EvalContext& /*ctx*/) override {
		const f32 delta = static_cast<f32>(Time::delta());
		if (m_x) {
			value.data.x *= delta;
		}
		if (m_y) {
			value.data.y *= delta;
		}
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "scale_by_deltatime";
	}

private:
	bool m_x = true;    ///< Scales x
	bool m_y = true;    ///< Scales y
};

/**
 * @brief `smooth`: moves toward the new value a bit each frame instead of jumping to it
 *
 * Put it on the action rather than on a bind if it should also ease back to 0, since a bind's modifiers
 * stop running when it's released.
 *
 * @ingroup api_ext_input
 */
class SmoothModifier : public IModifier {
public:
	/**
	 * @brief Reads `x` and `y` (true each, as booleans) and `speed` (10.0)
	 * @param t  The modifier's table
	 */
	explicit SmoothModifier(const toml::table& t)
	    : m_x(parse::boolean(t["x"], true)),
	      m_y(parse::boolean(t["y"], true)),
	      m_speed(parse::number(t["speed"], 10.0F)) { }

	void apply(Value& value, const EvalContext& /*ctx*/) override {
		const f32 delta = static_cast<f32>(Time::delta());
		const f32 t = glm::clamp(m_speed * delta, 0.0F, 1.0F);
		if (m_x) {
			m_current.x = glm::mix(m_current.x, value.data.x, t);
			value.data.x = m_current.x;
		}
		if (m_y) {
			m_current.y = glm::mix(m_current.y, value.data.y, t);
			value.data.y = m_current.y;
		}
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "smooth";
	}

private:
	bool m_x = true;               ///< Smooths x
	bool m_y = true;               ///< Smooths y
	f32 m_speed = 10.0F;           ///< Share of the distance covered per second, higher is snappier
	glm::vec2 m_current {0.0F};    ///< Where it is now
};

/**
 * @brief `key`: sets the value to 0 unless every listed keyboard modifier is held
 *
 * It only touches the value: the trigger's events still fire. Check the value too in a function that
 * shouldn't run without the keys.
 *
 * @ingroup api_ext_input
 */
class KeyModifier : public IModifier {
public:
	/**
	 * @brief Reads `control`, `shift` and `alt` (false each)
	 * @param t  The modifier's table
	 */
	explicit KeyModifier(const toml::table& t)
	    : m_control(parse::boolean(t["control"], false)),
	      m_shift(parse::boolean(t["shift"], false)),
	      m_alt(parse::boolean(t["alt"], false)) { }

	void apply(Value& value, const EvalContext& ctx) override {
		const bool ok = (!m_control || _detail::modifierHeld(ctx.mods, ModifierKey::control)) &&
		                (!m_shift || _detail::modifierHeld(ctx.mods, ModifierKey::shift)) &&
		                (!m_alt || _detail::modifierHeld(ctx.mods, ModifierKey::alt));
		if (!ok) {
			value.data = glm::vec2 {0.0F};
		}
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "key";
	}

private:
	bool m_control = false;    ///< Needs control
	bool m_shift = false;      ///< Needs shift
	bool m_alt = false;        ///< Needs alt
};

}
