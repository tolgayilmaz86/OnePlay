# properties-check: checks the YAML reader behind Properties::create, and compares a YAML file with
# the older-format file it was converted from. See main.cpp for its usage.
add_executable(properties-check main.cpp)
# OnePlayLib rather than oneplay-core alone: Game, which the file system reaches, needs the
# module list that OnePlayLib generates.
target_link_libraries(properties-check PRIVATE OnePlayLib)
