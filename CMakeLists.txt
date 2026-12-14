cmake_minimum_required(VERSION 3.23)
project(
  sonus
  VERSION 0.1.0
  LANGUAGES CXX)

include(cmake/Development.cmake)

add_library(sonus STATIC src/version.cpp src/core/render_spec.cpp)
add_library(sonus::core ALIAS sonus)
set_target_properties(
  sonus
  PROPERTIES CXX_EXTENSIONS OFF
             EXPORT_NAME core
             POSITION_INDEPENDENT_CODE ON)
target_compile_features(sonus PUBLIC cxx_std_23)
target_compile_definitions(sonus PRIVATE SONUS_VERSION="${PROJECT_VERSION}")
target_sources(
  sonus
  PUBLIC FILE_SET
         HEADERS
         BASE_DIRS
         include
         FILES
         include/sonus/version.hpp
         include/sonus/core/types.hpp
         include/sonus/core/status.hpp
         include/sonus/core/render_spec.hpp)

sonus_development_options(sonus)
include(cmake/Install.cmake)

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  if(BUILD_TESTING)
    add_subdirectory(tests)
  endif()
endif()
