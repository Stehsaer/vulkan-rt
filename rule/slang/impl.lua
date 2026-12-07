import("lib.detect.find_program")
import("core.project.depend")
import("utils.progress")
import("core.project.config")
import("core.project.project")
import("core.base.binutils")
import("string2cppid")

local rule_name = "compile.slang"

-- Gets fixed paths for files
function _get_path(target)
	local root_path = path.join(target:autogendir(), rule_name, config.get("mode"))
	local gen_header_root_path = path.join(root_path, "include")
	local gen_header_path = path.join(gen_header_root_path, "shader")
	local gen_temp_path = path.join(root_path, "src")

	return {
		header_root = gen_header_root_path,
		header = gen_header_path,
		temp = gen_temp_path,
	}
end

-- Finds compiler
function _get_tools()
	local tools = {
		slangc = find_program("slangc", {check="--help"}),
	}

	assert(tools.slangc, "Slang compiler not found, see README")

	return tools
end

-- Generates file paths from source file and fixed file paths
function _get_filepaths(target, paths, source_path)
	local fileconfig = target:fileconfig(source_path)
	
	local base_name = path.basename(source_path)
	local module_name = string.gsub(base_name, "[%.%-]", "_")
	local base_dir = path.absolute(fileconfig and fileconfig.base_dir or path.directory(source_path))
	local abs_directory = path.absolute(path.directory(source_path))
	local rel_directory = path.relative(abs_directory, base_dir)

	local spv_temp_path = path.join(paths.temp, rel_directory, base_name .. ".spv") 			
	local header_output_path = path.join(paths.header, rel_directory, base_name .. ".hpp")
	local object_output_path = target:objectfile(source_path)

	return {
		source = source_path,
		spv = spv_temp_path,
		header = header_output_path,
		object = object_output_path,
		varname = module_name,
		rel_directory = rel_directory
	}
end

-- Parse `.d` files from slang compiler
function _parse_dependencies(line)
	local deps = {}

	local colon_pos = string.find(line, ":")
	if not colon_pos then
		return deps
	end

	local deps_str = string.sub(line, colon_pos + 1)

	deps_str = deps_str
		:gsub(".*?:", "") 
		:match("^%s*(.-)%s*$") or ""

	for dep in deps_str:gmatch('"(.+)"') do
		dep = dep:gsub('^"(.*)"$', '%1')
		if dep ~= "" then
			table.insert(deps, dep)
		end
	end

	for dep in deps_str:gmatch("([^%s]+)") do
		dep = dep:gsub('^"(.*)"$', '%1')
		if dep ~= "" and dep:find("\"") == nil then
			table.insert(deps, dep)
		end
	end

	return deps
end

-- Iterates through slang dependency
function _iterate_deps(scope, dep, deps_set, includedirs)
    if deps_set[dep] then
		return
	end

	local dep_target = scope[dep]
	if not dep_target then
		raise("Slang dependency '%s' not found", dep)
	end

	deps_set[dep] = true
	local moduledirs = dep_target:get("moduledirs") or {}
	for _, moduledir in ipairs(moduledirs) do
		table.insert(includedirs, moduledir)
	end

	for _, dep in ipairs(dep_target:get("deps") or {}) do
		_iterate_deps(scope, dep, deps_set, includedirs)
	end
end

-- Finds slang include paths
function _find_includedirs(target)
	local primary_deps = target:get("slang_deps") or {}
	local slang_scope = project.scope("slang")

	if type(primary_deps) ~= "table" then
		primary_deps = {primary_deps}
	end

	-- Iterate over all dependencies and collect their moduledirs, while avoiding duplicates
	local deps_set = {}
	local includedirs = {}
	for _, dep in ipairs(primary_deps) do
		_iterate_deps(slang_scope, dep, deps_set, includedirs)
	end

	return includedirs
end

