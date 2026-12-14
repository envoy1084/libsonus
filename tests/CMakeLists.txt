foreach(mode IN ITEMS installed embedded)
  add_test(
    NAME ${mode}_consumer
    COMMAND
      "${CMAKE_COMMAND}" "-Dmode=${mode}" "-Dconfig=$<CONFIG>"
      "-Dgenerator=${CMAKE_GENERATOR}" "-Dcompiler=${CMAKE_CXX_COMPILER}"
      "-Dsource=${PROJECT_SOURCE_DIR}" "-Dbinary=${PROJECT_BINARY_DIR}"
      "-Dversion=${PROJECT_VERSION}" "-Dmajor=${PROJECT_VERSION_MAJOR}"
      "-Dminor=${PROJECT_VERSION_MINOR}" "-Dsanitize=${SONUS_SANITIZE}" -P
      "${CMAKE_CURRENT_SOURCE_DIR}/install.cmake")
endforeach()
