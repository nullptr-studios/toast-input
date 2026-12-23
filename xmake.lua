--[[
 * @file xmake.lua
 * @author Xein
 * @date 12 Dec 2026
]]

set_project("toast-input")
set_xmakever("3.0.0")
add_rules("mode.debug", "mode.releasedbg", "mode.release")

includes(path.join(os.getenv("TOAST_SDK"), "xmake"))

-- engine keeps its own SDL private so extensions link theirs
add_requires("libsdl3")

target("input", function()
	add_rules("toast.extension")
	add_toast_public_headers("input/input_events.hpp", "input/value.hpp")
	add_files("src/**.cpp")
	add_packages("libsdl3")

	-- the precision touchpad of Windows
	if is_plat("windows") then
		add_syslinks("comctl32", "ole32", "user32", "advapi32")
	else
		remove_files("src/input/trackpad.cpp")
	end
end)
