cmake_minimum_required(VERSION 3.26)

# vcpkg installs a module's third-party libraries only when the build has the module: each is a
# feature in vcpkg.json. This must come before project(), where the vcpkg toolchain installs them.
# A module's ONEPLAY_<MODULE> option is ON unless the cache or the command line says OFF.
set(VCPKG_MANIFEST_NO_DEFAULT_FEATURES ON)
foreach(module IN ITEMS AUDIO PHYSICS)
    if(NOT DEFINED ONEPLAY_${module} OR ONEPLAY_${module})
        string(TOLOWER "${module}" feature)
        list(APPEND VCPKG_MANIFEST_FEATURES ${feature})
    endif()
endforeach()
# Tracy, the profiler, is off unless asked for (ONEPLAY_TRACY, below).
if(ONEPLAY_TRACY)
    list(APPEND VCPKG_MANIFEST_FEATURES tracy)
endif()
# The presets share one vcpkg folder between builds. vcpkg removes the packages a build does not
# ask for, so a build without a feature gets a folder of its own, next to the shared one, named
# after the features it has: vcpkg_installed-core has none, vcpkg_installed-physics only physics.
if(DEFINED VCPKG_INSTALLED_DIR AND NOT VCPKG_MANIFEST_FEATURES STREQUAL "audio;physics")
    if(VCPKG_MANIFEST_FEATURES)
        string(JOIN "-" features_tag ${VCPKG_MANIFEST_FEATURES})
    else()
        set(features_tag core)
    endif()
    set(VCPKG_INSTALLED_DIR "${VCPKG_INSTALLED_DIR}-${features_tag}")
endif()

# The one place that holds the engine's version (docs/conventions.md, "Versions").
project(OnePlay
    VERSION 1.0.0
    DESCRIPTION "Modern C++20 game engine based on Gameplay3D"
    LANGUAGES CXX)

option(ONEPLAY_BUILD_SAMPLES "Build the sample games in samples/" ON)
option(ONEPLAY_BUILD_TOOLS "Build the developer tools in tools/, such as properties-check" ON)
option(ONEPLAY_BUILD_TESTS "Build the unit tests and compile-fail tests in tests/ (run them with ctest)" ON)
option(ONEPLAY_MEM_LEAK_DETECTION "Track heap allocations and report leaks on exit (the old DebugMem configuration)" OFF)
option(ONEPLAY_TRACY "Profile with Tracy: frames, zones and allocations (not in the browser)" OFF)
if(ONEPLAY_TRACY AND EMSCRIPTEN)
    message(FATAL_ERROR "ONEPLAY_TRACY is for native builds; the browser has its own profiler.")
endif()

# Allocation statistics (utils/AllocationStats.h): the engine replaces operator new and delete to
# count allocations, by the part of the engine that makes them, and to find the ones made in a
# running frame. On by default in debug builds; a sanitizer replaces operator new itself, so it is
# off with one, and the leak-detection build counts through its own operator new.
if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT ONEPLAY_SANITIZE)
    set(ONEPLAY_ALLOCATION_STATS_DEFAULT ON)
else()
    set(ONEPLAY_ALLOCATION_STATS_DEFAULT OFF)
endif()
option(ONEPLAY_ALLOCATION_STATS "Count heap allocations and find the ones made in a running frame" ${ONEPLAY_ALLOCATION_STATS_DEFAULT})
if(ONEPLAY_MEM_LEAK_DETECTION)
    set(ONEPLAY_ALLOCATION_STATS ON CACHE BOOL "Count heap allocations and find the ones made in a running frame" FORCE)
endif()

# Platform code lives in <module>/oneplay/<folder>/<platform>/ folders. CMake builds the
# folders for the target system and skips the others, so the code needs no platform #ifdefs.
if(WIN32)
    set(ONEPLAY_PLATFORM windows)
elseif(EMSCRIPTEN)
    set(ONEPLAY_PLATFORM web)
else()
    set(ONEPLAY_PLATFORM posix)
endif()
message(STATUS "OnePlay platform folders: ${ONEPLAY_PLATFORM}")

# The renderer: desktop OpenGL, or OpenGL ES 3, which is also what WebGL 2 offers. A browser build
# always uses ES 3, and skips the glGetError check after every GL call because it stalls WebGL.
if(EMSCRIPTEN)
    set(ONEPLAY_GLES_DEFAULT ON)
    set(ONEPLAY_GL_CHECKS_DEFAULT OFF)
else()
    set(ONEPLAY_GLES_DEFAULT OFF)
    set(ONEPLAY_GL_CHECKS_DEFAULT ON)
