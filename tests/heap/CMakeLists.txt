# Heap tests: one executable built with Google Test, run by ctest as the test "heap". Every test
# fails if it ends with more heap allocated than it started with, and HeapTestSupport.h measures
# what a piece of code allocates and how high its heap peaks (docs/building.md, "Tests and checks").
#
# They read the engine's own allocation counts (utils/AllocationStats.h), which only builds with
# ONEPLAY_ALLOCATION_STATS keep: the debug presets, not the release or sanitizer ones.
if(NOT ONEPLAY_ALLOCATION_STATS)
    message(STATUS "OnePlay heap tests: off, they need ONEPLAY_ALLOCATION_STATS (the debug presets)")
    return()
endif()

# Google Test is made in tests/CMakeLists.txt, for the unit tests and these.
file(GLOB heap_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_executable(oneplay-heap-tests ${heap_sources})
target_link_libraries(oneplay-heap-tests PRIVATE OnePlayLib GTest::gtest)
add_test(NAME heap COMMAND oneplay-heap-tests)
