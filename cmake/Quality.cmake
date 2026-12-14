# Developer tools are optional and never run during a normal build.
find_program(SONUS_CLANG_FORMAT clang-format)
find_program(SONUS_CLANG_TIDY clang-tidy)

if(SONUS_CLANG_FORMAT)
  file(
    GLOB_RECURSE
    _format_files
    CONFIGURE_DEPENDS
    "apps/*.cpp"
    "apps/*.hpp"
    "include/*.hpp"
    "src/*.cpp"
    "src/*.hpp"
    "benchmarks/*.cpp"
    "benchmarks/*.hpp"
    "tests/*.cpp"
    "tests/*.hpp")
  add_custom_target(
    format
    COMMENT "Format project C++ files"
    COMMAND "${SONUS_CLANG_FORMAT}" -i ${_format_files}
    VERBATIM)
  add_custom_target(
    format-check
    COMMENT "Check C++ formatting"
    COMMAND "${SONUS_CLANG_FORMAT}" --dry-run -Werror ${_format_files}
    VERBATIM)
endif()

if(SONUS_CLANG_TIDY AND CMAKE_EXPORT_COMPILE_COMMANDS)
  set(_tidy "${SONUS_CLANG_TIDY}")
  if(APPLE)
    execute_process(
      COMMAND xcrun --show-sdk-path
      OUTPUT_VARIABLE _sdk
      OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    set(_tidy "${CMAKE_COMMAND}" -E env "SDKROOT=${_sdk}" "${SONUS_CLANG_TIDY}")
  endif()
  file(GLOB_RECURSE _sources CONFIGURE_DEPENDS "src/*.cpp")
  if(TARGET sonus_cli)
    file(GLOB_RECURSE _cli CONFIGURE_DEPENDS "apps/sonus/*.cpp")
    list(APPEND _sources ${_cli})
  endif()
  if(BUILD_TESTING)
    file(GLOB_RECURSE _tests CONFIGURE_DEPENDS "tests/*.cpp")
    # The package consumer has its own build and compilation database.
    list(FILTER _tests EXCLUDE REGEX "/tests/fuzz/")
    list(REMOVE_ITEM _tests "${PROJECT_SOURCE_DIR}/tests/consumer/main.cpp")
    list(APPEND _sources ${_tests})
  endif()
  if(SONUS_BENCHMARKS)
    list(APPEND _sources "${PROJECT_SOURCE_DIR}/benchmarks/render.cpp"
         "${PROJECT_SOURCE_DIR}/benchmarks/primitives.cpp")
  endif()
  if(SONUS_FUZZ)
    list(APPEND _sources "${PROJECT_SOURCE_DIR}/tests/fuzz/patch.cpp")
  endif()
  add_custom_target(
    lint
    COMMENT "Lint configured C++ sources"
    COMMAND ${_tidy} -p "${PROJECT_BINARY_DIR}" ${_sources}
    VERBATIM)
  if(BUILD_TESTING)
    add_custom_command(
      TARGET lint
      POST_BUILD
      COMMENT "Lint standalone package consumer"
      COMMAND ${_tidy} "${PROJECT_SOURCE_DIR}/tests/consumer/main.cpp" --
              -std=c++23 "-I${PROJECT_SOURCE_DIR}/include"
      VERBATIM)
  endif()
endif()

find_package(Doxygen QUIET)
if(DOXYGEN_FOUND)
  set(DOXYGEN_EXTRACT_ALL YES)
  set(DOXYGEN_HAVE_DOT NO)
  set(DOXYGEN_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/api")
  set(DOXYGEN_STRIP_FROM_PATH "${PROJECT_SOURCE_DIR}/include")
  set(DOXYGEN_GENERATE_LATEX NO)
  doxygen_add_docs(api-docs include/sonus)
endif()
