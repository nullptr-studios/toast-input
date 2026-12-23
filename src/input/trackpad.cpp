/**
 * @file trackpad.cpp
 *
 * @ingroup api_ext_input
 */

#include "trackpad.hpp"

#include "trackpad_math.hpp"

#include <toast/extensions/extension.hpp>

#ifdef _WIN32

#include <Windows.h>
#include <array>
#include <atomic>
#include <commctrl.h>
#include <cstdint>
#include <directmanipulation.h>
#include <memory>
#include <mutex>
#include <toast/log.hpp>
#include <unordered_map>
#include <vector>
#include <wrl/client.h>

extern "C" TOAST_EXTENSION_EXPORT void toast_trackpad_destroy(u64 handle) noexcept;

#ifndef DM_POINTERHITTEST
/// Message for a new touchpad contact, missing from older Windows SDKs
#define DM_POINTERHITTEST 0x0250
#endif

namespace input::trackpad::_detail {

using Microsoft::WRL::ComPtr;

/// Side of the fake viewport we give DirectManipulation, we only want its gestures
constexpr LONG k_fake_viewport = 10000;
/// Id of our window hook, "TOASTTPD" in ASCII
constexpr UINT_PTR k_subclass_id = 0x544F415354545044ull;

struct ViewportState;

/**
 * @brief Receives DirectManipulation's callbacks for a tracker and passes them to its ViewportState
 *
 * Reference counted as COM wants. The state outlives it, since destroying a tracker removes the handler
 * first.
 */
class ViewportHandler final : public IDirectManipulationViewportEventHandler {
public:
	/**
	 * @brief Makes the handler with one reference
	 * @param owner  State to report to
	 */
	explicit ViewportHandler(ViewportState* owner) : m_owner(owner) { }

	/**
	 * @brief COM's cast
	 * @param iid     Interface asked for
	 * @param object  Receives the pointer, with a reference added
	 * @return `S_OK`, `E_NOINTERFACE` or `E_POINTER`
	 */
	auto STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) -> HRESULT override;

	/**
	 * @brief Adds a reference
	 * @return The new count
	 */
	auto STDMETHODCALLTYPE AddRef() -> ULONG override { return ++m_refs; }

	/**
	 * @brief Drops a reference, the last one deletes the handler
	 * @return The new count
	 */
	auto STDMETHODCALLTYPE Release() -> ULONG override {
		const auto refs = --m_refs;
		if (refs == 0) {
			delete this;
		}
		return refs;
	}

	/**
	 * @brief Remembers the status, and starts a new gesture when one ends
	 * @param viewport  The fake viewport
	 * @param current   New status
	 * @param previous  Old status
	 * @return `S_OK`
	 */
	auto STDMETHODCALLTYPE OnViewportStatusChanged(
	    IDirectManipulationViewport* viewport, DIRECTMANIPULATION_STATUS current, DIRECTMANIPULATION_STATUS previous
	) -> HRESULT override;

	/**
	 * @brief Not used
	 * @return `S_OK`
	 */
	auto STDMETHODCALLTYPE OnViewportUpdated(IDirectManipulationViewport*) -> HRESULT override { return S_OK; }

	/**
	 * @brief Takes a new transform
	 * @param content  Has the transform
	 * @return `S_OK`
	 */
	auto STDMETHODCALLTYPE OnContentUpdated(IDirectManipulationViewport*, IDirectManipulationContent* content) -> HRESULT override;

private:
	std::atomic<ULONG> m_refs {1};    ///< References
	ViewportState* m_owner;           ///< State to report to
};

/// A tracker: a fake DirectManipulation viewport and the movement nobody has drained yet
struct ViewportState {
	ComPtr<IDirectManipulationViewport> viewport;               ///< The fake viewport
	ComPtr<IDirectManipulationUpdateManager> update_manager;    ///< Pumps the callbacks
	ComPtr<ViewportHandler> handler;                            ///< Our callbacks
	DWORD handler_cookie = 0;                                   ///< To remove the handler
	bool inverted = false;                                      ///< Scroll direction when it was created

	/// Client area that takes gestures, guarded by g_mutex
	RECT hit_rect {0, 0, 0, 0};

