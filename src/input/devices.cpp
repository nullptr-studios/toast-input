/**
 * @file devices.cpp
 *
 * @ingroup api_ext_input
 */

#include "device_registry.hpp"

#include <algorithm>
#include <toast/log.hpp>

namespace input {

namespace _detail {

DeviceRegistry* g_registry = nullptr;    ///< The live registry, null while the extension isn't running

}

using namespace _detail;

// InputFrame

void InputFrame::set(i32 code, const InputSample& sample) {
	m_samples.insert_or_assign(code, sample);
}

void InputFrame::button(i32 code, bool down) {
	set(code, InputSample {.scalar = down ? 1.0F : 0.0F});
}

void InputFrame::axis(i32 code, f32 value) {
	set(code, InputSample {.scalar = value});
}

void InputFrame::axis2d(i32 code, glm::vec2 value) {
	set(code, InputSample {.vector = value, .is_vector = true});
}

void InputFrame::connected(bool is_connected) {
	m_connected = is_connected;
}

void InputFrame::activity(std::string_view name) {
	m_had_activity = true;
	m_activity = name;
}

auto InputFrame::find(i32 code) const -> const InputSample* {
	const auto it = m_samples.find(code);
	return it == m_samples.end() ? nullptr : &it->second;
}

void InputFrame::clear() {
	m_samples.clear();
	m_activity.clear();
	m_had_activity = false;
	m_connected = true;
}

// DeviceRegistry

DeviceRegistry::DeviceRegistry() {
	g_registry = this;
}

DeviceRegistry::~DeviceRegistry() {
	if (g_registry == this) {
		g_registry = nullptr;
	}
}

auto DeviceRegistry::current() noexcept -> DeviceRegistry* {
	return g_registry;
}

void DeviceRegistry::add(std::unique_ptr<IDeviceProvider> provider, toast::ModuleId module) {
	if (!provider) {
		return;
	}
	const std::string prefix(provider->prefix());
	if (prefix.empty() || prefix.find('/') != std::string::npos) {
		TOAST_ERROR("Input", "Device prefix '{}' is not valid, it must be a non empty name without '/'", prefix);
		return;
	}
	if (find(prefix) != nullptr) {
		TOAST_ERROR("Input", "A device with the prefix '{}' already exists, the new one is refused", prefix);
		return;
	}
	auto entry = std::make_unique<Entry>();
	entry->provider = std::move(provider);
	entry->module = module;
	entry->prefix = prefix;
	m_entries.push_back(std::move(entry));
	++m_version;
	TOAST_INFO("Input", "Device '{}' added", prefix);
}

void DeviceRegistry::remove(const IDeviceProvider* provider) {
	const auto it = std::ranges::find_if(m_entries, [provider](const auto& e) { return e->provider.get() == provider; });
	if (it != m_entries.end()) {
		TOAST_INFO("Input", "Device '{}' removed", (*it)->prefix);
		m_entries.erase(it);
		++m_version;
	}
}

u32 DeviceRegistry::addGamepadFilter(std::function<bool(const GamepadInfo&)> ignore, toast::ModuleId module) {
	const u32 id = m_next_filter++;
	m_filters.push_back({id, module, std::move(ignore)});
	return id;
}

void DeviceRegistry::removeGamepadFilter(u32 id) {
	std::erase_if(m_filters, [id](const Filter& f) { return f.id == id; });
}

auto DeviceRegistry::gamepadIgnored(const GamepadInfo& info) const -> bool {
	return std::ranges::any_of(m_filters, [&info](const Filter& f) { return f.ignore && f.ignore(info); });
}

void DeviceRegistry::removeModule(toast::ModuleId module) {
	std::erase_if(m_filters, [module](const Filter& f) { return f.module == module; });
	for (auto it = m_entries.begin(); it != m_entries.end();) {
		if ((*it)->module == module) {
			TOAST_INFO("Input", "Device '{}' removed, its module unloaded", (*it)->prefix);
			it = m_entries.erase(it);
			++m_version;
		} else {
			++it;
		}
	}
}

auto DeviceRegistry::find(std::string_view prefix) -> Entry* {
	const auto it = std::ranges::find_if(m_entries, [prefix](const auto& e) { return e->prefix == prefix; });
	return it == m_entries.end() ? nullptr : it->get();
}

auto DeviceRegistry::find(std::string_view prefix) const -> const Entry* {
	const auto it = std::ranges::find_if(m_entries, [prefix](const auto& e) { return e->prefix == prefix; });
	return it == m_entries.end() ? nullptr : it->get();
}

auto DeviceRegistry::sample(const KeyCode& key) const -> InputSample {
	InputSample out;
	if (!key.valid) {
		out.present = false;
		return out;
	}
	const Entry* entry = find(key.device);
	if (entry == nullptr || !entry->enabled || !entry->frame.isConnected()) {
		out.present = false;
		return out;
	}
	if (const InputSample* value = entry->frame.find(key.code)) {
		return *value;
	}
	// a code the device did not write this frame is released
	out.is_vector = key.kind == InputKind::axis2d || key.kind == InputKind::cursor;
	return out;
}

auto DeviceRegistry::parse(std::string_view device, std::string_view name) const -> KeyCode {
	KeyCode key {.device = std::string(device)};
	const Entry* entry = find(device);
	if (entry == nullptr) {
		return key;
	}
	if (const auto info = entry->provider->resolve(name)) {
		key.kind = info->kind;
		key.code = info->code;
		key.valid = true;
	}
	return key;
}

// public functions

void addDevice(std::unique_ptr<IDeviceProvider> provider) {
	if (g_registry == nullptr) {
		TOAST_ERROR("Input", "addDevice was called while the input extension is not running, the device is dropped");
		return;
	}
	g_registry->add(std::move(provider), toast::currentModule());
}

auto addGamepadFilter(std::function<bool(const GamepadInfo&)> ignore) -> u32 {
	if (g_registry == nullptr) {
		TOAST_ERROR("Input", "addGamepadFilter was called while the input extension is not running");
		return 0;
	}
	return g_registry->addGamepadFilter(std::move(ignore), toast::currentModule());
}

void removeGamepadFilter(u32 id) {
	if (g_registry != nullptr) {
		g_registry->removeGamepadFilter(id);
	}
}

void removeDevice(IDeviceProvider* provider) {
	if (g_registry != nullptr) {
		g_registry->remove(provider);
	}
}

void setDeviceEnabled(std::string_view prefix, bool enabled) {
	if (g_registry == nullptr) {
		return;
	}
	if (DeviceRegistry::Entry* entry = g_registry->find(prefix)) {
		entry->enabled = enabled;
	}
}

auto devices() -> std::vector<std::string> {
	std::vector<std::string> out;
	if (g_registry != nullptr) {
		for (const auto& entry : g_registry->entries()) {
			out.push_back(entry->prefix);
		}
	}
	return out;
}

auto allKeycodes() -> std::vector<std::string> {
	std::vector<std::string> out;
	if (g_registry != nullptr) {
		for (const auto& entry : g_registry->entries()) {
			for (const CodeInfo& info : entry->provider->codes()) {
				out.push_back(entry->prefix + "/" + info.name);
			}
		}
	}
	return out;
}

}
