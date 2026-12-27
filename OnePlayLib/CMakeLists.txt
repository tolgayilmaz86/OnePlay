find_package(PNG REQUIRED)

# The engine is split into modules. Each module is a folder
# <module>/oneplay/<folder>/ with its headers and sources side by side: code includes
# "oneplay/<folder>/X.h", and <module> is the include root. oneplay-core is always built. Each other
# module is its own library and a CMake option, ONEPLAY_<MODULE>, so a build can leave it out.
option(ONEPLAY_PARTICLES "Particle emitters (the particles module)" ON)
option(ONEPLAY_SPRITES "2D sprites and tile sets (the sprites module)" ON)
option(ONEPLAY_TERRAIN "Height-map terrain (the terrains module)" ON)
option(ONEPLAY_AI "AI agents, state machines and messages (the ai module)" ON)
option(ONEPLAY_AUDIO "Sound with OpenAL and Ogg Vorbis (the audio module)" ON)
option(ONEPLAY_PHYSICS "Bullet physics (the physics module)" ON)
option(ONEPLAY_ANIMATION "Keyframe animation and animation clips (the animations module)" ON)
option(ONEPLAY_UI "Forms, controls, themes, fonts and text (the ui module)" ON)
option(ONEPLAY_GAMEPAD "Physical gamepads: XInput, SDL or the browser's Gamepad API (the gamepads module)" ON)

# The folders of oneplay-core, which every build has.
set(ONEPLAY_CORE_FOLDERS core)

# The order in which Game registers, and so updates, the modules. It is the order the engine
# always used: animation, physics and AI before the game's update; forms and audio after it.
set(ONEPLAY_MODULE_ORDER animations physics ai gamepads ui audio particles sprites terrains)