	std::mutex mutex;                                       ///< Guards the two below
	input::TrackpadGesture gesture;                         ///< Current gesture
	input::TrackpadDelta accumulated {0.0F, 0.0F, 0.0F};    ///< Movement since the last drain

	/// Last status, a gesture is running or gliding to a stop or neither
	std::atomic<DIRECTMANIPULATION_STATUS> status {DIRECTMANIPULATION_BUILDING};

	/**
	 * @brief Ends the gesture and puts the fake viewport back to where it started
	 * @param v  The fake viewport
	 */
	void resetGesture(IDirectManipulationViewport* v) {
		std::scoped_lock lock(mutex);
		if (gesture.started()) {
			v->ZoomToRect(0.0F, 0.0F, static_cast<f32>(k_fake_viewport), static_cast<f32>(k_fake_viewport), FALSE);
		}
		gesture.reset();
	}

	/**
	 * @brief Adds a new transform to the movement
	 * @param content  Has the transform
	 */
	void acceptTransform(IDirectManipulationContent* content) {
		std::array<f32, 6> matrix {};
		if (FAILED(content->GetContentTransform(matrix.data(), static_cast<DWORD>(matrix.size())))) {
			return;
		}

		const input::TrackpadTransform current {
		  matrix[0] * input::TrackpadGesture::pinch_scale,
		  matrix[4],
		  matrix[5],
		};

		std::scoped_lock lock(mutex);
		const auto delta = gesture.accept(current);
		accumulated.dx += delta.dx;
		accumulated.dy += delta.dy;
		accumulated.zoom += delta.zoom;
	}
};

auto ViewportHandler::QueryInterface(REFIID iid, void** object) -> HRESULT {
	if (!object) {
		return E_POINTER;
	}
	if (iid == __uuidof(IUnknown) || iid == __uuidof(IDirectManipulationViewportEventHandler)) {
		*object = static_cast<IDirectManipulationViewportEventHandler*>(this);
		AddRef();
		return S_OK;
	}
	*object = nullptr;
	return E_NOINTERFACE;
}

auto ViewportHandler::OnViewportStatusChanged(
    IDirectManipulationViewport* viewport, DIRECTMANIPULATION_STATUS current, DIRECTMANIPULATION_STATUS previous
) -> HRESULT {
	m_owner->status = current;
	if (current == previous) {
		return S_OK;
	}

	if (previous == DIRECTMANIPULATION_ENABLED || current == DIRECTMANIPULATION_READY ||
	    (previous == DIRECTMANIPULATION_INERTIA && current != DIRECTMANIPULATION_INERTIA)) {
		m_owner->resetGesture(viewport);
	}
	return S_OK;
}

auto ViewportHandler::OnContentUpdated(IDirectManipulationViewport*, IDirectManipulationContent* content) -> HRESULT {
	m_owner->acceptTransform(content);
	return S_OK;
}

/// What the trackers of a window share
struct WindowHost {
	HWND window = nullptr;                                                ///< The window
	ComPtr<IDirectManipulationManager> manager;                           ///< DirectManipulation for this window
	ComPtr<IDirectManipulationUpdateManager> update_manager;              ///< Pumps the callbacks
	std::unordered_map<u64, std::shared_ptr<ViewportState>> viewports;    ///< Trackers by handle
	bool com_initialized = false;                                         ///< We have to uninitialize COM
};

/// Guards the two maps and every hit_rect
std::mutex g_mutex;
std::unordered_map<HWND, std::shared_ptr<WindowHost>> g_hosts;    ///< Hooked windows
/// Trackers by handle, with their window
std::unordered_map<u64, std::pair<HWND, std::shared_ptr<ViewportState>>> g_viewports;
std::atomic_uint64_t g_next_handle = 1;    ///< Next handle, 0 is never one

/**
 * @brief Reads the touchpad's scroll direction from the registry
 * @return True when it's set to "down motion scrolls down"
 */
auto scrollInverted() -> bool {
	DWORD value = 1;
	DWORD size = sizeof(value);
	const auto status = RegGetValueW(
	    HKEY_CURRENT_USER,
	    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\PrecisionTouchPad\\",
	    L"ScrollDirection",
	    RRF_RT_REG_DWORD,
	    nullptr,
	    &value,
	    &size
	);
	return status == ERROR_SUCCESS && value == 0;
}

