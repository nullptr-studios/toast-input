/**
 * @file trackpad_math.hpp
 * @author Xein
 * @date 16 Sep 2026
 * @brief Turns DirectManipulation's transforms into pan and zoom steps
 * @ingroup api_ext_input
 */

#pragma once

#include <cmath>
#include <cstdint>

namespace input {

/**
 * @brief Where a gesture is, as DirectManipulation reports it
 * @ingroup api_ext_input
 */
struct TrackpadTransform {
	f32 scale;    ///< Zoom times TrackpadGesture::pinch_scale, 0 means no data
	f32 x;        ///< Total pan
	f32 y;        ///< Total pan
};

/**
 * @brief How much a gesture moved
 * @ingroup api_ext_input
 */
struct TrackpadDelta {
	f32 dx;      ///< Pan, 0 during a pinch
	f32 dy;      ///< Pan, 0 during a pinch
	f32 zoom;    ///< Change of scale, 0 during a pan
};

/**
 * @brief One gesture, which is either a pan or a pinch
 *
 * It starts as a pan and becomes a pinch as soon as the scale changes, for good. Without that, two fingers
 * that aren't perfectly parallel would pan and zoom at once.
 *
 * @ingroup api_ext_input
 */
class TrackpadGesture {
public:
	/// Scale of an untouched gesture, it brings zoom to about the same size as pan
	static constexpr f32 pinch_scale = 125.0F;
	/// Changes smaller than this are noise
	static constexpr f32 epsilon = 3e-5F;

	/// Forgets the gesture, for the next one
	void reset() noexcept {
		m_kind = Kind::none;
		m_last = {pinch_scale, 0.0F, 0.0F};
	}

	/**
	 * @brief Tells whether the fingers have moved
	 * @return True once it's a pan or a pinch
	 */
	[[nodiscard]]
	auto started() const noexcept -> bool {
		return m_kind != Kind::none;
	}

	/**
	 * @brief Takes the next transform
	 * @param current  The transform
	 * @return What changed since the last one, 0 for noise
	 */
	auto accept(TrackpadTransform current) noexcept -> TrackpadDelta {
		if (current.scale == 0.0F || (std::abs(current.scale - m_last.scale) <= epsilon &&
		                              std::abs(current.x - m_last.x) <= epsilon && std::abs(current.y - m_last.y) <= epsilon)) {
			return {0.0F, 0.0F, 0.0F};
		}

		if (m_kind == Kind::none) {
			m_kind = Kind::pan;
		}
		if (m_kind == Kind::pan && std::abs(current.scale - pinch_scale) > epsilon) {
			m_kind = Kind::pinch;
		}

		if (m_kind == Kind::pinch) {
			const f32 zoom = current.scale - m_last.scale;
			m_last.scale = current.scale;
			return {0.0F, 0.0F, zoom};
		}

		const TrackpadDelta delta {current.x - m_last.x, current.y - m_last.y, 0.0F};
		m_last.x = current.x;
		m_last.y = current.y;
		return delta;
	}

private:
	/// What the gesture turned out to be
	enum class Kind : u8 {
		none,                                                ///< Hasn't moved
		pan,                                                 ///< Two fingers sliding
		pinch                                                ///< Fingers opening or closing
	};

	Kind m_kind = Kind::none;                              ///< What it is so far
	TrackpadTransform m_last {pinch_scale, 0.0F, 0.0F};    ///< Last transform taken
};

}
