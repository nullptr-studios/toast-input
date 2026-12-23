/**
 * @file input.hpp
 * @author nullptr Studios
 * @date 28 Nov 2026
 * @brief The input extension's main functions: read an action, the mouse or the last device from anywhere
 *
 * Lua has the same ones in the `input` table.
 *
 * @code{.cpp}
 * if (input::isPressed("Sprint")) {
 *     speed *= 2.0F;
 * }
 * const glm::vec2 move = input::vec2("Move");
 * @endcode
 *
 * The values change once a frame, before the nodes tick. An action that doesn't exist reads as released,
 * without a warning.
 *
 * @ingroup api_ext_input
 */

#pragma once

#include <glm/glm.hpp>
#include <string>
#include <string_view>
#include <toast/types.hpp>
#include <toast/uid.hpp>

namespace input {

/**
 * @brief Tells whether an action has a value right now
 *
 * Follows the trigger: with `start` it's true for a single frame, with `hold` for as long as the input is
 * held. On a 2D action it only looks at x, use vec2() there.
 *
 * @param action  The action's `name`
 * @return False if there's no such action
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto isPressed(std::string_view action) -> bool;

/**
 * @brief Returns an action's value as one number
 * @param action  The action's `name`
 * @return The number, x of a 2D action, 0 if there's no such action
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto value(std::string_view action) -> f32;

/**
 * @brief Returns the value of a 2D action
 * @param action  The action's `name`
 * @return The vector, 0 if the action isn't 2D or doesn't exist
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto vec2(std::string_view action) -> glm::vec2;

/**
 * @brief Tells whether an action has a value right now
 * @param action  UID of its `.taction`, which survives a rename
 * @return False if there's no such action
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto isPressed(toast::UID action) -> bool;

/**
 * @brief Returns an action's value as one number
 * @param action  UID of its `.taction`, which survives a rename
 * @return The number, x of a 2D action, 0 if there's no such action
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto value(toast::UID action) -> f32;

/**
 * @brief Returns the value of a 2D action
 * @param action  UID of its `.taction`, which survives a rename
 * @return The vector, 0 if the action isn't 2D or doesn't exist
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto vec2(toast::UID action) -> glm::vec2;

/**
 * @brief Returns the device the player used last, to pick button prompts
 *
 * LastInputType tells you when it changes.
 *
 * @return Device prefix like `keyboard`, empty until something is used
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto lastDevice() -> std::string;

/**
 * @brief Returns a more specific name for the last device
 *
 * The built-in ones are `keyboard`, `mouse`, `controller`, `controller, xbox`, `controller, playstation`
 * and `controller, nintendo`. An extension's device picks its own.
 *
 * @return The name, empty until something is used
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto lastDeviceName() -> std::string;

/**
 * @brief Returns where the cursor is
 * @return Window pixels, y grows downward
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto mousePosition() -> glm::vec2;

/**
 * @brief Returns how far the mouse moved in the last frame, scaled by the sensitivity setting
 *
 * Works while the mouse is locked. Don't multiply it by the delta time, it's already the movement of one
 * frame.
 *
 * @return Pixels, y grows downward
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto mouseDelta() -> glm::vec2;

/**
 * @brief Returns the gamepad behind `controller/` keycodes
 * @return SDL joystick id, 0 without a gamepad
 *
 * @ingroup api_ext_input
 */
[[nodiscard]]
INPUT_API auto activeGamepad() -> u32;

/**
 * @brief Says where the game is drawn in the window, for the `cursor` trigger
 *
 * Only needed when the game doesn't fill the window. A window resize sets it back to the whole window.
 *
 * @param position  Top-left corner in window pixels
 * @param size      Size in pixels
 *
 * @ingroup api_ext_input
 */
INPUT_API void setViewport(glm::vec2 position, glm::vec2 size);

/**
 * @brief Builds every action again from its asset
 *
 * You rarely need it: it happens by itself when a `.taction` changes or a device is added. Values,
 * countdowns and smoothing start over.
 *
 * @mainthread
 *
 * @ingroup api_ext_input
 */
INPUT_API void reloadActions();

}
