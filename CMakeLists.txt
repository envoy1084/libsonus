cmake_minimum_required(VERSION 3.23)
project(
  sonus
  VERSION 0.1.0
  LANGUAGES CXX)

include(GNUInstallDirs)

add_library(sonus STATIC src/version.cpp)
add_library(sonus::core ALIAS sonus)
set_target_properties(
  sonus
  PROPERTIES CXX_EXTENSIONS OFF
             EXPORT_NAME core
             POSITION_INDEPENDENT_CODE ON)
target_compile_features(sonus PUBLIC cxx_std_23)
target_compile_definitions(sonus PRIVATE SONUS_VERSION="${PROJECT_VERSION}")
target_sources(sonus PUBLIC FILE_SET HEADERS BASE_DIRS include FILES
                            include/sonus/version.hpp)

install(
  TARGETS sonus
  EXPORT sonusTargets
  FILE_SET HEADERS)
install(
  EXPORT sonusTargets
  FILE sonusConfig.cmake
  NAMESPACE sonus::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/sonus)

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  if(BUILD_TESTING)
    add_test(
      NAME installed_consumer
      COMMAND
        "${CMAKE_COMMAND}" "-Dconfig=$<CONFIG>"
        "-Dgenerator=${CMAKE_GENERATOR}" "-Dcompiler=${CMAKE_CXX_COMPILER}"
        "-Dsource=${CMAKE_CURRENT_SOURCE_DIR}" "-Dversion=${PROJECT_VERSION}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/install.cmake")
  endif()
endif()
