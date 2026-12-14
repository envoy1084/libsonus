cmake_minimum_required(VERSION 3.23)
project(sonus_consumer LANGUAGES CXX)

if(SONUS_SOURCE)
  add_subdirectory("${SONUS_SOURCE}" sonus)
else()
  math(EXPR incompatible_minor "${EXPECTED_MINOR} + 1")
  if(EXPECTED_MINOR GREATER 0)
    math(EXPR incompatible_minor "${EXPECTED_MINOR} - 1")
  endif()
  find_package(
    sonus
    ${EXPECTED_MAJOR}.${incompatible_minor}
    QUIET
    CONFIG
    PATHS
    "${CMAKE_PREFIX_PATH}"
    NO_DEFAULT_PATH)
  if(sonus_FOUND)
    message(FATAL_ERROR "Sonus accepted an incompatible version")
  endif()
  find_package(
    sonus
    ${EXPECTED_MAJOR}.${EXPECTED_MINOR}
    REQUIRED
    CONFIG
    PATHS
    "${CMAKE_PREFIX_PATH}"
    NO_DEFAULT_PATH)
endif()

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE sonus::core)
if(SONUS_SANITIZE)
  target_link_options(consumer PRIVATE -fsanitize=address,undefined)
endif()

enable_testing()
add_test(NAME version COMMAND consumer "${EXPECTED_VERSION}")
