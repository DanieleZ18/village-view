-- Based on levilamina-mod-template (CC0-1.0, LiteLDev). See THIRD_PARTY_NOTICES.md.
add_rules("mode.debug", "mode.release")

add_repositories("levimc-repo https://github.com/LiteLDev/xmake-repo.git")

option("target_type")
    set_default("client")
    set_showmenu(true)
    set_values("server", "client")
option_end()

-- Pinned to the LeviLamina release this mod is written against (client game 26.60.5).
add_requires("levilamina 26.60.12", {configs = {target_type = get_config("target_type")}})

add_requires("levibuildscript")

-- Same version LeviLamina 26.60.12 depends on.
add_requires("nlohmann_json v3.12.0")

if not has_config("vs_runtime") then
    set_runtimes("MD")
end

target("village-view")
    add_rules("@levibuildscript/linkrule")
    add_rules("@levibuildscript/modpacker")
    if is_plat("windows") then
        add_defines("NOMINMAX", "UNICODE", "_HAS_CXX23=1")
        set_exceptions("none") -- To avoid conflicts with /EHa.
        add_cxflags( "/EHa", "/utf-8", "/W4", "/w44265", "/w44289", "/w44296", "/w45263", "/w44738", "/w45204")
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
    add_packages("levilamina", "nlohmann_json")
    set_kind("shared")
    set_languages("c++20")
    set_symbols("debug")
    add_headerfiles("src/**.h")
    add_files("src/**.cpp")
    add_includedirs("src")

-- Host-side tests for src/core and the site logic (plain C++, no game headers): xmake build core-tests; xmake run core-tests
target("core-tests")
    set_kind("binary")
    set_default(false)
    if is_plat("windows") then
        add_defines("NOMINMAX", "UNICODE")
        add_cxflags("/utf-8", "/EHsc")
        set_toolchains("clang-cl")
    end
    set_languages("c++20")
    add_packages("nlohmann_json")
    add_files("src/core/**.cpp", "src/sites/IfdLogic.cpp", "tests/**.cpp")
    add_includedirs("src", "tests")
