set_xmakever("3.1.2")
set_project("Vulkan RT")

-- Compile modes
add_rules("mode.debug", "mode.release", "mode.releasedbg")

-- Compile policies
set_policy("build.warning", true)
set_policy("build.intermediate_directory", false)
set_policy("run.autobuild", true)
set_policy("package.sync_requires_to_deps", true)

-- Compile settings
set_encodings("utf-8")
set_warnings("all", "pedantic", "extra")
set_languages("c++23")

if is_arch("x86_64") then
	add_vectorexts("avx2")
end

-- GCC false warning
if is_plat("linux") then
	add_cxxflags("-Wno-maybe-uninitialized")
	add_cxxflags("-Wno-uninitialized")
	add_cxxflags("-Wno-stringop-overflow")
	add_cxxflags("-Wno-array-bounds")
end

-- I hate <windows.h> :-(
-- Stop defining min and max pls...
if is_plat("windows") then
	add_defines("NOMINMAX")
end

-- Linux atomic
if is_plat("linux") then
	add_syslinks("atomic")
end

-- Third-party packages

-- > Vulkan

local vulkan_version = "v1.4.351"

local vulkan_hpp_macro = {
	"VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1",
	"VULKAN_HPP_ENABLE_DYNAMIC_LOADER_TOOL=0",
	"VULKAN_HPP_NO_EXCEPTIONS", 
	"VULKAN_HPP_NO_STRUCT_CONSTRUCTORS", 
	"VULKAN_HPP_ASSERT_ON_RESULT=bool",
	"VULKAN_HPP_USE_STD_EXPECTED"
}

local vulkan_hpp_cxflags = {}
for _, v in ipairs(vulkan_hpp_macro) do
	table.insert(vulkan_hpp_cxflags, "-D" .. v)
end
if is_mode("debug", "asan") then
	table.insert(vulkan_hpp_cxflags, "-UNDEBUG")
else
	table.insert(vulkan_hpp_cxflags, "-DNDEBUG")
end

add_requires(string.format("vulkan-headers[system=n] %s", vulkan_version))
add_requires(string.format("vulkan-hpp %s", vulkan_version), {
	configs = {
		modules = true,
		cxflags = vulkan_hpp_cxflags,
	},
})

add_requires("vulkan-memory-allocator 3.3.0")

-- > Utilities
add_requires(
	"doctest 2.4.12",
	"argparse v3.2",
	"libassert[magic_enum=n] v2.2.1",
	"nlohmann_json v3.12.0",
	"cppcodec 2022.09.07"
)
-- > IO
add_requires(
	"mio 2023.3.3"
)
-- > Threading
add_requires(
	"libcoro v0.16.0"
)
-- > Graphics
add_requires(
	"libsdl3 3.4.2",
	"glm[modules=y] 1.0.2",
	"imgui[sdl3,freetype,vulkan_no_proto] v1.92.6-docking"
)

-- > Extra configurations
add_requireconfs("**libdwarf", {version = "2.3.2", override = true, system = false})

-- Global defines
add_defines(
	"GLM_FORCE_DEPTH_ZERO_TO_ONE", 
	"GLM_ENABLE_EXPERIMENTAL",
	"GLM_GTC_INLINE_NAMESPACE",
	"GLM_EXT_INLINE_NAMESPACE",
	"GLM_GTX_INLINE_NAMESPACE"
)

add_defines(
	"VK_NO_PROTOTYPES",
	"VMA_DYNAMIC_VULKAN_FUNCTIONS",
	table.unpack(vulkan_hpp_macro)
)

-- Rules
includes("rule")

-- Targets
includes(
	"common",
	"image",
	"graphics",
	"model",
	"shader", 
	"render",
	"project"
)
