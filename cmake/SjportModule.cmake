# [DR-1.0.1 #27] Port-target defaults, the module libraries and their dependency rule, and tests.
# TA-1.0.1 AD-1, AD-2, AD-4 (amended 2026-11-02), AD-7, §3; coding plan CP_27 S2, S3, S7.
include_guard(GLOBAL)

# ---------------------------------------------------------------------------------- sanitizers

# True when the C compiler is clang-cl (CMake reports it as Clang with the MSVC front end).
function(_sjport_is_clang_cl out)
    if(CMAKE_C_COMPILER_ID STREQUAL "Clang" AND CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        set(${out} TRUE PARENT_SCOPE)
    else()
        set(${out} FALSE PARENT_SCOPE)
    endif()
endfunction()

# Checks SJPORT_ASAN and SJPORT_UBSAN against the compiler, so that no option is silently
# ignored, and puts LLVM's ASan runtime beside the executables. VS 2019 ships same-named,
# incompatible clang_rt.asan files on the developer prompt's LIB and PATH, so the link takes
# LLVM's runtime by full path (sjport_target_defaults) and bin/ holds LLVM's DLL.
function(sjport_configure_sanitizers)
    if(NOT SJPORT_ASAN AND NOT SJPORT_UBSAN)
        return()
    endif()
    _sjport_is_clang_cl(clang_cl)
    if(NOT clang_cl)
        message(FATAL_ERROR
            "SJPORT_ASAN and SJPORT_UBSAN need clang-cl, not ${CMAKE_C_COMPILER_ID} "
            "(TA-1.0.1 AD-4, amended 2026-11-02: clang-cl-asan-ubsan is the one sanitizer build).")
    endif()
    if(SJPORT_UBSAN AND NOT SJPORT_ASAN)
        message(FATAL_ERROR
            "SJPORT_UBSAN needs SJPORT_ASAN "
            "(TA-1.0.1 AD-4, amended 2026-11-02: clang-cl-asan-ubsan is the one sanitizer build).")
    endif()
    execute_process(COMMAND "${CMAKE_C_COMPILER}" -print-resource-dir
        OUTPUT_VARIABLE resource_dir OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE result)
    file(TO_CMAKE_PATH "${resource_dir}" resource_dir)
    set(runtime_dir "${resource_dir}/lib/windows")
    set(runtime_dll "clang_rt.asan_dynamic-x86_64.dll")
    if(NOT result EQUAL 0 OR NOT EXISTS "${runtime_dir}/${runtime_dll}")
        message(FATAL_ERROR "LLVM's ASan runtime ${runtime_dll} not found in '${runtime_dir}'.")
    endif()
    set_property(GLOBAL PROPERTY SJPORT_SANITIZER_RUNTIME_DIR "${runtime_dir}")
    configure_file("${runtime_dir}/${runtime_dll}"
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${runtime_dll}" COPYONLY)
endfunction()

# ------------------------------------------------------------------------------ target defaults

# Applied to every port target (modules, sjport, tests) and never to SDL or utest, which keep
# their own flags (AD-2).
function(sjport_target_defaults target)
    # AD-1: C17 (CMake emits /std:c17 for cl and clang-cl).
    set_target_properties(${target} PROPERTIES
        C_STANDARD 17
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF)
    # AD-2: /W4 /WX on port code; /utf-8 because traceability comments cite "§".
    target_compile_options(${target} PRIVATE /W4 /WX /utf-8)
    _sjport_is_clang_cl(clang_cl)
    if(clang_cl)
        # AD-1's "no VLAs" fails the build here too (cl has no VLAs at all).
        target_compile_options(${target} PRIVATE -Wvla)
    endif()
    # [DR-1.0.1 #37] TA-1.0.1.1 AD-7: shutdown handlers are told apart by address (C17 6.5.9p6).
    # MSVC's Release link folds identical functions (/OPT:ICF), which would give two empty handlers
    # (the slot placeholders, the empty stubs) one address and let shutdown_unregister clear the
    # wrong slot. cl's link and lld-link take it; static libraries ignore link options.
    target_link_options(${target} PRIVATE /OPT:NOICF)
    if(SJPORT_ASAN)
        get_property(runtime_dir GLOBAL PROPERTY SJPORT_SANITIZER_RUNTIME_DIR)
        target_compile_options(${target} PRIVATE -fsanitize=address)
        # CMake links with lld-link directly, so the inputs clang-cl's driver adds for
        # -fsanitize=address with /MD are given here (UBSan's handlers live in the ASan runtime).
        # Link options apply to executables only; static libraries ignore them.
        target_link_options(${target} PRIVATE
            "/LIBPATH:${runtime_dir}"
            "/INCREMENTAL:NO"
            "${runtime_dir}/clang_rt.asan_dynamic-x86_64.lib"
            "/INCLUDE:__asan_seh_interceptor"
            "/WHOLEARCHIVE:${runtime_dir}/clang_rt.asan_dynamic_runtime_thunk-x86_64.lib")
    endif()
    if(SJPORT_UBSAN)
        # No recovery: undefined behaviour fails the test that runs into it.
        target_compile_options(${target} PRIVATE
            -fsanitize=undefined -fno-sanitize-recover=undefined)
    endif()
    if(SJPORT_REPLAY)
        target_compile_definitions(${target} PRIVATE SJPORT_REPLAY)
    endif()
    if(SJPORT_TRACE)
        target_compile_definitions(${target} PRIVATE SJPORT_TRACE)
    endif()
endfunction()

# --------------------------------------------------------------------------------- module rule

# TA-1.0.1 §3's dependency rule as data: the dependency patterns each module may link.
# "engine/*" is every path in SJPORT_ENGINE_MODULES (src/CMakeLists.txt); "*" is every module.
# The engine modules share the key ENGINE; sjport_check_module_graph keeps them acyclic.
set(SJPORT_RULE_app "*")
set(SJPORT_RULE_game_title "game/shared" "game/world" "persist" "audio" "engine/*")
set(SJPORT_RULE_game_space "game/shared" "game/world" "persist" "audio" "engine/*")
set(SJPORT_RULE_game_deck "game/shared" "game/world" "persist" "audio" "engine/*")
set(SJPORT_RULE_game_shared "game/world" "audio" "engine/*")
set(SJPORT_RULE_persist "game/world" "engine/*")
set(SJPORT_RULE_game_world "engine/*")
set(SJPORT_RULE_audio "engine/*" "host")
set(SJPORT_RULE_ENGINE "engine/*" "host")
set(SJPORT_RULE_host "")
set(SJPORT_RULE_host_win32 "")

# The rule-table key of a module path; stops configuration when the path is no §3 module.
function(_sjport_rule_key path out)
    if(path IN_LIST SJPORT_ENGINE_MODULES)
        set(key "ENGINE")
    else()
        string(REPLACE "/" "_" key "${path}")
    endif()
    if(NOT DEFINED SJPORT_RULE_${key}
            OR (key STREQUAL "ENGINE" AND NOT path IN_LIST SJPORT_ENGINE_MODULES))
        message(FATAL_ERROR "'${path}' is not a module of TA-1.0.1 §3.")
    endif()
    set(${out} "${key}" PARENT_SCOPE)
endfunction()

# sjport_add_module(<path> HEADERS <h>... SOURCES <c>... DEPS <path>...)
#
# Creates the static library sj_<path with / as _> of the §3 module <path> (AD-4), whose
# CMakeLists.txt sits in src/<path>/. Each listed public header gets a forwarding header under
# ${PROJECT_BINARY_DIR}/sjport_include/<target>/<path>/, the module's only PUBLIC include
# directory: a module sees "<path>/<h>" (AD-7) only for itself and the modules it links, and
# nothing adds src/ to an include path. Headers not listed stay private. DEPS are linked PRIVATE,
# so a static library passes them on as link-only: a module's dependencies' headers stay
# invisible to its dependants.
function(sjport_add_module path)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "HEADERS;SOURCES;DEPS")
    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR
            "sjport_add_module(${path}): unknown arguments ${arg_UNPARSED_ARGUMENTS}")
    endif()
    if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL "${PROJECT_SOURCE_DIR}/src/${path}")
        message(FATAL_ERROR "Module ${path} must be declared in src/${path}/ (TA-1.0.1 AD-7).")
    endif()
    _sjport_rule_key("${path}" key)
    set(dep_targets "")
    foreach(dep IN LISTS arg_DEPS)
        _sjport_rule_key("${dep}" dep_key)
        set(allowed FALSE)
        if(NOT dep STREQUAL path)
            foreach(pattern IN LISTS SJPORT_RULE_${key})
                if(pattern STREQUAL "*" OR pattern STREQUAL dep
                        OR (pattern STREQUAL "engine/*" AND dep IN_LIST SJPORT_ENGINE_MODULES))
                    set(allowed TRUE)
                endif()
            endforeach()
        endif()
        if(NOT allowed)
            message(FATAL_ERROR
                "Module ${path} may not depend on ${dep} (TA-1.0.1 §3 dependency rule).")
        endif()
        string(REPLACE "/" "_" dep_flat "${dep}")
        list(APPEND dep_targets "sj_${dep_flat}")
    endforeach()

    string(REPLACE "/" "_" flat "${path}")
    set(target "sj_${flat}")
    add_library(${target} STATIC ${arg_SOURCES})
    sjport_target_defaults(${target})

    set(include_root "${PROJECT_BINARY_DIR}/sjport_include/${target}")
    foreach(header IN LISTS arg_HEADERS)
        set(SJPORT_REAL_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/${header}")
        if(NOT EXISTS "${SJPORT_REAL_HEADER}")
            message(FATAL_ERROR "Module ${path}: public header ${header} not found.")
        endif()
        set(forward
            "/* Generated by cmake/SjportModule.cmake: public header of module ${path}. */\n"
            "#include \"@SJPORT_REAL_HEADER@\"\n")
        string(CONCAT forward ${forward})
        file(CONFIGURE OUTPUT "${include_root}/${path}/${header}" CONTENT "${forward}" @ONLY)
    endforeach()
    target_include_directories(${target} PUBLIC "${include_root}")
    target_link_libraries(${target} PRIVATE ${dep_targets})

    set_property(GLOBAL APPEND PROPERTY SJPORT_MODULES "${path}")
    set_property(GLOBAL PROPERTY SJPORT_MODULE_DEPS_${flat} "${arg_DEPS}")
endfunction()

# After every module is declared: each dependency names a declared module, and the module graph
# has no cycle (TA-1.0.1 §3: engine modules depend on one another without cycles).
function(sjport_check_module_graph)
    get_property(modules GLOBAL PROPERTY SJPORT_MODULES)
    foreach(module IN LISTS modules)
        string(REPLACE "/" "_" flat "${module}")
        get_property(deps GLOBAL PROPERTY SJPORT_MODULE_DEPS_${flat})
        foreach(dep IN LISTS deps)
            if(NOT dep IN_LIST modules)
                message(FATAL_ERROR "Module ${module} depends on ${dep}, which is not declared.")
            endif()
        endforeach()
    endforeach()
    # Kahn's algorithm: drop modules whose dependencies are all dropped until none is left.
    set(remaining ${modules})
    set(progress TRUE)
    while(remaining AND progress)
        set(progress FALSE)
        set(blocked "")
        foreach(module IN LISTS remaining)
            string(REPLACE "/" "_" flat "${module}")
            get_property(deps GLOBAL PROPERTY SJPORT_MODULE_DEPS_${flat})
            set(ready TRUE)
            foreach(dep IN LISTS deps)
                if(dep IN_LIST remaining)
                    set(ready FALSE)
                endif()
            endforeach()
            if(ready)
                set(progress TRUE)
            else()
                list(APPEND blocked "${module}")
            endif()
        endforeach()
        set(remaining ${blocked})
    endwhile()
    if(NOT remaining)
        return()
    endif()
    # What is left sits on a cycle or depends on one; drop the modules that no remaining module
    # depends on, so the message names the cycle.
    set(progress TRUE)
    while(progress)
        set(progress FALSE)
        set(needed "")
        foreach(module IN LISTS remaining)
            string(REPLACE "/" "_" flat "${module}")
            get_property(deps GLOBAL PROPERTY SJPORT_MODULE_DEPS_${flat})
            foreach(dep IN LISTS deps)
                if(dep IN_LIST remaining AND NOT dep IN_LIST needed)
                    list(APPEND needed "${dep}")
                endif()
            endforeach()
        endforeach()
        set(kept "")
        foreach(module IN LISTS remaining)
            if(module IN_LIST needed)
                list(APPEND kept "${module}")
            else()
                set(progress TRUE)
            endif()
        endforeach()
        set(remaining ${kept})
    endwhile()
    list(JOIN remaining ", " cycle)
    message(FATAL_ERROR "Dependency cycle among modules ${cycle} (TA-1.0.1 §3: without cycles).")
endfunction()

# ----------------------------------------------------------------------------------------- tests

# sjport_add_test(NAME <ctest name> SOURCES <c>... LINKS <targets>...)
#
# A utest executable built as port code and registered with CTest. It sees only the public
# headers of what it links.
function(sjport_add_test)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "NAME" "SOURCES;LINKS")
    if(arg_UNPARSED_ARGUMENTS OR NOT arg_NAME OR NOT arg_SOURCES)
        message(FATAL_ERROR "sjport_add_test: NAME and SOURCES are required")
    endif()
    string(REPLACE "." "_" target "test_${arg_NAME}")
    add_executable(${target} ${arg_SOURCES})
    sjport_target_defaults(${target})
    target_link_libraries(${target} PRIVATE utest ${arg_LINKS})
    add_test(NAME ${arg_NAME} COMMAND ${target})
    set_tests_properties(${arg_NAME} PROPERTIES TIMEOUT 30)
endfunction()
