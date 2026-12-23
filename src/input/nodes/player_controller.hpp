/**
 * @file player_controller.hpp
 * @author Xein
 * @date 21 Jun 2026
 * @brief The node that turns input actions into function calls on its parent
 * @ingroup api_ext_input
 */

#pragma once

#include "icontroller.hpp"

#include <input/assets/haptic.hpp>
#include <input/assets/input_layout.hpp>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace input {

struct InputEvent;

/**
 * @brief Child node that calls its parent's functions when the player does something
 *
 * Put it under the node it should drive and give it an InputLayout. Every event of an action in the
 * current layout and layer calls the function named by the action's `function_name`, in C++ or in a
 * script. A C++ function can take nothing, `(const Action&)`, or `(const Action&, input::ActionEvent)`; a
 * Lua one always gets both.
 *
 * Input only arrives while the game plays, never in an edit viewport.
 *
 * Every PlayerController reads the same devices. `controller_backend` and `controller_id` only choose
 * where its haptics play, they don't give each player a pad of their own.
 *
 * @see @ref manual_ext_input
 *
 * @ingroup api_ext_input
 */
class [[ToastNode]] PlayerController : public IController {
public:
	/**
	 * @brief Switches to another layout
	 *
	 * Keeps the layer. A name that matches no layout in `layouts` leaves the controller without actions, and
	 * there's no warning.
	 *
	 * @param layout  The layout's `name`, not its file name
	 */
	[[Reflect]]
	void setLayout(std::string_view layout);

	/**
	 * @brief Switches to another layer of the same layout, for menus or vehicles
	 * @param layer  Name of the layer, `default` for the one every layout has
	 */
	[[Reflect]]
	void setLayer(std::string_view layer);

	/**
	 * @brief Plays an effect on this controller's device
	 * @param haptic  Effect to play
	 */
	[[Reflect]]
	void playHaptic(assets::Handle<Haptic> haptic) const;

	/**
	 * @brief Locks the mouse in the window and hides it, or lets it go
	 *
	 * There's one mouse, so this is shared by every controller. A controller that ends lets go of a lock it
	 * asked for.
	 *
	 * @param locked  True to lock, ignored when the game isn't playing
	 */
	[[Reflect]]
	void setMouseLocked(bool locked);

	/**
	 * @brief Tells whether a controller has the mouse locked
	 * @return The state last asked for by any of them
	 */
	// NOLINTNEXTLINE(modernize-use-nodiscard) refgen would copy [[nodiscard]] into the reflected metadata
	[[Reflect]]
	auto isMouseLocked() const -> bool;

	/// Layout in use, change it with setLayout()
	[[Reflect, ReadOnly]]
	std::string active_layout;

	/// Layer in use, change it with setLayer()
	[[Reflect, ReadOnly]]
	std::string active_layer;

	/// Layout to start with, by its `name`
	[[Reflect]]
	std::string default_layout;

	/// Layer to start with, `default` when empty
	[[Reflect]]
	std::string default_layer;

	/// Layouts it can switch between
	[[Reflect]]
	std::vector<assets::Handle<InputLayout>> layouts;

	/// Not used yet
	[[Reflect]]
	bool use_settings = false;

	/// Not used yet
	[[Reflect]]
	std::string settings_name;

	/// Haptic backend for playHaptic(), empty for the last used device
	[[Reflect]]
	std::string controller_backend;

	/// Device id for playHaptic(), 0 for the backend's active one
	[[Reflect]]
	u32 controller_id = 0;

private:
	/// Warns in the Inspector about a missing parent or layout
	void updateInspectorMessages() override;
	/// Applies the defaults and starts listening
	void init();
	/// Lets go of the mouse if this controller locked it
	void end();

	/// Works out which actions the current layout and layer let through
	void rebuildEnabledActions();

	/**
	 * @brief Calls the parent's function for an event, logging a warning if it can't
	 * @param event  What happened
	 */
	void dispatchToParent(const InputEvent& event);

	/**
	 * @brief Tells whether an event is meant for this controller
	 * @param target  Name or UID from the event
	 * @return True if it's the parent's
	 */
	[[nodiscard]]
	auto matchesTarget(std::string_view target) const -> bool;

	std::unordered_set<u64> m_enabled_actions;    ///< UIDs of the actions let through
	toast::Box<toast::Node> m_parent;             ///< Node to call, kept since init()
	bool m_holds_mouse_lock = false;              ///< This controller asked for the lock
};

}
