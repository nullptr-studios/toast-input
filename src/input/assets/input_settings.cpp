/**
 * @file input_settings.cpp
 *
 * @ingroup api_ext_input
 */

#include "input_settings.hpp"

namespace input {

auto InputSettings::get() const -> toml::table {
	return m_root.asTomlTable();
}

auto InputSettings::getFloat(std::string_view key, f32 fallback) const noexcept -> f32 {
	const auto& d = m_root;
	if (!d.contains(key)) {
		return fallback;
	}
	const auto& v = d[key];
	if (v.type() == assets::DataType::float_t) {
		return static_cast<f32>(v.as<f64>());
	}
	if (v.type() == assets::DataType::int_t) {
		return static_cast<f32>(v.as<i64>());
	}
	return fallback;
}

}
