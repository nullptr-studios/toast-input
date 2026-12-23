/**
 * @file ffi.cpp
 *
 * @ingroup api_ext_input
 */

#include <input/haptics.hpp>
#include <input/input_events.hpp>
#include <toast/extensions/extension.hpp>
#include <toast/log.hpp>
#include <toml++/toml.hpp>

extern "C" {

/**
 * @brief Plays an effect that isn't saved yet, for the Haptics Editor's test button
 *
 * Safe from the editor's UI thread, since it only sends a PlayHapticDirect. Logs `Failed to parse test
 * haptic: ...` if the text isn't TOML.
 *
 * @param toml_text  Contents of a `.thaptic` file, null counts as empty
 */
TOAST_EXTENSION_EXPORT void toast_haptics_test(const char* toml_text) noexcept {
	try {
		const toml::table table = toml::parse(toml_text != nullptr ? toml_text : "");
		auto* haptic = new input::Haptic(table);
		assets::Handle<input::Haptic> handle {haptic, toast::UID::make(), "editor://haptic_test"};
		event::send<input::PlayHapticDirect>(input::HapticTarget {}, std::move(handle));
	} catch (const std::exception& e) { TOAST_ERROR("Haptics", "Failed to parse test haptic: {}", e.what()); }
}
}
