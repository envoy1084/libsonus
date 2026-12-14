# An initial cache preserves lists such as universal architectures and emulator
# arguments.
set(_cache "${CMAKE_CURRENT_BINARY_DIR}/consumer-cache.cmake")
file(WRITE "${_cache}" "")
foreach(
  key IN
  ITEMS SONUS_RUNTIME_CHECK
        SONUS_COVERAGE
        CMAKE_TOOLCHAIN_FILE
        CMAKE_CXX_COMPILER
        CMAKE_CXX_COMPILER_TARGET
        CMAKE_CXX_COMPILER_EXTERNAL_TOOLCHAIN
        CMAKE_SYSROOT
        CMAKE_SYSROOT_COMPILE
        CMAKE_SYSROOT_LINK
        CMAKE_OSX_ARCHITECTURES
        CMAKE_OSX_SYSROOT
        CMAKE_OSX_DEPLOYMENT_TARGET
        CMAKE_MSVC_RUNTIME_LIBRARY
        CMAKE_CROSSCOMPILING_EMULATOR
        CMAKE_GENERATOR_INSTANCE
        CMAKE_CXX_COMPILER_LAUNCHER)
  if(DEFINED ${key} AND NOT "${${key}}" STREQUAL "")
    file(APPEND "${_cache}"
         "set(${key} [==[${${key}}]==] CACHE STRING \"Producer setting\")\n")
  endif()
endforeach()

set(_suffix consumer)
if(SONUS_LINK_ONLY)
  set(_suffix consumer_link)
endif()
foreach(mode IN ITEMS installed embedded)
  if(mode STREQUAL "installed" AND NOT SONUS_INSTALL)
    continue()
  endif()
  add_test(
    NAME ${mode}_${_suffix}
    COMMAND
      "${CMAKE_COMMAND}" "-Dmode=${mode}" "-Dconfig=$<CONFIG>"
      "-Dgenerator=${CMAKE_GENERATOR}" "-Dplatform=${CMAKE_GENERATOR_PLATFORM}"
      "-Dtoolset=${CMAKE_GENERATOR_TOOLSET}" "-Dcache=${_cache}"
      "-Dsource=${PROJECT_SOURCE_DIR}" "-Dbinary=${PROJECT_BINARY_DIR}"
      "-Dversion=${PROJECT_VERSION}" "-Dmajor=${PROJECT_VERSION_MAJOR}"
      "-Dminor=${PROJECT_VERSION_MINOR}" "-Dsanitize=${SONUS_SANITIZE}"
      "-Dlink_only=${SONUS_LINK_ONLY}" -P
      "${CMAKE_CURRENT_SOURCE_DIR}/install.cmake")
  set_tests_properties(${mode}_${_suffix} PROPERTIES LABELS package TIMEOUT 600)
endforeach()
