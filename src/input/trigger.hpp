/**
 * @file trigger.hpp
 * @author Xein
 * @date 21 Jun 2026
 * @brief The triggers a bind can list, one class per `name`
 * @ingroup api_ext_input
 */

#pragma once

#include "parse_util.hpp"

#include <cmath>
#include <glm/glm.hpp>
#include <input/value.hpp>
#include <memory>
#include <string_view>
#include <toml++/toml.hpp>

namespace input {

/**
 * @brief Decides when a keycode's reading counts and what value it gives, listed as `trigger` in a bind
 *
 * Every subclass reads its options from the trigger's TOML table in its constructor and keeps its own
 * state between frames. A new kind of trigger has to be added to fromToml(), there's no registry for them.
 *
 * @ingroup api_ext_input
 */
class ITrigger {
public:
	/// What the trigger gives this frame
	struct Result {
		bool active = false;    ///< Whether the value counts
		Value value;            ///< Only read while active
		SignalList signals;     ///< Events to pass on, read even when it isn't active

		/**
		 * @brief Adds an event to `signals`
		 * @param event  What to add
		 */
		void emit(ActionEvent event) noexcept { signals.emit(event); }
	};

	/// Makes a trigger
	ITrigger() = default;
	/// Copies a trigger, with its state
	ITrigger(const ITrigger&) = default;
	/**
	 * @brief Copies a trigger, with its state
	 * @return This trigger
	 */
	auto operator=(const ITrigger&) -> ITrigger& = default;
	/// Destroys the trigger
	virtual ~ITrigger() = default;

	/**
	 * @brief Looks at this frame's reading, once a frame
	 * @param sample  The keycode's reading
	 * @param ctx     Shared state of the frame
	 * @return Whether it's active, with what value, and its events
	 */
	virtual auto evaluate(const InputSample& sample, const EvalContext& ctx) -> Result = 0;

	/**
	 * @brief Returns the name the asset uses for it
	 * @return The trigger's `name`
	 */
	[[nodiscard]]
	virtual auto name() const -> std::string_view = 0;

	/**
	 * @brief Makes the trigger a table describes
	 *
	 * A table without a `name` is a `start`. Logs `Unknown trigger '...'; ignoring it` when no class has that
	 * name.
	 *
	 * @param table  A `[[bind.trigger]]` table
	 * @param vt     The action's type
	 * @return The trigger, or null if its `name` is unknown
	 */
	static auto fromToml(const toml::table& table, ValueType vt) -> std::shared_ptr<ITrigger>;
};

/// Helpers of the triggers
namespace _detail {

/**
 * @brief Returns how far an input is pushed, to compare with a threshold
 * @param sample  A reading
 * @return The vector's length or the number without its sign
 */
inline auto levelOf(const InputSample& sample) -> f32 {
	return sample.is_vector ? glm::length(sample.vector) : std::abs(sample.scalar);
}

/**
 * @brief Converts a window position to -1 to 1 across the viewport
 * @param screen  Position in window pixels
 * @param ctx     Has the viewport's rectangle
 * @return Position with y up, outside -1 to 1 when the cursor is outside the viewport
 */
inline auto toNDC(glm::vec2 screen, const EvalContext& ctx) -> glm::vec2 {
	const glm::vec2 size = glm::max(ctx.viewport_size, glm::vec2 {1.0F});
	const glm::vec2 local = screen - ctx.viewport_pos;
	return glm::vec2 {((local.x / size.x) * 2.0F) - 1.0F, 1.0F - ((local.y / size.y) * 2.0F)};
}

/**
 * @brief Converts a movement in pixels to the same units as toNDC()
 * @param screen_delta  Movement in pixels
 * @param ctx           Has the viewport's size
 * @return Movement with y up
 */
inline auto deltaToNDC(glm::vec2 screen_delta, const EvalContext& ctx) -> glm::vec2 {
	const glm::vec2 size = glm::max(ctx.viewport_size, glm::vec2 {1.0F});
	return glm::vec2 {(screen_delta.x / size.x) * 2.0F, -(screen_delta.y / size.y) * 2.0F};
}

/**
 * @brief Applies an axis trigger's `[min, max]` threshold
 * @param value      Axis reading, sign included
 * @param range      Minimum in x, maximum in y
 * @param normalize  Stretches the range to 0 to 1, otherwise the reading passes unchanged and the maximum is unused
 * @return 0 below the minimum, otherwise the value with its sign
 */
inline auto applyAxisThreshold(f32 value, glm::vec2 range, bool normalize) -> f32 {
	const f32 mag = std::abs(value);
	if (mag < range.x) {
		return 0.0F;
	}
	if (!normalize) {
		return value;
	}
	const f32 span = std::max(range.y - range.x, 0.0001F);
	const f32 t = glm::clamp((mag - range.x) / span, 0.0F, 1.0F);
	return std::copysign(t, value);
}

}

/**
 * @brief `start`: active for the one frame the input gets pressed
 *
 * Raises `start`. With a countdown it raises `tries` first, `countdown` while waiting, and `cancelled` if
 * the input is let go too early.
 *
 * @ingroup api_ext_input
 */
class StartTrigger : public ITrigger {
public:
	/**
	 * @brief Reads `threshold` (0.5), `value` and `countdown` (0 seconds)
	 * @param t   The trigger's table
	 * @param vt  The action's type
	 */
	StartTrigger(const toml::table& t, ValueType vt)
	    : m_threshold(parse::number(t["threshold"], 0.5F)),
	      m_value(parse::value(t["value"], vt)),
	      m_countdown(parse::number(t["countdown"], 0.0F)) { }