# Collects a module folder's sources: the shared ones and those in ONEPLAY_PLATFORM's platform
# folders (set in the root CMakeLists.txt), leaving out every other platform's.
function(oneplay_module_files folder sources_var headers_var)
    set(root "${CMAKE_CURRENT_SOURCE_DIR}/${folder}")
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${root}/oneplay/*.cpp")
    file(GLOB_RECURSE headers CONFIGURE_DEPENDS "${root}/*.h")
    list(FILTER sources EXCLUDE REGEX "/oneplay/[^/]+/(windows|posix|web)/")
    file(GLOB_RECURSE platform_sources CONFIGURE_DEPENDS "${root}/oneplay/*/${ONEPLAY_PLATFORM}/*.cpp")
    set(${sources_var} ${sources} ${platform_sources} PARENT_SCOPE)
    set(${headers_var} ${headers} PARENT_SCOPE)
endfunction()

# The headers most files include, compiled once per library.
set(ONEPLAY_COMMON_PCH
    "${CMAKE_CURRENT_SOURCE_DIR}/core/oneplay/Base.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/oneplay/GL.h")

# ---- oneplay-core ----------------------------------------------------------------------------

set(ONEPLAY_CORE_SOURCES)
set(ONEPLAY_CORE_HEADERS)
set(ONEPLAY_CORE_INCLUDE_ROOTS)
foreach(folder IN LISTS ONEPLAY_CORE_FOLDERS)
    oneplay_module_files(${folder} sources headers)
    list(APPEND ONEPLAY_CORE_SOURCES ${sources})
    list(APPEND ONEPLAY_CORE_HEADERS ${headers})
    list(APPEND ONEPLAY_CORE_INCLUDE_ROOTS "${CMAKE_CURRENT_SOURCE_DIR}/${folder}")
endforeach()

add_library(oneplay-core STATIC ${ONEPLAY_CORE_SOURCES} ${ONEPLAY_CORE_HEADERS})

target_include_directories(oneplay-core PUBLIC "$<BUILD_INTERFACE:${ONEPLAY_CORE_INCLUDE_ROOTS}>")

# OpenGL, Bullet, OpenAL and Vorbis are the engine's own business: its .cpp files include them
# through internal headers (ONEPLAY_INTERNAL_HEADERS_REGEX, below), and its public headers do not.
# The engine's static libraries link them PRIVATE, so a game links them without their include
# paths. oneplay-internal gathers them for the engine's tests, which look at the internals.
add_library(oneplay-internal INTERFACE)
# The OpenGL a library of the engine compiles against: GL.h is in every library's precompiled header.
add_library(oneplay-gl INTERFACE)
target_link_libraries(oneplay-core PRIVATE oneplay-gl)
target_link_libraries(oneplay-internal INTERFACE oneplay-gl)

target_compile_definitions(oneplay-core
    PUBLIC
        $<$<BOOL:${ONEPLAY_MEM_LEAK_DETECTION}>:GP_USE_MEM_LEAK_DETECTION>
        $<$<BOOL:${ONEPLAY_ALLOCATION_STATS}>:ONEPLAY_ALLOCATION_STATS>)

if(ONEPLAY_GLES)
    # OPENGL_ES selects the ES 3 headers in GL.h and the ES 3 shader prelude in Effect.cpp.
    target_compile_definitions(oneplay-core PUBLIC OPENGL_ES)
    if(NOT EMSCRIPTEN)
        # Emscripten provides GL itself; elsewhere libGLESv2 exports the ES 3 functions.
        find_library(ONEPLAY_GLESV2_LIBRARY GLESv2 REQUIRED)
        target_link_libraries(oneplay-gl INTERFACE ${ONEPLAY_GLESV2_LIBRARY})
    endif()
else()
    find_package(GLEW REQUIRED)
    find_package(OpenGL REQUIRED)
    target_link_libraries(oneplay-gl INTERFACE GLEW::GLEW OpenGL::GL)
endif()

if(NOT ONEPLAY_GL_CHECKS)
    target_compile_definitions(oneplay-core PUBLIC ONEPLAY_NO_GL_CHECKS)
endif()

if(ONEPLAY_TRACY)
    # utils/Profiler.h: frames, zones, and the allocations of the counted operator new.
    find_package(Tracy CONFIG REQUIRED)
    target_link_libraries(oneplay-core PUBLIC Tracy::TracyClient)
    target_compile_definitions(oneplay-core PUBLIC ONEPLAY_TRACY TRACY_ENABLE)
endif()

if(EMSCRIPTEN)
    # Release builds keep CMake's -O3. Measured against it, -Oz saves about 110 KB of gzipped
    # .wasm but runs slower, and -flto makes the file larger (docs/building.md, "Web (Emscripten)").

    # Every program built with the library runs in a browser page on WebGL 2. These settings
    # apply when the program links.
    target_link_options(oneplay-core PUBLIC
        -sMIN_WEBGL_VERSION=2
        -sMAX_WEBGL_VERSION=2
        # The oldest browser supported is Qt WebEngine 5.15.2, which is Chromium 83.
        # Emscripten 5.x is the last release that supports it (6.0 needs Chrome 85).
        -sMIN_CHROME_VERSION=83
        # WebAssembly passes 64-bit integers to JavaScript as BigInt only from Chrome 85.
        -sWASM_BIGINT=0
        # Measured (2026-09): spaceship, character and racer stay within 16 MB of heap; the
        # browser sample's tour peaks at 30 MB, in Terrain. Starting at 32 MB means no sample
        # grows the memory; the cap leaves room for bigger scenes and stays small
        # next to the memory of a device with 2 GB. The web platform logs each growth to the console.
        -sINITIAL_MEMORY=32MB
        -sALLOW_MEMORY_GROWTH=1
        -sMAXIMUM_MEMORY=256MB
        -sSTACK_SIZE=1MB
        # An ES module whose default export, createOnePlay(options), starts the game.
        # options.canvas is the <canvas> to draw on; options.arguments are main()'s arguments.
        -sMODULARIZE=1
        -sEXPORT_ES6=1
        -sEXPORT_NAME=createOnePlay
        -sENVIRONMENT=web)
endif()

if((ONEPLAY_MEM_LEAK_DETECTION OR ONEPLAY_ALLOCATION_STATS) AND ONEPLAY_PLATFORM STREQUAL "posix")
    # Exports function names, so the leak report, the allocation profile and the stack of an
    # unexpected allocation can show them.
    target_link_options(oneplay-core PUBLIC -rdynamic)
endif()

if(ONEPLAY_PLATFORM STREQUAL "posix")
    # SDL3 provides the window, OpenGL context and input (framework/posix/PlatformSdl.cpp).
    find_package(SDL3 CONFIG REQUIRED)
    target_link_libraries(oneplay-core PUBLIC SDL3::SDL3)
endif()

if(WIN32)
    # NOMINMAX stops windows.h from defining min and max as macros.
    target_compile_definitions(oneplay-core PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    # dbghelp: stack traces in the leak report (utils/windows/DebugNewStackTrace.cpp).
    target_link_libraries(oneplay-core PUBLIC dbghelp)
endif()

target_precompile_headers(oneplay-core PRIVATE ${ONEPLAY_COMMON_PCH})

target_link_libraries(oneplay-core
    PUBLIC
        PNG::PNG)

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${ONEPLAY_CORE_SOURCES} ${ONEPLAY_CORE_HEADERS})

# ---- Optional modules ------------------------------------------------------------------------

# Empty, not unset: an unset variable would read the cached list of the last configure.
set(ONEPLAY_ENABLED_MODULES "")

# Adds the library oneplay-<folder> for an optional module. DEPENDS lists the other optional
# modules it needs; configuring stops with a message if one of them is off.
function(oneplay_add_module folder)
    cmake_parse_arguments(ARG "" "" "DEPENDS;PCH" ${ARGN})
    foreach(dependency IN LISTS ARG_DEPENDS)
        if(NOT dependency IN_LIST ONEPLAY_ENABLED_MODULES)
            string(TOUPPER "${folder}" option)
            string(TOUPPER "${dependency}" dependency_option)
            message(FATAL_ERROR "ONEPLAY_${option} needs ONEPLAY_${dependency_option}. Turn both on, or ${folder} off.")
        endif()
    endforeach()

    oneplay_module_files(${folder} sources headers)
    add_library(oneplay-${folder} STATIC ${sources} ${headers})
    target_include_directories(oneplay-${folder} PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/${folder}>")
    target_link_libraries(oneplay-${folder} PUBLIC oneplay-core PRIVATE oneplay-gl)
    foreach(dependency IN LISTS ARG_DEPENDS)
        target_link_libraries(oneplay-${folder} PUBLIC oneplay-${dependency})
    endforeach()
    target_precompile_headers(oneplay-${folder} PRIVATE ${ONEPLAY_COMMON_PCH} ${ARG_PCH})
    source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${sources} ${headers})

    set(ONEPLAY_ENABLED_MODULES ${ONEPLAY_ENABLED_MODULES} ${folder} PARENT_SCOPE)
endfunction()

if(ONEPLAY_PARTICLES)
    oneplay_add_module(particles)
endif()
if(ONEPLAY_SPRITES)
    oneplay_add_module(sprites)
endif()
if(ONEPLAY_TERRAIN)
    oneplay_add_module(terrains)
endif()
if(ONEPLAY_AI)
    oneplay_add_module(ai)
endif()
if(ONEPLAY_ANIMATION)
    oneplay_add_module(animations)
endif()
if(ONEPLAY_PHYSICS)
    oneplay_add_module(physics PCH "${CMAKE_CURRENT_SOURCE_DIR}/physics/oneplay/physics/Bullet.h")
    find_package(Bullet CONFIG REQUIRED)
    # SYSTEM keeps warnings from Bullet's headers out of our build output.
    target_include_directories(oneplay-physics SYSTEM PRIVATE ${BULLET_INCLUDE_DIRS})
    target_include_directories(oneplay-internal SYSTEM INTERFACE ${BULLET_INCLUDE_DIRS})
    target_link_libraries(oneplay-physics PRIVATE ${BULLET_LIBRARIES})
endif()
if(ONEPLAY_UI)
    oneplay_add_module(ui)
endif()
if(ONEPLAY_GAMEPAD)
    oneplay_add_module(gamepads)
    if(WIN32)
        target_link_libraries(oneplay-gamepads PUBLIC xinput)
    endif()
endif()
if(ONEPLAY_AUDIO)
    oneplay_add_module(audio PCH "${CMAKE_CURRENT_SOURCE_DIR}/audio/oneplay/audio/OpenAL.h")
    find_package(Vorbis CONFIG REQUIRED)
    target_link_libraries(oneplay-audio PRIVATE Vorbis::vorbisfile)
    target_link_libraries(oneplay-internal INTERFACE Vorbis::vorbisfile)
    if(EMSCRIPTEN)
        # Emscripten's own OpenAL plays through WebAudio.
        target_link_options(oneplay-audio PUBLIC -lopenal)
    else()
        find_package(OpenAL CONFIG REQUIRED)
        target_link_libraries(oneplay-audio PRIVATE OpenAL::OpenAL)
        target_link_libraries(oneplay-internal INTERFACE OpenAL::OpenAL)
    endif()
endif()

list(JOIN ONEPLAY_ENABLED_MODULES ", " enabled)
message(STATUS "OnePlay optional modules: ${enabled}")
# For samples/CMakeLists.txt, which leaves out the samples that need a module this build lacks.
set(ONEPLAY_ENABLED_MODULES ${ONEPLAY_ENABLED_MODULES} CACHE INTERNAL "The optional engine modules this build contains")

# ---- OnePlayLib: what a game links ---------------------------------------------------------

# OnePlayLib links oneplay-core and every enabled module. It also gives the game three generated
# files: oneplay/OnePlay.h, which includes every header of the build, oneplay/Version.h, which
# holds the engine's version, and EngineModules.cpp, which registers the enabled modules with Game.
set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated")

set(module_includes)
set(module_calls)
foreach(folder IN LISTS ONEPLAY_MODULE_ORDER)
    if(folder IN_LIST ONEPLAY_ENABLED_MODULES)
        file(GLOB entry RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/${folder}"
            "${CMAKE_CURRENT_SOURCE_DIR}/${folder}/oneplay/${folder}/*Module.h")
        string(APPEND module_includes "#include <${entry}>\n")
        # The module's namespace is in its entry header's first "namespace OnePlay::X" that is
        # not Framework.
        file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/${folder}/${entry}" namespaces REGEX "^namespace OnePlay::")
        list(FILTER namespaces EXCLUDE REGEX "Framework")
        list(GET namespaces 0 namespace)
        # Only the name: the line also has the opening brace, and maybe a comment.
        string(REGEX MATCH "OnePlay::[A-Za-z0-9_:]+" namespace "${namespace}")
        string(APPEND module_calls "    ${namespace}::registerModule(game);\n")
    endif()
endforeach()
file(CONFIGURE OUTPUT "${generated}/EngineModules.cpp" CONTENT
"// Generated by OnePlayLib/CMakeLists.txt from the ONEPLAY_<MODULE> options. Do not edit.
#include <oneplay/Base.h>

#include <oneplay/framework/EngineModules.h>

${module_includes}
void OnePlay::Framework::registerEngineModules([[maybe_unused]] Game& game) noexcept
{
${module_calls}}
")

# The headers that are not part of the API: platform folders, the utils folder's private headers,
# and the headers that include OpenGL, Bullet or OpenAL, which only the engine's .cpp files
# include. A game compiles none of those libraries' headers (tests/unit/PublicHeaders.cpp checks).
set(ONEPLAY_INTERNAL_HEADERS_REGEX
    "/(windows|posix|web)/|utils/(DebugNewStackTrace|HeapUsage)\\.h$|^oneplay/GL\\.h$|renderer/Gl(Enums|Objects)\\.h$|physics/Bullet\\.h$|physics/detail/|audio/OpenAL\\.h$")

file(CONFIGURE OUTPUT "${generated}/oneplay/Version.h" CONTENT
"// Generated by OnePlayLib/CMakeLists.txt from project(OnePlay VERSION ...) in the root
// CMakeLists.txt. Do not edit.
#pragma once

#include <string_view>

namespace OnePlay {

    /** The engine's version, as MAJOR.MINOR.PATCH. */
    inline constexpr std::string_view kVersion = \"${OnePlay_VERSION}\";

}  // namespace OnePlay
")

