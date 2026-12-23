/**
 * @file icontroller.hpp
 * @author Xein
 * @date 21 Jun 2026
 * @brief Base of the nodes that feed input to other nodes
 * @ingroup api_ext_input
 */

#pragma once

#include <string>
#include <string_view>
#include <toast/world/node.hpp>

namespace input {

/**
 * @brief Remembers the device the player used last, hidden from the editor's node list
 *
 * @see input::PlayerController
 *
 * @ingroup api_ext_input
 */
class [[ToastNode, Hidden]] INPUT_API IController : public toast::Node {
public:
	/**
	 * @brief Returns the last device the player used while this node was playing
	 * @return Device prefix like `keyboard`, empty until something is used
	 */
	[[nodiscard]]
	auto lastInputType() const noexcept -> std::string_view {
		return m_last_input_type;
	}

	/**
	 * @brief Returns that device's own name
	 * @return The name, like `controller, xbox`
	 */
	[[nodiscard]]
	auto lastInputName() const noexcept -> std::string_view {
		return m_last_input_name;
	}

protected:
	/// Starts listening to LastInputType
	void init();

	std::string m_last_input_type;    ///< Device prefix
	std::string m_last_input_name;    ///< The device's own name
};

}
