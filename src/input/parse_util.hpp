/**
 * @file parse_util.hpp
 * @author Xein
 * @date 21 Jun 2026
 * @brief Readers for the TOML values of triggers and modifiers, each with a fallback
 * @ingroup api_ext_input
 */

#pragma once

#include <glm/glm.hpp>
#include <input/value.hpp>
#include <toml++/toml.hpp>

/// Readers that fall back instead of failing, so a typo in an asset gives the default
namespace input::parse {

/**
 * @brief Reads a pair of numbers
 * @param node      An array of numbers, or one number for both
 * @param fallback  Used for whatever is missing
 * @return The pair
 */
inline auto vec2(const toml::node_view<const toml::node>& node, glm::vec2 fallback) -> glm::vec2 {
	if (const auto* arr = node.as_array()) {
		glm::vec2 out = fallback;
		if (not arr->empty()) {
			out.x = static_cast<f32>((*arr)[0].value_or(static_cast<f64>(fallback.x)));
		}
		if (arr->size() >= 2) {
			out.y = static_cast<f32>((*arr)[1].value_or(static_cast<f64>(fallback.y)));
		}
		return out;
	}
	if (auto scalar = node.value<f64>()) {
		return glm::vec2 {static_cast<f32>(*scalar)};
	}
	return fallback;
}

/**
 * @brief Reads a number, whole or not
 * @param node      Value to read
 * @param fallback  Used when it's missing or isn't a number
 * @return The number
 */
inline auto number(const toml::node_view<const toml::node>& node, f32 fallback) -> f32 {
	return static_cast<f32>(node.value_or(static_cast<f64>(fallback)));
}

/**
 * @brief Reads a boolean
 *
 * A whole number counts too (0 is false), but a float like `1.0` doesn't and gives the fallback.
 *
 * @param node      Value to read
 * @param fallback  Used when it's missing or can't be a boolean
 * @return The boolean
 */
inline auto boolean(const toml::node_view<const toml::node>& node, bool fallback) -> bool {
	return node.value_or(fallback);
}

/**
 * @brief Reads a trigger's `value` as the action's type
 * @param node  Value to read
 * @param vt    The action's type
 * @return What was read, or true, 1.0 or (1, 0) when it's missing
 */
inline auto value(const toml::node_view<const toml::node>& node, ValueType vt) -> Value {
	switch (vt) {
		case ValueType::axis_0d: return Value {boolean(node, true), ValueType::axis_0d};
		case ValueType::axis_1d: return Value {number(node, 1.0F), ValueType::axis_1d};
		case ValueType::axis_2d: return Value {vec2(node, glm::vec2 {1.0F, 0.0F}), ValueType::axis_2d};
	}
	return Value {};
}

}