endif()
option(ONEPLAY_GLES "Render with OpenGL ES 3 (the WebGL 2 feature set) instead of desktop OpenGL" ${ONEPLAY_GLES_DEFAULT})
option(ONEPLAY_GL_CHECKS "Check for an OpenGL error after every GL call in debug builds" ${ONEPLAY_GL_CHECKS_DEFAULT})
if(ONEPLAY_GLES AND WIN32)
    message(FATAL_ERROR "ONEPLAY_GLES needs OpenGL ES libraries, which Windows does not have. Use Linux or Emscripten.")
endif()
if(ONEPLAY_GLES)
    message(STATUS "OnePlay renderer: OpenGL ES 3")
else()
    message(STATUS "OnePlay renderer: desktop OpenGL")
endif()

# Without a platform layer (framework/<platform>), the library still builds on its own,
# which is enough to check that the code compiles. The samples need the platform layer.
if(NOT EXISTS "${PROJECT_SOURCE_DIR}/OnePlayLib/core/oneplay/framework/${ONEPLAY_PLATFORM}" AND ONEPLAY_BUILD_SAMPLES)
    message(STATUS "No ${ONEPLAY_PLATFORM} platform layer yet: building the library only, without samples.")
    set(ONEPLAY_BUILD_SAMPLES OFF)
endif()

# Core::Result is the engine's own stand-in for std::expected (core/detail/Expected.h) until the
# project moves to C++23. This option builds everything on std::expected instead, as a check that
# engine code uses only what both have; the linux-gcc14-cxx23 preset turns it on.
option(ONEPLAY_STD_EXPECTED "Build Core::Result on C++23 std::expected (switches the build to C++23)" OFF)
if(ONEPLAY_STD_EXPECTED)
    set(CMAKE_CXX_STANDARD 23)
    add_compile_definitions(ONEPLAY_STD_EXPECTED=1)
    message(STATUS "OnePlay Result: std::expected (C++23)")
else()
    set(CMAKE_CXX_STANDARD 20)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# /Z7 keeps debug info inside each .obj, so parallel Ninja jobs never fight over one .pdb.
# The linker still writes the executable's .pdb for the debugger.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")

# No run-time type information (-fno-rtti) and no exceptions (-fno-exceptions), on every platform.
# Type checks use the engine's own type IDs, such as Drawable::getType(); errors are return values.
# A standard library call that would throw ends the program instead. The code is smaller, and has
# no unwinding tables.
if(MSVC)
    # CMake's default flags ask for RTTI and exceptions (/GR /EHsc); replace them rather than
    # override them, which MSVC warns about. _HAS_EXCEPTIONS=0 makes its standard library abort
    # where it would throw.
    string(REPLACE "/GR" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    add_compile_options(/GR- /EHs-c-)
    add_compile_definitions(_HAS_EXCEPTIONS=0)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-fno-rtti -fno-exceptions)
endif()

option(ONEPLAY_WARNINGS_AS_ERRORS "Treat every compiler warning as an error (tools/check.sh turns this on)" OFF)

if(MSVC)
    # /W4, with these off:
    #   C4100: an unreferenced parameter, as GCC's -Wno-unused-parameter: overrides often ignore some.
    #   C4458: a parameter hides a class member, as in `void set(float x) { this->x = x; }`.
    #   C4244, C4267: a conversion that may lose data, such as double to float or size_t to int. There
    #     are about 290; they are to be fixed module by module, and then turned on with -Wconversion.
    # Level-1 warnings that /W4 leaves out:
    #   C4265: a class with virtual functions has a destructor that is not virtual.
    #   C4062: a switch on an enum has no case for an enumerator, and no default.
    #   C4263: a member function hides a virtual function of its base instead of overriding it.
    #   C4296: comparison is always true or false, e.g. `size_t i ...; i >= 0` loops that never end.
    # Level-4 warnings kept on, which matter here:
    #   C4702: unreachable code, such as code after Log::Fatal, which does not return. Errors are
    #     logged with Log::Error and returned; Fatal is only for a platform that cannot start.
    # Errors:
    #   C4840: class type passed to a C variadic function, e.g. std::string to a printf-style %s.
    #   C4834: a [[nodiscard]] result is discarded. Write `std::ignore = f();` when that is intended.
    add_compile_options(/W4 /wd4100 /wd4458 /wd4244 /wd4267 /w14265 /w14062 /w14263 /w14296 /we4840
                        /we4834)
    # MSVC deprecates standard C functions such as sscanf and strcpy in favour of its own *_s ones
    # (C4996). The engine replaces them with C++ instead (std::from_chars, std::format_to_n); this
    # keeps C4996 for everything else, such as calls to [[deprecated]] functions.
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
    if(ONEPLAY_WARNINGS_AS_ERRORS)
        add_compile_options(/WX)
    endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # -Wall, -Wextra, -Wpedantic, -Wnarrowing and -Wuninitialized, plus:
    #   -Wnon-virtual-dtor, -Woverloaded-virtual: the virtual-function mistakes of MSVC's C4265 and C4263.
    #   -Wdouble-promotion: a float silently computed as a double, e.g. `x * 0.5` instead of `x * 0.5f`.
    #   -Wshadow=local (GCC): a local that hides another local or a parameter. Plain -Wshadow, and
    #     Clang's, also reports parameters named like the members they set, which is fine: about 970
    #     of them, so Clang builds (the web) go without it.
    #   -Wimplicit-fallthrough, -Wcast-align, -Wnull-dereference, -Wformat=2.
    # -Werror=unused-result does the job of /we4834: a discarded [[nodiscard]] result is an error.
    add_compile_options(
        -Wall -Wextra -Wpedantic -Wnarrowing -Wuninitialized
        -Wnon-virtual-dtor -Woverloaded-virtual -Wdouble-promotion -Wimplicit-fallthrough -Wcast-align
        -Wnull-dereference -Wformat=2
        -Wno-unused-parameter -Wno-missing-field-initializers
        -Werror=return-type -Werror=unused-result -Werror=format)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        add_compile_options(-Wshadow=local)
    else()
        # -Wunreachable-code: code after a call that does not return, such as Log::Fatal, as C4702.
        add_compile_options(-Wunreachable-code)
    endif()
    if(ONEPLAY_WARNINGS_AS_ERRORS)
        add_compile_options(-Werror)
    endif()
