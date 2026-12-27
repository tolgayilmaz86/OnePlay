set(ONEPLAY_ENGINE_RES "${PROJECT_SOURCE_DIR}/OnePlayLib/res")

# Adds the executable sample-<name> built from samples/<name>/src and the code the samples share
# in samples/common.
#
# Samples load resources relative to the working directory, so they run from samples/<name>.
# Before each build, the shared engine resources are copied into samples/<name>/res
# (these copies are git-ignored): the shaders, and for a sample that needs the ui module, the
# UI resources and the splash logo.
#
# GAME_CONFIG_FROM_DXT: also copy game.dxt.config.yaml to game.config.yaml.
# REQUIRES: the optional engine modules the sample needs. Without one of them the sample is not
# built. A source file that needs more modules than its sample says so with
# oneplay_source_requires(); it is left out of builds without them.
function(oneplay_add_sample name)
    cmake_parse_arguments(ARG "GAME_CONFIG_FROM_DXT" "" "REQUIRES" ${ARGN})

    foreach(module IN LISTS ARG_REQUIRES)
        if(NOT module IN_LIST ONEPLAY_ENABLED_MODULES)
            message(STATUS "Not building sample-${name}: it needs the ${module} module.")
            return()
        endif()
    endforeach()

    set(sample_dir "${CMAKE_CURRENT_SOURCE_DIR}/${name}")
    set(target sample-${name})

    file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${sample_dir}/src/*.cpp" "${sample_dir}/src/*.h")
    foreach(source IN LISTS sources)
        get_filename_component(stem "${source}" NAME_WE)
        foreach(module IN LISTS ONEPLAY_SOURCE_REQUIRES_${stem})
            if(NOT module IN_LIST ONEPLAY_ENABLED_MODULES)
                list(REMOVE_ITEM sources "${source}")
            endif()
        endforeach()
    endforeach()
    file(GLOB common_sources CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/common/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/common/*.h")

    add_executable(${target} WIN32 ${sources} ${common_sources})
    if(WIN32)
        # The icon shown on the window, the taskbar and in Task Manager.
        target_sources(${target} PRIVATE "${ONEPLAY_ENGINE_RES}/icon.rc")
    endif()
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/common")
    target_link_libraries(${target} PRIVATE OnePlayLib)
    set_target_properties(${target} PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${sample_dir}")

    if(EMSCRIPTEN)
        # In a browser the sample is sample-<name>.js (the module), .wasm, and .data: its res
        # folder and game.config.yaml, loaded into the virtual file system before main() runs.
        # sample-<name>.html is a page that starts it.
        set_target_properties(${target} PROPERTIES SUFFIX ".js")
        target_link_options(${target} PRIVATE
            "SHELL:--preload-file ${sample_dir}/res@/res"
            "SHELL:--preload-file ${sample_dir}/game.config.yaml@/game.config.yaml")
        set(TARGET ${target})
        set(TITLE "OnePlay ${name}")
        configure_file("${CMAKE_CURRENT_SOURCE_DIR}/web/sample.html.in"
                       "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${target}.html" @ONLY)
    endif()
    source_group(TREE "${sample_dir}" FILES ${sources})

    set(copy_commands
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
                "${ONEPLAY_ENGINE_RES}/shaders" "${sample_dir}/res/shaders")
    if("ui" IN_LIST ARG_REQUIRES)
        list(APPEND copy_commands
            COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
                    "${ONEPLAY_ENGINE_RES}/ui" "${sample_dir}/res/ui"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                    "${ONEPLAY_ENGINE_RES}/logo_powered_white.png" "${sample_dir}/res/")
    endif()
    if(ARG_GAME_CONFIG_FROM_DXT)
        list(APPEND copy_commands
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                    "${sample_dir}/game.dxt.config.yaml" "${sample_dir}/game.config.yaml")
    endif()

    add_custom_target(${target}-assets
        ${copy_commands}
        COMMENT "Copying engine resources into samples/${name}/res"
        VERBATIM)
    add_dependencies(${target} ${target}-assets)
endfunction()

# Records the optional modules the source files named <stem>.cpp and <stem>.h need.
macro(oneplay_source_requires stem)
    set(ONEPLAY_SOURCE_REQUIRES_${stem} ${ARGN})
endmacro()

# The browser sample's samples register themselves in its menu, so leaving one out removes it.
oneplay_source_requires(ParticlesSample particles)
oneplay_source_requires(SpriteSample sprites animations)
oneplay_source_requires(FormsSample animations)
oneplay_source_requires(TerrainSample terrains physics)
oneplay_source_requires(PhysicsCollisionObjectSample physics)
oneplay_source_requires(Audio3DSample audio)
oneplay_source_requires(AudioSample audio)

# Every sample draws text, so every sample needs the ui module; the browser sample's menu is a form.
oneplay_add_sample(basketmaster REQUIRES ui audio physics particles)
oneplay_add_sample(browser REQUIRES ui)
oneplay_add_sample(character GAME_CONFIG_FROM_DXT REQUIRES ui physics animations)
oneplay_add_sample(racer GAME_CONFIG_FROM_DXT REQUIRES ui audio physics animations)
oneplay_add_sample(spaceship REQUIRES ui audio)
# The viewer needs no optional module: it shows what a build with every module off can do.
oneplay_add_sample(viewer)
