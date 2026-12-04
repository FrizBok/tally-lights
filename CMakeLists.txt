# Host build of the unit tests without PlatformIO:
#   cmake -B build && cmake --build build && ctest --test-dir build
# PlatformIO users run `pio test -e native` instead; both use the same sources.
cmake_minimum_required(VERSION 3.16)
project(tally_lights_host_tests CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(unity
  GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
  GIT_TAG v2.6.1)
FetchContent_Declare(arduinojson
  GIT_REPOSITORY https://github.com/bblanchon/ArduinoJson.git
  GIT_TAG v7.4.3)
FetchContent_MakeAvailable(unity arduinojson)

file(GLOB_RECURSE CORE_SOURCES ${CMAKE_SOURCE_DIR}/lib/tally_core/src/*.cpp)
add_library(tally_core STATIC ${CORE_SOURCES})
target_include_directories(tally_core PUBLIC ${CMAKE_SOURCE_DIR}/lib/tally_core/src)
target_link_libraries(tally_core PUBLIC ArduinoJson)
target_compile_options(tally_core PRIVATE -Wall -Wextra -Werror)

enable_testing()
file(GLOB TEST_DIRS LIST_DIRECTORIES true ${CMAKE_SOURCE_DIR}/test/test_*)
foreach(dir ${TEST_DIRS})
  get_filename_component(name ${dir} NAME)
  file(GLOB test_sources ${dir}/*.cpp)
  add_executable(${name} ${test_sources})
  target_link_libraries(${name} PRIVATE tally_core unity)
  target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
  add_test(NAME ${name} COMMAND ${name})
endforeach()

# PC version of the bridge's source handling, for the simulators in tools/sim.
if(UNIX)
  add_executable(host_bridge tools/host_bridge/host_bridge.cpp)
  target_link_libraries(host_bridge PRIVATE tally_core)
  target_compile_options(host_bridge PRIVATE -Wall -Wextra -Werror)
endif()
