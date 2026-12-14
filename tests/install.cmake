set(_prefix "${CMAKE_CURRENT_BINARY_DIR}/staged")
set(_build "${CMAKE_CURRENT_BINARY_DIR}/consumer")

execute_process(COMMAND "${CMAKE_COMMAND}" --install . --prefix "${_prefix}"
                        --config "${config}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(
  COMMAND
    "${CMAKE_COMMAND}" -G "${generator}" -S "${source}/tests/consumer" -B
    "${_build}" "-DCMAKE_PREFIX_PATH=${_prefix}"
    "-DCMAKE_CXX_COMPILER=${compiler}" "-DEXPECTED_VERSION=${version}"
    "-DCMAKE_BUILD_TYPE=${config}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" --build "${_build}" --config
                        "${config}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(
  COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${_build}" -C "${config}"
          --output-on-failure COMMAND_ERROR_IS_FATAL ANY)
