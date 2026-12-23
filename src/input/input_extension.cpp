/**
 * @file input_extension.cpp
 *
 * @ingroup api_ext_input
 */

#include "device_registry.hpp"
#include "haptics_system.hpp"
#include "input_params.hpp"
#include "input_system.hpp"
#include "lua_bindings.hpp"
#include "sdl_unload.hpp"

#include <memory>
#include <toast/extensions/extension.hpp>
#include <toast/log.hpp>
#include <toast/module.hpp>
#include <toast/time.hpp>

#if defined(_WIN32)
#include "trackpad.hpp"
#endif

namespace input {

class InputExtension : public toast::Extension {
public:
	void init(toast::ExtensionContext& ctx) override {
		TOAST_INFO("Input", "{} {} is starting", ctx.manifest().name, ctx.manifest().versionString());
		m_params = std::make_unique<InputParams>();

		m_input = std::make_unique<InputSystem>(*m_params);
		m_input->addBuiltinDevices();

		m_haptics = std::make_unique<HapticsSystem>(*m_params);
		m_haptics->addBuiltinModes();
		if (m_input->gamepads() != nullptr) {
			m_haptics->addBackend(std::make_unique<SdlRumbleBackend>(*m_input->gamepads()), toast::engine_module);
		}

		// drop registry entries of a module before its library unloads
		toast::onModuleUnload("input registries", 250, [](toast::ModuleId module) {
			if (HapticsSystem* haptics = HapticsSystem::current()) {
				haptics->removeModule(module);
			}
			if (DeviceRegistry* devices = DeviceRegistry::current()) {
				devices->removeModule(module);
			}
		});

		bindLua(ctx);
	}

	void load(toast::ExtensionContext& /*ctx*/) override {
		TOAST_INFO("Input", "project open, building the actions");
		m_input->reloadActions();
	}

	void earlyTick(toast::ExtensionContext& /*ctx*/) override {
		if (m_input) {
			m_input->poll();
		}
	}

	void tick(toast::ExtensionContext& /*ctx*/) override {
		if (m_haptics) {
			m_haptics->tick(static_cast<f32>(Time::delta()));
		}
	}

	void unload(toast::ExtensionContext& /*ctx*/) override {
		TOAST_INFO("Input", "project closed, dropping the actions");
		if (m_haptics) {
			m_haptics->stopAll();
		}
		if (m_input) {
			m_input->clearActions();
		}
	}

	void destroy(toast::ExtensionContext& /*ctx*/) override {
		TOAST_INFO("Input", "shutting down");
#if defined(_WIN32)
		trackpad::shutdown();
#endif
		// haptics go first since their SDL backend points at the gamepads
		m_haptics.reset();
		m_input.reset();
		m_params.reset();
		// nothing of its SDL may stay registered after unload
		releaseSdl();
	}

private:
	std::unique_ptr<InputParams> m_params;       ///< The player's settings
	std::unique_ptr<InputSystem> m_input;        ///< Devices and actions
	std::unique_ptr<HapticsSystem> m_haptics;    ///< Effects, uses m_input's gamepads
};

}

TOAST_EXTENSION(input::InputExtension)
