/**
 * @file icontroller.cpp
 *
 * @ingroup api_ext_input
 */

#include "icontroller.hpp"

#include <input/input_events.hpp>

namespace input {

void IController::init() {
	listener().subscribe<LastInputType>([this](const LastInputType& e) {
		if (!participatesIn(toast::NodeOwnerParticipation::runtime_input)) {
			return false;
		}
		m_last_input_name = e.name;
		m_last_input_type = e.device.empty() ? "none" : e.device;
		return false;
	});
}

}
