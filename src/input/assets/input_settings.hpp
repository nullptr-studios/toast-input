/**
 * @file input_settings.hpp
 * @author Xein
 * @date 21 Jun 2026
 * @brief The `.tinput` asset
 * @ingroup api_ext_input
 */

#pragma once

#include <memory>
#include <string_view>
#include <toast/assets/asset_type.hpp>
#include <toast/assets/data.hpp>

namespace input {

/**
 * @brief A table of input tuning values for your own code to read
 *
 * The extension itself doesn't use it, and the editor's New menu doesn't offer it. The player's real
 * settings are in InputParams.
 *
 * @ingroup api_ext_input
 */
class [[ToastAsset(
    Type("input_settings"), Extension(".tinput"), Loader(schema_toml),
    Schema("core://Toast Input/schemas/input_settings.schema.json"), Name("Input Settings"), Icon("sliders-horizontal"),
    Color("Yellow"), Chip("INPUT"), Category("Input"), Editor("generic")
)]] INPUT_API InputSettings : public assets::Data {
public:
	/**
	 * @brief Reads the settings from a parsed file
	 * @param table   Contents of the file
	 * @param schema  Schema that fills in and clamps values, empty to take them as they are
	 */
	explicit InputSettings(const toml::table& table, assets::Handle<assets::Schema> schema = {})
	    : Data(table, std::move(schema), Data::keep_all_keys) { }

	/**
	 * @brief Loader for the asset manager
	 * @param table   Contents of the file
	 * @param schema  The settings schema
	 * @return The asset
	 */
	[[nodiscard]]
	static auto load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<InputSettings> {
		return std::make_unique<InputSettings>(table, std::move(schema));
	}

	/**
	 * @brief Returns the asset type's name
	 * @return `input_settings`
	 */
	[[nodiscard]]
	auto type() const -> std::string_view override {
		return "input_settings";
	}

	/**
	 * @brief Returns the whole file
	 * @return A copy
	 */
	[[nodiscard]]
	auto get() const -> toml::table;

	/**
	 * @brief Reads a number, whole or not
	 * @param key       Key in the file, like `look_sensitivity`
	 * @param fallback  Used when it's missing or isn't a number
	 * @return The number
	 */
	[[nodiscard]]
	auto getFloat(std::string_view key, f32 fallback) const noexcept -> f32;
};

}
