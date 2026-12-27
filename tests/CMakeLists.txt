# Tests for the engine, run with ctest from the build folder (ctest --preset <preset>, or ctest in
# build/<preset>). There are three kinds:
#
# - Unit tests (unit/*.cpp), one executable built with Google Test. They need no window and no GL
#   context, so they test what runs without them: math, the scene graph, parsers, core types.
# - Compile-fail tests (compile-fail/*.cpp), which prove that misuse of the API does not compile.
#   See the section below.
# - Heap tests (heap/*.cpp), a second Google Test executable, in builds that count allocations.
#   Each test fails if it leaks, and can check what a piece of code allocates. See
#   heap/CMakeLists.txt.

# ---- Google Test -----------------------------------------------------------------------------

include(FetchContent)

# Google Test is built from source here rather than taken from vcpkg, which makes it a DLL on
# Windows. The engine replaces operator new in the test executables only: a DLL keeps the runtime's,
# so memory that one side allocates and the other frees would corrupt the heap. Built here, it is a
# static library, and its allocations are counted with the engine's on every platform.
FetchContent_Declare(googletest
    URL https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    # Its headers count as system headers, so their warnings do not fail a warnings-as-errors build.
    SYSTEM)
set(BUILD_GMOCK OFF)
set(INSTALL_GTEST OFF)
# MSVC: the engine's runtime library, the DLL one (/MD), rather than Google Test's default (/MT).
set(gtest_force_shared_crt ON)

# Google Test builds with flags of its own: exceptions on, its own warnings. The engine's options
# (no exceptions, no RTTI, its warnings, perhaps warnings as errors or sanitizers) are for the
# engine's code, so they are set aside while Google Test's targets are made, and put back for the
# tests.
get_directory_property(engine_options COMPILE_OPTIONS)
get_directory_property(engine_definitions COMPILE_DEFINITIONS)
set_directory_properties(PROPERTIES COMPILE_OPTIONS "" COMPILE_DEFINITIONS "")
FetchContent_MakeAvailable(googletest)
set_directory_properties(PROPERTIES COMPILE_OPTIONS "${engine_options}" COMPILE_DEFINITIONS "${engine_definitions}")

# ---- Unit tests ------------------------------------------------------------------------------

