set(_root "${CMAKE_CURRENT_BINARY_DIR}/${mode} check")
set(_build "${_root}/consumer")
file(REMOVE_RECURSE "${_root}")
file(COPY "${source}/tests/consumer/" DESTINATION "${_root}/client")
if(mode STREQUAL "installed")
  execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${binary}" --prefix "${_root}/stage"
            --config "${config}" COMMAND_ERROR_IS_FATAL ANY)
  file(RENAME "${_root}/stage" "${_root}/moved prefix")
  set(_location "-DCMAKE_PREFIX_PATH=${_root}/moved prefix")
else()
  set(_location "-DSONUS_SOURCE=${source}")
endif()
set(_generator -G "${generator}")
if(platform)
  list(APPEND _generator -A "${platform}")
endif()
if(toolset)
  list(APPEND _generator -T "${toolset}")
endif()
execute_process(
  COMMAND
    "${CMAKE_COMMAND}" ${_generator} -C "${cache}" -S "${_root}/client" -B
    "${_build}" "${_location}" "-DEXPECTED_VERSION=${version}"
    "-DEXPECTED_MAJOR=${major}" "-DEXPECTED_MINOR=${minor}"
    "-DCMAKE_BUILD_TYPE=${config}" "-DSONUS_SANITIZE=${sanitize}"
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" --build "${_build}" --config
                        "${config}" --parallel 3 COMMAND_ERROR_IS_FATAL ANY)
if(mode STREQUAL "embedded")
  execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${_build}" --config "${config}"
            --prefix "${_root}/host" COMMAND_ERROR_IS_FATAL ANY)
  file(GLOB_RECURSE _installed "${_root}/host/*")
  if(_installed)
    message(
      FATAL_ERROR
        "Embedded Sonus leaked files into the host install: ${_installed}")
  endif()
endif()
if(NOT link_only)
  execute_process(
    COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${_build}" -C "${config}"
            --no-tests=error --output-on-failure COMMAND_ERROR_IS_FATAL ANY)
endif()
