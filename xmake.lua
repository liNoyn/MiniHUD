add_rules("mode.debug", "mode.release")
set_license("LGPL-3.0-only")

add_repositories("levimc-repo https://github.com/LiteLDev/xmake-repo.git")

local miniHudVersion = "0.4.0"

-- MiniHUD is a client-side mod (like the original). The option is kept
-- because LeviBuildScript's link/pack rules read it; "client" is the only
-- accepted value.
option("target_type")
    set_default("client")
    set_showmenu(true)
    set_values("client")
option_end()

add_requires("levilamina 26.60.*", {configs = {target_type = get_config("target_type")}})
add_requires("levibuildscript")

if not has_config("vs_runtime") then
    set_runtimes("MD")
end

target("MiniHUD")
    add_shflags("/PDBALTPATH:%_PDB%", {force = true}) -- keeps the path of the build folder out of the DLL
    add_rules("@levibuildscript/linkrule")
    add_rules("@levibuildscript/modpacker", {modVersion = miniHudVersion})
    add_defines('MINIHUD_VERSION="' .. miniHudVersion .. '"')
    if is_plat("windows") then
        add_defines("NOMINMAX", "UNICODE", "_HAS_CXX23=1")
        set_exceptions("none") -- To avoid conflicts with /EHa.
        add_cxflags("/EHa", "/utf-8", "/W4", "/w44265", "/w44289", "/w44296", "/w45263", "/w44738", "/w45204")
        add_cxflags(
            "/EHs",
            "-Wno-microsoft-cast",
            "-Wno-invalid-offsetof",
            "-Wno-c++2b-extensions",
            "-Wno-microsoft-include",
            "-Wno-overloaded-virtual",
            "-Wno-ignored-qualifiers",
            "-Wno-missing-field-initializers",
            "-Wno-potentially-evaluated-expression",
            "-Wno-pragma-system-header-outside-header",
            {tools = {"clang_cl"}}
        )
        set_toolchains("clang-cl")
        -- Process memory for the Memory Usage info line.
        add_syslinks("psapi", "user32", "gdi32") -- user32: the clipboard of the text fields
    end
    add_packages("levilamina")
    set_kind("shared")
    set_languages("c++20")
    set_symbols("debug")
    add_headerfiles("src/**.h")
    add_files("src/**.cpp")
    add_includedirs("src", "third_party")
    after_build(function (target)
        local dest = path.join(os.projectdir(), "bin", target:name())
        os.mkdir(path.join(dest, "assets"))
        os.cp(path.join(os.projectdir(), "assets", "*"), path.join(dest, "assets"))
        os.cp(path.join(os.projectdir(), "COPYING"), dest)
        os.cp(path.join(os.projectdir(), "LICENSE"), dest)
        os.cp(path.join(os.projectdir(), "NOTICE.md"), dest)
        os.cp(path.join(os.projectdir(), "licenses"), dest)
    end)
