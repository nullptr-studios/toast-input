/**
 * @file action.hpp
 * @author Xein
 * @date 7 May 2025
 * @brief An action at run time: its binds, its value and its timers
 * @ingroup api_ext_input
 */

#pragma once

#include <functional>
#include <input/assets/action_asset.hpp>
#include <input/bind.hpp>
#include <input/value.hpp>
#include <memory>
#include <string>
#include <string_view>
#include <toast/assets/core_types.hpp>
#include <toast/uid.hpp>
#include <vector>

namespace input {

class IModifier;

/**
 * @brief Something the player can do, built from an ActionAsset and evaluated every frame
 *
 * This is what InputEvent, a PlayerController's parent and Lua receive. The input system owns them: treat
 * a reference as valid only inside the callback that gave it to you, since reloading the actions replaces
 * them.
 *
 * @code{.cpp}
 * void Player::move(const input::Action& action) {
 *     m_wish_direction = action.value().as<glm::vec2>();
 * }
 * @endcode
 *
 * @see @ref manual_ext_input
 *
 * @ingroup api_ext_input
 */
class INPUT_API Action {
public:
	/// Makes an empty action, fromAsset() makes the useful ones
	Action();
	/// Copies the action, its binds share their triggers with the original
	Action(const Action&);
	/**
	 * @brief Copies the action, its binds share their triggers with the original
	 * @return This action
	 */
	auto operator=(const Action&) -> Action&;
	/// Moves the action
	Action(Action&&) noexcept;
	/**
	 * @brief Moves the action
	 * @return This action
	 */
	auto operator=(Action&&) noexcept -> Action&;
	/// Destroys its binds and modifiers
	~Action();

	/// Function that reads a keycode for this frame, tests pass their own
	using Sampler = std::function<InputSample(const KeyCode&)>;

	/**
	 * @brief Builds an action from its asset
	 *
	 * Keycodes are resolved here, so a device added later needs the actions built again. The input system does
	 * that on its own.
	 *
	 * @param handle  A loaded action asset
	 * @return The action, or null if the handle has no asset
	 */
	static auto fromAsset(assets::Handle<ActionAsset> handle) -> std::unique_ptr<Action>;

	/**
	 * @brief Reads every bind and works out this frame's value and events
	 *
	 * Active binds are averaged or the strongest one wins, by the asset's `accumulation`. The action's own
	 * modifiers run last, and they run every frame, active or not.
	 *
	 * A 1D or 2D action that stops being active raises one last `hold` with a value of 0, so a listener that
	 * only stores the value doesn't get stuck.
	 *
	 * @param sampler  Reads a keycode
	 * @param ctx      Shared state of the frame
	 * @return Events of every bind, each kind at most once
	 * @mainthread
	 */
	auto evaluate(const Sampler& sampler, const EvalContext& ctx) -> SignalList;

	/**
	 * @brief Returns the UID of the `.taction` it came from
	 * @return The asset's UID
	 */
	[[nodiscard]]
	auto uid() const noexcept -> toast::UID;

	/**
	 * @brief Returns the asset's `name`, which is what input::isPressed() takes
	 * @return The name, not checked to be unique
	 */
	[[nodiscard]]
	auto name() const noexcept -> std::string_view;

	/**
	 * @brief Returns the function a PlayerController calls on its parent
	 * @return The asset's `function_name`
	 */
	[[nodiscard]]
	auto functionName() const noexcept -> std::string_view;

	/**
	 * @brief Returns the type of its value
	 * @return Fixed by the asset's `type`
	 */
	[[nodiscard]]
	auto valueType() const noexcept -> ValueType;

	/**
	 * @brief Returns this frame's value
	 * @return The value, 0 while nothing is active (before the action's own modifiers), overwritten by the next poll
	 */
	[[nodiscard]]
	auto value() const noexcept -> const Value&;

	/**
	 * @brief Returns the shift, control and alt keys held this frame
	 * @return The keys, held or not the action uses them
	 */
	[[nodiscard]]
	auto modifiers() const noexcept -> ModifierKey;

	/**
	 * @brief Returns the device behind the current value
	 * @return Device prefix like `controller`, empty while the action isn't active
	 */
	[[nodiscard]]
	auto device() const noexcept -> std::string_view;

	/**
	 * @brief Returns how long the action has been active
	 * @return Real seconds, 0 while it isn't active
	 */
	[[nodiscard]]
	auto timeSinceStart() const noexcept -> f32;

	/**
	 * @brief Returns how long a countdown has been running
	 * @return Real seconds since the last `tries`, keeps its last reading afterwards
	 */
	[[nodiscard]]
	auto timeSinceTry() const noexcept -> f32;

	/**
	 * @brief Meant to return the seconds left in a countdown
	 *
	 * Nothing writes it yet, so it's always 0.
	 *
	 * @return 0
	 */
	[[nodiscard]]
	auto remainingCountdown() const noexcept -> f32;

	/**
	 * @brief Returns the binds, to show them in a controls menu
	 * @return Binds in file order, owned by the action
	 */
	[[nodiscard]]
	auto binds() const noexcept -> const std::vector<Bind>& {
		return m_binds;
	}

private:
	/**
	 * @brief Moves the timers forward and remembers this frame's state
	 * @param fired   Events raised this frame
	 * @param active  Whether any bind is active
	 * @param delta   Real seconds since the last poll
	 */
	void updateTiming(const SignalList& fired, bool active, f32 delta);

	assets::Handle<ActionAsset> m_handle;                           ///< Keeps the asset loaded
	toast::UID m_uid;                                               ///< The asset's UID
	std::string m_name;                                             ///< Asset's `name`
	std::string m_function_name;                                    ///< Asset's `function_name`
	ValueType m_value_type = ValueType::axis_0d;                    ///< Asset's `type`
	AccumulationType m_accumulation = AccumulationType::highest;    ///< How active binds combine

	std::vector<Bind> m_binds;                                      ///< In file order
	std::vector<std::shared_ptr<IModifier>> m_modifiers;            ///< The action's own, after the binds

	Value m_value;                                                  ///< This frame's value
	f32 m_time_since_start = 0.0F;                                  ///< Seconds active
	f32 m_time_since_try = 0.0F;                                    ///< Seconds since `tries`
	f32 m_remaining_countdown = 0.0F;                               ///< Never written
	ModifierKey m_modifier_keys = ModifierKey::none;                ///< Keys held this frame
	std::string m_device;                                           ///< Device that gave the value
	bool m_was_active = false;                                      ///< Active last frame
	bool m_was_trying = false;                                      ///< A countdown is running
};

}
