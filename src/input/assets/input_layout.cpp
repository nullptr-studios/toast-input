/**
 * @file input_layout.cpp
 *
 * @ingroup api_ext_input
 */

#include "input_layout.hpp"

#include <algorithm>

namespace input {

InputLayout::InputLayout(const toml::table& table, assets::Handle<assets::Schema> schema)
    : Data(table, std::move(schema), Data::keep_all_keys) {
	readFields();
}

auto InputLayout::load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<InputLayout> {
	return std::make_unique<InputLayout>(table, std::move(schema));
}

auto InputLayout::create() -> std::vector<u8> {
	constexpr std::string_view k_text = "# Toast Input Layout\n"
	                                    "name = \"Unnamed Layout\"\n";
	return {k_text.begin(), k_text.end()};
}

void InputLayout::onReloaded() {
	readFields();
}

void InputLayout::readFields() {
	m_name.clear();
	m_layers.clear();
	m_entries.clear();
	const auto& d = static_cast<const assets::DataValue&>(m_root);

	if (d.contains("name")) {
		m_name = d["name"].as<std::string>();
	}

	m_layers.emplace_back(default_layer);
	if (d.contains("layers") && d["layers"].isArray()) {
		const auto& layers_val = d["layers"];
		for (usize i = 0; i < layers_val.size(); ++i) {
			const auto& elem = layers_val[i];
			if (elem.type() == assets::DataType::string_t) {
				auto layer_name = elem.as<std::string>();
				if (layer_name != default_layer) {
					m_layers.push_back(std::move(layer_name));
				}
			}
		}
	}

	if (d.contains("action") && d["action"].isArray()) {
		const auto& actions_val = d["action"];
		for (usize i = 0; i < actions_val.size(); ++i) {
			const auto& node = actions_val[i];
			if (!node.isObject()) {
				continue;
			}

			Entry entry;

			if (node.contains("id")) {
				const auto& id_val = node["id"];
				if (id_val.type() == assets::DataType::string_t) {
					auto id_str = id_val.as<std::string>();
					if (id_str.size() == 11) {
						entry.id = toast::UID(toast::UID::fromString(id_str));
					}
				} else if (id_val.type() == assets::DataType::int_t) {
					entry.id = toast::UID(static_cast<u64>(id_val.as<i64>()));
				}
			}

			if (node.contains("included") && node["included"].isArray()) {
				const auto& inc = node["included"];
				for (usize j = 0; j < inc.size(); ++j) {
					if (inc[j].type() == assets::DataType::string_t) {
						entry.included.push_back(inc[j].as<std::string>());
					}
				}
			}

			if (node.contains("excluded") && node["excluded"].isArray()) {
				const auto& exc = node["excluded"];
				for (usize j = 0; j < exc.size(); ++j) {
					if (exc[j].type() == assets::DataType::string_t) {
						entry.excluded.push_back(exc[j].as<std::string>());
					}
				}
			}

			m_entries.push_back(std::move(entry));
		}
	}
}

auto InputLayout::name() const noexcept -> std::string_view {
	return m_name;
}

auto InputLayout::layers() const noexcept -> const std::vector<std::string>& {
	return m_layers;
}

auto InputLayout::entries() const noexcept -> const std::vector<Entry>& {
	return m_entries;
}

auto InputLayout::isActiveForLayer(const Entry& entry, std::string_view layer) noexcept -> bool {
	if (std::ranges::find(entry.excluded, layer) != entry.excluded.end()) {
		return false;
	}
	if (entry.included.empty()) {
		return true;
	}
	return std::ranges::find(entry.included, layer) != entry.included.end();
}

}