/**
 * @brief Finds a tracker
 * @param handle  Its handle
 * @return The tracker, or null
 */
auto lookup(u64 handle) -> std::shared_ptr<ViewportState> {
	std::scoped_lock lock(g_mutex);
	auto it = g_viewports.find(handle);
	return it == g_viewports.end() ? nullptr : it->second.second;
}

/**
 * @brief Gives a touchpad contact to the tracker under it, so DirectManipulation follows the fingers
 * @param window      Window that got it
 * @param pointer_id  The contact
 */
void claimContact(HWND window, UINT32 pointer_id) {
	POINTER_INPUT_TYPE type {};
	if (!GetPointerType(pointer_id, &type) || type != PT_TOUCHPAD) {
		return;
	}

	POINTER_INFO info {};
	if (!GetPointerInfo(pointer_id, &info)) {
		return;
	}
	POINT point = info.ptPixelLocation;
	ScreenToClient(window, &point);

	std::shared_ptr<ViewportState> target;
	{
		std::scoped_lock lock(g_mutex);
		auto host_it = g_hosts.find(window);
		if (host_it == g_hosts.end()) {
			return;
		}
		for (const auto& [_, state] : host_it->second->viewports) {
			if (PtInRect(&state->hit_rect, point)) {
				target = state;
				break;
			}
		}
	}

	if (target) {
		target->viewport->SetContact(pointer_id);
	}
}

/// Sent to the host window to run toast_trackpad_destroy(wparam) on the thread that owns it
const UINT k_destroy_message = RegisterWindowMessageW(L"toast.trackpad.destroy");

/**
 * @brief Our hook in the window's messages
 * @param window   The window
 * @param message  The message
 * @param wparam   Its first parameter
 * @param lparam   Its second parameter
 * @return 0 for our own message, otherwise what the next procedure returns
 */
auto CALLBACK subclassProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR, DWORD_PTR) -> LRESULT {
	if (message == k_destroy_message && k_destroy_message != 0) {
		// removing the subclass from inside its own proc is allowed
		toast_trackpad_destroy(static_cast<u64>(wparam));
		return 0;
	}
	if (message == DM_POINTERHITTEST) {
		claimContact(window, GET_POINTERID_WPARAM(wparam));
	}
	return DefSubclassProc(window, message, wparam, lparam);
}

/**
 * @brief Starts DirectManipulation on a window and hooks its messages
 * @param window  The window
 * @return The host, or null if Windows refused
 */
auto createHost(HWND window) -> std::shared_ptr<WindowHost> {
	const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	if (FAILED(init) && init != RPC_E_CHANGED_MODE) {
		return {};
	}

	auto host = std::make_shared<WindowHost>();
	host->window = window;
	host->com_initialized = init == S_OK || init == S_FALSE;

	const auto fail = [&host]() -> std::shared_ptr<WindowHost> {
		if (host->com_initialized) {
			CoUninitialize();
		}
		return {};
	};

	if (FAILED(CoCreateInstance(
	        CLSID_DirectManipulationManager, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(host->manager.ReleaseAndGetAddressOf())
	    ))) {
		return fail();
	}
	if (FAILED(host->manager->GetUpdateManager(IID_PPV_ARGS(host->update_manager.ReleaseAndGetAddressOf()))) ||
	    FAILED(host->manager->Activate(window))) {
		return fail();
	}

	SetWindowSubclass(window, subclassProc, k_subclass_id, 0);
	return host;
}

}

using namespace input::trackpad::_detail;

