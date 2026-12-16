set_xmakever("3.0.0")
set_project("AozoraPowerArmorManager")
set_version("1.0.1")
set_arch("x64")
set_languages("c++23")
set_warnings("allextra")
set_encodings("utf-8")
add_rules("mode.debug", "mode.releasedbg")
local commonlib = os.getenv("COMMONLIBF4_ROOT")
if commonlib == nil or commonlib == "" then
    raise("Set COMMONLIBF4_ROOT to the local CommonLibF4 xmake root.")
end
includes(commonlib)
target("AozoraPowerArmorManager", function()
    add_rules("commonlibf4.plugin", {
        name = "AozoraPowerArmorManager",
        author = "Aozora",
        plugin_template = "commonlibf4-plugin.cpp.in"
    })
    add_syslinks("winmm")
    add_files("src/**.cpp")
    add_includedirs("src")
end)
