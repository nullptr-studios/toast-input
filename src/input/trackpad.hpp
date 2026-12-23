/**
 * @file trackpad.hpp
 * @author Xein
 * @date 16 Sep 2026
 * @brief Precision touchpad gestures for the editor's viewport, Windows only
 *
 * The editor calls the `toast_trackpad_*` exports of trackpad.cpp by name, there's nothing here for a
 * game.
 *
 * @ingroup api_ext_input
 */

#pragma once

#include <toast/types.hpp>

/**
 * @brief What a gesture did since the last drain, laid out for the editor
 * @ingroup api_ext_input
 */
struct toast_trackpad_state {
	f32 pan_x;       ///< Two-finger pan, in pixels
	f32 pan_y;       ///< Two-finger pan, in pixels
	f32 zoom;        ///< Pinch, 125 is twice the size
	i32 inverted;    ///< 1 when Windows is set to scroll with "down motion scrolls down"
};

/// Windows touchpad support
namespace input::trackpad {

/**
 * @brief Destroys every tracker, before the library unloads
 * @ingroup api_ext_input
 */
void shutdown();

}
