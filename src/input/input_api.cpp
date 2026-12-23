/**
 * @file input_api.cpp
 *
 * @ingroup api_ext_input
 */

#include "haptics_system.hpp"
#include "input_system.hpp"

#include <input/haptics.hpp>
#include <input/input.hpp>
#include <toast/log.hpp>

namespace input {

namespace _detail {

/**
 * @brief Finds an action by name
 * @param name  The action's `name`
 * @return The action, or null, also while the extension isn't running
 */
auto findAction(std::string_view name) -> const Action* {
	const InputSystem* system = InputSystem::get();
	return system != nullptr ? system->findAction(name) : nullptr;
}

/**
 * @brief Finds an action by asset
 * @param uid  UID of its `.taction`
 * @return The action, or null, also while the extension isn't running
 */
auto findAction(toast::UID uid) -> const Action* {
	const InputSystem* system = InputSystem::get();
	return system != nullptr ? system->findAction(uid) : nullptr;
}

/**
 * @brief Reads an action as one number
 * @param action  The action, may be null
 * @return Its number, 0 for null
 */
auto valueOf(const Action* action) -> f32 {
	return action != nullptr ? action->value().as<f32>() : 0.0F;
}

/**
 * @brief Reads an action as a button
 * @param action  The action, may be null
 * @return Whether it's pressed, false for null
 */
auto pressedOf(const Action* action) -> bool {
	return action != nullptr && action->value().as<bool>();
}

/**
 * @brief Reads a 2D action
 * @param action  The action, may be null
 * @return Its vector, 0 for null or another type
 */
auto vec2Of(const Action* action) -> glm::vec2 {
	return action != nullptr && action->valueType() == ValueType::axis_2d ? action->value().as<glm::vec2>() : glm::vec2 {0.0F};
}

}

using namespace _detail;

auto isPressed(std::string_view action) -> bool {
	return pressedOf(findAction(action));
}

auto value(std::string_view action) -> f32 {
	return valueOf(findAction(action));
}

auto vec2(std::string_view action) -> glm::vec2 {
	return vec2Of(findAction(action));
}

auto isPressed(toast::UID action) -> bool {
	return pressedOf(findAction(action));
}

auto value(toast::UID action) -> f32 {
	return valueOf(findAction(action));
}

auto vec2(toast::UID action) -> glm::vec2 {
	return vec2Of(findAction(action));
}

auto lastDevice() -> std::string {
	const InputSystem* system = InputSystem::get();
	return system != nullptr ? system->lastDevice() : std::string {};
}

auto lastDeviceName() -> std::string {
	const InputSystem* system = InputSystem::get();
	return system != nullptr ? system->lastName() : std::string {};
}

auto mousePosition() -> glm::vec2 {
	const InputSystem* system = InputSystem::get();
	return system != nullptr ? system->mousePosition() : glm::vec2 {0.0F};
}

auto mouseDelta() -> glm::vec2 {
	const InputSystem* system = InputSystem::get();
	return system != nullptr ? system->mouseDelta() : glm::vec2 {0.0F};
}

auto activeGamepad() -> u32 {
	const InputSystem* system = InputSystem::get();
	return system != nullptr && system->gamepads() != nullptr ? system->gamepads()->activeId() : 0;
}

void setViewport(glm::vec2 position, glm::vec2 size) {
	if (InputSystem* system = InputSystem::get()) {
		system->setViewport(position, size);
	}
}

void reloadActions() {
	if (InputSystem* system = InputSystem::get()) {
		system->reloadActions();
	}
}

// haptics

namespace _detail {

/**
 * @brief Returns the haptics system for a call that needs it, logging an error if it isn't running
 * @return The system, or null
 */
auto haptics() -> HapticsSystem* {
	HapticsSystem* system = HapticsSystem::current();
	if (system == nullptr) {
		TOAST_ERROR("Haptics", "The input extension is not running, haptics are not available");
	}
	return system;
}

}

void addHapticMode(std::unique_ptr<IHapticMode> mode) {
	if (HapticsSystem* system = haptics()) {
		system->addMode(std::move(mode), toast::currentModule());
	}
}

void removeHapticMode(IHapticMode* mode) {
	if (HapticsSystem* system = HapticsSystem::current()) {
		system->removeMode(mode);
	}
}

void addHapticBackend(std::unique_ptr<IHapticBackend> backend) {
	if (HapticsSystem* system = haptics()) {
		system->addBackend(std::move(backend), toast::currentModule());
	}
}

void removeHapticBackend(IHapticBackend* backend) {
	if (HapticsSystem* system = HapticsSystem::current()) {
		system->removeBackend(backend);
	}
}

auto hapticModes() -> std::vector<std::string> {
	const HapticsSystem* system = HapticsSystem::current();
	return system != nullptr ? system->modes() : std::vector<std::string> {};
}

auto hapticBackends() -> std::vector<std::string> {
	const HapticsSystem* system = HapticsSystem::current();
	return system != nullptr ? system->backends() : std::vector<std::string> {};
}

void playHaptic(const assets::Handle<Haptic>& haptic, const HapticTarget& target) {
	if (HapticsSystem* system = haptics()) {
		system->play(haptic, target);
	}
}

void stopHaptics(const HapticTarget& target) {
	if (HapticsSystem* system = HapticsSystem::current()) {
		system->stop(target);
	}
}

void setHapticsMultiplier(f32 multiplier) {
	if (HapticsSystem* system = HapticsSystem::current()) {
		system->setMultiplier(multiplier);
	}
}

auto hapticsMultiplier() -> f32 {
	const HapticsSystem* system = HapticsSystem::current();
	return system != nullptr ? system->multiplier() : 1.0F;
}

}
