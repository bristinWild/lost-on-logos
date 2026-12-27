cmake_minimum_required(VERSION 3.14)
project(lol_core LANGUAGES CXX)

# The game engine: map reader, pack builder, rules. No Qt, no Logos SDK, so it
# builds and tests on its own (scripts/test-core.sh).
find_package(ZLIB REQUIRED)
find_package(nlohmann_json REQUIRED)

add_library(lol_core STATIC src/pbf.cpp src/pack.cpp src/game.cpp)
target_include_directories(lol_core PUBLIC include)
target_compile_features(lol_core PUBLIC cxx_std_17)
set_target_properties(lol_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(lol_core PRIVATE ZLIB::ZLIB nlohmann_json::nlohmann_json)

if(PROJECT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  enable_testing()
  add_executable(lol_core_tests tests/core_tests.cpp)
  target_link_libraries(lol_core_tests PRIVATE lol_core ZLIB::ZLIB nlohmann_json::nlohmann_json)
  add_test(NAME core COMMAND lol_core_tests)
  add_executable(lol-pack tools/lol_pack.cpp)
  target_link_libraries(lol-pack PRIVATE lol_core)
endif()
