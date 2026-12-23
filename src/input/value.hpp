/**
 * @file value.hpp
 * @author Xein
 * @date 21 Jun 2026
 * @brief Values, events and samples that flow from a device to an action
 * @ingroup api_ext_input
 */

#pragma once

#include <array>
#include <cmath>
#include <glm/glm.hpp>
#include <input/keycodes.hpp>

namespace input {

/**
 * @brief How many numbers an action's value has
 * @ingroup api_ext_input
 */
enum class ValueType : u8 {
	axis_0d,    ///< A button, pressed or not
	axis_1d,    ///< One number, like a trigger
	axis_2d,    ///< Two numbers, like a stick
};

/**
 * @brief An action's value, always stored as two floats plus how many of them count
 *
 * The shorter types use `data.x` and leave `data.y` at 0, and as() reads any of them as any other type.
 *
 * @ingroup api_ext_input
 */
struct Value {
	glm::vec2 data {0.0F, 0.0F};            ///< The numbers, unused ones are 0
	ValueType type = ValueType::axis_0d;    ///< How many of them count

	/// Makes a released button
	Value() = default;

	/**
	 * @brief Makes a value from a button state
	 * @param v  Pressed or not, stored as 1 or 0
	 * @param t  Type to report
	 */
	Value(bool v, ValueType t = ValueType::axis_0d) : data(v ? 1.0F : 0.0F, 0.0F), type(t) { }

	/**
	 * @brief Makes a value from one number
	 * @param v  The number
	 * @param t  Type to report
	 */
	Value(f32 v, ValueType t = ValueType::axis_1d) : data(v, 0.0F), type(t) { }

	/**
	 * @brief Makes a value from a vector
	 * @param v  The vector
	 * @param t  Type to report
	 */
	Value(glm::vec2 v, ValueType t = ValueType::axis_2d) : data(v), type(t) { }

	/**
	 * @brief Reads the value as another type, whatever its own type is
	 * @tparam T `bool` (x isn't 0), `f32` (x) or `glm::vec2` (both)
	 * @return The converted value
	 */
	template<typename T>
	[[nodiscard]]
	auto as() const noexcept -> T;

	/**
	 * @brief Returns how strong the value is, which is how binds and triggers compete
	 * @return The vector's length for a 2D value, |x| for the others
	 */
	[[nodiscard]]
	auto magnitude() const noexcept -> f32 {
		if (type == ValueType::axis_2d) {
			return glm::length(data);
		}
		return std::abs(data.x);
	}
};

/**
 * @brief Reads the value as a button
 * @return True when x isn't exactly 0
 */
template<>
inline auto Value::as() const noexcept -> bool {
	return data.x != 0.0F;
}

/**
 * @brief Reads the value as one number
 * @return x, so the horizontal part of a 2D value
 */
template<>
inline auto Value::as() const noexcept -> f32 {
	return data.x;
}

/**
 * @brief Reads the value as a vector
 * @return Both numbers, y is 0 unless the value is 2D
 */
template<>
inline auto Value::as() const noexcept -> glm::vec2 {
	return data;
}

/**
 * @brief What happened to an action this frame, the `type` of an InputEvent
 *
 * Lua gets it as the integer, `input.Event` has the names.
 *
 * @ingroup api_ext_input
 */
enum class ActionEvent : u8 {
	start,        ///< The action began
	hold,         ///< It has a value this frame, repeats while it lasts
	release,      ///< The input was let go
	tries,        ///< Pressed, but the trigger has a countdown to wait for
	countdown,    ///< Still waiting for the countdown
	cancelled,    ///< Let go before the countdown finished
};

/**
 * @brief The events a trigger, bind or action raised in one frame, without allocating
 * @ingroup api_ext_input
 */
struct SignalList {
	std::array<ActionEvent, 8> items {};    ///< Storage, only the first `count` are set
	u8 count = 0;                           ///< How many events there are

	                                        /**
																					 * @brief Adds an event, a ninth one is dropped silently
																					 * @param event  What to add
																					 */
	void emit(ActionEvent event) noexcept {
		if (count < items.size()) {
			items[count++] = event;
		}
	}

	/**
	 * @brief Adds every event of another list, duplicates included
	 * @param other  List to copy from
	 */
	void merge(const SignalList& other) noexcept {
		for (u8 i = 0; i < other.count; ++i) {
			emit(other.items[i]);
		}
	}

	/**
	 * @brief Returns the first event, so a range-for works
	 * @return Iterator to the first event
	 */
	[[nodiscard]]
	auto begin() const noexcept {
		return items.begin();
	}

	/**
	 * @brief Returns the end of the events that are set
	 * @return Iterator past the last event
	 */
	[[nodiscard]]
	auto end() const noexcept {
		return items.begin() + count;
	}

	/**
	 * @brief Tells whether nothing happened
	 * @return True with no events
	 */
	[[nodiscard]]
	auto empty() const noexcept -> bool {
		return count == 0;
	}
};

/**
 * @brief What one keycode reads this frame, before any trigger looks at it
 * @ingroup api_ext_input
 */
struct InputSample {
	f32 scalar = 0.0F;                ///< Buttons (0 or 1), axes and scroll
	glm::vec2 vector {0.0F, 0.0F};    ///< Sticks, touchpad and cursor
	bool is_vector = false;           ///< Which of the two holds the reading
	bool present = true;              ///< False when the device is missing, disabled or disconnected
};

/**
 * @brief The frame's shared state that triggers and modifiers may need
 * @ingroup api_ext_input
 */
struct EvalContext {
	f32 delta = 0.0F;                        ///< Real seconds since the last poll, not affected by Time's scale
	ModifierKey mods = ModifierKey::none;    ///< Shift, control and alt held right now
	glm::vec2 viewport_size {0.0F, 0.0F};    ///< Area the cursor is normalized to, in pixels
	glm::vec2 viewport_pos {0.0F, 0.0F};     ///< Its top-left corner in the window
};

}