	auto evaluate(const InputSample& sample, const EvalContext& ctx) -> Result override {
		Result r;
		const bool on = _detail::levelOf(sample) >= m_threshold;

		if (on && !m_was_on) {
			m_elapsed = 0.0F;
			if (m_countdown <= 0.0F) {
				m_started = true;
				r.active = true;
				r.value = m_value;
				r.emit(ActionEvent::start);
			} else {
				m_started = false;
				r.emit(ActionEvent::tries);
			}
		} else if (on && !m_started) {
			m_elapsed += ctx.delta;
			if (m_elapsed >= m_countdown) {
				m_started = true;
				r.active = true;
				r.value = m_value;
				r.emit(ActionEvent::start);
			} else {
				r.emit(ActionEvent::countdown);
			}
		} else if (!on && m_was_on) {
			if (!m_started) {
				r.emit(ActionEvent::cancelled);
			}
			m_started = false;
		}

		m_was_on = on;
		return r;
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "start";
	}

private:
	f32 m_threshold = 0.5F;    ///< Level that counts as pressed
	Value m_value {true};      ///< Value while active
	f32 m_countdown = 0.0F;    ///< Seconds to hold before it starts
	bool m_was_on = false;     ///< Pressed last frame
	bool m_started = false;    ///< Already fired for this press
	f32 m_elapsed = 0.0F;      ///< Seconds waited
};

/**
 * @brief `release`: active for the one frame the input is let go, raises `release`
 * @ingroup api_ext_input
 */
class ReleaseTrigger : public ITrigger {
public:
	/**
	 * @brief Reads `threshold` (0.5) and `value`
	 * @param t   The trigger's table
	 * @param vt  The action's type
	 */
	ReleaseTrigger(const toml::table& t, ValueType vt)
	    : m_threshold(parse::number(t["threshold"], 0.5F)),
	      m_value(parse::value(t["value"], vt)) { }

	auto evaluate(const InputSample& sample, const EvalContext& /*ctx*/) -> Result override {
		Result r;
		const bool on = _detail::levelOf(sample) >= m_threshold;
		if (!on && m_was_on) {
			r.active = true;
			r.value = m_value;
			r.emit(ActionEvent::release);
		}
		m_was_on = on;
		return r;
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "release";
	}

private:
	f32 m_threshold = 0.5F;    ///< Level that counts as pressed
	Value m_value {false};     ///< Value while active
	bool m_was_on = false;     ///< Pressed last frame
};

/**
 * @brief `hold`: active for as long as the input is held
 *
 * Raises `hold` every frame. The two thresholds let an analog trigger press at one level and release at a
 * lower one, so it doesn't flicker around a single value.
 *
 * @ingroup api_ext_input
 */
class HoldTrigger : public ITrigger {
public:
	/**
	 * @brief Reads the thresholds (0.5), `value`, `send_start` and `send_release` (false), and `countdown` (0 seconds)
	 * @param t   The trigger's table
	 * @param vt  The action's type
	 */
	HoldTrigger(const toml::table& t, ValueType vt)
	    : m_threshold_start(parse::number(t["threshold_start"], 0.5F)),
	      m_threshold_release(parse::number(t["threshold_release"], 0.5F)),
	      m_value(parse::value(t["value"], vt)),
	      m_send_start(parse::boolean(t["send_start"], false)),
	      m_send_release(parse::boolean(t["send_release"], false)),
	      m_countdown(parse::number(t["countdown"], 0.0F)) { }

