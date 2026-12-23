/**
 * @file sdl_unload.hpp
 * @author nullptr Studios
 * @date 13 Dec 2026
 * @brief Clean shutdown of the extension's own copy of SDL
 * @ingroup api_ext_input
 */

#pragma once

namespace input {

/**
 * @brief Quits SDL and removes the windows and window classes it leaves behind on Windows
 *
 * Without it a hot reload crashes: Windows would still call window procedures inside the unloaded library.
 *
 * @ingroup api_ext_input
 */
void releaseSdl();

}
