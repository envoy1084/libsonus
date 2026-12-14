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
    ${EXPECTED_VERSION}
    EXACT
    REQUIRED
    CONFIG
    PATHS
    "${CMAKE_PREFIX_PATH}"
    NO_DEFAULT_PATH)
endif()

if(NOT SONUS_SOURCE)
  file(
    GLOB_RECURSE _headers
    RELATIVE "${CMAKE_PREFIX_PATH}/include"
    "${CMAKE_PREFIX_PATH}/include/sonus/*.hpp")
  foreach(header IN LISTS _headers)
    string(REPLACE "/" "_" _name "${header}")
    set(_unit "${CMAKE_CURRENT_BINARY_DIR}/${_name}.cpp")
    file(WRITE "${_unit}" "#include <${header}>\n")
    list(APPEND _units "${_unit}")
  endforeach()
  add_library(public_headers OBJECT ${_units})
  target_link_libraries(public_headers PRIVATE sonus::core)
endif()
add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE sonus::core)
if(SONUS_RUNTIME_CHECK)
  target_link_options(consumer PRIVATE "-fsanitize=${SONUS_RUNTIME_CHECK}")
endif()
if(SONUS_COVERAGE)
  target_link_options(consumer PRIVATE -fprofile-instr-generate)
endif()
if(SONUS_SANITIZE)
  target_link_options(consumer PRIVATE -fsanitize=address,undefined)
endif()

enable_testing()
add_test(NAME version COMMAND consumer "${EXPECTED_VERSION}")
