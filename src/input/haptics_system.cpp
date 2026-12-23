/**
 * @file haptics_system.cpp
 *
 * @ingroup api_ext_input
 */

#include "haptics_system.hpp"

#include "input_events.hpp"
#include "input_system.hpp"

#include <algorithm>
#include <toast/log.hpp>
#include <tracy/Tracy.hpp>
#include <unordered_map>

namespace input {

namespace _detail {

/// The live system, null while the extension isn't running
HapticsSystem* g_haptics_instance = nullptr;

/**
 * @brief Compares two targets
 * @param a  First target
 * @param b  Second target
 * @return True for the same backend and device
 */
auto sameDevice(const HapticTarget& a, const HapticTarget& b) -> bool {
	return a.backend == b.backend && a.device == b.device;
}

/// The built-in modes, both read their levels from Haptic::sample()
class MotorMode final : public IHapticMode {
public:
	/**
	 * @brief Makes the mode
	 * @param name  `standard` or `curve`, not copied
	 */
	explicit MotorMode(std::string_view name) : m_name(name) { }

	[[nodiscard]]
	auto name() const -> std::string_view override {
		return m_name;
	}

	[[nodiscard]]
	auto update(const HapticRequest& request) -> std::optional<glm::vec2> override {
		const f32 t01 = request.duration > 0.0F ? std::clamp(request.elapsed / request.duration, 0.0F, 1.0F) : 0.0F;
		return request.haptic->sample(t01);
	}

private:
	std::string_view m_name;    ///< Name in `.thaptic` files
};

}

using namespace _detail;

void HapticsSystem::addBuiltinModes() {
	addMode(std::make_unique<MotorMode>("standard"), toast::engine_module);
	addMode(std::make_unique<MotorMode>("curve"), toast::engine_module);
}

HapticsSystem::HapticsSystem(const InputParams& params) : m_params(params) {
	g_haptics_instance = this;

	m_listener.subscribe<SetHapticsMultiplier>([this](const SetHapticsMultiplier& e) {
		setMultiplier(e.multiplier);
		return false;
	});

	m_listener.subscribe<PlayHapticDirect>([this](const PlayHapticDirect& e) {
		play(e.haptic, e.target);
		return false;
	});

	TOAST_INFO("Haptics", "Haptics system created");
}

HapticsSystem::~HapticsSystem() {
	if (g_haptics_instance == this) {
		g_haptics_instance = nullptr;
	}
}

auto HapticsSystem::current() noexcept -> HapticsSystem* {
	return g_haptics_instance;
}

void HapticsSystem::addMode(std::unique_ptr<IHapticMode> mode, toast::ModuleId module) {
	if (!mode) {
		return;
	}
	const std::string name(mode->name());
	if (name.empty() || findMode(name) != nullptr) {
		TOAST_ERROR("Haptics", "Haptic mode '{}' is empty or already exists, the new one is refused", name);
		return;
	}
	m_modes.push_back({std::move(mode), module});
	m_warned_modes.erase(name);
	TOAST_INFO("Haptics", "Haptic mode '{}' added", name);
}

void HapticsSystem::removeMode(const IHapticMode* mode) {
	const auto it = std::ranges::find_if(m_modes, [mode](const ModeEntry& e) { return e.mode.get() == mode; });
	if (it == m_modes.end()) {
		return;
	}
	const std::string name(it->mode->name());
	// stop the effects while the mode is still alive
	for (const Playback& playback : m_playbacks) {
		if (playback.haptic.hasValue() && playback.haptic->mode() == name) {
			it->mode->stop(playback.target);
		}
	}
	std::erase_if(m_playbacks, [&name](const Playback& p) { return p.haptic.hasValue() && p.haptic->mode() == name; });
	TOAST_INFO("Haptics", "Haptic mode '{}' removed", name);
	m_modes.erase(it);
}

void HapticsSystem::addBackend(std::unique_ptr<IHapticBackend> backend, toast::ModuleId module) {
	if (!backend) {
		return;
	}
	const std::string name(backend->name());
	if (name.empty() || findBackend(name) != nullptr) {
		TOAST_ERROR("Haptics", "Haptic backend '{}' is empty or already exists, the new one is refused", name);
		return;
	}
	m_backends.push_back({std::move(backend), module});
	TOAST_INFO("Haptics", "Haptic backend '{}' added", name);
}

void HapticsSystem::removeBackend(const IHapticBackend* backend) {
	const auto it = std::ranges::find_if(m_backends, [backend](const BackendEntry& e) { return e.backend.get() == backend; });
	if (it == m_backends.end()) {
		return;
	}
	const std::string name(it->backend->name());
	for (const Playback& playback : m_playbacks) {
		if (playback.target.backend == name) {
			end(playback);
		}
	}
	std::erase_if(m_playbacks, [&name](const Playback& p) { return p.target.backend == name; });
	for (const HapticTarget& target : m_rumbling) {
		if (target.backend == name) {
			it->backend->stop(target.device);
		}
	}
	std::erase_if(m_rumbling, [&name](const HapticTarget& t) { return t.backend == name; });
	TOAST_INFO("Haptics", "Haptic backend '{}' removed", name);
	m_backends.erase(it);
}

void HapticsSystem::removeModule(toast::ModuleId module) {
	// collect first since removing changes the vectors
	std::vector<const IHapticMode*> modes;
	for (const ModeEntry& entry : m_modes) {
		if (entry.module == module) {
			modes.push_back(entry.mode.get());
		}
	}
	for (const IHapticMode* mode : modes) {
		removeMode(mode);
	}
	std::vector<const IHapticBackend*> backends;
	for (const BackendEntry& entry : m_backends) {
		if (entry.module == module) {
			backends.push_back(entry.backend.get());
		}
	}
	for (const IHapticBackend* backend : backends) {
		removeBackend(backend);
	}
}

auto HapticsSystem::modes() const -> std::vector<std::string> {
	std::vector<std::string> out;
	for (const ModeEntry& entry : m_modes) {
		out.emplace_back(entry.mode->name());
	}
	return out;
}

auto HapticsSystem::backends() const -> std::vector<std::string> {
	std::vector<std::string> out;
	for (const BackendEntry& entry : m_backends) {
		out.emplace_back(entry.backend->name());
	}
	return out;
}

auto HapticsSystem::findMode(std::string_view name) const -> IHapticMode* {
	const auto it = std::ranges::find_if(m_modes, [name](const ModeEntry& e) { return e.mode->name() == name; });
	return it == m_modes.end() ? nullptr : it->mode.get();
}

auto HapticsSystem::findBackend(std::string_view name) const -> IHapticBackend* {
	const auto it = std::ranges::find_if(m_backends, [name](const BackendEntry& e) { return e.backend->name() == name; });
	return it == m_backends.end() ? nullptr : it->backend.get();
}

auto HapticsSystem::resolve(const HapticTarget& wanted, HapticTarget& out) const -> bool {
	IHapticBackend* backend = nullptr;
	if (!wanted.backend.empty()) {
		backend = findBackend(wanted.backend);
	} else {
		if (const InputSystem* input = InputSystem::get()) {
			if (IHapticBackend* last = findBackend(input->lastDevice()); last != nullptr && last->activeDevice() != 0) {
				backend = last;
			}
		}
		if (backend == nullptr) {
			for (const BackendEntry& entry : m_backends) {
				if (entry.backend->activeDevice() != 0) {
					backend = entry.backend.get();
					break;
				}
			}
		}
	}
	if (backend == nullptr) {
		return false;
	}
	const i32 device = wanted.device != 0 ? wanted.device : backend->activeDevice();
	if (device == 0) {
		return false;
	}
	out.backend = std::string(backend->name());
	out.device = device;
	return true;
}

auto HapticsSystem::strength() const -> f32 {
	return m_params.haptics_enabled ? m_multiplier * m_params.haptics_strength : 0.0F;
}

auto HapticsSystem::request(const Playback& playback) const -> HapticRequest {
	return HapticRequest {
	  .haptic = playback.haptic,
	  .target = playback.target,
	  .elapsed = playback.elapsed,
	  .duration = playback.duration,
	  .strength = strength(),
	};
}

void HapticsSystem::play(const assets::Handle<Haptic>& haptic, const HapticTarget& target) {
	if (!haptic.hasValue()) {
		TOAST_WARN("Haptics", "Ignoring play request with an unresolved haptic asset");
		return;
	}

	const std::string mode_name(haptic->mode());
	IHapticMode* mode = findMode(mode_name);
	if (mode == nullptr) {
		if (m_warned_modes.insert(mode_name).second) {
			TOAST_WARN("Haptics", "No haptic mode '{}' is registered, haptics of that mode play nothing", mode_name);
		}
		return;
	}

	Playback playback;
	playback.haptic = haptic;
	playback.duration = static_cast<f32>(haptic->durationMs()) / 1000.0F;
	if (!resolve(target, playback.target)) {
		TOAST_WARN("Haptics", "No device available to play the haptic on");
		return;
	}

	mode->play(request(playback));
	m_playbacks.push_back(std::move(playback));
}

void HapticsSystem::end(const Playback& playback) {
	if (!playback.haptic.hasValue()) {
		return;
	}
	if (IHapticMode* mode = findMode(playback.haptic->mode())) {
		mode->stop(playback.target);
	}
}

void HapticsSystem::stop(const HapticTarget& target) {
	const auto matches = [&target](const Playback& p) {
		return target.backend.empty() ||
		       (p.target.backend == target.backend && (target.device == 0 || p.target.device == target.device));
	};
	for (const Playback& playback : m_playbacks) {
		if (matches(playback)) {
			end(playback);
		}
	}
	std::erase_if(m_playbacks, matches);
}

void HapticsSystem::stopAll() {
	stop(HapticTarget {});
	for (const HapticTarget& target : m_rumbling) {
		if (IHapticBackend* backend = findBackend(target.backend)) {
			backend->stop(target.device);
		}
	}
	m_rumbling.clear();
}

void HapticsSystem::setMultiplier(f32 multiplier) noexcept {
	m_multiplier = std::max(0.0F, multiplier);
}

void HapticsSystem::tick(f32 delta) {
	ZoneScoped;

	// the effects that ran their duration end now
	for (Playback& playback : m_playbacks) {
		playback.elapsed += delta;
	}
	for (const Playback& playback : m_playbacks) {
		if (!playback.haptic.hasValue() || playback.elapsed >= playback.duration) {
			end(playback);
		}
	}
	std::erase_if(m_playbacks, [](const Playback& p) { return !p.haptic.hasValue() || p.elapsed >= p.duration; });

	// highest priority wins, ties take the per-motor max
	/// What a device gets this frame
	struct Blend {
		HapticTarget target;        ///< The device
		i32 priority = 0;           ///< Highest priority so far
		glm::vec2 motors {0.0F};    ///< Low and high motor
	};

	std::vector<Blend> blends;

	for (const Playback& playback : m_playbacks) {
		IHapticMode* mode = findMode(playback.haptic->mode());
		if (mode == nullptr) {
			continue;
		}
		const auto motors = mode->update(request(playback));
		if (!motors) {
			continue;
		}
		const glm::vec2 scaled = *motors * strength();
		const i32 priority = playback.haptic->priority();

		auto it = std::ranges::find_if(blends, [&playback](const Blend& b) { return sameDevice(b.target, playback.target); });
		if (it == blends.end()) {
			blends.push_back({playback.target, priority, scaled});
		} else if (priority > it->priority) {
			it->priority = priority;
			it->motors = scaled;
		} else if (priority == it->priority) {
			it->motors = glm::max(it->motors, scaled);
		}
	}

	const u32 slice = static_cast<u32>(delta * 1000.0F) + static_cast<u32>(std::max(m_params.haptics_slack, 0));
	std::vector<HapticTarget> active_now;
	for (const Blend& blend : blends) {
		if (IHapticBackend* backend = findBackend(blend.target.backend)) {
			backend->rumble(blend.target.device, blend.motors.x, blend.motors.y, slice);
			active_now.push_back(blend.target);
		}
	}

	for (const HapticTarget& target : m_rumbling) {
		const bool still = std::ranges::any_of(active_now, [&target](const HapticTarget& t) { return sameDevice(t, target); });
		if (!still) {
			if (IHapticBackend* backend = findBackend(target.backend)) {
				backend->stop(target.device);
			}
		}
	}
	m_rumbling = std::move(active_now);
}

}
