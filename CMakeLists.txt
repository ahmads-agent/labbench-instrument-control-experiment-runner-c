cmake_minimum_required(VERSION 3.20)

project(labbench
  VERSION 0.1.0
  DESCRIPTION "SCPI-style instrument control and experiment runner"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SQLite3 REQUIRED)
find_package(Threads REQUIRED)

add_library(labbench_core
  src/async_csv_writer.cpp
  src/config.cpp
  src/config_diff.cpp
  src/experiment_runner.cpp
  src/scpi_client.cpp
  src/sqlite_store.cpp
  src/util.cpp)

target_include_directories(labbench_core PUBLIC include)
target_link_libraries(labbench_core PUBLIC SQLite3::SQLite3 Threads::Threads)

if(MSVC)
  target_compile_options(labbench_core PRIVATE /W4)
else()
  target_compile_options(labbench_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(labbench_runner src/runner_main.cpp)
target_link_libraries(labbench_runner PRIVATE labbench_core)

add_executable(labbench_emulator src/device_emulator.cpp)
target_link_libraries(labbench_emulator PRIVATE labbench_core)
