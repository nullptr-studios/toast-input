/**
 * @file keycodes.cpp
 *
 * @ingroup api_ext_input
 */

#include "keycodes.hpp"

#include "device_registry.hpp"

#include <algorithm>
#include <cctype>
#include <toast/log.hpp>

namespace input {

namespace _detail {

/**
 * @brief Puts a keycode name in the form the tables use
 * @param raw  Name as written
 * @return Trimmed, lowercase, with `_` for spaces and dashes
 */
auto normalize(std::string_view raw) -> std::string {
	std::string s(raw);
	s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](unsigned char ch) { return std::isspace(ch) == 0; }));
	s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char ch) { return std::isspace(ch) == 0; }).base(), s.end());
	std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	for (char& c : s) {
		if (c == ' ' || c == '-') {
			c = '_';
		}
	}
	return s;
}

}

using namespace _detail;

auto parseKeycode(std::string_view str) -> KeyCode {
	const std::string lowered = normalize(str);
	const DeviceRegistry* registry = DeviceRegistry::current();

	KeyCode key;
	if (registry != nullptr) {
		const usize slash = lowered.find('/');
		if (slash != std::string::npos && registry->find(std::string_view(lowered).substr(0, slash)) != nullptr) {
			key = registry->parse(std::string_view(lowered).substr(0, slash), std::string_view(lowered).substr(slash + 1));
		} else {
			key = registry->parse("keyboard", lowered);
		}
	}

	if (!key.valid) {
		TOAST_WARN("Input", "Unrecognized keycode '{}'", str);
	}
	return key;
}

}
