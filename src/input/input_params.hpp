/**
 * @file input_params.hpp
 * @author Xein
 * @date 24 Nov 2026
 * @brief The player settings of the input extension
 * @ingroup api_ext_input
 */

#pragma once

#include <toast/settings/group.hpp>
#include <toast/types.hpp>

namespace input {

/**
 * @brief The `input` settings group, on the player's settings page
 *
 * Read them from anywhere by key, like `input.mouse.sensitivity`. Changes apply on the next frame.
 *
 * @see @ref manual_settings
 *
 * @ingroup api_ext_input
 */
struct InputParams : toast::params::Group<"input"> {
	using Kind = toast::params::Kind;    ///< Where a setting is shown

	/// `mouse.sensitivity`: scales input::mouseDelta(), but not the `mouse/cursor` keycode
	f32 mouse_sensitivity = param(
	    &mouse_sensitivity, "mouse.sensitivity", 1.0F,
	    {.name = "Sensitivity", .min = 0.05F, .max = 10.0F, .description = "Scales mouse movement"}
	);
	/// `mouse.scroll_speed`: scales both wheel keycodes
	f32 mouse_scroll_speed = param(
	    &mouse_scroll_speed, "mouse.scroll_speed", 1.0F,
	    {.name = "Scroll speed", .min = 0.1F, .max = 10.0F, .description = "Scales the wheel"}
	);
	/// `gamepad.activity_threshold`: how far an axis moves before the pad becomes the last device
	f32 gamepad_activity_threshold = param(
	    &gamepad_activity_threshold, "gamepad.activity_threshold", 0.5F,
	    {.name = "Wake threshold", .min = 0.05F, .max = 1.0F, .description = "Stick push that switches prompts to the gamepad"}
	);
	/// `haptics.enabled`: off makes every effect play at strength 0
	bool haptics_enabled =
	    param(&haptics_enabled, "haptics.enabled", true, {.name = "Rumble", .description = "Controller vibration"});
	/// `haptics.strength`: scales every effect
	f32 haptics_strength = param(
	    &haptics_strength, "haptics.strength", 1.0F,
	    {.name = "Rumble strength", .min = 0.0F, .max = 2.0F, .description = "Scales every rumble"}
	);
	/// `haptics.slack`: how much longer than a frame each rumble lasts, raise it if effects stutter
	i32 haptics_slack = param(
	    &haptics_slack, "haptics.slack", 50,
	    {.name = "Rumble slack",
			 .min = 0,
			 .max = 500,
			 .unit = "ms",
			 .kind = Kind::advanced,
			 .description = "Extra time a rumble is kept on past each frame"}
	);
};

}
