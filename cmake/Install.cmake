include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/sonus")
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/sonusConfigVersion.cmake"
  VERSION "${PROJECT_VERSION}"
  COMPATIBILITY ExactVersion)
install(
  TARGETS sonus
  EXPORT sonusTargets
  FILE_SET HEADERS)
install(
  EXPORT sonusTargets
  FILE sonusConfig.cmake
  NAMESPACE sonus::
  DESTINATION "${_package_dir}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/sonusConfigVersion.cmake"
        DESTINATION "${_package_dir}")
install(FILES schemas/patch.schema.json
        DESTINATION "${CMAKE_INSTALL_DATADIR}/sonus/schemas")
install(FILES third_party/nlohmann/LICENSE.MIT
        DESTINATION "${CMAKE_INSTALL_DATADIR}/sonus/licenses/nlohmann")
install(FILES LICENSE NOTICE
        DESTINATION "${CMAKE_INSTALL_DATADIR}/sonus/licenses")