	auto evaluate(const InputSample& sample, const EvalContext& ctx) -> Result override {
		Result r;
		const f32 level = _detail::levelOf(sample);

		const bool was_holding = m_holding;
		if (!m_holding && level >= m_threshold_start) {
			m_holding = true;
			m_elapsed = 0.0F;
			m_started = false;
		} else if (m_holding && level < m_threshold_release) {
			m_holding = false;
		}

		if (m_holding) {
			if (!m_started) {
				if (!was_holding && m_countdown <= 0.0F) {
					m_started = true;
				} else {
					m_elapsed += ctx.delta;
					if (m_elapsed >= m_countdown) {
						m_started = true;
					}
				}

				if (m_started) {
					if (m_send_start) {
						r.emit(ActionEvent::start);
					}
				} else {
					r.emit(ActionEvent::countdown);
				}
			}

			if (m_started) {
				r.active = true;
				r.value = m_value;
				r.emit(ActionEvent::hold);
			}
		} else if (was_holding) {
			if (!m_started) {
				r.emit(ActionEvent::cancelled);
			} else if (m_send_release) {
				r.emit(ActionEvent::release);
			}
			m_started = false;
		}

		return r;
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "hold";
	}

private:
	f32 m_threshold_start = 0.5F;      ///< Level that presses it
	f32 m_threshold_release = 0.5F;    ///< Falling below this level lets go
	Value m_value {true};              ///< Value while active
	bool m_send_start = false;         ///< Also raises `start`
	bool m_send_release = false;       ///< Also raises `release`
	f32 m_countdown = 0.0F;            ///< Seconds to hold before it starts
	bool m_holding = false;            ///< Pressed, counting down or not
	bool m_started = false;            ///< The countdown is over
	f32 m_elapsed = 0.0F;              ///< Seconds waited
};

/**
 * @brief `pulse`: fires once when pressed and then again every `rate` seconds while held
 *
 * It's active only on the frames it pulses, with a `hold` event on each. At most one pulse a frame.
 *
 * @ingroup api_ext_input
 */
class PulseTrigger : public ITrigger {
public:
	/**
	 * @brief Reads the options of `hold` plus `rate` (1.0), the seconds between pulses
	 * @param t   The trigger's table
	 * @param vt  The action's type
	 */
	PulseTrigger(const toml::table& t, ValueType vt)
	    : m_threshold_start(parse::number(t["threshold_start"], 0.5F)),
	      m_threshold_release(parse::number(t["threshold_release"], 0.5F)),
	      m_value(parse::value(t["value"], vt)),
	      m_rate(std::max(parse::number(t["rate"], 1.0F), 0.0001F)),
	      m_send_start(parse::boolean(t["send_start"], false)),
	      m_send_release(parse::boolean(t["send_release"], false)),
	      m_countdown(parse::number(t["countdown"], 0.0F)) { }

