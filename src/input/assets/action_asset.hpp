/**
 * @file action_asset.hpp
 * @author Xein
 * @date 21 Jun 2026
 * @brief The `.taction` asset
 * @ingroup api_ext_input
 */

#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <toast/assets/asset_type.hpp>
#include <toast/assets/data.hpp>
#include <vector>

namespace input {

/**
 * @brief The `type` key of an action
 * @ingroup api_ext_input
 */
enum class ActionValueType : u8 {
	action_0d,    ///< `Action0D`, a button
	action_1d,    ///< `Action1D`, one number
	action_2d     ///< `Action2D`, a vector
};

/**
 * @brief How several active binds become one value, the `accumulation` key of an action
 * @ingroup api_ext_input
 */
enum class AccumulationType : u8 {
	highest,    ///< `true`, the strongest one wins
	average     ///< `false`, their mean
};

/**
 * @brief An input action as it's saved: names, type, binds and modifiers
 *
 * This is only the file. The input system builds an Action from each one, that's what has a value.
 *
 * @see @ref manual_ext_input for the format
 *
 * @ingroup api_ext_input
 */
class [[ToastAsset(
    Type("input_action"), Extension(".taction"), Loader(schema_toml), Schema("core://Toast Input/schemas/action.schema.json"),
    Name("Input Action"), Icon("zap"), Color("Yellow"), Chip("ACTION"), Category("Input"), Editor("generic"), Creatable
)]] INPUT_API ActionAsset : public assets::Data {
public:
	/**
	 * @brief Reads an action from a parsed file
	 * @param table   Contents of the file
	 * @param schema  Schema that fills in and clamps values, empty to take them as they are
	 */
	explicit ActionAsset(const toml::table& table, assets::Handle<assets::Schema> schema = {});

	/**
	 * @brief Loader for the asset manager
	 * @param table   Contents of the file
	 * @param schema  The action schema
	 * @return The asset
	 */
	[[nodiscard]]
	static auto load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<ActionAsset>;

	/**
	 * @brief Makes the contents of a new file: a button called `Unnamed` without binds
	 * @return TOML text
	 */
	[[nodiscard]]
	static auto create() -> std::vector<u8>;

	/**
	 * @brief Returns the asset type's name
	 * @return `input_action`
	 */
	[[nodiscard]]
	auto type() const -> std::string_view override {
		return "input_action";
	}

	/**
	 * @brief Returns the whole file, binds and modifiers included
	 * @return A copy
	 */
	[[nodiscard]]
	auto get() const -> toml::table;

	/**
	 * @brief Returns the name code asks for
	 * @return `name`, empty if it's missing
	 */
	[[nodiscard]]
	auto name() const noexcept -> std::string_view;

	/**
	 * @brief Returns the function a PlayerController calls
	 * @return `function_name`, empty if it's missing
	 */
	[[nodiscard]]
	auto functionName() const noexcept -> std::string_view;

	/**
	 * @brief Returns the note for whoever reads the asset, nothing shows it at run time
	 * @return `description`, empty if it's missing
	 */
	[[nodiscard]]
	auto description() const noexcept -> std::string_view;

	/**
	 * @brief Returns the action's type
	 * @return `Action0D` for anything it doesn't know
	 */
	[[nodiscard]]
	auto valueType() const noexcept -> ActionValueType;

	/**
	 * @brief Returns how active binds combine
	 * @return AccumulationType::average if the key is missing
	 */
	[[nodiscard]]
	auto accumulation() const noexcept -> AccumulationType;

protected:
	/// Reads the fields again after the file changed
	void onReloaded() override;

private:
	/// Copies the keys into the members
	void readFields();

	std::string m_name;                                             ///< `name`
	std::string m_function_name;                                    ///< `function_name`
	std::string m_description;                                      ///< `description`
	ActionValueType m_value_type = ActionValueType::action_0d;      ///< `type`
	AccumulationType m_accumulation = AccumulationType::highest;    ///< `accumulation`
};

}