endif()

# Sanitizers, for the *-asan presets: ONEPLAY_SANITIZE lists them, e.g. "address;undefined" with
# GCC and Clang, or "address", the only one MSVC has. A sanitizer replaces operator new itself, so
# it cannot be combined with ONEPLAY_MEM_LEAK_DETECTION.
set(ONEPLAY_SANITIZE "" CACHE STRING "Sanitizers to build with, e.g. address;undefined (MSVC: address)")
if(ONEPLAY_SANITIZE)
    if(ONEPLAY_MEM_LEAK_DETECTION OR ONEPLAY_ALLOCATION_STATS)
        message(FATAL_ERROR "ONEPLAY_SANITIZE replaces operator new, as ONEPLAY_MEM_LEAK_DETECTION and ONEPLAY_ALLOCATION_STATS do; turn them off.")
    endif()
    if(MSVC)
        if(NOT ONEPLAY_SANITIZE STREQUAL "address")
            message(FATAL_ERROR "MSVC has only the address sanitizer: set ONEPLAY_SANITIZE to address.")
        endif()
        add_compile_options(/fsanitize=address)
        add_link_options(/INCREMENTAL:NO)
        # vcpkg's libraries are built without the sanitizer, and MSVC refuses to link them with
        # code whose std::vector and std::string carry sanitizer annotations. Heap, stack and global
        # overflows and use after free are still found; overflows inside a container's capacity are not.
        add_compile_definitions(_DISABLE_VECTOR_ANNOTATION _DISABLE_STRING_ANNOTATION)
        # /RTC1, one of CMake's default debug options, cannot be combined with /fsanitize=address.
        string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
        # The sanitizer's runtime next to the executables, so they also run outside a Visual Studio prompt.
        get_filename_component(msvc_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
        file(COPY "${msvc_bin}/clang_rt.asan_dynamic-x86_64.dll" DESTINATION "${CMAKE_BINARY_DIR}/bin")
    else()
        # Stop at the first undefined behaviour, so a test or the sample tour fails on it.
        list(JOIN ONEPLAY_SANITIZE "," sanitizers)
        add_compile_options(-fsanitize=${sanitizers} -fno-omit-frame-pointer -fno-sanitize-recover=all)
        add_link_options(-fsanitize=${sanitizers})
    endif()
    message(STATUS "OnePlay sanitizers: ${ONEPLAY_SANITIZE}")
endif()

# All samples and the vcpkg DLLs they need land in one folder.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_subdirectory(OnePlayLib)

if(ONEPLAY_BUILD_SAMPLES)
    add_subdirectory(samples)
endif()

# Command-line tools for engine developers. They run on the build machine, never in a browser.
if(ONEPLAY_BUILD_TOOLS AND NOT EMSCRIPTEN)
    add_subdirectory(tools/properties-check)
endif()

# Unit tests and heap tests (Google Test) and compile-fail tests, run with ctest. They run on the build machine.
if(ONEPLAY_BUILD_TESTS AND NOT EMSCRIPTEN)
    enable_testing()
    add_subdirectory(tests)
endif()