	auto evaluate(const InputSample& sample, const EvalContext& ctx) -> Result override {
		Result r;
		const f32 level = _detail::levelOf(sample);

		const bool was_holding = m_holding;
		if (!m_holding && level >= m_threshold_start) {
			m_holding = true;
			m_elapsed = 0.0F;
			m_pulse_acc = 0.0F;
			m_started = false;
		} else if (m_holding && level < m_threshold_release) {
			m_holding = false;
		}

		if (m_holding) {
			if (!m_started) {
				if (!was_holding && m_countdown <= 0.0F) {
					m_started = true;
				} else {
					m_elapsed += ctx.delta;
					if (m_elapsed >= m_countdown) {
						m_started = true;
					}
				}

				if (m_started) {
					m_pulse_acc = 0.0F;
					r.active = true;
					r.value = m_value;
					if (m_send_start) {
						r.emit(ActionEvent::start);
					}
					r.emit(ActionEvent::hold);
				} else {
					r.emit(ActionEvent::countdown);
				}
			} else {
				m_pulse_acc += ctx.delta;
				if (m_pulse_acc >= m_rate) {
					m_pulse_acc -= m_rate;
					r.active = true;
					r.value = m_value;
					r.emit(ActionEvent::hold);
				}
			}
		} else if (was_holding) {
			if (!m_started) {
				r.emit(ActionEvent::cancelled);
			} else if (m_send_release) {
				r.emit(ActionEvent::release);
			}
			m_started = false;
		}

		return r;
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "pulse";
	}

private:
	f32 m_threshold_start = 0.5F;      ///< Level that presses it
	f32 m_threshold_release = 0.5F;    ///< Falling below this level lets go
	Value m_value {true};              ///< Value on each pulse
	f32 m_rate = 1.0F;                 ///< Seconds between pulses, not pulses per second
	bool m_send_start = false;         ///< Also raises `start`
	bool m_send_release = false;       ///< Also raises `release`
	f32 m_countdown = 0.0F;            ///< Seconds to hold before the first pulse
	bool m_holding = false;            ///< Pressed, counting down or not
	bool m_started = false;            ///< The countdown is over
	f32 m_elapsed = 0.0F;              ///< Seconds waited
	f32 m_pulse_acc = 0.0F;            ///< Seconds since the last pulse
};

/**
 * @brief `axis1d`: passes one number through, for triggers, single stick axes and the wheel
 *
 * Raises `hold` every frame it's past the minimum, and once more when it falls back. It reads the sample's
 * number, so a whole stick gives 0: use `axis2d` for that.
 *
 * @ingroup api_ext_input
 */
class Axis1DTrigger : public ITrigger {
public:
	/**
	 * @brief Reads `threshold` ([0.2, 1.0]), `normalize`, `axis` (0), `send_start` and `send_release` (false)
	 * @param t   The trigger's table
	 * @param vt  The action's type
	 */
	Axis1DTrigger(const toml::table& t, ValueType vt)
	    : m_value_type(vt),
	      m_threshold(parse::vec2(t["threshold"], glm::vec2 {0.2F, 1.0F})),
	      m_normalize(parse::boolean(t["normalize"], false)),
	      m_axis(static_cast<i32>(parse::number(t["axis"], 0.0F))),
	      m_send_start(parse::boolean(t["send_start"], false)),
	      m_send_release(parse::boolean(t["send_release"], false)) { }

	auto evaluate(const InputSample& sample, const EvalContext& /*ctx*/) -> Result override {
		Result r;
		const f32 out = _detail::applyAxisThreshold(sample.scalar, m_threshold, m_normalize);
		const bool active = std::abs(sample.scalar) >= m_threshold.x;

		if (active) {
			if (m_value_type == ValueType::axis_2d) {
				glm::vec2 v {0.0F};
				v[m_axis == 1 ? 1 : 0] = out;
				r.value = Value {v};
			} else {
				r.value = Value {out};
			}
			r.active = true;
			if (!m_was_active && m_send_start) {
				r.emit(ActionEvent::start);
			}
			r.emit(ActionEvent::hold);
		} else if (m_was_active) {
			if (m_send_release) {
				r.emit(ActionEvent::release);
			}
			r.emit(ActionEvent::hold);
		}

		m_was_active = active;
		return r;
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "axis1d";
	}

private:
	ValueType m_value_type = ValueType::axis_1d;    ///< The action's type
	glm::vec2 m_threshold {0.2F, 1.0F};             ///< Minimum and maximum
	bool m_normalize = false;                       ///< Stretches the range to 0 to 1
	i32 m_axis = 0;                                 ///< Component to fill in a 2D action, 1 is y
	bool m_send_start = false;                      ///< Also raises `start`
	bool m_send_release = false;                    ///< Also raises `release`
	bool m_was_active = false;                      ///< Active last frame
};

/**
 * @brief `axis2d`: passes a vector through, for sticks and the touchpad
 *
 * Raises `hold` every frame either axis is past its minimum, and once more when both fall back.
 *
 * @ingroup api_ext_input
 */
class Axis2DTrigger : public ITrigger {
public:
	/**
	 * @brief Reads `threshold_x` and `threshold_y` ([0.2, 1.0]), `normalize`, `send_start` and `send_release` (false)
	 * @param t  The trigger's table
	 */
	Axis2DTrigger(const toml::table& t, ValueType /*vt*/)
	    : m_threshold_x(parse::vec2(t["threshold_x"], glm::vec2 {0.2F, 1.0F})),
	      m_threshold_y(parse::vec2(t["threshold_y"], glm::vec2 {0.2F, 1.0F})),
	      m_normalize(parse::boolean(t["normalize"], false)),
	      m_send_start(parse::boolean(t["send_start"], false)),
	      m_send_release(parse::boolean(t["send_release"], false)) { }

