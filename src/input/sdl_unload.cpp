/**
 * @file sdl_unload.cpp
 *
 * @ingroup api_ext_input
 */

#include "sdl_unload.hpp"

#include <SDL3/SDL_init.h>
#include <toast/log.hpp>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace input {

namespace _detail {

#if defined(_WIN32)

/// Window classes SDL registers and may leave behind
constexpr const char* k_sdl_classes[] = {
  "SDL_HIDAPI_DEVICE_DETECTION",
  "SDL_HIDAPI_DEVICE_DETECTION_WINDOW",
  "Message",
  "SDLHelperWindowInputCatcher",
};

/**
 * @brief Returns the library this code is in
 * @return Its handle
 */
auto thisModule() -> HMODULE {
	HMODULE module = nullptr;
	GetModuleHandleExW(
	    GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
	    reinterpret_cast<LPCWSTR>(&thisModule),
	    &module
	);
	return module;
}

/**
 * @brief Tells whether an address belongs to a library
 * @param module   The library
 * @param address  Any address, null gives false
 * @return True if it's inside
 */
auto ownedBy(HMODULE module, const void* address) -> bool {
	HMODULE owner = nullptr;
	return address != nullptr &&
	       GetModuleHandleExW(
	           GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
	           static_cast<LPCWSTR>(address),
	           &owner
	       ) &&
	       owner == module;
}

/**
 * @brief Closes a window, from its own thread or by asking it to
 * @param window  The window
 * @return False if it's still there after half a second
 */
auto destroy(HWND window) -> bool {
	if (GetWindowThreadProcessId(window, nullptr) == GetCurrentThreadId()) {
		return DestroyWindow(window) != FALSE;
	}
	DWORD_PTR result = 0;
	SendMessageTimeoutW(window, WM_CLOSE, 0, 0, SMTO_BLOCK | SMTO_ABORTIFHUNG, 500, &result);
	return IsWindow(window) == FALSE;
}

/**
 * @brief Removes SDL's window classes that point into this library
 *
 * The engine has its own SDL with classes of the same names, those are left alone.
 */
void unregisterOwnClasses() {
	const HMODULE module = thisModule();
	const HINSTANCE exe = GetModuleHandleW(nullptr);
	for (const char* name : k_sdl_classes) {
		for (const HINSTANCE instance : {exe, static_cast<HINSTANCE>(module)}) {
			WNDCLASSEXA info {.cbSize = sizeof(WNDCLASSEXA)};
			if (!GetClassInfoExA(instance, name, &info) || !ownedBy(module, reinterpret_cast<const void*>(info.lpfnWndProc))) {
				continue;
			}
			// a class with windows cannot be unregistered
			for (HWND parent : {HWND_MESSAGE, static_cast<HWND>(nullptr)}) {
				while (HWND window = FindWindowExA(parent, nullptr, name, nullptr)) {
					if (!destroy(window)) {
						TOAST_WARN("Input", "SDL left a {} window that could not be destroyed", name);
						break;
					}
				}
			}
			if (UnregisterClassA(name, instance)) {
				TOAST_TRACE("Input", "unregistered the {} window class SDL left behind", name);
			} else {
				TOAST_WARN("Input", "the {} window class of SDL could not be unregistered ({})", name, GetLastError());
			}
		}
	}
}

#endif

}

using namespace _detail;

void releaseSdl() {
	SDL_Quit();
#if defined(_WIN32)
	unregisterOwnClasses();
#endif
}

}
