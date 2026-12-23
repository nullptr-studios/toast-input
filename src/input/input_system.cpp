/**
 * @file input_system.cpp
 *
 * @ingroup api_ext_input
 */

#include "input_system.hpp"

#include <input/input_events.hpp>
#include <toast/assets/assets.hpp>
#include <toast/log.hpp>
#include <toast/window/window_events.hpp>
#include <tracy/Tracy.hpp>

namespace input {

namespace _detail {

/// The live system, null while the extension isn't running
InputSystem* g_input_instance = nullptr;

}

using namespace _detail;

InputSystem::InputSystem(const InputParams& params) : m_params(params) {
	g_input_instance = this;

	m_listener.subscribe<event::WindowResize>([this](const event::WindowResize& e) {
		// TODO: The cursor NDC conversion needs the active viewport; track the full window by default
		if (e.width > 0 && e.height > 0) {
			setViewport(glm::vec2 {0.0F}, glm::vec2 {static_cast<f32>(e.width), static_cast<f32>(e.height)});
		}
		return false;
	});

	m_listener.subscribe<ReloadInputActions>([this](const ReloadInputActions&) {
		reloadActions();
		return false;
	});

	// a .taction added or removed while the project is open only shows up in the asset database. The
	// AssetManager re-reads it on this same event, and the order listeners run in isn't fixed, so the
	// actions are rebuilt on the next poll rather than here
	m_listener.subscribe<event::ReloadAssetsManifest>([this](const event::ReloadAssetsManifest&) {
		m_manifest_changed = true;
		return false;
	});

	// a changed .taction builds its action again
	m_listener.subscribe<event::AssetReloaded>([this](const event::AssetReloaded& e) {
		if (e.type == "input_action") {
			reloadActions();
		}
		return false;
	});

	TOAST_INFO("Input", "Input system created");
}

InputSystem::~InputSystem() {
	if (g_input_instance == this) {
		g_input_instance = nullptr;
	}
}

auto InputSystem::get() noexcept -> InputSystem* {
	return g_input_instance;
}

void InputSystem::addBuiltinDevices() {
	auto keyboard = std::make_unique<KeyboardProvider>(m_shared);
	auto mouse = std::make_unique<MouseProvider>(m_shared);
	auto gamepads = std::make_unique<GamepadProvider>();
	m_mouse = mouse.get();
	m_gamepads = gamepads.get();
	gamepads->start();

	m_devices.add(std::move(keyboard), toast::engine_module);
	m_devices.add(std::move(mouse), toast::engine_module);
	m_devices.add(std::move(gamepads), toast::engine_module);
}

void InputSystem::reloadActions() {
	ZoneScoped;
	m_project_open = true;
	m_devices_version = m_devices.version();
	for (auto& action : m_actions) {
		m_retired.push_back(std::move(action));
	}
	m_actions.clear();

	const auto uids = assets::listByType("input_action");
	for (toast::UID uid : uids) {
		auto handle = assets::load<ActionAsset>(uid);
		if (auto action = Action::fromAsset(handle)) {
			m_actions.push_back(std::move(action));
		} else {
			TOAST_WARN("Input", "Failed to build action from asset {}", uid);
		}
	}
	TOAST_INFO("Input", "Loaded {} of {} input action(s)", m_actions.size(), uids.size());
}

void InputSystem::clearActions() {
	m_project_open = false;
	for (auto& action : m_actions) {
		m_retired.push_back(std::move(action));
	}
	m_actions.clear();
}

void InputSystem::noteLastInput(const std::string& device, const std::string& name) {
	if (m_last_device == device && m_last_name == name) {
		return;
	}
	m_last_device = device;
	m_last_name = name;
	event::send<LastInputType>(m_last_device, m_last_name);
}

void InputSystem::poll() {
	ZoneScoped;
	// events naming old actions were dispatched before this poll
	m_retired.clear();

	const auto now = std::chrono::steady_clock::now();
	f32 delta = 0.0F;
	if (m_has_last_poll) {
		delta = std::chrono::duration<f32>(now - m_last_poll).count();
	}
	m_last_poll = now;
	m_has_last_poll = true;

	const bool manifest_changed = m_manifest_changed.exchange(false);
	if (m_project_open && (manifest_changed || m_devices.version() != m_devices_version)) {
		reloadActions();
	}

	if (m_mouse != nullptr) {
		m_mouse->setSettings(m_params.mouse_sensitivity, m_params.mouse_scroll_speed);
	}
	if (m_gamepads != nullptr) {
		m_gamepads->setActivityThreshold(m_params.gamepad_activity_threshold);
	}

	// copy since a provider may add a device while polling
	std::vector<DeviceRegistry::Entry*> entries;
	for (auto& entry : m_devices.entries()) {
		entries.push_back(entry.get());
	}
	for (DeviceRegistry::Entry* entry : entries) {
		entry->frame.clear();
		if (!entry->enabled) {
			continue;
		}
		entry->provider->poll(entry->frame);
		if (entry->frame.hadActivity()) {
			const std::string& name = entry->frame.activityName();
			noteLastInput(entry->prefix, name.empty() ? entry->prefix : name);
		}
	}

	EvalContext ctx;
	ctx.delta = delta;
	ctx.mods = m_shared.mods;
	ctx.viewport_pos = m_viewport_position;
	ctx.viewport_size = m_viewport_size;

	const Action::Sampler sampler = [this](const KeyCode& key) { return m_devices.sample(key); };

	for (auto& action : m_actions) {
		const SignalList signals = action->evaluate(sampler, ctx);
		for (ActionEvent event_type : signals) {
			event::send<InputEvent>(action->uid(), *action, event_type);
		}
	}
}

void InputSystem::setViewport(glm::vec2 position, glm::vec2 size) noexcept {
	m_viewport_position = position;
	m_viewport_size = size;
}

auto InputSystem::findAction(std::string_view name) const -> const Action* {
	for (const auto& action : m_actions) {
		if (action->name() == name) {
			return action.get();
		}
	}
	return nullptr;
}

auto InputSystem::findAction(toast::UID uid) const -> const Action* {
	for (const auto& action : m_actions) {
		if (action->uid() == uid) {
			return action.get();
		}
	}
	return nullptr;
}

auto InputSystem::mousePosition() const noexcept -> glm::vec2 {
	return m_mouse != nullptr ? m_mouse->position() : glm::vec2 {0.0F};
}

auto InputSystem::mouseDelta() const noexcept -> glm::vec2 {
	return m_mouse != nullptr ? m_mouse->delta() : glm::vec2 {0.0F};
}

}
