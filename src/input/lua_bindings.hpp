/**
 * @file lua_bindings.hpp
 * @author nullptr Studios
 * @date 28 Nov 2026
 * @brief Registers the `input` table and the events Lua can't get from reflection
 * @ingroup api_ext_input
 */

#pragma once

#include <toast/extensions/extension.hpp>

namespace input {

/**
 * @brief Fills the extension's Lua table: enums, types and functions
 * @param ctx  The input extension's context, the bindings are dropped with it
 *
 * @ingroup api_ext_input
 */
void bindLua(toast::ExtensionContext& ctx);

}
