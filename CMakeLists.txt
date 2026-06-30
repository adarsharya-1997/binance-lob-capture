cmake_minimum_required(VERSION 3.16)
project(binance_lob_capture LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(APPLE)
  find_program(HOMEBREW_BIN brew)
  if(HOMEBREW_BIN)
    execute_process(
      COMMAND ${HOMEBREW_BIN} --prefix openssl@3
      OUTPUT_VARIABLE HOMEBREW_OPENSSL_PREFIX
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )
    if(HOMEBREW_OPENSSL_PREFIX AND EXISTS "${HOMEBREW_OPENSSL_PREFIX}/include/openssl/ssl.h")
      list(PREPEND CMAKE_PREFIX_PATH "${HOMEBREW_OPENSSL_PREFIX}")
      set(OPENSSL_ROOT_DIR "${HOMEBREW_OPENSSL_PREFIX}" CACHE PATH "OpenSSL root")
    endif()

    execute_process(
      COMMAND ${HOMEBREW_BIN} --prefix boost
      OUTPUT_VARIABLE HOMEBREW_BOOST_PREFIX
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )
    if(HOMEBREW_BOOST_PREFIX AND EXISTS "${HOMEBREW_BOOST_PREFIX}/include/boost/version.hpp")
      list(PREPEND CMAKE_PREFIX_PATH "${HOMEBREW_BOOST_PREFIX}")
    endif()
  endif()
endif()

if(POLICY CMP0167)
  cmake_policy(SET CMP0167 NEW)
endif()

include(FetchContent)
FetchContent_Declare(
  simdjson
  GIT_REPOSITORY https://github.com/simdjson/simdjson.git
  GIT_TAG v3.9.4
)
set(SIMDJSON_DEVELOPER_MODE OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(simdjson)

find_package(Boost CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

add_library(capture_core
  src/decimal.cpp
  src/latency.cpp
  src/time_util.cpp
  src/csv.cpp
  src/order_book.cpp
  src/json_fields.cpp
  src/replay.cpp
  src/ws_client.cpp
  src/capture_engine.cpp
)

target_include_directories(capture_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(capture_core
  PUBLIC
    simdjson::simdjson
    Boost::headers
    OpenSSL::SSL
    OpenSSL::Crypto
    Threads::Threads
)

target_compile_options(capture_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(binance_capture src/main.cpp)
target_link_libraries(binance_capture PRIVATE capture_core)
target_compile_options(binance_capture PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_executable(unit_tests
  tests/unit_tests.cpp
  tests/test_decimal.cpp
  tests/test_csv.cpp
  tests/test_json.cpp
  tests/test_time.cpp
  tests/test_types.cpp
  tests/test_order_book.cpp
  tests/test_replay_e2e.cpp
  tests/test_latency.cpp
  tests/test_pipeline_e2e.cpp
)
target_link_libraries(unit_tests PRIVATE capture_core)
target_compile_definitions(unit_tests PRIVATE TEST_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME unit_tests COMMAND unit_tests)
add_custom_target(tests DEPENDS unit_tests)
