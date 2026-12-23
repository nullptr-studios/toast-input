/**
 * @file haptic.cpp
 *
 * @ingroup api_ext_input
 */

#include "haptic.hpp"

#include <algorithm>
#include <curves/curve.hpp>
#include <toast/log.hpp>

namespace input {

namespace _detail {

/**
 * @brief Reads a number, whole or not
 * @param value     Value to read
 * @param fallback  Used when it isn't a number
 * @return The number
 */
auto number(const assets::DataValue& value, f32 fallback) -> f32 {
	switch (value.type()) {
		case assets::DataType::float_t: return static_cast<f32>(value.as<f64>());
		case assets::DataType::int_t: return static_cast<f32>(value.as<i64>());
		default: return fallback;
	}
}

/**
 * @brief Reads a curve table inside the effect
 * @param d    The effect
 * @param key  Name of the table
 * @return The curve, or null if it's missing or broken, a broken one is logged
 */
auto loadCurve(const assets::DataValue& d, std::string_view key) -> std::unique_ptr<curves::Curve> {
	if (!d.contains(key) || !d[key].isObject()) {
		return nullptr;
	}
	try {
		return curves::Curve::load(d[key].asTomlTable());
	} catch (const std::exception& e) {
		TOAST_WARN("Haptic", "Failed to parse [{}]: {}", key, e.what());
		return nullptr;
	}
}

}

using namespace _detail;

Haptic::Haptic(const toml::table& table, assets::Handle<assets::Schema> schema)
    : Data(table, std::move(schema), Data::keep_all_keys) {
	readFields();
}

Haptic::~Haptic() = default;

auto Haptic::load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<Haptic> {
	return std::make_unique<Haptic>(table, std::move(schema));
}

auto Haptic::create() -> std::vector<u8> {
	constexpr std::string_view k_text = "# Toast Haptic Effect\n"
	                                    "mode = \"standard\"\n"
	                                    "priority = 0\n"
	                                    "duration_ms = 200\n"
	                                    "left = 0.5\n"
	                                    "right = 0.5\n";
	return {k_text.begin(), k_text.end()};
}

void Haptic::onReloaded() {
	readFields();
}

void Haptic::readFields() {
	m_mode = "standard";
	m_priority = 0;
	m_duration_ms = 0;
	m_left = 0.0F;
	m_right = 0.0F;
	m_channels = HapticChannels::single;
	m_pan = 0.0F;
	m_multiplier = 1.0F;
	m_curve.reset();
	m_curve_right.reset();

	const auto& d = static_cast<const assets::DataValue&>(m_root);

	if (d.contains("mode") && d["mode"].type() == assets::DataType::string_t) {
		m_mode = d["mode"].as<std::string>();
	}
	if (d.contains("priority")) {
		m_priority = static_cast<i32>(number(d["priority"], 0.0F));
	}
	if (d.contains("duration_ms")) {
		m_duration_ms = static_cast<u32>(std::max(number(d["duration_ms"], 0.0F), 0.0F));
	}

	if (m_mode == "standard") {
		if (d.contains("left")) {
			m_left = number(d["left"], 0.0F);
		}
		if (d.contains("right")) {
			m_right = number(d["right"], 0.0F);
		}
	} else if (m_mode == "curve") {
		std::string channels_str;
		if (d.contains("channels") && d["channels"].type() == assets::DataType::string_t) {
			channels_str = d["channels"].as<std::string>();
		}
		m_channels = (channels_str == "dual") ? HapticChannels::dual : HapticChannels::single;

		if (d.contains("pan")) {
			m_pan = std::clamp(number(d["pan"], 0.0F), -1.0F, 1.0F);
		}
		if (d.contains("multiplier")) {
			m_multiplier = number(d["multiplier"], 1.0F);
		}

		m_curve = loadCurve(d, "curve");
		if (!m_curve) {
			TOAST_WARN("Haptic", "curve mode is missing a valid [curve] table");
		}

		if (m_channels == HapticChannels::dual) {
			m_curve_right = loadCurve(d, "curve_right");
			if (!m_curve_right) {
				TOAST_WARN("Haptic", "dual channels need a valid [curve_right] table");
			}
		}
	}
}

auto Haptic::sample(f32 t01) const -> glm::vec2 {
	const f32 t = std::clamp(t01, 0.0F, 1.0F);

	if (m_mode == "standard") {
		return {std::clamp(m_left, 0.0F, 1.0F), std::clamp(m_right, 0.0F, 1.0F)};
	}

	if (m_mode == "curve") {
		if (!m_curve) {
			return {0.0F, 0.0F};
		}

		const f32 left_y = m_curve->evalAtX(t) * m_multiplier;

		if (m_channels == HapticChannels::dual) {
			const f32 right_y = m_curve_right ? m_curve_right->evalAtX(t) * m_multiplier : 0.0F;
			return {std::clamp(left_y, 0.0F, 1.0F), std::clamp(right_y, 0.0F, 1.0F)};
		}

		// -1 left .. +1 right
		const f32 left_gain = m_pan > 0.0F ? 1.0F - m_pan : 1.0F;
		const f32 right_gain = m_pan < 0.0F ? 1.0F + m_pan : 1.0F;
		return {std::clamp(left_y * left_gain, 0.0F, 1.0F), std::clamp(left_y * right_gain, 0.0F, 1.0F)};
	}

	return {0.0F, 0.0F};
}

}
