# Only standalone, uninstrumented builds may produce a development SDK.
if(NOT SONUS_INSTALL
   OR NOT SONUS_BUILD_CLI
   OR SONUS_SANITIZE
   OR SONUS_COVERAGE
   OR SONUS_RUNTIME_CHECK)
  message(FATAL_ERROR "Packaging requires a plain SDK and CLI build")
endif()
set(CPACK_GENERATOR TGZ)
set(CPACK_PACKAGE_NAME libsonus)
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_VENDOR libsonus)
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_ARCHIVE_THREADS 1)
set(CPACK_PACKAGE_FILE_NAME
    "libsonus-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}"
)
file(WRITE "${PROJECT_BINARY_DIR}/compiler.txt"
     "${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}\n")
include(CPack)
# CPack's directory-based source generator would include ignored local files.
file(
  WRITE "${CPACK_SOURCE_OUTPUT_CONFIG_FILE}"
  "message(FATAL_ERROR \"Use tools/release/rehearse.py for source archives\")\n"
)
