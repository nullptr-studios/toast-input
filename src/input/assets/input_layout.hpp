/**
 * @file input_layout.hpp
 * @author Xein
 * @date 21 Jun 2026
 * @brief The `.tlayout` asset
 * @ingroup api_ext_input
 */

#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <toast/assets/asset_type.hpp>
#include <toast/assets/data.hpp>
#include <toast/uid.hpp>
#include <vector>

namespace input {

/**
 * @brief The actions a PlayerController lets through, split in layers
 *
 * A layer is a mode of the same controls: walking, driving, a menu. Each action lists the layers that
 * include it or leave it out.
 *
 * @see @ref manual_ext_input
 *
 * @ingroup api_ext_input
 */
class [[ToastAsset(
    Type("input_layout"), Extension(".tlayout"), Loader(schema_toml), Schema("core://Toast Input/schemas/layout.schema.json"),
    Name("Input Layout"), Icon("gamepad-2"), Color("Yellow"), Chip("LAYOUT"), Category("Input"), Editor("generic"), Creatable
)]] INPUT_API InputLayout : public assets::Data {
public:
	/// Layer every layout has, listed or not
	static constexpr std::string_view default_layer = "default";

	/// An action in the layout
	struct Entry {
		toast::UID id;                        ///< UID of the `.taction`, 0 if the text isn't a UID
		std::vector<std::string> included;    ///< Layers it works in, empty for all of them
		std::vector<std::string> excluded;    ///< Layers it doesn't work in, wins over included
	};

	/**
	 * @brief Reads a layout from a parsed file
	 * @param table   Contents of the file
	 * @param schema  Schema that fills in and clamps values, empty to take them as they are
	 */
	explicit InputLayout(const toml::table& table, assets::Handle<assets::Schema> schema = {});

	/**
	 * @brief Loader for the asset manager
	 * @param table   Contents of the file
	 * @param schema  The layout schema
	 * @return The asset
	 */
	[[nodiscard]]
	static auto load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<InputLayout>;

	/**
	 * @brief Makes the contents of a new file: an empty layout called `Unnamed Layout`
	 * @return TOML text
	 */
	[[nodiscard]]
	static auto create() -> std::vector<u8>;

	/**
	 * @brief Returns the asset type's name
	 * @return `input_layout`
	 */
	[[nodiscard]]
	auto type() const -> std::string_view override {
		return "input_layout";
	}

	/**
	 * @brief Returns the name PlayerController::setLayout() takes
	 * @return `name`, empty if it's missing
	 */
	[[nodiscard]]
	auto name() const noexcept -> std::string_view;

	/**
	 * @brief Returns the layers
	 * @return `default` first, then the ones in the file
	 */
	[[nodiscard]]
	auto layers() const noexcept -> const std::vector<std::string>&;

	/**
	 * @brief Returns the actions
	 * @return Entries in file order
	 */
	[[nodiscard]]
	auto entries() const noexcept -> const std::vector<Entry>&;

	/**
	 * @brief Tells whether an action works in a layer
	 * @param entry  The action
	 * @param layer  Name of the layer, not checked against the layout's own
	 * @return False if the layer is excluded, or not among the included ones when there are any
	 */
	[[nodiscard]]
	static auto isActiveForLayer(const Entry& entry, std::string_view layer) noexcept -> bool;

protected:
	/// Reads the fields again after the file changed, a PlayerController only notices on its next layout or layer change
	void onReloaded() override;

private:
	/// Copies the keys into the members
	void readFields();

	std::string m_name;                   ///< `name`
	std::vector<std::string> m_layers;    ///< `default` and then `layers`
	std::vector<Entry> m_entries;         ///< The `[[action]]` tables
};

}
