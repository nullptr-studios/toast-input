/**
 * @file keycodes.hpp
 * @author Xein
 * @date 13 Dec 2025
 * @brief Keycode names like `keyboard/space` and what they resolve to
 * @ingroup api_ext_input
 */

#pragma once

#include <string>
#include <string_view>
#include <toast/types.hpp>

namespace input {

/**
 * @brief Keyboard modifiers, combined as bits
 *
 * Left and right keys aren't told apart. Super isn't tracked.
 *
 * @ingroup api_ext_input
 */
enum class ModifierKey : u8 {
	none = 0,           ///< No modifier
	shift = 0b001,      ///< Either shift
	control = 0b010,    ///< Either control
	alt = 0b100,        ///< Either alt
};

/**
 * @brief Combines two sets of modifiers
 * @param a  First set
 * @param b  Second set
 * @return Every modifier in either
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
constexpr auto operator|(ModifierKey a, ModifierKey b) -> ModifierKey {
	return static_cast<ModifierKey>(static_cast<u8>(a) | static_cast<u8>(b));
}

/**
 * @brief Keeps the modifiers two sets share
 * @param a  First set
 * @param b  Second set
 * @return Every modifier in both
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
constexpr auto operator&(ModifierKey a, ModifierKey b) -> ModifierKey {
	return static_cast<ModifierKey>(static_cast<u8>(a) & static_cast<u8>(b));
}

/**
 * @brief What kind of reading a keycode gives, which decides the triggers that suit it
 * @ingroup api_ext_input
 */
enum class InputKind : u8 {
	button,    ///< 0 or 1, for `start`, `release`, `hold` and `pulse`
	axis1d,    ///< One number, for `axis1d`
	axis2d,    ///< A vector, for `axis2d`
	scroll,    ///< Wheel movement this frame, one number, for `axis1d`
	cursor,    ///< Position in window pixels, for `cursor`
};

/**
 * @brief A parsed keycode, everything needed to sample it
 * @ingroup api_ext_input
 */
struct KeyCode {
	std::string device;                    ///< Prefix of the device it belongs to, `keyboard`
	InputKind kind = InputKind::button;    ///< What it reads
	i32 code = 0;                          ///< Number the device writes its sample under, only meaningful to that device
	bool valid = false;                    ///< False when the name wasn't recognized
};

/**
 * @brief Resolves a keycode name like `controller/left_stick`
 *
 * Names aren't case sensitive, and spaces and dashes count as underscores: `Keyboard/Left Shift` works. A
 * name that doesn't start with a known device is looked up as a keyboard key.
 *
 * Logs `Unrecognized keycode '...'` when nothing matches. Ask again after adding a device, a result
 * doesn't update itself.
 *
 * @param str  Name to resolve
 * @return The keycode, with `valid` false if it's unknown or the extension isn't running
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto parseKeycode(std::string_view str) -> KeyCode;

}