extern "C" {

/**
 * @brief Tells whether Windows has DirectManipulation, not whether there's a touchpad
 * @return 1 or 0
 */
TOAST_EXTENSION_EXPORT auto toast_trackpad_supported() noexcept -> i32 {
	auto* const module = LoadLibraryW(L"directmanipulation.dll");
	if (!module) {
		return 0;
	}
	FreeLibrary(module);
	return 1;
}

/**
 * @brief Starts tracking gestures over a window
 *
 * Nothing is reported until toast_trackpad_set_rect() gives it an area. Call it from the thread that owns
 * the window.
 *
 * @param native_window  The `HWND`
 * @return Handle for the other functions, 0 if it failed
 */
TOAST_EXTENSION_EXPORT auto toast_trackpad_create(void* native_window) noexcept -> u64 {
	try {
		auto* window = static_cast<HWND>(native_window);
		if (!window || !IsWindow(window)) {
			return 0;
		}

		std::scoped_lock lock(g_mutex);
		auto host_it = g_hosts.find(window);
		std::shared_ptr<WindowHost> host;
		if (host_it == g_hosts.end()) {
			host = createHost(window);
			if (!host) {
				return 0;
			}
			g_hosts.emplace(window, host);
		} else {
			host = host_it->second;
		}

		auto state = std::make_shared<ViewportState>();
		state->update_manager = host->update_manager;
		state->inverted = scrollInverted();
		if (FAILED(host->manager->CreateViewport(nullptr, window, IID_PPV_ARGS(state->viewport.ReleaseAndGetAddressOf())))) {
			return 0;
		}

		const auto config = DIRECTMANIPULATION_CONFIGURATION_INTERACTION | DIRECTMANIPULATION_CONFIGURATION_TRANSLATION_X |
		                    DIRECTMANIPULATION_CONFIGURATION_TRANSLATION_Y | DIRECTMANIPULATION_CONFIGURATION_TRANSLATION_INERTIA |
		                    DIRECTMANIPULATION_CONFIGURATION_SCALING;

		state->handler.Attach(new ViewportHandler(state.get()));
		const RECT rect {0, 0, k_fake_viewport, k_fake_viewport};
		if (FAILED(state->viewport->ActivateConfiguration(config)) ||
		    FAILED(state->viewport->SetViewportOptions(DIRECTMANIPULATION_VIEWPORT_OPTIONS_MANUALUPDATE)) ||
		    FAILED(state->viewport->AddEventHandler(window, state->handler.Get(), &state->handler_cookie)) ||
		    FAILED(state->viewport->SetViewportRect(&rect)) || FAILED(state->viewport->Enable())) {
			return 0;
		}

		const auto handle = g_next_handle++;
		host->viewports.emplace(handle, state);
		g_viewports.emplace(handle, std::make_pair(window, state));
		return handle;
	} catch (...) { return 0; }
}

/**
 * @brief Stops tracking and unhooks the window after its last tracker, from any thread
 * @param handle  The tracker, unknown ones are ignored
 */
TOAST_EXTENSION_EXPORT void toast_trackpad_destroy(u64 handle) noexcept {
	try {
		// SetWindowSubclass, RemoveWindowSubclass and the DirectManipulation/COM calls only work on the thread
		// that owns the window. A hot reload destroys from the engine thread: the removal failed silently, the
		// subclass outlived the unloaded DLL and the next message to the editor window jumped into freed code.
		// So from any other thread the destroy is handed to the window's own thread
		HWND owner = nullptr;
		{
			std::scoped_lock lock(g_mutex);
			if (auto it = g_viewports.find(handle); it != g_viewports.end()) {
				owner = it->second.first;
			}
		}
		if (owner != nullptr && IsWindow(owner) && GetWindowThreadProcessId(owner, nullptr) != GetCurrentThreadId()) {
			DWORD_PTR result = 0;
			if (k_destroy_message != 0 &&
			    SendMessageTimeoutW(
			        owner, k_destroy_message, static_cast<WPARAM>(handle), 0, SMTO_BLOCK | SMTO_ABORTIFHUNG, 5000, &result
			    ) != 0) {
				return;
			}
			TOAST_WARN("Trackpad", "the window's thread didn't answer; removing the trackpad hook from this thread instead");
		}

		std::shared_ptr<WindowHost> host;
		std::shared_ptr<ViewportState> state;
		HWND window = nullptr;
		bool host_empty = false;
		{
			std::scoped_lock lock(g_mutex);
			auto it = g_viewports.find(handle);
			if (it == g_viewports.end()) {
				return;
			}
			window = it->second.first;
			state = it->second.second;
			g_viewports.erase(it);

			auto host_it = g_hosts.find(window);
			if (host_it != g_hosts.end()) {
				host = host_it->second;
				host->viewports.erase(handle);
				host_empty = host->viewports.empty();
				if (host_empty) {
					g_hosts.erase(host_it);
				}
			}
		}

		if (state->viewport) {
			state->viewport->Stop();
			if (state->handler_cookie) {
				state->viewport->RemoveEventHandler(state->handler_cookie);
			}
			state->viewport->Abandon();
		}
		state->handler.Reset();
		state->viewport.Reset();
		state->update_manager.Reset();

		if (host && host_empty) {
			host->manager->Deactivate(window);
			RemoveWindowSubclass(window, subclassProc, k_subclass_id);
			host->update_manager.Reset();
			host->manager.Reset();
			if (host->com_initialized) {
				CoUninitialize();
			}
		}
	} catch (...) { TOAST_WARN("Trackpad", "toast_trackpad_destroy: unexpected exception"); }
}

/**
 * @brief Sets the area that takes gestures
 * @param handle  The tracker
 * @param x       Left, in client pixels
 * @param y       Top
 * @param width   Width
 * @param height  Height
 */
TOAST_EXTENSION_EXPORT void toast_trackpad_set_rect(u64 handle, i32 x, i32 y, i32 width, i32 height) noexcept {
	try {
		std::scoped_lock lock(g_mutex);
		auto it = g_viewports.find(handle);
		if (it == g_viewports.end()) {
			return;
		}
		it->second.second->hit_rect = RECT {x, y, x + width, y + height};
	} catch (...) { TOAST_WARN("Trackpad", "toast_trackpad_set_rect: unexpected exception"); }
}

/**
 * @brief Lets a running gesture report its movement, once a frame before draining
 * @param handle  The tracker
 */
TOAST_EXTENSION_EXPORT void toast_trackpad_update(u64 handle) noexcept {
	try {
		auto state = lookup(handle);
		if (!state || !state->update_manager) {
			return;
		}
		const auto status = state->status.load();
		if (status == DIRECTMANIPULATION_RUNNING || status == DIRECTMANIPULATION_INERTIA) {
			state->update_manager->Update(nullptr);
		}
	} catch (...) { TOAST_WARN("Trackpad", "toast_trackpad_update: unexpected exception"); }
}

/**
 * @brief Takes the movement since the last call
 * @param handle  The tracker
 * @param[out] out_state  Receives it, untouched when there was none
 * @return 1 if something moved
 */
TOAST_EXTENSION_EXPORT auto toast_trackpad_drain(u64 handle, toast_trackpad_state* out_state) noexcept -> i32 {
	if (!out_state) {
		return 0;
	}
	try {
		auto state = lookup(handle);
		if (!state) {
			return 0;
		}

		std::scoped_lock lock(state->mutex);
		if (state->accumulated.dx == 0.0F && state->accumulated.dy == 0.0F && state->accumulated.zoom == 0.0F) {
			return 0;
		}
		out_state->pan_x = state->accumulated.dx;
		out_state->pan_y = state->accumulated.dy;
		out_state->zoom = state->accumulated.zoom;
		out_state->inverted = state->inverted ? 1 : 0;
		state->accumulated = {0.0F, 0.0F, 0.0F};
		return 1;
	} catch (...) { return 0; }
}

/**
 * @brief Tells whether a gesture is going on, gliding to a stop included
 * @param handle  The tracker
 * @return 1 or 0
 */
TOAST_EXTENSION_EXPORT auto toast_trackpad_active(u64 handle) noexcept -> i32 {
	try {
		auto state = lookup(handle);
		if (!state) {
			return 0;
		}
		const auto status = state->status.load();
		return status == DIRECTMANIPULATION_RUNNING || status == DIRECTMANIPULATION_INERTIA ? 1 : 0;
	} catch (...) { return 0; }
}
}

namespace input::trackpad {

void shutdown() {
	std::vector<u64> handles;
	{
		std::scoped_lock lock(g_mutex);
		for (const auto& [handle, _] : g_viewports) {
			handles.push_back(handle);
		}
	}
	for (const u64 handle : handles) {
		toast_trackpad_destroy(handle);
	}
}

}

#endif
