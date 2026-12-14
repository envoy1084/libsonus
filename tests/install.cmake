set(_root "${CMAKE_CURRENT_BINARY_DIR}/${mode} check")
set(_build "${_root}/consumer")
file(REMOVE_RECURSE "${_root}")
if(mode STREQUAL "installed")
  execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${binary}" --prefix "${_root}/stage"
            --config "${config}" COMMAND_ERROR_IS_FATAL ANY)
  file(RENAME "${_root}/stage" "${_root}/moved prefix")
  set(_location "-DCMAKE_PREFIX_PATH=${_root}/moved prefix")
else()
  set(_location "-DSONUS_SOURCE=${source}")
endif()

execute_process(
  COMMAND
    "${CMAKE_COMMAND}" -G "${generator}" -S "${source}/tests/consumer" -B
    "${_build}" "${_location}" "-DCMAKE_CXX_COMPILER=${compiler}"
    "-DEXPECTED_VERSION=${version}" "-DEXPECTED_MAJOR=${major}"
    "-DEXPECTED_MINOR=${minor}" "-DCMAKE_BUILD_TYPE=${config}"
    "-DSONUS_SANITIZE=${sanitize}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" --build "${_build}" --config
                        "${config}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(
  COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${_build}" -C "${config}"
          --output-on-failure COMMAND_ERROR_IS_FATAL ANY)