-- Compile file into SPIR-V
function _compile_spv(tools, files, debug, include_dirs)
	local generic_opt_flags = debug and {"-O0", "-g3"} or {"-O3", "-g3"}

	local fine_opt_flags = debug and {} or {
		"-fp-mode", "fast",
		"-Xspirv-opt", "-O"
	}

	local compile_flags = {
		"-target", "spirv",
		"-profile", "spirv_1_4+all",
		"-emit-spirv-directly",
		"-matrix-layout-column-major",
		"-fvk-invert-y",
		"-fvk-use-c-layout",
		"-fvk-use-entrypoint-name"
	}

	local include_flags = {}
	for _, dir in ipairs(include_dirs) do
		table.insert(include_flags, "-I")
		table.insert(include_flags, dir)
	end

	os.vrunv(tools.slangc, table.join(
		compile_flags, 
		generic_opt_flags,
		fine_opt_flags,
		include_flags, 
		{
			"-o", files.spv,
			"-depfile", files.spv .. ".d",
			"--",
			files.source
		}
	))
end

function _encode_target_name(target)
	return string2cppid.encode(target:name())
end

function load_rule(target)
	local paths = _get_path(target)
	local public_include = target:extraconf("rules", rule_name, "public") or false
	target:add("includedirs", paths.header_root, {public=public_include})
end

function prepare_file(target, source_path, opt)

	local paths = _get_path(target)

	local tools = _get_tools()
	local files = _get_filepaths(target, paths, source_path)

	if not os.exists(path.directory(files.spv)) then
		os.mkdir(path.directory(files.spv))
	end

	if not os.exists(path.directory(files.header)) then
		os.mkdir(path.directory(files.header))
	end

	local dependencies = os.exists(files.spv .. ".d") and _parse_dependencies(io.readfile(files.spv .. ".d")) or {}
	
	local target_name = _encode_target_name(target)
	local symbol_name = format("_asset_shader_%s_%s", target_name, string2cppid.encode(files.source))
	local additional_namespace = 
		files.rel_directory ~= "." 
		and ("::" .. files.rel_directory:gsub("[/\\]", "::"):gsub("[%.%-]", "_")) 
		or ""

	local header_file_template = io.readfile(path.join(os.projectdir(), "rule", "slang", "header.txt"))

	local header_file_content = format(
		header_file_template, 
		symbol_name, 
		symbol_name, 
		additional_namespace,
		files.varname, 
		symbol_name, 
		symbol_name
	);

	depend.on_changed(function ()
		if not os.isfile(files.header) or io.readfile(files.header) ~= header_file_content then
			io.writefile(files.header, header_file_content)
		end
	end,{
		files = files.source,
		dependfile = target:dependfile(files.source.. ".header-gen"),
		changed = target:is_rebuilt() or not os.exists(files.header)
	})
end

function build_file(target, source_path, opt)
	
	local paths = _get_path(target)
	local tools = _get_tools()
	local files = _get_filepaths(target, paths, source_path)
	local include_dirs = _find_includedirs(target)
	local arch = target:arch()
	local plat = target:plat()

	local debug = target:extraconf("rules", rule_name, "debug") or config.mode() == "debug"
	local dependencies = os.exists(files.spv .. ".d") and _parse_dependencies(io.readfile(files.spv .. ".d")) or {}

	depend.on_changed(function() 
		progress.show(opt.progress, "${color.build.object}compiling.slang %s", source_path)
		_compile_spv(tools, files, debug, include_dirs)
		binutils.bin2obj(files.spv, files.object, {
			symbol_prefix = format("_asset_shader_%s_", _encode_target_name(target)),
			basename = string2cppid.encode(files.source),
			arch = arch,
			plat = plat
		})
	end, {
		files = table.join(dependencies, {files.source}),
		dependfile = target:dependfile(files.source .. ".source-gen"),
		changed = target:is_rebuilt() or not os.exists(files.object)
	})

	table.insert(target:objectfiles(), files.object)
end
