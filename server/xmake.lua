-- MiniHUD-Server: the server side helper of the MiniHUD client mod (the
-- Bedrock counterpart of Servux). It sends the server side data (TPS, mob
-- counts, looked-at block / entity values, structures, villager trades) to
-- MiniHUD clients over a LeviLamina custom packet.
--
-- A separate xmake project because it is built against the server SDK:
--   cd server && xmake f -y && xmake -y
add_rules("mode.debug", "mode.release")
set_license("LGPL-3.0-only")

add_repositories("levimc-repo https://github.com/LiteLDev/xmake-repo.git")

local miniHudVersion = "0.4.0"

option("target_type")
    set_default("server")
    set_showmenu(true)
    set_values("server")
option_end()

add_requires("levilamina 26.60.0", {configs = {target_type = "server"}})
add_requires("levibuildscript")

if not has_config("vs_runtime") then
    set_runtimes("MD")
end

target("MiniHUD-Server")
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
    end
    add_packages("levilamina")
    set_kind("shared")
    set_languages("c++20")
    set_symbols("debug")
    add_headerfiles("src/**.h", "../src/common/**.h")
    add_files("src/**.cpp", "../src/common/**.cpp")
    add_includedirs("src", "../src")
    after_build(function (target)
        local dest = path.join(os.projectdir(), "bin", target:name())
        os.cp(path.join(os.projectdir(), "..", "COPYING"), dest)
        os.cp(path.join(os.projectdir(), "..", "LICENSE"), dest)
        os.cp(path.join(os.projectdir(), "..", "NOTICE.md"), dest)
        os.cp(path.join(os.projectdir(), "..", "licenses"), dest)
    end)
