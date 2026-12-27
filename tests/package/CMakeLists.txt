# A small game built on the library package, the way a game outside this repository is: it finds
# OnePlay with find_package. It is not part of the engine's build; docs/building.md ("Library
# packages") has the commands.
cmake_minimum_required(VERSION 3.26)
project(OnePlayPackageTest LANGUAGES CXX)

find_package(OnePlay CONFIG REQUIRED)

add_executable(package-test WIN32 main.cpp)
target_link_libraries(package-test PRIVATE OnePlay::OnePlayLib)

# The game loads its resources from the folder it runs in.
file(COPY "${OnePlay_RESOURCES}" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")
