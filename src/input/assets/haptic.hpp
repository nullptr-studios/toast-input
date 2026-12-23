/**
 * @file haptic.hpp
 * @author Xein
 * @date 22 Jun 2026
 * @brief The `.thaptic` asset
 * @ingroup api_ext_input
 */

#pragma once

#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <string_view>
#include <toast/assets/asset_type.hpp>
#include <toast/assets/data.hpp>
#include <vector>

/// From the Toast Curves extension
namespace curves {
class Curve;
}

namespace input {

/**
 * @brief How many curves an effect in `curve` mode has
 * @ingroup api_ext_input
 */
enum class HapticChannels : u8 {
	single,    ///< One, shared by both motors
	dual,      ///< One per motor
};

/**
 * @brief A haptic effect: a mode, a duration, a priority, and the mode's own keys
 *
 * Keys of modes from other extensions are kept, so their IHapticMode can read them from the asset.
 *
 * @see @ref editor_ext_input for making one
 *
 * @ingroup api_ext_input
 */
class [[ToastAsset(
    Type("haptic"), Extension(".thaptic"), Loader(schema_toml), Schema("core://Toast Input/schemas/haptic.schema.json"),
    Name("Haptic Effect"), Icon("vibrate"), Color("Yellow"), Chip("HAPTIC"), Category("Input"), Editor("haptics"), Creatable
)]] INPUT_API Haptic : public assets::Data {
public:
	/**
	 * @brief Reads an effect from a parsed file
	 * @param table   Contents of the file
	 * @param schema  Schema that fills in and clamps values, empty to take them as they are
	 */
	explicit Haptic(const toml::table& table, assets::Handle<assets::Schema> schema = {});
	/// Destroys the curves
	~Haptic() override;

	/**
	 * @brief Loader for the asset manager
	 * @param table   Contents of the file
	 * @param schema  The haptic schema
	 * @return The asset
	 */
	[[nodiscard]]
	static auto load(const toml::table& table, assets::Handle<assets::Schema> schema) -> std::unique_ptr<Haptic>;

	/**
	 * @brief Makes the contents of a new file: both motors at half for 200 ms
	 * @return TOML text
	 */
	[[nodiscard]]
	static auto create() -> std::vector<u8>;

	/**
	 * @brief Returns the asset type's name
	 * @return `haptic`
	 */
	[[nodiscard]]
	auto type() const -> std::string_view override {
		return "haptic";
	}

	/**
	 * @brief Returns the mode that plays it
	 * @return Name of an IHapticMode, `standard` if the key is missing
	 */
	[[nodiscard]]
	auto mode() const noexcept -> std::string_view {
		return m_mode;
	}

	/**
	 * @brief Returns its priority
	 * @return Higher silences lower on the same device, 0 if the key is missing
	 */
	[[nodiscard]]
	auto priority() const noexcept -> i32 {
		return m_priority;
	}

	/**
	 * @brief Returns how long it lasts
	 * @return Milliseconds, 0 if the key is missing, which plays nothing
	 */
	[[nodiscard]]
	auto durationMs() const noexcept -> u32 {
		return m_duration_ms;
	}

	/**
	 * @brief Returns the motor levels at a point of the effect
	 * @param t  Progress from 0 to 1
	 * @return Left and right motor from 0 to 1, 0 for modes that aren't built in
	 */
	[[nodiscard]]
	auto sample(f32 t) const -> glm::vec2;

protected:
	/// Reads the fields again after the file changed
	void onReloaded() override;

private:
	/// Copies the keys into the members, logging what's wrong with a curve
	void readFields();

	std::string m_mode = "standard";    ///< `mode`
	i32 m_priority = 0;                 ///< `priority`
	u32 m_duration_ms = 0;              ///< `duration_ms`

	// standard mode
	f32 m_left = 0.0F;     ///< `left`, the low frequency motor
	f32 m_right = 0.0F;    ///< `right`, the high frequency motor

	// curve mode
	HapticChannels m_channels = HapticChannels::single;    ///< `channels`
	f32 m_pan = 0.0F;                                      ///< `pan`, -1 is left and 1 is right
	f32 m_multiplier = 1.0F;                               ///< `multiplier`, scales the curves
	std::unique_ptr<curves::Curve> m_curve;                ///< `[curve]`, null if it's missing or broken
	std::unique_ptr<curves::Curve> m_curve_right;          ///< `[curve_right]`, only read for dual channels
};

}