	auto evaluate(const InputSample& sample, const EvalContext& /*ctx*/) -> Result override {
		Result r;
		const glm::vec2 out {
		  _detail::applyAxisThreshold(sample.vector.x, m_threshold_x, m_normalize),
		  _detail::applyAxisThreshold(sample.vector.y, m_threshold_y, m_normalize),
		};
		const bool active = out.x != 0.0F || out.y != 0.0F;

		if (active) {
			r.active = true;
			r.value = Value {out};
			if (!m_was_active && m_send_start) {
				r.emit(ActionEvent::start);
			}
			r.emit(ActionEvent::hold);
		} else if (m_was_active) {
			if (m_send_release) {
				r.emit(ActionEvent::release);
			}
			r.emit(ActionEvent::hold);
		}

		m_was_active = active;
		return r;
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "axis2d";
	}

private:
	glm::vec2 m_threshold_x {0.2F, 1.0F};    ///< Minimum and maximum of x
	glm::vec2 m_threshold_y {0.2F, 1.0F};    ///< Minimum and maximum of y
	bool m_normalize = false;                ///< Stretches each range to 0 to 1
	bool m_send_start = false;               ///< Also raises `start`
	bool m_send_release = false;             ///< Also raises `release`
	bool m_was_active = false;               ///< Active last frame
};

/**
 * @brief `cursor`: reports the mouse position, or how much it moved
 *
 * Active only on frames where the reported value changes, with a `hold` event. While the mouse is still
 * the action reads 0, so keep the last value you got instead of polling.
 *
 * @ingroup api_ext_input
 */
class CursorTrigger : public ITrigger {
	// TODO: Camera and world space fall back to NDC until renderer camera access is wired

public:
	/**
	 * @brief Reads `space` (1) and `delta` (false)
	 * @param t  The trigger's table
	 */
	CursorTrigger(const toml::table& t, ValueType /*vt*/)
	    : m_space(static_cast<i32>(parse::number(t["space"], 1.0F))),
	      m_delta(parse::boolean(t["delta"], false)) { }

	auto evaluate(const InputSample& sample, const EvalContext& ctx) -> Result override {
		Result r;
		const glm::vec2 screen = sample.vector;

		glm::vec2 measured = screen;
		if (m_delta) {
			measured = m_has_last ? (screen - m_last) : glm::vec2 {0.0F};
			m_last = screen;
			m_has_last = true;
		}

		glm::vec2 out;
		if (m_space == 0) {
			out = measured;    // screen space: raw pixels
		} else {
			// TODO: implement camera (2) and world (3) space projection once camera access is wired
			out = m_delta ? _detail::deltaToNDC(measured, ctx) : _detail::toNDC(measured, ctx);
		}

		if (!m_has_reported || out != m_reported) {
			m_reported = out;
			m_has_reported = true;
			r.active = true;
			r.value = Value {out};
			r.emit(ActionEvent::hold);
		}
		return r;
	}

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return "cursor";
	}

private:
	i32 m_space = 1;                ///< 0 is window pixels, anything else -1 to 1 with y up
	bool m_delta = false;           ///< Reports movement instead of position
	glm::vec2 m_last {0.0F};        ///< Position last frame, only kept for `delta`
	bool m_has_last = false;        ///< Whether m_last is set
	glm::vec2 m_reported {0.0F};    ///< Last value given
	bool m_has_reported = false;    ///< Whether m_reported is set
};

}
