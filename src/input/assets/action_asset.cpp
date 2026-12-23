/**
 * @file action_asset.cpp
 *
 * @ingroup api_ext_input
 */

#include "action_asset.hpp"

namespace input {

ActionAsset::ActionAsset(const toml::table& table, assets::Handle<assets::Schema> schema)
    : Data(table, std::move(schema), Data::keep_all_keys) {
	readFields();
}

auto ActionAsset::load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<ActionAsset> {
	return std::make_unique<ActionAsset>(table, std::move(schema));
}

auto ActionAsset::create() -> std::vector<u8> {
	constexpr std::string_view k_text = "# Toast Input Action\n"
	                                    "name = \"Unnamed\"\n"
	                                    "function_name = \"onUnnamed\"\n"
	                                    "type = \"Action0D\"\n"
	                                    "accumulation = false\n";
	return {k_text.begin(), k_text.end()};
}

void ActionAsset::onReloaded() {
	readFields();
}

void ActionAsset::readFields() {
	m_name.clear();
	m_function_name.clear();
	m_description.clear();

	const auto& d = static_cast<const assets::DataValue&>(m_root);

	if (d.contains("name")) {
		m_name = d["name"].as<std::string>();
	}
	if (d.contains("function_name")) {
		m_function_name = d["function_name"].as<std::string>();
	}
	if (d.contains("description")) {
		m_description = d["description"].as<std::string>();
	}

	std::string type_str;
	if (d.contains("type")) {
		type_str = d["type"].as<std::string>();
	}
	if (type_str == "Action1D") {
		m_value_type = ActionValueType::action_1d;
	} else if (type_str == "Action2D") {
		m_value_type = ActionValueType::action_2d;
	} else {
		m_value_type = ActionValueType::action_0d;
	}

	// accumulation = true selects Highest, false selects Average, matching the asset schema default
	bool acc = false;
	if (d.contains("accumulation")) {
		acc = d["accumulation"].as<bool>();
	}
	m_accumulation = acc ? AccumulationType::highest : AccumulationType::average;
}

auto ActionAsset::get() const -> toml::table {
	return m_root.asTomlTable();
}

auto ActionAsset::name() const noexcept -> std::string_view {
	return m_name;
}

auto ActionAsset::functionName() const noexcept -> std::string_view {
	return m_function_name;
}

auto ActionAsset::description() const noexcept -> std::string_view {
	return m_description;
}

auto ActionAsset::valueType() const noexcept -> ActionValueType {
	return m_value_type;
}

auto ActionAsset::accumulation() const noexcept -> AccumulationType {
	return m_accumulation;
}

}