file(GLOB unit_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/unit/*.cpp")
# Tests of an optional module are left out of builds without it.
set(module_tests
    "AITests.cpp:ai"
    "AnimationClipTests.cpp:animations"
    "AudioTests.cpp:audio"
    "UiTests.cpp:ui"
    "PhysicsTests.cpp:physics"
    "SpriteTests.cpp:sprites")
foreach(entry IN LISTS module_tests)
    string(REPLACE ":" ";" entry "${entry}")
    list(GET entry 0 file)
    list(GET entry 1 module)
    if(NOT module IN_LIST ONEPLAY_ENABLED_MODULES)
        list(REMOVE_ITEM unit_sources "${CMAKE_CURRENT_SOURCE_DIR}/unit/${file}")
    endif()
endforeach()
add_executable(oneplay-tests ${unit_sources})
# OnePlayLib rather than oneplay-core alone: Game, which the file system reaches, needs the
# module list that OnePlayLib generates.
# gtest_main is Google Test's main(): oneplay-tests --help lists its options.
target_link_libraries(oneplay-tests PRIVATE OnePlayLib oneplay-internal GTest::gtest_main)
# For unit/VersionTests.cpp.
target_compile_definitions(oneplay-tests PRIVATE ONEPLAY_TEST_PROJECT_VERSION="${OnePlay_VERSION}")
# TestSupport.h, and Google Test with it, is every test source's precompiled header.
target_precompile_headers(oneplay-tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/unit/TestSupport.h")
add_test(NAME unit COMMAND oneplay-tests)

# unit/PublicHeaders.cpp includes every public header, and fails to compile when one of them
# brings in a library the engine hides. It is built without the precompiled header, which could
# bring those in itself.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/unit/PublicHeaders.cpp" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)

# ---- Heap tests ------------------------------------------------------------------------------

add_subdirectory(heap)

# ---- Compile-fail tests ----------------------------------------------------------------------
#
# Each compile-fail/<name>.cpp holds code that must not compile, inside
# #ifdef ONEPLAY_EXPECT_COMPILE_ERROR, and a line
#     // expect-error: <regular expression>
# that the compiler's output must match, such as "C4834|unused-result" for a discarded
# [[nodiscard]] result. Each file gives two tests, both left out of the normal build and built by
# ctest:
# - compile-fail.<name>.control compiles the file without the macro, and must succeed. It proves
#   that the file itself is sound, so the other test fails for the intended reason.
# - compile-fail.<name> compiles it with the macro, and passes only if the output matches the
#   expected error.
# They build targets of this build folder, so they take a lock and run one at a time.

file(GLOB compile_fail_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/compile-fail/*.cpp")
# std::expected has value(), which the engine's own Result leaves out.
if(ONEPLAY_STD_EXPECTED)
    list(REMOVE_ITEM compile_fail_sources "${CMAKE_CURRENT_SOURCE_DIR}/compile-fail/ResultValue.cpp")
endif()
# Tests of an optional module are left out of builds without it.
if(NOT "ui" IN_LIST ONEPLAY_ENABLED_MODULES)
    list(REMOVE_ITEM compile_fail_sources "${CMAKE_CURRENT_SOURCE_DIR}/compile-fail/ValueSignalOnButton.cpp")
endif()
foreach(source IN LISTS compile_fail_sources)
    get_filename_component(name "${source}" NAME_WE)

    file(STRINGS "${source}" expect_line REGEX "^// expect-error: ")
    if(NOT expect_line)
        message(FATAL_ERROR "${source} needs a line '// expect-error: <regular expression>'.")
    endif()
    string(REGEX REPLACE "^// expect-error: " "" expected_error "${expect_line}")

    foreach(kind IN ITEMS control fail)
        set(target compile-fail-${name}-${kind})
        add_library(${target} OBJECT EXCLUDE_FROM_ALL "${source}")
        # For include directories and compile definitions only; an object library links nothing.
        target_link_libraries(${target} PRIVATE oneplay-core)
        foreach(folder IN LISTS ONEPLAY_ENABLED_MODULES)
            target_link_libraries(${target} PRIVATE oneplay-${folder})
        endforeach()

        if(kind STREQUAL "control")
            set(test_name compile-fail.${name}.control)
        else()
            set(test_name compile-fail.${name})
            target_compile_definitions(${target} PRIVATE ONEPLAY_EXPECT_COMPILE_ERROR)
        endif()
        add_test(NAME ${test_name}
                 COMMAND "${CMAKE_COMMAND}" --build "${CMAKE_BINARY_DIR}" --target ${target} --config $<CONFIG>)
        set_tests_properties(${test_name} PROPERTIES RESOURCE_LOCK build-folder LABELS compile-fail)
        if(kind STREQUAL "fail")
            set_tests_properties(${test_name} PROPERTIES PASS_REGULAR_EXPRESSION "${expected_error}")
        endif()
    endforeach()
endforeach()

# ---- Tour gate -------------------------------------------------------------------------------

# ONEPLAY_TOUR_TEST adds a test that runs every sample of the browser sample for two seconds and
# fails when one allocates in its running frames (it needs ONEPLAY_ALLOCATION_STATS, which debug
# builds have). It opens a window, so it is off by default: on Linux, run it under WSLg or xvfb-run.
option(ONEPLAY_TOUR_TEST "Add a ctest that runs the sample tour and fails on allocations in running frames" OFF)
if(ONEPLAY_TOUR_TEST AND TARGET sample-browser)
    if(NOT ONEPLAY_ALLOCATION_STATS)
        message(WARNING "ONEPLAY_TOUR_TEST needs ONEPLAY_ALLOCATION_STATS to find allocations; the tour only runs.")
    endif()
    add_test(NAME tour COMMAND sample-browser --all 2 WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/samples/browser")
    # Without a sound device, OpenAL's null driver keeps the audio samples running.
    set_tests_properties(tour PROPERTIES LABELS tour TIMEOUT 600 ENVIRONMENT "ALSOFT_DRIVERS=null")
endif()