set(umbrella_includes "#include <oneplay/Version.h>\n")
set(public_headers)  # their paths, for the library package below
foreach(folder IN LISTS ONEPLAY_CORE_FOLDERS ONEPLAY_ENABLED_MODULES)
    file(GLOB_RECURSE headers RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/${folder}" CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/${folder}/oneplay/*.h")
    list(FILTER headers EXCLUDE REGEX "${ONEPLAY_INTERNAL_HEADERS_REGEX}")
    list(SORT headers)
    foreach(header IN LISTS headers)
        string(APPEND umbrella_includes "#include <${header}>\n")
        list(APPEND public_headers "${folder}/${header}")
    endforeach()
endforeach()
file(CONFIGURE OUTPUT "${generated}/oneplay/OnePlay.h" CONTENT
"// Generated by OnePlayLib/CMakeLists.txt: every header of the engine modules this build
// contains. Do not edit.
#pragma once

${umbrella_includes}")

add_library(OnePlayLib INTERFACE)
target_link_libraries(OnePlayLib INTERFACE oneplay-core)
foreach(folder IN LISTS ONEPLAY_ENABLED_MODULES)
    target_link_libraries(OnePlayLib INTERFACE oneplay-${folder})
endforeach()
target_include_directories(OnePlayLib INTERFACE "$<BUILD_INTERFACE:${generated}>")
target_sources(OnePlayLib INTERFACE
    "$<BUILD_INTERFACE:${generated}/EngineModules.cpp>"
    "$<INSTALL_INTERFACE:$<INSTALL_PREFIX>/share/oneplay/EngineModules.cpp>")

# ---- The library package --------------------------------------------------------------------

# "cmake --install" collects the libraries, the public headers, the engine's resources and a
# CMake package, so a game outside this repository can find_package(OnePlay) (docs/building.md,
# "Library packages"). Web builds and the builds for engine developers have no package.
if(EMSCRIPTEN OR ONEPLAY_GLES OR ONEPLAY_TRACY OR ONEPLAY_STD_EXPECTED OR ONEPLAY_SANITIZE)
    return()
endif()

include(CMakePackageConfigHelpers)

# A game must be compiled the way the libraries were: without RTTI and without exceptions.
target_compile_features(OnePlayLib INTERFACE cxx_std_20)
if(MSVC)
    target_compile_options(OnePlayLib INTERFACE "$<INSTALL_INTERFACE:/GR-;/EHs-c->")
    target_compile_definitions(OnePlayLib INTERFACE "$<INSTALL_INTERFACE:_HAS_EXCEPTIONS=0>")
else()
    target_compile_options(OnePlayLib INTERFACE "$<INSTALL_INTERFACE:-fno-rtti;-fno-exceptions>")
endif()

set(package_targets OnePlayLib oneplay-core oneplay-gl)
foreach(folder IN LISTS ONEPLAY_ENABLED_MODULES)
    list(APPEND package_targets oneplay-${folder})
endforeach()
install(TARGETS ${package_targets} EXPORT OnePlayTargets
    ARCHIVE DESTINATION lib
    INCLUDES DESTINATION include)
install(EXPORT OnePlayTargets NAMESPACE OnePlay:: DESTINATION share/oneplay)

foreach(header IN LISTS public_headers)
    string(REGEX MATCH "oneplay/.*/" header_folder "${header}")
    if(NOT header_folder)
        set(header_folder oneplay)  # Base.h and the other headers at the top
    endif()
    install(FILES "${header}" DESTINATION "include/${header_folder}")
endforeach()
install(FILES "${generated}/oneplay/OnePlay.h" "${generated}/oneplay/Version.h" DESTINATION include/oneplay)

configure_package_config_file(OnePlayConfig.cmake.in "${generated}/OnePlayConfig.cmake"
    INSTALL_DESTINATION share/oneplay)
write_basic_package_version_file("${generated}/OnePlayConfigVersion.cmake"
    VERSION ${OnePlay_VERSION} COMPATIBILITY SameMajorVersion)
install(FILES
    "${generated}/OnePlayConfig.cmake"
    "${generated}/OnePlayConfigVersion.cmake"
    "${generated}/EngineModules.cpp"
    "${PROJECT_SOURCE_DIR}/vcpkg.json"
    DESTINATION share/oneplay)
install(DIRECTORY res/shaders res/materials res/ui DESTINATION share/oneplay/res
    PATTERN "arial.gpb" EXCLUDE)  # only this repository's samples use it
install(FILES res/logo_powered_white.png DESTINATION share/oneplay/res)
install(FILES "${PROJECT_SOURCE_DIR}/LICENSE.txt" "${PROJECT_SOURCE_DIR}/CHANGELOG.md" DESTINATION .)
