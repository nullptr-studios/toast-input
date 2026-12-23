/**
 * @file input_events.hpp
 * @author Xein
 * @date 21 Jun 2026
 * @brief Events the input extension sends, and the ones it listens to
 * @ingroup api_ext_input
 */

#pragma once

#include <input/action.hpp>
#include <input/haptics.hpp>
#include <string>
#include <toast/events/event.hpp>
#include <toast/uid.hpp>
#include <utility>

namespace input {

/**
 * @brief Sent for everything that happens to an action
 *
 * One per event, so an action with a `hold` trigger sends one every frame. A PlayerController turns these
 * into calls on its parent, subscribe yourself when you want them without a node. They're sent after the
 * poll and arrive at the start of the next frame.
 *
 * Lua can receive it but not send it.
 *
 * @ingroup api_ext_input
 */
struct InputEvent : event::Event<InputEvent> {
	/**
	 * @brief Makes the event
	 * @param action_id  UID of the action's asset
	 * @param action     The action
	 * @param type       What happened
	 */
	InputEvent(toast::UID action_id, Action& action, ActionEvent type) : action_id(action_id), action(action), type(type) { }

	toast::UID action_id;    ///< UID of the action's asset
	Action& action;          ///< The action, only valid inside the callback
	ActionEvent type;        ///< What happened to it
};

/**
 * @brief Sent when the player switches to another device, the moment to change button prompts
 * @ingroup api_ext_input
 */
struct LastInputType : event::Event<LastInputType> {
	/**
	 * @brief Makes the event
	 * @param device  Device prefix
	 * @param name    More specific name
	 */
	LastInputType(std::string device, std::string name) : device(std::move(device)), name(std::move(name)) { }

	std::string device;    ///< What input::lastDevice() returns now
	std::string name;      ///< What input::lastDeviceName() returns now
};

/**
 * @brief Sent when a gamepad is connected or disconnected, ignored pads included
 *
 * The pads that were already connected send one on the first poll.
 *
 * @ingroup api_ext_input
 */
struct GamepadChanged : event::Event<GamepadChanged> {
	/**
	 * @brief Makes the event
	 * @param connected    True when it was connected
	 * @param name         Name SDL gives it
	 * @param vendor       USB vendor id
	 * @param product      USB product id
	 * @param playstation  Whether it's a PlayStation pad
	 */
	GamepadChanged(bool connected, std::string name, i32 vendor, i32 product, bool playstation)
	    : connected(connected),
	      name(std::move(name)),
	      vendor(vendor),
	      product(product),
	      playstation(playstation) { }

	bool connected;      ///< True when it was connected, false when it left
	std::string name;    ///< Name SDL gives it
	i32 vendor;          ///< USB vendor id
	i32 product;         ///< USB product id
	bool playstation;    ///< A PS3, PS4 or PS5 pad
};

/**
 * @brief Send it to change the layout of a PlayerController
 * @ingroup api_ext_input
 */
struct SetInputLayout : event::Event<SetInputLayout> {
	/**
	 * @brief Makes the event
	 * @param target  Name or UID of the controller's parent
	 * @param layout  Name of the layout
	 */
	SetInputLayout(std::string target, std::string layout) : target(std::move(target)), layout(std::move(layout)) { }

	std::string target;    ///< Name or UID of the controller's parent node, every match reacts
	std::string layout;    ///< The layout's `name`, not its file name
};

/**
 * @brief Send it to change the layer of a PlayerController
 * @ingroup api_ext_input
 */
struct SetInputLayer : event::Event<SetInputLayer> {
	/**
	 * @brief Makes the event
	 * @param target  Name or UID of the controller's parent
	 * @param layer   Name of the layer
	 */
	SetInputLayer(std::string target, std::string layer) : target(std::move(target)), layer(std::move(layer)) { }

	std::string target;    ///< Name or UID of the controller's parent node, every match reacts
	std::string layer;     ///< One of the layout's layers
};

/**
 * @brief Send it to build every action again, like input::reloadActions()
 * @ingroup api_ext_input
 */
struct ReloadInputActions : event::Event<ReloadInputActions> { };

/**
 * @brief Send it to play an effect on a PlayerController's device
 * @ingroup api_ext_input
 */
struct PlayHaptic : event::Event<PlayHaptic> {
	/**
	 * @brief Makes the event
	 * @param target  Name or UID of the controller's parent
	 * @param haptic  Effect to play
	 */
	PlayHaptic(std::string target, assets::Handle<Haptic> haptic) : target(std::move(target)), haptic(std::move(haptic)) { }

	std::string target;               ///< Name or UID of the controller's parent node, every match reacts
	assets::Handle<Haptic> haptic;    ///< Effect to play
};

/**
 * @brief Send it to play an effect without a PlayerController, like input::playHaptic() from any thread
 *
 * From Lua the target is two fields, `backend` and `device`.
 *
 * @ingroup api_ext_input
 */
struct PlayHapticDirect : event::Event<PlayHapticDirect> {
	/**
	 * @brief Makes the event
	 * @param target  Where to play it
	 * @param haptic  Effect to play
	 */
	PlayHapticDirect(HapticTarget target, assets::Handle<Haptic> haptic) : target(std::move(target)), haptic(std::move(haptic)) { }

	/**
	 * @brief Makes the event from the fields Lua sends
	 * @param backend  Backend name, empty for the last used device's
	 * @param device   Device id, 0 for the backend's active one
	 * @param haptic   Effect to play
	 */
	PlayHapticDirect(std::string backend, i32 device, assets::Handle<Haptic> haptic)
	    : target(HapticTarget {.backend = std::move(backend), .device = device}),
	      haptic(std::move(haptic)) { }

	HapticTarget target;              ///< Where to play it
	assets::Handle<Haptic> haptic;    ///< Effect to play
};

/**
 * @brief Send it to scale every effect, like input::setHapticsMultiplier()
 * @ingroup api_ext_input
 */
struct SetHapticsMultiplier : event::Event<SetHapticsMultiplier> {
	/**
	 * @brief Makes the event
	 * @param multiplier  1 is normal
	 */
	explicit SetHapticsMultiplier(f32 multiplier) : multiplier(multiplier) { }

	f32 multiplier;    ///< 1 is normal, negative values count as 0
};

}
